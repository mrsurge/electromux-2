// Copyright (c) 2014 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_web_contents.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "third_party/blink/public/mojom/frame/user_activation_notification_type.mojom.h"
#include "net/base/net_errors.h"
#include "shell/browser/javascript_environment.h"
#include "shell/common/gin_converters/frame_converter.h"
#include "shell/common/gin_converters/callback_converter.h"
#include "gin/data_object_builder.h"
#include "shell/common/gin_helper/node_entry_scope.h"
namespace gin {
template <>
struct Converter<content::JavaScriptDialogType> {
  static v8::Local<v8::Value> ToV8(v8::Isolate* isolate,
                                   content::JavaScriptDialogType val) {
    switch (val) {
      case content::JAVASCRIPT_DIALOG_TYPE_ALERT:
        return gin::ConvertToV8(isolate, "alert");
      case content::JAVASCRIPT_DIALOG_TYPE_CONFIRM:
        return gin::ConvertToV8(isolate, "confirm");
      case content::JAVASCRIPT_DIALOG_TYPE_PROMPT:
        return gin::ConvertToV8(isolate, "prompt");
    }
  }
};

}  // namespace gin
namespace electron::api {
void WebContents::RunJavaScriptDialog(content::WebContents* web_contents,
                                      content::RenderFrameHost* rfh,
                                      content::JavaScriptDialogType dialog_type,
                                      const std::u16string& message_text,
                                      const std::u16string& default_prompt_text,
                                      DialogClosedCallback callback,
                                      bool* did_suppress_message) {
  CHECK_EQ(web_contents, this->web_contents());

  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope scope(isolate);
#if BUILDFLAG(IS_ANDROID)
  if (!js_initialized_ || !rfh || !rfh->IsRenderFrameLive() ||
      !CanUseAndroidFrameApi(rfh)) {
    std::move(callback).Run(false, std::u16string());
    return;
  }
  auto context = host_context_.Get(isolate);
  v8::Context::Scope context_scope(context);
  gin_helper::NodeEntryScope callbacks(context, context->Global());
#endif
  auto info = gin::DataObjectBuilder(isolate)
                  .Set("frame", rfh)
                  .Set("dialogType", dialog_type)
                  .Set("messageText", message_text)
                  .Set("defaultPromptText", default_prompt_text)
                  .Build();

  EmitWithoutEvent("-run-dialog", info,
                   ResyncFocusAfterDialog(std::move(callback)));
}

void WebContents::CancelDialogs(content::WebContents* web_contents,
                                bool reset_state) {
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope scope(isolate);
#if BUILDFLAG(IS_ANDROID)
  if (!js_initialized_) return;
  auto context = host_context_.Get(isolate);
  v8::Context::Scope context_scope(context);
  gin_helper::NodeEntryScope callbacks(context, context->Global());
#endif
  EmitWithoutEvent(
      "-cancel-dialogs",
      gin::DataObjectBuilder(isolate).Set("resetState", reset_state).Build());
}

void WebContents::NotifyUserActivation() {
  content::RenderFrameHost* frame = web_contents()->GetPrimaryMainFrame();
  if (frame && frame->IsRenderFrameLive())
    frame->NotifyUserActivation(
        blink::mojom::UserActivationNotificationType::kInteraction);
}

void WebContents::BeforeUnloadFired(content::WebContents* tab,
                                    bool proceed,
                                    bool* proceed_to_fire_unload) {

#if BUILDFLAG(IS_ANDROID)
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  auto context = host_context_.Get(isolate);
  v8::Context::Scope context_scope(context);
  gin_helper::NodeEntryScope callbacks(context, context->Global());
#endif
  // Note that Chromium does not emit this for navigations.

  // Only the types a user may be looking at get to veto the unload; every
  // other type unloads regardless of |proceed|. The event is internal (specs
  // watch it); preventing it vetoes too.
  const bool interactive = type_ == Type::kBrowserWindow ||
                           type_ == Type::kOffScreen ||
                           type_ == Type::kBrowserView;
  const bool prevented = Emit("-before-unload-fired", proceed);
  *proceed_to_fire_unload = !prevented && (proceed || !interactive);
}

void WebContents::RunBeforeUnloadDialog(content::WebContents* web_contents,
                                        content::RenderFrameHost* rfh,
                                        bool is_reload,
                                        DialogClosedCallback callback) {

#if BUILDFLAG(IS_ANDROID)
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  auto context = host_context_.Get(isolate);
  v8::Context::Scope context_scope(context);
  gin_helper::NodeEntryScope callbacks(context, context->Global());
#endif
  bool default_prevented = Emit("will-prevent-unload");

  if (pending_unload_url_.has_value() && !default_prevented) {
    GURL url = std::exchange(pending_unload_url_, std::nullopt).value();
#if BUILDFLAG(IS_ANDROID)
    EmitLoadFailure(net::ERR_ABORTED, net::ErrorToShortString(net::ERR_ABORTED),
                    url, true);
#else
    EmitDidFailLoad(net::ERR_ABORTED, net::ErrorToShortString(net::ERR_ABORTED),
                    url, true);
#endif
  }

  ResyncFocusAfterDialog(std::move(callback))
      .Run(default_prevented, std::u16string());
}

}  // namespace electron::api
