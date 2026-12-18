// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/window_surface_bridge.h"
#include <limits>
#include <vector>
#include "base/android/jni_android.h"
#include "base/android/jni_string.h"
#include "base/functional/bind.h"
#include "base/no_destructor.h"
#include "base/task/single_thread_task_runner.h"
#include "content/public/browser/browser_thread.h"
#include "content/public/browser/web_contents.h"
#include "shell/android/web_contents_bridge.h"
#include "shell/android/native_style_runtime.h"
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/browser/api/electron_api_base_window.h"
#include "shell/browser/native_window.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_converters/gurl_converter.h"
#include "shell/common/gin_helper/error_thrower.h"
#include "shell/common/gin_helper/handle.h"
#include "shell/common/node_includes.h"
#include "url/gurl.h"
#include "shell/android/window_surface_jni.h"
namespace electromux {
namespace {
node::Environment* g_demo_environment = nullptr;
auto& DemoHandler() {
  static base::NoDestructor<v8::Global<v8::Function>> handler;
  return *handler;
}
void SetDemoHandler(v8::Isolate* isolate, v8::Local<v8::Function> handler) {
  g_demo_environment = node::Environment::GetCurrent(isolate->GetCurrentContext());
  CHECK(g_demo_environment);
  DemoHandler().Reset(isolate, handler);
}
bool IsReady();
int g_picker_token = 0;
auto& PickerHandler() {
  static base::NoDestructor<v8::Global<v8::Function>> handler;
  return *handler;
}
int OpenNativePicker(v8::Isolate* isolate, v8::Local<v8::Function> handler) {
  if (!IsReady() || !g_demo_environment || !PickerHandler().IsEmpty() ||
      g_picker_token == std::numeric_limits<int>::max()) return 0;
  const int token = ++g_picker_token;
  PickerHandler().Reset(isolate, handler);
  if (!OpenHostNativePicker(token)) { PickerHandler().Reset(); return 0; }
  return token;
}
void CancelNativePicker(int token) {
  if (token != g_picker_token) return;
  PickerHandler().Reset();
  CancelHostNativePicker(token);
}
bool g_activity_ready = false;
int g_next_surface_id = 0;
auto& PendingReady() {
  static base::NoDestructor<std::vector<base::OnceClosure>> callbacks;
  return *callbacks;
}
bool IsReady() {
  return g_activity_ready && WindowActivityReady();
}
void ScheduleReady(base::OnceClosure callback) {
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(FROM_HERE,
      base::BindOnce([](base::OnceClosure callback) {
        if (IsReady()) std::move(callback).Run();
        else PendingReady().push_back(std::move(callback));
      }, std::move(callback)));
}
int Create(gin_helper::ErrorThrower thrower, const gin_helper::Dictionary& options) {
  if (!IsReady()) {
    thrower.ThrowError("Android window surface Activity is not ready");
    return 0;
  }
  int owner = 0, width = 420, height = 300;
  bool modal = false, show = false;
  std::string placement = "center-owner", animation = "system";
  options.Get("owner", &owner);
  options.Get("width", &width);
  options.Get("height", &height);
  options.Get("modal", &modal);
  options.Get("show", &show);
  options.Get("placement", &placement);
  options.Get("animation", &animation);
  const bool valid_placement = placement == "center-owner" || placement == "center-screen" ||
      placement == "center" || placement == "top-left" || placement == "top-center" ||
      placement == "top-right" || placement == "center-left" || placement == "center-right" ||
      placement == "bottom-left" || placement == "bottom-center" || placement == "bottom-right" ||
      placement == "bottom";
  if (owner < 0 || width < 1 || width > 16384 || height < 1 || height > 16384 ||
      !valid_placement ||
      (animation != "system" && animation != "none" && animation != "fade" && animation != "pop-up-from-bottom" && animation != "rise-fade") ||
      g_next_surface_id == std::numeric_limits<int>::max()) {
    thrower.ThrowError("Invalid Android surface options");
    return 0;
  }
  int id = ++g_next_surface_id;
  if (!CreateWindowSurface(id, owner, modal, width, height, placement, animation)) {
    thrower.ThrowError(WindowSurfaceError());
    return 0;
  }
  std::string offset_x = "0px", offset_y = "0px";
  options.Get("offsetX", &offset_x); options.Get("offsetY", &offset_y);
  std::string exit_animation = animation == "pop-up-from-bottom" ? "pop-down-to-bottom" : animation;
  bool mobile_fill = false; double mobile_padding = 0, corner_radius = -1;
  options.Get("exitAnimation", &exit_animation); options.Get("mobileFill", &mobile_fill);
  options.Get("mobilePadding", &mobile_padding);
  options.Get("cornerRadius", &corner_radius);
  std::string timing = "1x"; options.Get("timing", &timing);
  bool dialog_role = false;
  options.Get("dialogRole", &dialog_role);
  if (!ConfigureWindowPresentation(id, offset_x, offset_y, exit_animation, mobile_fill, mobile_padding, corner_radius, timing, dialog_role, options.ValueOrDefault("frameless", false))) {
    DestroyWindowSurface(id); thrower.ThrowError("Invalid Android surface offset"); return 0;
  }
  std::string overscroll = "auto";
  options.Get("overscroll", &overscroll);
  if (!ConfigureWindowOverscroll(id, overscroll)) {
    DestroyWindowSurface(id); thrower.ThrowError("Invalid Android overscroll policy"); return 0;
  }
  ObserveHostWebContents(WindowSurfaceContents(id));
  if (show && !ShowWindowSurface(id)) {
    DestroyWindowSurface(id);
    thrower.ThrowError("Android surface cannot be shown");
    return 0;
  }
  return id;
}
v8::Local<v8::Value> GetContents(v8::Isolate* isolate, int id) {
  auto* contents = WindowSurfaceContents(id);
  if (!contents) return v8::Null(isolate);
  return electron::api::WebContents::ForAndroidHost(isolate, contents).ToV8();
}
bool DragHit(v8::Isolate* isolate, v8::Local<v8::Value> value, int x, int y) {
  auto* window = electron::api::BaseWindow::FromValue(isolate, value);
  return window && WindowDragHit(window->window()->surface_id(), x, y);
}
std::string DraggingState(v8::Isolate* isolate, v8::Local<v8::Value> value) {
  auto* window = electron::api::BaseWindow::FromValue(isolate, value);
  return window ? WindowDraggingState(window->window()->surface_id()) : "null";
}
bool SetDemoBackdrop(v8::Isolate* isolate, v8::Local<v8::Value> value, const std::string& css) {
  auto* window = electron::api::BaseWindow::FromValue(isolate, value);
  return window && SetWindowDemoBackdrop(window->window()->surface_id(), DemoBackdropDescriptor(css));
}
bool ProbePageZoom(v8::Isolate* isolate, v8::Local<v8::Value> value, double level) {
  auto* window = electron::api::BaseWindow::FromValue(isolate, value);
  return window && ProbeWindowPageZoom(window->window()->surface_id(), level);
}
int g_native_fallback_token = 0;
auto& NativeFallbackHandler() {
  static base::NoDestructor<v8::Global<v8::Function>> handler;
  return *handler;
}
bool IsPresented(v8::Isolate* isolate, v8::Local<v8::Value> value) {
  auto* window = electron::api::BaseWindow::FromValue(isolate, value);
  return window && IsWindowSurfacePresented(window->window()->surface_id());
}
bool ConfigureTitleBar(v8::Isolate* isolate, v8::Local<v8::Value> value,
                       const std::string& title, bool visible) {
  auto* window = electron::api::BaseWindow::FromValue(isolate, value);
  return window && title.size() <= 1024 &&
      ConfigureWindowTitleBar(window->window()->surface_id(), title, visible);
}
bool OpenNativeFallback(v8::Isolate* isolate, v8::Local<v8::Value> value,
                        v8::Local<v8::Function> handler) {
  auto* window = electron::api::BaseWindow::FromValue(isolate, value);
  if (!window || !g_demo_environment || !IsReady() || !NativeFallbackHandler().IsEmpty() ||
      g_native_fallback_token == std::numeric_limits<int>::max()) return false;
  const int token = ++g_native_fallback_token;
  NativeFallbackHandler().Reset(isolate, handler);
  if (!OpenWindowNativeFallback(window->window()->surface_id(), token)) {
    NativeFallbackHandler().Reset(); return false;
  }
  return true;
}
bool Show(int id) { return ShowWindowSurface(id); }
bool Hide(int id) { return HideWindowSurface(id); }
bool Destroy(int id) { return DestroyWindowSurface(id); }
bool LoadURL(gin_helper::ErrorThrower thrower, int id, const GURL& url) {
  if (!url.is_valid()) { thrower.ThrowError("Invalid surface URL"); return false; }
  return LoadWindowSurfaceURL(id, url.spec());
}

void Initialize(v8::Local<v8::Object> exports, v8::Local<v8::Value>, v8::Local<v8::Context>, void*) {
  gin_helper::Dictionary dictionary(v8::Isolate::GetCurrent(), exports);
  dictionary.SetMethod("isWindowPresented", &IsPresented);
  dictionary.SetMethod("configureDemoTitleBar", &ConfigureTitleBar);
  dictionary.SetMethod("openNativeFallback", &OpenNativeFallback);
  dictionary.SetMethod("openNativePicker", &OpenNativePicker);
  dictionary.SetMethod("cancelNativePicker", &CancelNativePicker);
  dictionary.SetMethod("setPresentationDemoHandler", &SetDemoHandler);
  dictionary.SetMethod("reportPresentationDemoResult", &NotifyHostPresentationResult);
  dictionary.SetMethod("isReady", &IsReady);
  dictionary.SetMethod("windowDragHit", &DragHit);
  dictionary.SetMethod("windowDraggingState", &DraggingState);
  dictionary.SetMethod("setDemoBackdrop", &SetDemoBackdrop);
  dictionary.SetMethod("probePageZoom", &ProbePageZoom);
  dictionary.SetMethod("create", &Create);
  dictionary.SetMethod("webContents", &GetContents);
  dictionary.SetMethod("show", &Show);
  dictionary.SetMethod("hide", &Hide);
  dictionary.SetMethod("destroy", &Destroy);
  dictionary.SetMethod("loadURL", &LoadURL);
}
}
void NotifyHostNativeFallbackResult(int token, bool accepted) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  if (!g_demo_environment || token != g_native_fallback_token || NativeFallbackHandler().IsEmpty()) return;
  auto* isolate = g_demo_environment->isolate();
  v8::HandleScope handles(isolate);
  auto context = g_demo_environment->context();
  v8::Context::Scope scope(context);
  node::CallbackScope callbacks(isolate, g_demo_environment->process_object(), {0, 0});
  auto handler = NativeFallbackHandler().Get(isolate);
  NativeFallbackHandler().Reset();
  v8::Local<v8::Value> argument = v8::Boolean::New(isolate, accepted), result;
  v8::TryCatch errors(isolate);
  if (!handler->Call(context, v8::Null(isolate), 1, &argument).ToLocal(&result)) return;
}
void NotifyHostNativePickerResult(int token, const std::string& json) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  if (!g_demo_environment || token != g_picker_token || PickerHandler().IsEmpty()) return;
  auto* isolate = g_demo_environment->isolate();
  v8::HandleScope handles(isolate);
  auto context = g_demo_environment->context();
  v8::Context::Scope scope(context);
  node::CallbackScope callbacks(isolate, g_demo_environment->process_object(), {0, 0});
  auto handler = PickerHandler().Get(isolate);
  PickerHandler().Reset();
  v8::Local<v8::Value> argument = gin::StringToV8(isolate, json), result;
  v8::TryCatch errors(isolate);
  if (!handler->Call(context, v8::Null(isolate), 1, &argument).ToLocal(&result)) return;
}
bool RequestHostPresentationDemo(const std::string& name) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  if (!g_demo_environment || DemoHandler().IsEmpty() || !IsReady()) return false;
  auto* isolate = g_demo_environment->isolate();
  v8::HandleScope handles(isolate);
  auto context = g_demo_environment->context();
  v8::Context::Scope scope(context);
  node::CallbackScope callbacks(isolate, g_demo_environment->process_object(), {0, 0});
  v8::TryCatch errors(isolate);
  v8::Local<v8::Value> argument = gin::StringToV8(isolate, name), result;
  if (!DemoHandler().Get(isolate)->Call(context, v8::Null(isolate), 1, &argument).ToLocal(&result))
    return false;
  return result->IsTrue();
}
int CreateElectronWindowSurface(gin_helper::ErrorThrower thrower,
                                const gin_helper::Dictionary& options) {
  return Create(thrower, options);
}
void RunWhenWindowActivityReady(base::OnceClosure callback) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  if (IsReady()) ScheduleReady(std::move(callback));
  else PendingReady().push_back(std::move(callback));
}
void OnWindowActivityState(bool ready) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  g_activity_ready = ready;
  if (!ready) return;
  auto callbacks = std::move(PendingReady());
  PendingReady().clear();
  for (auto& callback : callbacks) ScheduleReady(std::move(callback));
}
}
NODE_LINKED_BINDING_CONTEXT_AWARE(electromux_window_surface_probe, electromux::Initialize)
void _register_electromux_window_surface_probe();
namespace electromux {
void RegisterWindowSurfaceProbe() {
  SetWindowActivityCallback(base::BindRepeating(&OnWindowActivityState));
  _register_electromux_window_surface_probe();
}
}
