// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.

#include <string>

#include "base/android/jni_string.h"
#include "content/public/browser/web_contents.h"
#if defined(ELECTROMUX_ENABLE_BORROWED_WEB_CONTENTS)
#include "shell/android/web_contents_bridge.h"
#include "shell/android/ipc_bridge.h"
#endif

#if defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
#include <memory>

#include "android_webview/browser/aw_browser_context.h"
#include "android_webview/browser/aw_browser_context_store.h"
#include "android_webview/browser/aw_contents.h"
#include "base/check.h"
#include "base/json/json_writer.h"
#include "base/process/process_handle.h"
#include "base/supports_user_data.h"
#include "base/values.h"
#include "content/public/browser/browser_thread.h"
#include "electron/shell/android/session_services.h"
#include "shell/android/permission_manager.h"
#include "shell/browser/session_profile_preferences.h"
#endif

// Must follow WebContents' JNI conversion specialization.
#include "electron/shell/android/draw_fn_jni/BrowserContextBridge_jni.h"

namespace electromux {
#if defined(ELECTROMUX_ENABLE_BORROWED_WEB_CONTENTS)
content::DownloadManagerDelegate* HostDownloadDelegate(content::BrowserContext*);
#endif
namespace {
#if defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
int kContextIdentityKey;
int kSurfaceIdentityKey;
int g_context_count = 0;
int g_surface_count = 0;

std::vector<std::string> RegisterProfilePrefs(PrefRegistrySimple* registry) {
  // Download location is selected explicitly by the app on Android.
  return electron::RegisterSessionProfilePrefs(registry, base::FilePath());
}

std::unique_ptr<android_webview::AwPermissionManager> CreatePermissionManager(
    android_webview::AwBrowserContext& context) {
  return std::make_unique<AndroidPermissionManager>(context);
}

struct Identity : base::SupportsUserData::Data {
  explicit Identity(int value) : value(value) {}
  const int value;
};

// AW still owns all profile services and context lifetimes. This subclass is an
// ownership seam, not an implementation of ElectronBrowserContext or Session.
class HostBrowserContext final : public android_webview::AwBrowserContext {
 public:
  HostBrowserContext(const std::string& name,
                     const base::FilePath& relative_path,
                     bool is_default)
      : AwBrowserContext(name, relative_path, is_default, RegisterProfilePrefs,
                          CreatePermissionManager) {
    SetUserData(&kContextIdentityKey,
                std::make_unique<Identity>(++g_context_count));
  }
#if defined(ELECTROMUX_ENABLE_BORROWED_WEB_CONTENTS)
  content::DownloadManagerDelegate* GetDownloadManagerDelegate() override {
    return HostDownloadDelegate(this);
  }
#endif
  ~HostBrowserContext() override {
    AndroidSessionServices::Shutdown(this);
  }
};

std::unique_ptr<android_webview::AwBrowserContext> CreateContext(
    const std::string& name,
    const base::FilePath& relative_path,
    bool is_default) {
  DCHECK_CURRENTLY_ON(content::BrowserThread::UI);
  return std::make_unique<HostBrowserContext>(name, relative_path, is_default);
}
#endif
}  // namespace

static bool JNI_BrowserContextBridge_InstallFactory(JNIEnv* env) {
#if defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  android_webview::AwBrowserContextStore::SetContextFactoryForEmbedder(
      &CreateContext);
#if defined(ELECTROMUX_ENABLE_BORROWED_WEB_CONTENTS)
  RegisterHostFrameIpcBinder();
#endif
  return true;
#else
  return false;
#endif
}

static std::string JNI_BrowserContextBridge_Describe(
    JNIEnv* env,
    content::WebContents* contents) {
#if defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  DCHECK_CURRENTLY_ON(content::BrowserThread::UI);
  CHECK(contents);
#if defined(ELECTROMUX_ENABLE_BORROWED_WEB_CONTENTS)
  ObserveHostWebContents(contents);
#endif
  auto* context = contents->GetBrowserContext();
  auto* services = AndroidSessionServices::GetOrCreate(context);
  auto* identity = static_cast<Identity*>(
      context->GetUserData(&kContextIdentityKey));
  CHECK(identity);
  if (!contents->GetUserData(&kSurfaceIdentityKey)) {
    contents->SetUserData(&kSurfaceIdentityKey,
                         std::make_unique<Identity>(++g_surface_count));
  }
  const auto* surface = static_cast<Identity*>(
      contents->GetUserData(&kSurfaceIdentityKey));
  base::DictValue report;
  report.Set("pid", base::GetCurrentProcId());
  report.Set("contextId", identity->value);
  report.Set("surfaceId", surface->value);
  report.Set("contextsCreated", g_context_count);
  report.Set("surfacesObserved", g_surface_count);
  report.Set("contextPath", context->GetPath().value());
  report.Set("offTheRecord", context->IsOffTheRecord());
  report.Set("awOwnsWebContents",
              android_webview::AwContents::FromWebContents(contents) != nullptr);
  report.Set("usesDefaultContext",
              context == android_webview::AwBrowserContext::GetDefault());
  report.Set("electronSessionImplemented", false);
  report.Set("electronCookieNotifier", true);
  report.Set("cookieChangeEvents", services->cookie_change_events());
  return base::WriteJson(report).value_or("{}");
#else
  return "{}";
#endif
}
}  // namespace electromux

DEFINE_JNI(BrowserContextBridge)
