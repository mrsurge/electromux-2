// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_app.h"
#include "base/json/json_reader.h"
#include "base/task/thread_pool.h"
#include "base/uuid.h"
#include "shell/android/window_surface_jni.h"
#include "shell/common/gin_helper/promise.h"
#include "shell/browser/api/electron_api_event_emitter.h"
#include "shell/common/gin_converters/file_path_converter.h"
#include "shell/common/gin_converters/value_converter.h"
#include "gin/object_template_builder.h"
#include "android_webview/browser/aw_browser_context.h"
#include "shell/common/gin_converters/callback_converter.h"
#include "shell/common/gin_helper/error_thrower.h"
#include "shell/common/gin_helper/wrappable_pointer_tags.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/node_includes.h"
namespace electron::api {
namespace {
v8::Local<v8::Promise> QuerySettings(gin_helper::Promise<base::DictValue> promise,
                                     base::OnceCallback<std::string()> task) {
  auto handle = promise.GetHandle();
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      std::move(task),
      base::BindOnce([](gin_helper::Promise<base::DictValue> promise, std::string json) {
        auto result = base::JSONReader::ReadDict(json, base::JSON_PARSE_RFC);
        if (result) promise.Resolve(*result);
        else promise.RejectWithErrorMessage("Android settings lookup failed");
      }, std::move(promise)));
  return handle;
}
v8::Local<v8::Promise> CheckAndroidPermissions(v8::Isolate* isolate,
                                              std::vector<std::string> names) {
  gin_helper::Promise<base::DictValue> promise(isolate);
  auto handle = promise.GetHandle();
  for (const auto& name : names) {
    if (name.empty() || name.find('\0') != std::string::npos) {
      promise.RejectWithErrorMessage("Expected nonempty Android permission names");
      return handle;
    }
  }
  return QuerySettings(std::move(promise), base::BindOnce(&electromux::QueryAndroidPermissions, std::move(names)));
}
v8::Local<v8::Promise> IsAndroidBatteryOptimizationExempt(v8::Isolate* isolate) {
  gin_helper::Promise<bool> promise(isolate);
  auto handle = promise.GetHandle();
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce(&electromux::QueryBatteryOptimizationExemption),
      base::BindOnce([](gin_helper::Promise<bool> promise, int result) {
        if (result < 0)
          promise.RejectWithErrorMessage("Android battery optimization lookup failed");
        else
          promise.Resolve(result != 0);
      }, std::move(promise)));
  return handle;
}
v8::Local<v8::Promise> StartSession(v8::Isolate* isolate, base::DictValue options,
                                    base::OnceCallback<void(std::string)> interrupted) {
  gin_helper::Promise<std::string> promise(isolate);
  auto handle = promise.GetHandle();
  const auto* title = options.FindString("title");
  auto awake = options.FindBool("keepCpuAwake");
  if (!title || title->empty() || (options.contains("keepCpuAwake") && !awake.has_value())) {
    promise.RejectWithErrorMessage("Expected title and optional boolean keepCpuAwake");
    return handle;
  }
  auto token = base::Uuid::GenerateRandomV4().AsLowercaseString();
  electromux::StartAndroidSession(token, *title, awake.value_or(false),
      base::BindOnce([](gin_helper::Promise<std::string> promise, std::string id, std::string error) {
        if (error.empty()) promise.Resolve(id);
        else promise.RejectWithErrorMessage(error);
      }, std::move(promise), token), std::move(interrupted));
  return handle;
}
std::string StartAndroidOngoingWork(gin_helper::ErrorThrower thrower, base::DictValue options,
                                    base::OnceCallback<void(std::string)> interrupted) {
  const auto* title = options.FindString("title");
  const auto* body = options.FindString("body");
  auto timeout = options.FindInt("timeoutMs");
  if (!title || title->empty() || !timeout || *timeout <= 0 || (options.contains("body") && !body)) {
    thrower.ThrowTypeError("Expected title, optional body and a positive integer timeoutMs");
    return {};
  }
  auto token = base::Uuid::GenerateRandomV4().AsLowercaseString();
  auto error = electromux::StartOngoingWork(token, *title, body ? *body : "", *timeout, std::move(interrupted));
  if (!error.empty()) {
    thrower.ThrowError(error);
    return {};
  }
  return token;
}
v8::Local<v8::Promise> CheckStorageAccess(v8::Isolate* isolate, gin::Arguments* args) {
  gin_helper::Promise<base::DictValue> promise(isolate);
  std::string path;
  if (args->Length() != 1 || !args->GetNext(&path) || path.empty() ||
      path.front() != '/' || path.find('\0') != std::string::npos) {
    promise.RejectWithErrorMessage("Expected one absolute Android path");
    return promise.GetHandle();
  }
  return QuerySettings(std::move(promise),
                       base::BindOnce(&electromux::QueryStorageAccess, std::move(path)));
}
v8::Local<v8::Promise> CheckNotificationDelivery(v8::Isolate* isolate, gin::Arguments* args) {
  gin_helper::Promise<base::DictValue> promise(isolate);
  std::string channel;
  if (args->Length() && (!args->GetNext(&channel) || channel.empty() ||
                         channel.find('\0') != std::string::npos || args->Length() != 1)) {
    promise.RejectWithErrorMessage("Expected an optional nonempty notification channel ID");
    return promise.GetHandle();
  }
  return QuerySettings(std::move(promise), base::BindOnce(&electromux::QueryNotificationDelivery, std::move(channel)));
}
}  // namespace
gin::WrapperInfo App::kWrapperInfo = electron::MakeWrapperInfo(electron::kElectronApp);
App::App() { Browser::Get()->AddObserver(this); }
App::~App() { Browser::Get()->RemoveObserver(this); }
// Android executes the packaged APK host, not a desktop electron executable.
bool App::IsPackaged() { return true; }
void App::OnQuit() { Emit("quit", 0); }
base::FilePath App::GetPath(gin_helper::ErrorThrower thrower, const std::string& name) {
  if (name == "userData" || name == "sessionData")
    return android_webview::AwBrowserContext::GetDefault()->GetPath();
  thrower.ThrowError("Android app.getPath does not support " + name + " yet");
  return {};
}
const gin::WrapperInfo* App::wrapper_info() const { return &kWrapperInfo; }
const char* App::GetHumanReadableName() const { return "Electron / App"; }
void App::Trace(cppgc::Visitor* visitor) const {
  gin::Wrappable<App>::Trace(visitor);
  visitor->Trace(command_line_);
  visitor->Trace(client_cert_password_handler_);
  visitor->Trace(name_string_);
  visitor->Trace(version_string_);
  visitor->Trace(app_path_value_);
}
gin::ObjectTemplateBuilder App::GetObjectTemplateBuilder(v8::Isolate* isolate) {
  // The Android Browser singleton has process lifetime.
  auto* browser = Browser::Get();
  return gin::Wrappable<App>::GetObjectTemplateBuilder(isolate)
      .SetMethod("isAndroidBatteryOptimizationExempt", base::BindRepeating(&IsAndroidBatteryOptimizationExempt))
      .SetMethod("startAndroidSession", base::BindRepeating(&StartSession))
      .SetMethod("setAndroidSessionCpuAwake", base::BindRepeating(&electromux::SetSessionAwake))
      .SetMethod("stopAndroidSession", base::BindRepeating(&electromux::StopAndroidSession))
      .SetMethod("startAndroidOngoingWork", base::BindRepeating(&StartAndroidOngoingWork))
      .SetMethod("finishAndroidOngoingWork", base::BindRepeating(&electromux::FinishOngoingWork))
      .SetMethod("checkAndroidStorageAccess", base::BindRepeating(&CheckStorageAccess))
      .SetMethod("checkAndroidNotificationDelivery", base::BindRepeating(&CheckNotificationDelivery))
      .SetMethod("checkAndroidPermissions", base::BindRepeating(&CheckAndroidPermissions))
      .SetMethod("quit", base::BindRepeating(&Browser::Quit, base::Unretained(browser)))
      .SetMethod("exit", base::BindRepeating([](std::optional<int> code) {
        const int exit_code = code.value_or(0);
        App::Get()->Emit("quit", exit_code);
        Browser::Get()->ExitWithCode(exit_code);
      }))
      .SetMethod("isReady", base::BindRepeating(&Browser::is_ready, base::Unretained(browser)))
      .SetMethod("whenReady", base::BindRepeating(&Browser::WhenReady, base::Unretained(browser)))
      .SetMethod("getName", &App::GetNameString)
      .SetMethod("setName", base::BindRepeating(&Browser::SetName, base::Unretained(browser)))
      .SetMethod("setAboutPanelOptions", base::BindRepeating(&Browser::SetAboutPanelOptions, base::Unretained(browser)))
      .SetMethod("showAboutPanel", base::BindRepeating(&Browser::ShowAboutPanel, base::Unretained(browser)))
      .SetMethod("getVersion", &App::GetVersionString)
      .SetMethod("setVersion", base::BindRepeating(&Browser::SetVersion, base::Unretained(browser)))
      .SetProperty("commandLine", &App::GetCommandLine)
      .SetMethod("getPath", &App::GetPath)
      .SetMethod("getAppPath", &App::GetAppPathValue)
      .SetMethod("setAppPath", &App::SetAppPath);
}
}  // namespace electron::api
namespace {
void Initialize(v8::Local<v8::Object> exports, v8::Local<v8::Value>,
                v8::Local<v8::Context> context, void*) {
  gin_helper::Dictionary dictionary(v8::Isolate::GetCurrent(), exports);
  auto* app = electron::api::App::Get();
  auto* isolate = v8::Isolate::GetCurrent();
  v8::Local<v8::Object> wrapper;
  if (app->GetWrapper(isolate).ToLocal(&wrapper))
    std::ignore = wrapper->SetPrototype(context, electron::GetEventEmitterPrototype(isolate));
  dictionary.Set("app", app);
}
}
NODE_LINKED_BINDING_CONTEXT_AWARE(electron_browser_app, Initialize)
