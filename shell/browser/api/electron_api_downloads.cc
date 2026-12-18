// Copyright (c) Electron contributors. MIT license.
#include "shell/browser/api/electron_api_session.h"
#include "shell/browser/api/electron_api_web_contents.h"

#include "base/strings/string_util.h"
#include "components/download/public/common/download_url_parameters.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/download_item_utils.h"
#include "content/public/browser/download_request_utils.h"
#include "content/public/browser/web_contents.h"
#include "net/http/http_request_headers.h"
#include "net/traffic_annotation/network_traffic_annotation.h"
#include "shell/browser/api/electron_api_download_item.h"
#include "shell/common/asar/asar_util.h"
#include "shell/common/gin_converters/content_converter.h"
#include "shell/common/gin_converters/frame_converter.h"
#include "shell/common/gin_converters/std_converter.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/node_entry_scope.h"

namespace electron::api {

void WebContents::DownloadURL(const GURL& url, gin::Arguments* args) {
  std::map<std::string, std::string> headers;
  gin_helper::Dictionary options;
  if (args->GetNext(&options)) {
    if (options.Has("headers") && !options.Get("headers", &headers)) {
      args->ThrowTypeError("Invalid value for headers - must be an object");
      return;
    }
  }

  GURL download_url = url;
  std::u16string asar_file_name;
  const bool from_asar =
      asar::GetExtractedFileURL(url, &download_url, &asar_file_name);
  std::unique_ptr<download::DownloadUrlParameters> download_params(
      content::DownloadRequestUtils::CreateDownloadForWebContentsMainFrame(
          web_contents(), download_url, MISSING_TRAFFIC_ANNOTATION));
  if (from_asar) {
    // The suggested name is dropped when a page initiator is set.
    download_params->set_suggested_name(asar_file_name);
    download_params->set_initiator(std::nullopt);
  }
  for (const auto& [name, value] : headers) {
    if (base::ToLowerASCII(name) ==
        base::ToLowerASCII(net::HttpRequestHeaders::kReferer)) {
      // Setting a Referer header with HTTPS scheme while the download URL's
      // scheme is HTTP might lead to download failure.
      download_params->set_referrer(GURL(value));
      continue;
    }
    download_params->add_request_header(name, value);
  }

  auto* download_manager =
      web_contents()->GetBrowserContext()->GetDownloadManager();
  download_manager->DownloadUrl(std::move(download_params));
}

void Session::OnDownloadCreated(content::DownloadManager* manager,
                                download::DownloadItem* item) {
  if (item->IsSavePackageDownload())
    return;

  v8::HandleScope handle_scope(isolate_);
#if BUILDFLAG(IS_ANDROID)
  v8::Local<v8::Object> session;
  if (!GetWrapper(isolate_).ToLocal(&session)) {
    item->Cancel(true);
    return;
  }
  auto context = session->GetCreationContextChecked(isolate_);
  v8::Context::Scope scope(context);
  gin_helper::NodeEntryScope callbacks(context, context->Global());
#endif
  auto* handle = DownloadItem::FromOrCreate(isolate_, item);
  v8::Local<v8::Object> handle_object;
  if (!handle->GetWrapper(isolate_).ToLocal(&handle_object))
    return;
  if (item->GetState() == download::DownloadItem::INTERRUPTED)
    handle->SetSavePath(item->GetTargetFilePath());
  content::WebContents* web_contents =
      content::DownloadItemUtils::GetWebContents(item);
  content::RenderFrameHost* frame =
      content::DownloadItemUtils::GetRenderFrameHost(item);
#if BUILDFLAG(IS_ANDROID)
  // AW owns WebContents. Never create a new wrapper for a retired source.
  auto* sender = web_contents ? WebContents::From(web_contents) : nullptr;
  v8::Local<v8::Object> wrapper;
  v8::Local<v8::Value> source = v8::Null(isolate_);
  if (sender && sender->GetWrapper(isolate_).ToLocal(&wrapper))
    source = wrapper;
  bool prevent_default = Emit("will-download", handle_object, source, frame);
#else
  bool prevent_default =
      Emit("will-download", handle_object, web_contents, frame);
#endif
  if (prevent_default) {
    item->Cancel(true);
    item->Remove();
  }
}

}  // namespace electron::api
