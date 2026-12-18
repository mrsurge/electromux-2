// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/cookie_runtime_probe.h"

#include "android_webview/browser/aw_browser_context.h"
#include "base/check.h"
#include "chrome/common/pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/user_prefs/user_prefs.h"
#include "content/public/browser/browser_thread.h"
#include "gin/dictionary.h"
#include "base/functional/bind.h"
#include "shell/android/session_services.h"
#include "shell/android/permission_runtime_probe.h"
#include "shell/browser/api/electron_api_cookies.h"
#include "shell/browser/api/electron_api_session.h"
#include "shell/common/api/electron_api_url_loader.h"
#include "shell/browser/javascript_environment.h"
#include "shell/browser/session_preferences.h"
#include "shell/browser/session_profile_preferences.h"
#include "shell/common/gin_converters/file_path_converter.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_converters/gurl_converter.h"
#include "shell/common/gin_converters/value_converter.h"
#include "shell/common/gin_helper/event.h"
#include "shell/common/gin_helper/promise.h"
#include "shell/common/node_includes.h"
#include "url/gurl.h"
#include "url/origin.h"

void _register_electron_browser_event_emitter();
void _register_electromux_cookie_probe();

namespace {
electron::api::Session& DefaultSession() {
  return *electron::api::Session::ForAndroidHost(
      electron::JavascriptEnvironment::GetIsolate(),
      android_webview::AwBrowserContext::GetDefault());
}

v8::Local<v8::Object> GetDefaultSession(v8::Isolate* isolate) {
  return DefaultSession().GetWrapper(isolate).ToLocalChecked();
}

PrefService& ProfilePrefs() {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  auto* context = android_webview::AwBrowserContext::GetDefault();
  CHECK(context);
  auto* prefs = context->GetPrefService();
  CHECK(prefs);
  CHECK_EQ(prefs, user_prefs::UserPrefs::Get(context));
  return *prefs;
}

base::DictValue GetProfilePrefs() {
  auto& service = ProfilePrefs();
  CHECK(service.FindPreference(prefs::kSelectFileLastDirectory));
  CHECK(service.FindPreference(prefs::kDevToolsFileSystemPaths));
  base::DictValue result;
  result.Set("sameProfilePrefService", true);
  result.Set("downloadPath", service.GetFilePath(prefs::kDownloadDefaultDirectory).value());
  result.Set("downloadHasUserValue",
             service.GetUserPrefValue(prefs::kDownloadDefaultDirectory) != nullptr);
  result.Set("downloadManaged", service.IsManagedPreference(prefs::kDownloadDefaultDirectory));
  return result;
}

void SetDownloadPath(const base::FilePath& path) {
  DefaultSession().SetDownloadPath(path);
}

void ClearDownloadPath() {
  ProfilePrefs().ClearPref(prefs::kDownloadDefaultDirectory);
}

v8::Local<v8::Promise> FlushProfilePrefs(v8::Isolate* isolate) {
  gin_helper::Promise<void> promise(isolate);
  auto handle = promise.GetHandle();
  ProfilePrefs().CommitPendingWrite(base::BindOnce(
      [](gin_helper::Promise<void> promise) { promise.Resolve(); },
      std::move(promise)));
  return handle;
}

electron::SessionPreferences& Preferences() {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  auto* context = android_webview::AwBrowserContext::GetDefault();
  CHECK(context);
  return electromux::AndroidSessionServices::GetOrCreate(context)
      ->preload_preferences();
}

std::string RegisterPreload(gin_helper::ErrorThrower thrower,
                           electron::PreloadScript script) {
  return DefaultSession().RegisterPreloadScript(thrower, std::move(script));
}

void UnregisterPreload(gin_helper::ErrorThrower thrower, const std::string& id) {
  DefaultSession().UnregisterPreloadScript(thrower, id);
}

std::vector<electron::PreloadScript> GetPreloads() {
  return DefaultSession().GetPreloadScripts();
}

void EnsurePreloads() {
  electron::SessionPreferences::CreateForBrowserContext(
      android_webview::AwBrowserContext::GetDefault());
}

bool MatchesDocument(const std::string& id, const GURL& url,
                     const GURL& origin_url) {
  for (const auto& script : Preferences().preload_scripts()) {
    if (script.id == id)
      return script.MatchesDocument(url, url::Origin::Create(origin_url));
  }
  return false;
}

bool MatchesWorker(const GURL& url) {
  return Preferences().HasServiceWorkerPreloadScript(url);
}

// Diagnostic entry only: exports the actual Electron wrapper, not a Session
// facade. The wrapper uses the same AW context/notifier as Chromium networking.
void Initialize(v8::Local<v8::Object> exports,
                v8::Local<v8::Value>,
                v8::Local<v8::Context> context,
                void*) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  auto* browser_context = android_webview::AwBrowserContext::GetDefault();
  CHECK(browser_context);
  auto* isolate = electron::JavascriptEnvironment::GetIsolate();
  // NodeBindings::CreateEnvironment normally installs this constructor before
  // browser APIs emit events. This diagnostic does not run that bootstrap yet.
  gin_helper::internal::Event::GetConstructor(
      isolate, context, &gin_helper::internal::Event::kWrapperInfo);
  auto& session = DefaultSession();
  auto* cookies = session.Cookies(isolate);
  gin_helper::Dictionary dictionary(isolate, exports);
  dictionary.Set("cookies", cookies->GetWrapper(isolate).ToLocalChecked());
  dictionary.Set("session", session.GetWrapper(isolate).ToLocalChecked());
  dictionary.SetMethod("getDefaultSession", &GetDefaultSession);
  dictionary.SetMethod<&electron::api::SimpleURLLoaderWrapper::Create>("createURLLoader");
  dictionary.SetMethod("registerPreloadScript", &RegisterPreload);
  dictionary.SetMethod("unregisterPreloadScript", &UnregisterPreload);
  dictionary.SetMethod("getPreloadScripts", &GetPreloads);
  dictionary.SetMethod("ensurePreloadRegistry", &EnsurePreloads);
  dictionary.SetMethod("matchesDocument", &MatchesDocument);
  dictionary.SetMethod("matchesServiceWorker", &MatchesWorker);
  dictionary.SetMethod("getSessionProfilePrefs", &GetProfilePrefs);
  dictionary.SetMethod("setDownloadPath", &SetDownloadPath);
  dictionary.SetMethod("clearDownloadPath", &ClearDownloadPath);
  dictionary.SetMethod("flushProfilePrefs", &FlushProfilePrefs);
}
}  // namespace

NODE_LINKED_BINDING_CONTEXT_AWARE(electromux_cookie_probe, Initialize)

namespace electromux {
void RegisterCookieRuntimeProbe() {
  RegisterPermissionRuntimeProbe();
  _register_electron_browser_event_emitter();
  _register_electromux_cookie_probe();
}
}  // namespace electromux
