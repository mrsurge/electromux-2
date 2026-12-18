// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_browser_window.h"

#include "shell/android/window_surface_jni.h"
#include "shell/android/renderer_process_policy.h"
#include "shell/android/session_partition.h"
#include "shell/android/popup_window.h"
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/browser/browser.h"
#include "base/files/file_path.h"
#include "base/logging.h"
#include "base/command_line.h"
#include "base/environment.h"
#include "shell/browser/native_window.h"
#include "shell/common/gin_helper/constructor.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/handle.h"
#include "shell/common/gin_helper/object_template_builder.h"
#include "shell/common/node_includes.h"

namespace electron::api {
namespace {
bool ReadFailUnsupported(gin::Arguments* args, bool* fail) {
  auto* command = base::CommandLine::ForCurrentProcess();
  std::optional<std::string> value;
  if (command->HasSwitch("fail-unsupported")) {
    value = command->GetSwitchValueASCII("fail-unsupported");
    if (value->empty()) value = "true";
  } else {
    value = base::Environment::Create()->GetVar("ELECTROMUX_FAIL_UNSUPPORTED");
  }
  if (!value || *value == "true") { *fail = true; return true; }
  if (*value == "false") { *fail = false; return true; }
  args->ThrowTypeError("fail-unsupported / ELECTROMUX_FAIL_UNSUPPORTED must be true or false");
  return false;
}
bool UnsupportedPreference(gin::Arguments* args, const std::string& name,
                           bool fail) {
  if (fail) {
    args->ThrowTypeError("Android webPreferences option is not supported yet: " + name);
    return false;
  }
  LOG(WARNING) << "Android ignores unsupported webPreferences." << name
               << " (fail-unsupported=false)";
  return true;
}
}  // namespace
BrowserWindow::BrowserWindow(gin::Arguments* args,
                             std::unique_ptr<NativeWindow> window,
                             BaseWindow* parent)
    : BaseWindow(args, std::move(window), parent) {
  auto contents = WebContents::ForAndroidHost(args->isolate(),
      electromux::WindowSurfaceContents(this->window()->surface_id()));
  contents->SetOwnerWindow(this->window());
  web_contents_.Reset(args->isolate(), contents.ToV8());
}
BrowserWindow::~BrowserWindow() = default;
void BrowserWindow::OnCloseButtonClicked(bool* prevent_default) {
  // Same close dispatch as upstream BrowserWindow; AW retains contents ownership.
  *prevent_default = true;
  auto* contents = electromux::WindowSurfaceContents(window()->surface_id());
  auto* wrapper = contents ? WebContents::From(contents) : nullptr;
  if (!wrapper) return;
  wrapper->NotifyUserActivation();
  if (contents->NeedToFireBeforeUnloadOrUnloadEvents())
    contents->DispatchBeforeUnload(false /* auto_cancel */);
  else
    contents->Close();
}
v8::Local<v8::Value> BrowserWindow::From(v8::Isolate* isolate, NativeWindow* native_window) {
  for (auto* window : BaseWindow::GetAllNative())
    if (window->window() == native_window) return window->GetWrapper();
  return v8::Null(isolate);
}
v8::Local<v8::Value> BrowserWindow::GetWebContents(v8::Isolate* isolate) {
  return web_contents_.Get(isolate);
}

gin_helper::WrappableBase* BrowserWindow::New(gin::Arguments* args) {
  if (!Browser::Get()->is_ready()) {
    args->ThrowTypeError("Cannot create BrowserWindow before app is ready");
    return nullptr;
  }
  auto options = gin_helper::Dictionary::CreateEmpty(args->isolate());
  if (args->Length() && !args->GetNext(&options)) {
    args->ThrowTypeError("Window options must be an object");
    return nullptr;
  }
  bool fail_unsupported = true;
  if (!ReadFailUnsupported(args, &fail_unsupported)) return nullptr;
  // Launch policy must be selected before AwContents can start its renderer.
  std::optional<base::FilePath> preload;
  bool context_isolation = true;
  android_webview::AwBrowserContext* profile = nullptr;
  bool sandboxed = true;
  bool disable_dialogs = false;
  bool safe_dialogs = false;
  std::string safe_dialogs_message;
  if (options.Has("webPreferences")) {
    gin_helper::Dictionary prefs;
    if (!options.Get("webPreferences", &prefs)) {
      args->ThrowTypeError("webPreferences must be an object");
      return nullptr;
    }
    auto context = args->isolate()->GetCurrentContext();
    v8::Local<v8::Array> keys;
    if (!prefs.GetHandle()->GetOwnPropertyNames(context).ToLocal(&keys)) return nullptr;
    for (uint32_t i = 0; i < keys->Length(); ++i) {
      v8::Local<v8::Value> key, value;
      if (!keys->Get(context, i).ToLocal(&key) ||
          !prefs.GetHandle()->Get(context, key).ToLocal(&value)) return nullptr;
      std::string name;
      if (!gin::ConvertFromV8(args->isolate(), key, &name)) return nullptr;
      if (name == "preload") {
        std::string path;
        if (!gin::ConvertFromV8(args->isolate(), value, &path) ||
            !base::FilePath(path).IsAbsolute()) {
          args->ThrowTypeError("Android preload must be an absolute path");
          return nullptr;
        }
        preload = base::FilePath(path);
        continue;
      }
      if (name == "disableDialogs" || name == "safeDialogs") {
        if (!value->IsBoolean()) {
          args->ThrowTypeError(name + " must be a boolean");
          return nullptr;
        }
        (name == "disableDialogs" ? disable_dialogs : safe_dialogs) =
            value->BooleanValue(args->isolate());
        continue;
      }
      if (name == "safeDialogsMessage") {
        if (!gin::ConvertFromV8(args->isolate(), value, &safe_dialogs_message)) {
          args->ThrowTypeError("safeDialogsMessage must be a string");
          return nullptr;
        }
        continue;
      }
      if (name == "sandbox") {
        if (!value->IsBoolean()) { args->ThrowTypeError("sandbox must be a boolean"); return nullptr; }
        sandboxed = value->BooleanValue(args->isolate());
        continue;
      }
      if (name == "contextIsolation") {
        if (!value->IsBoolean()) {
          args->ThrowTypeError("contextIsolation must be a boolean");
          return nullptr;
        }
        context_isolation = value->BooleanValue(args->isolate());
        continue;
      }
      if (options.Has("webContents") && (name == "backgroundColor" || name == "transparent") &&
          (value->IsUndefined() || (name == "backgroundColor" && value->IsString()) ||
           (name == "transparent" && value->IsFalse()))) continue;
      if (name == "experimentalFeatures") {
        if (!value->IsBoolean()) {
          args->ThrowTypeError("experimentalFeatures must be a boolean");
          return nullptr;
        }
        if (value->BooleanValue(args->isolate())) {
          if (!UnsupportedPreference(args, name, fail_unsupported)) return nullptr;
        }
        continue;
      }
      if (name == "nodeIntegrationInWorker") {
        if (!value->IsBoolean() || value->BooleanValue(args->isolate())) {
          args->ThrowTypeError("Android nodeIntegrationInWorker currently supports only false");
          return nullptr;
        }
        continue;
      }
      if (name == "nodeIntegration" || name == "nodeIntegrationInSubFrames" ||
          name == "webviewTag" || name == "devTools" || name == "javascript") {
        if (!value->IsBoolean()) {
          args->ThrowTypeError(name + " must be a boolean"); return nullptr;
        }
        const bool enabled = value->BooleanValue(args->isolate());
        if ((name == "nodeIntegration" || name == "nodeIntegrationInSubFrames") && !enabled) continue;
        if (name == "webviewTag" && !enabled) continue;
        if (name == "javascript" && enabled) continue;
        if (name == "nodeIntegration" || name == "nodeIntegrationInSubFrames" ||
            ((name == "javascript" || name == "devTools") && !enabled)) {
          args->ThrowTypeError("Android cannot honor required webPreferences." + name);
          return nullptr;
        }
      }
      if (name == "partition") {
        std::string partition;
        if (!value->IsString() || !gin::ConvertFromV8(args->isolate(), value, &partition) ||
            !(profile = electromux::ResolvePartition(partition))) {
          args->ThrowTypeError("Android requires a persistent session partition");
          return nullptr;
        }
        continue;
      }
      if (name == "session") {
        args->ThrowTypeError("Android webPreferences.session is unsupported; use a persistent partition");
        return nullptr;
      }
      if (name == "offscreen" && !value->IsFalse()) {
        args->ThrowTypeError("Android offscreen rendering is not supported yet");
        return nullptr;
      }
      if (name == "offscreen") continue;
      if (!UnsupportedPreference(args, name, fail_unsupported)) return nullptr;
    }
  }
  bool resizable = true, maximizable = true;
  for (const char* key : {"resizable", "maximizable"}) {
    v8::Local<v8::Value> value;
    if (options.Has(key) && (!options.Get(key, &value) || !value->IsBoolean())) {
      args->ThrowTypeError(std::string(key) + " must be a boolean"); return nullptr;
    }
  }
  options.Get("resizable", &resizable); options.Get("maximizable", &maximizable);
  WebContents* guest = nullptr;
  int popup_source = 0;
  if (options.Has("webContents")) {
    if (!options.Get("webContents", &guest) || !guest || !guest->web_contents() ||
        !sandboxed || !context_isolation || preload ||
        (profile && profile != guest->web_contents()->GetBrowserContext()) ||
        !(popup_source = electromux::PopupSourceFor(guest))) {
      args->ThrowTypeError("Expected the current sandboxed Android popup WebContents");
      return nullptr;
    }
    profile = static_cast<android_webview::AwBrowserContext*>(guest->web_contents()->GetBrowserContext());
  }
  BaseWindow* parent = nullptr;
  auto native = [&] {
    electromux::ScopedRendererCreationPolicy policy(sandboxed, profile);
    return CreateAndroidWindow(args, options, &parent, popup_source, guest ? guest->web_contents() : nullptr);
  }();
  if (!native) return nullptr;
  auto* window = new BrowserWindow(args, std::move(native), parent);
  bool modal = false;
  options.Get("modal", &modal);
  gin_helper::Dictionary hints;
  std::string role, presentation;
  if (options.Get("presentationHints", &hints)) {
    hints.Get("role", &role); hints.Get("presentation", &presentation);
  }
  bool allow_floating = true;
  gin_helper::Dictionary android;
  if (options.Has("presentationHints") && hints.Get("android", &android)) android.Get("allowFloating", &allow_floating);
  window->window()->ConfigureShell(
      !parent && !modal && (!options.Has("presentationHints") || role == "document"),
      presentation == "floating", allow_floating, resizable, maximizable);
  // Run original WebContents initialization before browser-window-created.
  auto* contents = WebContents::From(
      electromux::WindowSurfaceContents(window->window()->surface_id()));
  CHECK(contents);
  contents->SetAndroidSandbox(sandboxed);
  contents->SetAndroidContextIsolation(context_isolation);
  contents->SetAndroidPreloadPath(std::move(preload));
  contents->SetAndroidDialogPreferences(disable_dialogs, safe_dialogs, safe_dialogs_message);
  contents->InitializeJS(args->isolate());
  // Original BrowserWindow.prototype._init runs after WebContents is attached.
  window->FinishInit(args, options);
  if (!window->IsDestroyed() && !options.ValueOrDefault("show", true) &&
      options.ValueOrDefault("paintWhenInitiallyHidden", true))
    electromux::PrepareWindowInitialPaint(window->window()->surface_id());
  return window;
}

void BrowserWindow::BuildPrototype(v8::Isolate* isolate,
                                   v8::Local<v8::FunctionTemplate> prototype) {
  prototype->SetClassName(gin::StringToV8(isolate, "BrowserWindow"));
  gin_helper::ObjectTemplateBuilder(isolate, prototype->PrototypeTemplate())
      .SetProperty<&BrowserWindow::GetWebContents>("webContents");
}
}  // namespace electron::api
namespace {
void Initialize(v8::Local<v8::Object> exports, v8::Local<v8::Value>,
                v8::Local<v8::Context> context, void*) {
  using electron::api::BaseWindow;
  using electron::api::BrowserWindow;
  auto* isolate = v8::Isolate::GetCurrent();
  gin_helper::Dictionary(isolate, exports).Set("BrowserWindow",
      gin_helper::CreateConstructor<BrowserWindow>(isolate,
          base::BindRepeating(&BrowserWindow::New),
          BaseWindow::GetConstructorTemplate(isolate)));
}
}
NODE_LINKED_BINDING_CONTEXT_AWARE(electron_browser_window, Initialize)
