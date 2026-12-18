// Copyright (c) 2015 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_session.h"
#include <set>
#include <utility>
#include "base/functional/callback_helpers.h"
#include "shell/common/gin_converters/gurl_converter.h"
#include "shell/common/gin_converters/std_converter.h"
#include "base/functional/bind.h"
#include "content/public/browser/storage_partition.h"
#include "net/base/net_errors.h"
#include "net/base/address_list.h"
#include "shell/browser/net/resolve_host_function.h"
#include "shell/common/gin_converters/net_converter.h"
#include "services/network/public/mojom/clear_data_filter.mojom.h"
#include "services/network/public/mojom/network_context.mojom.h"
#include "shell/common/gin_helper/promise.h"
#include "content/public/browser/browser_context.h"
#include "shell/browser/api/electron_api_cookies.h"
#include "shell/browser/api/electron_api_app.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/node_includes.h"
#include "shell/browser/api/electron_api_protocol.h"
#include "shell/browser/javascript_environment.h"
#include "shell/browser/session_preferences.h"
#include "shell/browser/session_profile_preferences.h"
#include "shell/common/gin_converters/file_path_converter.h"
#include "shell/common/gin_helper/error_thrower.h"
namespace electron::api {
void Session::SetDownloadPath(const base::FilePath& path) {
  SetSessionDownloadPath(ProfilePrefs(), path);
}

bool Session::IsPersistent() {
  return !native_browser_context()->IsOffTheRecord();
}

std::string Session::RegisterPreloadScript(gin_helper::ErrorThrower thrower,
                                           PreloadScript new_preload_script) {
  auto* prefs = SessionPreferences::FromBrowserContext(native_browser_context());
  CHECK(prefs);
  auto result = prefs->RegisterPreloadScript(std::move(new_preload_script));
  if (!result.has_value()) {
    thrower.ThrowError(result.error());
    return "";
  }
  return std::move(result).value();
}

void Session::UnregisterPreloadScript(gin_helper::ErrorThrower thrower,
                                      const std::string& script_id) {
  auto* prefs = SessionPreferences::FromBrowserContext(native_browser_context());
  CHECK(prefs);
  auto result = prefs->UnregisterPreloadScript(script_id);
  if (!result.has_value())
    thrower.ThrowError(result.error());
}

std::vector<PreloadScript> Session::GetPreloadScripts() const {
  auto* prefs = SessionPreferences::FromBrowserContext(native_browser_context());
  CHECK(prefs);
  return prefs->preload_scripts();
}

api::Cookies* Session::Cookies(v8::Isolate* isolate) {
  if (!cookies_) {
    cookies_ = api::Cookies::Create(isolate, native_browser_context(), CookieNotifier());
  }
  return cookies_;
}

v8::Local<v8::Value> Session::GetPath(v8::Isolate* isolate) {
  if (native_browser_context()->IsOffTheRecord()) {
    return v8::Null(isolate);
  }
  return gin::ConvertToV8(isolate, native_browser_context()->GetPath());
}

void Session::New() {
  gin_helper::ErrorThrower(JavascriptEnvironment::GetIsolate())
      .ThrowError("Session objects cannot be created with 'new'");
}

v8::Local<v8::Promise> Session::GetCacheSize() {
  gin_helper::Promise<int64_t> promise(isolate_);
  auto handle = promise.GetHandle();

  native_browser_context()->GetDefaultStoragePartition()
      ->GetNetworkContext()
      ->ComputeHttpCacheSize(
          base::Time(), base::Time::Max(),
          base::BindOnce(
              [](gin_helper::Promise<int64_t> promise, bool is_upper_bound,
                 int64_t size_or_error) {
                if (size_or_error < 0) {
                  promise.RejectWithErrorMessage(
                      net::ErrorToString(size_or_error));
                } else {
                  promise.Resolve(size_or_error);
                }
              },
              std::move(promise)));

  return handle;
}

v8::Local<v8::Promise> Session::ClearCache() {
  gin_helper::Promise<void> promise(isolate_);
  auto handle = promise.GetHandle();

  native_browser_context()->GetDefaultStoragePartition()
      ->GetNetworkContext()
      ->ClearHttpCache(base::Time(), base::Time::Max(), nullptr,
                       base::BindOnce(gin_helper::Promise<void>::ResolvePromise,
                                      std::move(promise)));

  return handle;
}

v8::Local<v8::Promise> Session::ClearCodeCaches(
    const gin_helper::Dictionary& options) {
  auto* isolate = JavascriptEnvironment::GetIsolate();
  gin_helper::Promise<void> promise(isolate);
  v8::Local<v8::Promise> handle = promise.GetHandle();

  std::set<GURL> url_list;
  base::RepeatingCallback<bool(const GURL&)> url_matcher = base::NullCallback();
  if (options.Get("urls", &url_list) && !url_list.empty()) {
    url_matcher = base::BindRepeating(
        [](const std::set<GURL>& url_list, const GURL& url) {
          return url_list.contains(url);
        },
        url_list);
  }

  native_browser_context()->GetDefaultStoragePartition()->ClearCodeCaches(
      base::Time(), base::Time::Max(), url_matcher,
      base::BindOnce(gin_helper::Promise<void>::ResolvePromise,
                     std::move(promise)));

  return handle;
}

void Session::FlushStorageData() {
  native_browser_context()->GetDefaultStoragePartition()->Flush();
}

v8::Local<v8::Promise> Session::CloseAllConnections() {
  gin_helper::Promise<void> promise(isolate_);
  auto handle = promise.GetHandle();

  native_browser_context()->GetDefaultStoragePartition()
      ->GetNetworkContext()
      ->CloseAllConnections(base::BindOnce(
          gin_helper::Promise<void>::ResolvePromise, std::move(promise)));

  return handle;
}

api::Protocol* Session::Protocol() {
  return protocol_.Get();
}

Session* Session::InitializeNewSession(v8::Isolate* isolate, Session* session) {
  v8::TryCatch try_catch(isolate);
  gin_helper::CallMethod(isolate, session, "_init");
  if (try_catch.HasCaught()) {
    node::errors::TriggerUncaughtException(isolate, try_catch);
    return nullptr;
  }

  v8::Local<v8::Object> wrapper;
  if (!session->GetWrapper(isolate).ToLocal(&wrapper)) {
    return nullptr;
  }
  App::Get()->EmitWithoutEvent("session-created", wrapper);

  return session;
}
v8::Local<v8::Promise> Session::ResolveHost(
    std::string host,
    std::optional<network::mojom::ResolveHostParametersPtr> params) {
  gin_helper::Promise<gin_helper::Dictionary> promise(isolate_);
  v8::Local<v8::Promise> handle = promise.GetHandle();

  auto fn = base::MakeRefCounted<ResolveHostFunction>(
      native_browser_context(), std::move(host),
      params ? std::move(params.value()) : nullptr,
      base::BindOnce(
          [](gin_helper::Promise<gin_helper::Dictionary> promise,
             int64_t net_error, const std::optional<net::AddressList>& addrs) {
            if (net_error < 0) {
              promise.RejectWithErrorMessage(net::ErrorToString(net_error));
            } else {
              DCHECK(addrs.has_value() && !addrs->empty());

              v8::HandleScope handle_scope(promise.isolate());
              auto dict =
                  gin_helper::Dictionary::CreateEmpty(promise.isolate());
              dict.Set("endpoints", addrs->endpoints());
              promise.Resolve(dict);
            }
          },
          std::move(promise)));

  fn->Run();

  return handle;
}
}  // namespace electron::api
