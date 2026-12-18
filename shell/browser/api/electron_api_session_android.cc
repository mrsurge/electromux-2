// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_session.h"
#include "android_webview/browser/aw_browser_context.h"
#include "base/check.h"
#include "components/prefs/pref_service.h"
#include "components/user_prefs/user_prefs.h"
#include "content/public/browser/browser_thread.h"
#include "shell/android/session_services.h"
#include "shell/android/permission_manager.h"
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/common/gin_converters/callback_converter.h"
#include "shell/common/gin_converters/content_converter.h"
#include "shell/android/session_partition.h"
#include "shell/browser/api/electron_api_cookies.h"
#include "shell/browser/api/electron_api_web_request.h"
#include "shell/browser/browser.h"
#include "shell/browser/protocol_registry.h"
#include "shell/browser/api/electron_api_protocol.h"
#include "shell/browser/javascript_environment.h"
#include "shell/browser/preload_script.h"
#include "shell/common/gin_converters/file_path_converter.h"
#include "shell/common/gin_converters/net_converter.h"
#include "shell/common/gin_helper/error_thrower.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_converters/value_converter.h"
#include "shell/common/node_includes.h"
#include "shell/common/gin_helper/wrappable_pointer_tags.h"
#include "v8/include/cppgc/allocation.h"
#include "v8/include/v8-cppgc.h"

namespace electron::api {
namespace {
int kHostSessionKey;
struct UserDataLink : base::SupportsUserData::Data {
  explicit UserDataLink(cppgc::WeakPersistent<gin::WeakCell<Session>> value)
      : session(value) {}
  cppgc::WeakPersistent<gin::WeakCell<Session>> session;
};
}  // namespace

gin::WrapperInfo Session::kWrapperInfo =
    electron::MakeWrapperInfo(electron::kElectronSession);

Session::Session(v8::Isolate* isolate, content::BrowserContext* context)
    : isolate_(isolate), native_browser_context_(context) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  CHECK(electromux::IsSessionContext(context));
  auto* services = electromux::AndroidSessionServices::GetOrCreate(context);
  if (!services->has_protocols()) {
    services->InstallProtocols({new ProtocolRegistry(context),
                                [](ProtocolRegistry* registry) { delete registry; }});
  }
  api::Protocol::GetConstructor(isolate, isolate->GetCurrentContext(),
                               &api::Protocol::kWrapperInfo);
  protocol_ = api::Protocol::Create(isolate, &services->protocols());
  context->GetDownloadManager()->AddObserver(this);
  gin::PerIsolateData::From(isolate)->AddDisposeObserver(this);
  context->SetUserData(&kHostSessionKey, std::make_unique<UserDataLink>(
      cppgc::WeakPersistent<gin::WeakCell<Session>>(
          weak_factory_.GetWeakCell(isolate->GetCppHeap()->GetAllocationHandle()))));
}

WebRequest* Session::WebRequest(v8::Isolate* isolate) {
  if (!web_request_)
    web_request_ = api::WebRequest::Create(isolate, base::PassKey<Session>{}, {});
  return web_request_;
}

void Session::SetPermissionRequestHandler(v8::Local<v8::Value> value, gin::Arguments* args) {
  auto& manager = electromux::AndroidSessionServices::GetOrCreate(native_browser_context())->permissions();
  if (value->IsNull()) {
    manager.SetRequestHandler({}, {});
    return;
  }
  using Decision = electromux::AndroidPermissionManager::Decision;
  using Handler = base::RepeatingCallback<void(v8::Local<v8::Value>, blink::PermissionType,
                                               Decision, const base::Value&)>;
  Handler handler;
  if (!gin::ConvertFromV8(args->isolate(), value, &handler)) {
    args->ThrowTypeError("Must pass null or function");
    return;
  }
  manager.SetRequestHandler(base::BindRepeating(
      [](Handler fn, content::WebContents* contents, blink::PermissionType permission,
         Decision respond, const base::Value& details) {
        auto* isolate = JavascriptEnvironment::GetIsolate();
        v8::HandleScope handles(isolate);
        auto wrapper = api::WebContents::From(contents)->GetWrapper(isolate).ToLocalChecked();
        v8::Context::Scope scope(wrapper->GetCreationContextChecked(isolate));
        fn.Run(wrapper, permission, std::move(respond), details);
      }, std::move(handler)), base::BindRepeating([](content::WebContents* contents) {
        return api::WebContents::From(contents) != nullptr;
      }));
}

Session::~Session() { Dispose(); }

Session* Session::FromPartition(v8::Isolate* isolate,
                              const std::string& partition,
                              base::DictValue options) {
  auto* context = options.empty() ? electromux::ResolvePartition(partition) : nullptr;
  if (!context) {
    gin_helper::ErrorThrower(isolate).ThrowError(
        "Android Session requires a persistent partition and default options");
    return nullptr;
  }
  return FromOrCreate(isolate, context);
}

Session* Session::FromOrCreate(v8::Isolate* isolate, content::BrowserContext* context) {
  CHECK(electromux::IsSessionContext(context));
  if (auto* cell = FromBrowserContext(context); cell && cell->Get())
    return cell->Get();
  return InitializeNewSession(isolate, ForAndroidHost(isolate, context));
}

Session* Session::ForAndroidHost(v8::Isolate* isolate, content::BrowserContext* context) {
  CHECK_EQ(isolate, JavascriptEnvironment::GetIsolate());
  CHECK(electromux::IsSessionContext(context));
  if (auto* cell = FromBrowserContext(context); cell && cell->Get())
    return cell->Get();
  // Constructible classes require their real prototype to be installed first.
  GetConstructor(isolate, isolate->GetCurrentContext(), &kWrapperInfo);
  return cppgc::MakeGarbageCollected<Session>(
      isolate->GetCppHeap()->GetAllocationHandle(), isolate, context);
}

gin::WeakCell<Session>* Session::FromBrowserContext(content::BrowserContext* context) {
  auto* link = static_cast<UserDataLink*>(context->GetUserData(&kHostSessionKey));
  return link && link->session ? link->session.Get() : nullptr;
}

PrefService& Session::ProfilePrefs() {
  auto* service = user_prefs::UserPrefs::Get(native_browser_context());
  CHECK(service);
  return *service;
}

CookieChangeNotifier& Session::CookieNotifier() {
  return electromux::AndroidSessionServices::GetOrCreate(native_browser_context())
      ->cookie_notifier();
}

void Session::Dispose() {
  if (!keep_alive_)
    return;
  gin::PerIsolateData::From(isolate_)->RemoveDisposeObserver(this);
  native_browser_context_->GetDownloadManager()->RemoveObserver(this);
  weak_factory_.Invalidate();
  native_browser_context_ = nullptr;
  keep_alive_.Clear();
}

void Session::OnBeforeMicrotasksRunnerDispose(v8::Isolate*) { Dispose(); }

void Session::FillObjectTemplate(v8::Isolate* isolate,
                                 v8::Local<v8::ObjectTemplate> templ) {
  // Portable native core only. The browser JS module and its full API are not
  // registered by this host entry; unsupported desktop services stay unbound.
  gin::ObjectTemplateBuilder(isolate, GetClassName(), templ)
      .SetMethod("setPermissionRequestHandler", &Session::SetPermissionRequestHandler)
      .SetMethod("resolveHost", &Session::ResolveHost)
      .SetMethod("getCacheSize", &Session::GetCacheSize)
      .SetMethod("clearCache", &Session::ClearCache)
      .SetMethod("clearCodeCaches", &Session::ClearCodeCaches)
      .SetMethod("flushStorageData", &Session::FlushStorageData)
      .SetMethod("closeAllConnections", &Session::CloseAllConnections)
      .SetMethod("isPersistent", &Session::IsPersistent)
      .SetMethod("getStoragePath", &Session::GetPath)
      .SetMethod("setDownloadPath", &Session::SetDownloadPath)
      .SetMethod("registerPreloadScript", &Session::RegisterPreloadScript)
      .SetMethod("unregisterPreloadScript", &Session::UnregisterPreloadScript)
      .SetMethod("getPreloadScripts", &Session::GetPreloadScripts)
      .SetProperty("storagePath", &Session::GetPath)
      .SetProperty("webRequest", &Session::WebRequest)
      .SetProperty("cookies", &Session::Cookies)
      .SetProperty("protocol", &Session::Protocol)
      .Build();
}

void Session::Trace(cppgc::Visitor* visitor) const {
  gin::Wrappable<Session>::Trace(visitor);
  visitor->Trace(web_request_);
  visitor->Trace(cookies_);
  visitor->Trace(protocol_);
  visitor->Trace(weak_factory_);
}
const gin::WrapperInfo* Session::wrapper_info() const { return &kWrapperInfo; }
const char* Session::GetHumanReadableName() const { return "Electron / Session"; }
}  // namespace electron::api

namespace {
using electron::api::Session;
Session* FromPartition(const std::string& partition, gin::Arguments* args) {
  if (!electron::Browser::Get()->is_ready()) {
    args->ThrowTypeError("Session can only be received when app is ready");
    return nullptr;
  }
  base::DictValue options;
  args->GetNext(&options);
  return Session::FromPartition(args->isolate(), partition, std::move(options));
}
Session* FromPath(gin::Arguments* args) {
  args->ThrowTypeError("Android Session.fromPath is not supported yet");
  return nullptr;
}
void Initialize(v8::Local<v8::Object> exports, v8::Local<v8::Value>,
                v8::Local<v8::Context> context, void*) {
  auto* isolate = v8::Isolate::GetCurrent();
  gin_helper::Dictionary dict(isolate, exports);
  dict.SetMethod<&FromPartition>("fromPartition");
  dict.SetMethod<&FromPath>("fromPath");
  dict.Set("Session", Session::GetConstructor(isolate, context, &Session::kWrapperInfo));
}
}
NODE_LINKED_BINDING_CONTEXT_AWARE(electron_browser_session, Initialize)
