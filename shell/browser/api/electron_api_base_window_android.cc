// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_base_window.h"

#include "shell/android/child_view.h"
#include "shell/android/window_surface_jni.h"
#include "ui/gfx/geometry/rect_conversions.h"
#include "ui/gfx/geometry/rect_f.h"
#include "shell/common/gin_converters/gfx_converter.h"
#include <algorithm>
#include "base/strings/utf_string_conversions.h"
#include <cmath>
#include "base/functional/bind.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/task/single_thread_task_runner.h"
#include "shell/android/window_surface_bridge.h"
#include "shell/android/menu_bridge.h"
#include "shell/browser/api/electron_api_menu.h"
#include "shell/browser/browser.h"
#include "shell/browser/native_window.h"
#include "shell/common/gin_helper/destroyable.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_converters/std_converter.h"
#include "shell/common/gin_helper/error_thrower.h"
#include "shell/common/gin_helper/event_emitter_template.h"
#include "shell/common/gin_helper/object_template_builder.h"
#include "shell/common/node_includes.h"

namespace {
bool ReadCoordinate(gin_helper::Dictionary& dict,
                    std::string_view key,
                    std::optional<float>* out) {
  v8::Local<v8::Value> field;
  if (!dict.Get(key, &field) || field->IsUndefined())
    return true;
  double value = 0;
  if (!gin::ConvertFromV8(dict.isolate(), field, &value) ||
      !std::isfinite(value) || value < std::numeric_limits<int>::min() ||
      value > std::numeric_limits<int>::max())
    return false;
  *out = static_cast<float>(value);
  return true;
}
bool ReadPresentation(gin::Arguments* args, const gin_helper::Dictionary& options,
                      gin_helper::Dictionary* surface) {
  if (!options.Has("presentationHints")) return true;
  auto fail = [&](const std::string& message) {
    args->ThrowTypeError("Invalid presentationHints: " + message); return false;
  };
  gin_helper::Dictionary hints;
  if (!options.Get("presentationHints", &hints) ||
      hints.GetHandle()->IsArray()) return fail("expected an object");
  auto keysAllowed = [&](const gin_helper::Dictionary& dict,
                         std::initializer_list<std::string_view> allowed) {
    auto context = args->isolate()->GetCurrentContext();
    v8::Local<v8::Array> keys;
    if (!dict.GetHandle()->GetOwnPropertyNames(context).ToLocal(&keys)) return false;
    for (uint32_t i = 0; i < keys->Length(); ++i) {
      v8::Local<v8::Value> key; std::string name;
      if (!keys->Get(context, i).ToLocal(&key) ||
          !gin::ConvertFromV8(args->isolate(), key, &name)) return false;
      if (std::find(allowed.begin(), allowed.end(), name) == allowed.end())
        return fail("unsupported field " + name);
    }
    return true;
  };
  if (!keysAllowed(hints, {"role", "presentation", "placement", "animation", "animationTiming", "offset", "android"})) return false;
  std::string role = "dialog", placement = "center-owner", animation = "system";
  if ((hints.Has("role") && !hints.Get("role", &role)) || (role != "dialog" && role != "document"))
    return fail("role must be dialog or document");
  std::string presentation = "fill";
  if (hints.Has("presentation") &&
      (!hints.Get("presentation", &presentation) || role != "document" ||
       (presentation != "fill" && presentation != "floating")))
    return fail("document presentation must be fill or floating");
  if (hints.Has("placement") && !hints.Get("placement", &placement))
    return fail("placement must be a string");
  constexpr std::string_view placements[] = {"center-owner", "center-screen", "center",
      "top-left", "top-center", "top-right", "center-left", "center-right",
      "bottom-left", "bottom-center", "bottom-right", "bottom"};
  if (std::find(std::begin(placements), std::end(placements), placement) == std::end(placements))
    return fail("unsupported placement");
  std::string exit_animation = "system";
  if (hints.Has("animation")) {
    v8::Local<v8::Value> value;
    if (!hints.Get("animation", &value)) return false;
    if (value->IsString()) {
      gin::ConvertFromV8(args->isolate(), value, &animation);
      exit_animation = animation == "pop-up-from-bottom" ? "pop-down-to-bottom" : animation;
    } else {
      gin_helper::Dictionary pair;
      if (!hints.Get("animation", &pair) || pair.GetHandle()->IsArray() ||
          !keysAllowed(pair, {"enter", "exit"})) return fail("animation requires a preset or enter/exit object");
      animation = exit_animation = "none";
      if ((pair.Has("enter") && !pair.Get("enter", &animation)) ||
          (pair.Has("exit") && !pair.Get("exit", &exit_animation)))
        return fail("animation names must be strings");
    }
  }
  if ((animation != "system" && animation != "none" && animation != "fade" && animation != "pop-up-from-bottom" && animation != "rise-fade") ||
      (exit_animation != "system" && exit_animation != "none" && exit_animation != "fade" && exit_animation != "pop-down-to-bottom" && exit_animation != "rise-fade") ||
      ((animation == "system") != (exit_animation == "system")))
    return fail("unsupported enter/exit animation pair");
  std::string timing = "1x";
  if (hints.Has("animationTiming")) {
    v8::Local<v8::Value> value;
    if (!hints.Get("animationTiming", &value)) return false;
    double number = 0;
    bool multiplier = false;
    if (value->IsNumber()) {
      if (!gin::ConvertFromV8(args->isolate(), value, &number)) return false;
    } else {
      std::string text;
      if (!gin::ConvertFromV8(args->isolate(), value, &text)) return fail("animationTiming requires a number or timing string");
      base::TrimWhitespaceASCII(text, base::TRIM_ALL, &text);
      if (text == "system") timing = text;
      else {
        multiplier = text.ends_with('x');
        std::string numeric = multiplier ? text.substr(0, text.size() - 1)
            : text.ends_with("ms") ? text.substr(0, text.size() - 2) : text;
        if (!base::StringToDouble(numeric, &number)) return fail("invalid animationTiming units");
      }
    }
    if (timing != "system") {
      if (!std::isfinite(number) || (multiplier ? number < .01 || number > 100 : number < 0 || number > 60000))
        return fail("animationTiming requires 0..60000ms or 0.01x..100x");
      timing = base::NumberToString(number) + (multiplier ? "x" : "ms");
      if (animation == "system") return fail("custom timing requires an explicit animation");
    }
  }
  surface->Set("timing", timing);
  std::string overscroll = "auto";
  bool mobile_fill = false;
  double mobile_padding = 0, corner_radius = 0;
  if (hints.Has("android")) {
    gin_helper::Dictionary android, mobile;
    if (!hints.Get("android", &android) || android.GetHandle()->IsArray() ||
        !keysAllowed(android, {"mobile", "cornerRadius", "draggable", "overscroll", "allowFloating"})) return fail("invalid android presentation options");
    if (android.Has("allowFloating")) {
      v8::Local<v8::Value> value;
      if (!android.Get("allowFloating", &value) || !value->IsBoolean())
        return fail("android.allowFloating must be a boolean");
      if (role == "document" && presentation == "floating" && value->IsFalse())
        return fail("floating presentation requires allowFloating");
    }
    if (android.Has("overscroll") &&
        (!android.Get("overscroll", &overscroll) ||
         (overscroll != "auto" && overscroll != "none")))
      return fail("android.overscroll must be auto or none");
    if (android.Has("draggable")) {
      v8::Local<v8::Value> value;
      if (!android.Get("draggable", &value) || !value->IsBoolean())
        return fail("android.draggable must be a boolean");
      surface->Set("draggable", value->IsTrue());
    }
    if (android.Has("cornerRadius") && (!android.Get("cornerRadius", &corner_radius) ||
        !std::isfinite(corner_radius) || corner_radius < 0 || corner_radius > 256))
      return fail("android.cornerRadius must be between 0 and 256 logical pixels");
    if (android.Has("cornerRadius")) surface->Set("cornerRadius", corner_radius);
    if (android.Has("mobile")) {
      if (!android.Get("mobile", &mobile) || mobile.GetHandle()->IsArray() ||
          !keysAllowed(mobile, {"width", "edgePadding"})) return fail("invalid android.mobile geometry");
      if (mobile.Has("width")) {
        std::string width;
        if (!mobile.Get("width", &width) || width != "available") return fail("mobile width must be available");
        mobile_fill = true;
      }
      if (mobile.Has("edgePadding") && (!mobile.Get("edgePadding", &mobile_padding) ||
          !std::isfinite(mobile_padding) || mobile_padding < 0 || mobile_padding > 64))
        return fail("mobile edgePadding must be between 0 and 64 logical pixels");
    }
  }
  std::string x = "0px", y = "0px";
  if (hints.Has("offset")) {
    gin_helper::Dictionary offset;
    if (!hints.Get("offset", &offset) || offset.GetHandle()->IsArray())
      return fail("offset must be an object");
    if (!keysAllowed(offset, {"x", "y"})) return false;
    auto read = [&](const char* key, std::string* result) {
      if (!offset.Has(key)) return true;
      v8::Local<v8::Value> value;
      if (!offset.Get(key, &value)) return false;
      double number;
      if (value->IsNumber()) {
        if (!gin::ConvertFromV8(args->isolate(), value, &number) ||
            !std::isfinite(number) || std::abs(number) > 32768) return fail("offset out of range");
        *result = base::NumberToString(number) + "px"; return true;
      }
      if (!gin::ConvertFromV8(args->isolate(), value, result)) return fail("offset requires number, px or %");
      bool percent = result->ends_with('%');
      if (!percent && !result->ends_with("px")) return fail("offset requires px or % units");
      std::string numeric = result->substr(0, result->size() - (percent ? 1 : 2));
      if (numeric.empty() || !base::StringToDouble(numeric, &number) ||
          !std::isfinite(number) || std::abs(number) > (percent ? 1000 : 32768))
        return fail("offset out of range");
      return true;
    };
    if (!read("x", &x) || !read("y", &y)) return false;
  }
  surface->Set("placement", placement); surface->Set("animation", animation);
  surface->Set("exitAnimation", exit_animation);
  surface->Set("dialogRole", role == "dialog");
  surface->Set("overscroll", overscroll);
  surface->Set("mobileFill", mobile_fill); surface->Set("mobilePadding", mobile_padding);
  surface->Set("offsetX", x); surface->Set("offsetY", y);
  return true;
}

void IsWindowDestroyed(const v8::FunctionCallbackInfo<v8::Value>& info) {
  info.GetReturnValue().Set(gin_helper::Destroyable::IsDestroyed(info.This()));
}
}  // namespace
namespace electron::api {
BaseWindow::BaseWindow(gin::Arguments* args, std::unique_ptr<NativeWindow> window,
                       BaseWindow* parent)
    : window_(std::move(window)),
      host_context_(args->isolate(), args->isolate()->GetCurrentContext()) {
  if (parent) parent_window_.Reset(args->isolate(), parent->GetWrapper());
  window_->AddObserver(this);
}

BaseWindow::~BaseWindow() {
  electromux::RemoveAndroidWindowMenu(this);
  window_->RemoveObserver(this);
  CloseImmediately();
  base::SingleThreadTaskRunner::GetCurrentDefault()->DeleteSoon(
      FROM_HERE, window_.release());
  self_ref_.Reset();
}

void BaseWindow::InitWith(v8::Isolate* isolate, v8::Local<v8::Object> wrapper) {
  gin_helper::TrackableObject<BaseWindow>::InitWith(isolate, wrapper);
  self_ref_.Reset(isolate, wrapper);
}

void BaseWindow::WillCloseWindow(bool* prevent_default) {
  v8::HandleScope handles(isolate());
  v8::Context::Scope context(host_context_.Get(isolate()));
  if (Emit("close")) *prevent_default = true;
}

void BaseWindow::OnWindowClosed() {
  electromux::ReleaseContentView(this);
  electromux::RemoveAndroidWindowMenu(this);
  v8::HandleScope handles(isolate());
  v8::Context::Scope context(host_context_.Get(isolate()));
  weak_factory_.InvalidateWeakPtrs();
  RemoveFromWeakMap();
  window_->RemoveObserver(this);
  MarkDestroyed();
  Emit("closed");
  parent_window_.Reset();
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, GetDestroyClosure());
}

void BaseWindow::EmitWindowEventSoon(const char* event) {
  // Match desktop's queued focus delivery. The host context must be entered
  // when the task runs, not while the Android WindowManager callback runs.
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce([](base::WeakPtr<BaseWindow> window,
                                  const char* name) {
        if (!window) return;
        v8::HandleScope handles(window->isolate());
        v8::Context::Scope context(window->host_context_.Get(window->isolate()));
        window->Emit(name);
      }, weak_factory_.GetWeakPtr(), event));
}
void BaseWindow::OnWindowMove() { EmitWindowEventSoon("move"); }
void BaseWindow::OnWindowMoved() { EmitWindowEventSoon("moved"); }
void BaseWindow::OnWindowFocus() { EmitWindowEventSoon("focus"); }
void BaseWindow::OnWindowBlur() { EmitWindowEventSoon("blur"); }
void BaseWindow::OnWindowShow() {
  v8::HandleScope handles(isolate());
  v8::Context::Scope context(host_context_.Get(isolate()));
  Emit("show");
}
void BaseWindow::OnWindowHide() {
  v8::HandleScope handles(isolate());
  v8::Context::Scope context(host_context_.Get(isolate()));
  Emit("hide");
}
void BaseWindow::Close() { window_->Close(); }
void BaseWindow::CloseImmediately() { window_->CloseImmediately(); }
void BaseWindow::Show() {
  if (!window_->Show()) gin_helper::ErrorThrower(isolate()).ThrowError("Android window cannot be shown");
}
void BaseWindow::Hide() { window_->Hide(); }
void BaseWindow::Focus() { window_->Focus(); }
void BaseWindow::Minimize() { window_->Minimize(); }
void BaseWindow::Maximize() { window_->Maximize(); }
void BaseWindow::Unmaximize() { window_->Unmaximize(); }
bool BaseWindow::IsFullscreen() const {
  // Managed Android windows can fill the workspace, but the presenter has no
  // immersive Electron window mode. Filled windows still expose system chrome.
  return false;
}

bool BaseWindow::IsMaximized() const { return window_->IsMaximized(); }
void BaseWindow::SetAlwaysOnTop(bool value) { window_->SetAlwaysOnTop(value); }
bool BaseWindow::IsAlwaysOnTop() const { return window_->IsAlwaysOnTop(); }
void BaseWindow::OnWindowAlwaysOnTopChanged(bool value) {
  v8::HandleScope handles(isolate());
  v8::Context::Scope context(host_context_.Get(isolate()));
  Emit("always-on-top-changed", value);
}
void BaseWindow::SetCollapsedHeaderHeight(int height) {
  electromux::SetWindowCollapsedHeaderHeight(window_->surface_id(), height);
}

void BaseWindow::SetResizable(bool value) { window_->SetResizable(value); }
bool BaseWindow::IsResizable() const { return window_->IsResizable(); }
void BaseWindow::SetMaximizable(bool value) { window_->SetMaximizable(value); }
bool BaseWindow::IsMaximizable() const { return window_->IsMaximizable(); }
void BaseWindow::OnWindowMaximize() { EmitWindowEventSoon("maximize"); }
void BaseWindow::OnWindowUnmaximize() { EmitWindowEventSoon("unmaximize"); }
void BaseWindow::OnWindowResize() { EmitWindowEventSoon("resize"); }
void BaseWindow::OnWindowResized() { EmitWindowEventSoon("resized"); }
void BaseWindow::Restore() { window_->Restore(); }
bool BaseWindow::IsMinimized() const { return window_->IsMinimized(); }
void BaseWindow::OnWindowMinimize() { EmitWindowEventSoon("minimize"); }
void BaseWindow::OnWindowRestore() { EmitWindowEventSoon("restore"); }
bool BaseWindow::IsFocused() const { return window_->IsFocused(); }
bool BaseWindow::IsVisible() const { return window_->IsVisible(); }
v8::Local<v8::Value> BaseWindow::GetParentWindow(v8::Isolate* isolate) {
  return parent_window_.IsEmpty() ? v8::Local<v8::Value>(v8::Null(isolate))
                                 : parent_window_.Get(isolate);
}
std::vector<v8::Local<v8::Object>> BaseWindow::GetChildWindows(v8::Isolate* isolate) {
  std::vector<v8::Local<v8::Object>> result;
  for (auto* child : GetAllNative())
    if (child->window()->parent() == window()) result.push_back(child->GetWrapper());
  return result;
}
BaseWindow* BaseWindow::FromValue(v8::Isolate*, v8::Local<v8::Value> value) {
  if (value.IsEmpty() || !value->IsObject()) return nullptr;
  for (auto* window : GetAllNative())
    if (window->window() && window->GetWrapper() == value) return window;
  return nullptr;
}

BaseWindow* BaseWindow::GetFocusedWindow() {
  for (auto* window : GetAllNative())
    if (window->window() && window->IsFocused()) return window;
  return nullptr;
}
bool BaseWindow::IsLive(const BaseWindow* window) {
  for (auto* live : GetAllNative())
    if (live == window) return live->window() != nullptr;
  return false;
}
void BaseWindow::SetMenuNatively(Menu* menu) {
  electromux::SetAndroidWindowMenu(this, menu);
  electromux::SetAndroidMenuBarVisible(this, menu_bar_visible_);
}
void BaseWindow::RemoveMenu() { electromux::RemoveAndroidWindowMenu(this); }
void BaseWindow::SetMenuBarVisibility(bool visible) {
  menu_bar_visible_ = visible;
  electromux::SetAndroidMenuBarVisible(this, visible);
}
bool BaseWindow::IsMenuBarVisible() const {
  return electromux::IsAndroidMenuBarVisible(const_cast<BaseWindow*>(this));
}
void BaseWindow::SetMenu(v8::Isolate* isolate, v8::Local<v8::Value> value) {
  if (value->IsNull()) return RemoveMenu();
  Menu* menu = nullptr;
  if (gin::ConvertFromV8(isolate, value, &menu) && menu) return SetMenuNatively(menu);
  gin_helper::ErrorThrower(isolate).ThrowTypeError("Invalid Menu");
}

gin_helper::WrappableBase* BaseWindow::New(gin::Arguments* args) {
  if (!Browser::Get()->is_ready()) {
    args->ThrowTypeError("Cannot create BaseWindow before app is ready");
    return nullptr;
  }
  auto options = gin_helper::Dictionary::CreateEmpty(args->isolate());
  if (args->Length() && !args->GetNext(&options)) {
    args->ThrowTypeError("Window options must be an object");
    return nullptr;
  }
  BaseWindow* parent = nullptr;
  auto native = CreateAndroidWindow(args, options, &parent);
  if (!native) return nullptr;
  auto* window = new BaseWindow(args, std::move(native), parent);
  window->FinishInit(args, options);
  return window;
}

std::unique_ptr<NativeWindow> BaseWindow::CreateAndroidWindow(
    gin::Arguments* args, const gin_helper::Dictionary& options, BaseWindow** parent_out,
    int popup_source, content::WebContents* guest) {
  BaseWindow* parent = nullptr;
  v8::Local<v8::Value> parent_value;
  if (options.Get("parent", &parent_value) && !parent_value->IsNullOrUndefined()) {
    parent = FromValue(args->isolate(), parent_value);
    if (!parent) {
      args->ThrowTypeError("parent must be a live BaseWindow");
      return nullptr;
    }
  }
  // Copy supported options; never mutate the application's options object.
  auto surface_options = gin_helper::Dictionary::CreateEmpty(args->isolate());
  for (const char* key : {"width", "height", "modal"}) {
    v8::Local<v8::Value> value;
    if (options.Get(key, &value)) surface_options.Set(key, value);
  }
  const bool frameless = !options.ValueOrDefault("frame", true);
  surface_options.Set("frameless", frameless);
  if (frameless && !options.ValueOrDefault("roundedCorners", true))
    surface_options.Set("cornerRadius", 0);
  if (!ReadPresentation(args, options, &surface_options)) return nullptr;
  surface_options.Set("owner", parent ? parent->window()->surface_id() : 0);
  const int id = electromux::CreateElectronWindowSurface(
      gin_helper::ErrorThrower(args->isolate()), surface_options);
  if (!id) return nullptr;
  if (popup_source && (!electromux::AdoptPopupSurface(id, popup_source) ||
                       electromux::WindowSurfaceContents(id) != guest)) {
    electromux::DestroyWindowSurface(id);
    args->ThrowTypeError("Android popup adoption failed");
    return nullptr;
  }
  auto native = NativeWindow::FromAndroidSurface(id, parent ? parent->window() : nullptr);
  CHECK(native);
  bool frame = true, movable = true;
  options.Get("frame", &frame);
  options.Get("movable", &movable);
  bool draggable = !frame;
  surface_options.Get("draggable", &draggable);
  draggable = movable && draggable;
  if (!native->ConfigureDragging(draggable)) {
    gin_helper::ErrorThrower(args->isolate()).ThrowError("Android window dragging cannot be configured");
    return nullptr;
  }
  *parent_out = parent;
  return native;
}


void BaseWindow::SetBounds(v8::Local<v8::Object> partial,
                           gin::Arguments* const args) {
  // Any of x, y, width and height may be left out and keeps its current
  // value. The rounding is the same as gfx::Rect's converter.
  gin_helper::Dictionary dict(args->isolate(), partial);
  std::optional<float> x, y, width, height;
  if (!ReadCoordinate(dict, "x", &x) || !ReadCoordinate(dict, "y", &y) ||
      !ReadCoordinate(dict, "width", &width) ||
      !ReadCoordinate(dict, "height", &height)) {
    args->ThrowError();
    return;
  }
  gfx::RectF bounds(GetBounds());
  if (x)
    bounds.set_x(*x);
  if (y)
    bounds.set_y(*y);
  if (width)
    bounds.set_width(*width);
  if (height)
    bounds.set_height(*height);
  bool animate = false;
  args->GetNext(&animate);
  const auto rect = gfx::ToRoundedRect(bounds);
  electromux::SetWindowBounds(window_->surface_id(), rect.x(), rect.y(), rect.width(), rect.height());
}

gfx::Rect BaseWindow::GetBounds() const {
  auto [x, y, width, height] = electromux::GetWindowBounds(window_->surface_id());
  return gfx::Rect(x, y, width, height);
}

std::array<int, 2> BaseWindow::GetContentSize() const {
  return electromux::GetWindowContentSize(window_->surface_id());
}

void BaseWindow::SetTitle(const std::string& title) {
  title_set_from_api_ = true;
  title_ = title;
  electromux::SetWindowTitle(window_->surface_id(), title, true);
}

void BaseWindow::OnAndroidPageTitleUpdated(const std::u16string& title, bool explicit_set,
                                           bool same_document_history) {
  auto self = GetAndroidWeakPtr();
  if (Emit("page-title-updated", title, explicit_set) || !self || IsDestroyed() ||
      (same_document_history && title_set_from_api_))
    return;
  title_set_from_api_ = false;
  title_ = base::UTF16ToUTF8(title);
  electromux::SetWindowTitle(window_->surface_id(), title_, false);
}

void BaseWindow::FinishInit(gin::Arguments* args, const gin_helper::Dictionary& options) {
  v8::TryCatch errors(args->isolate());
  title_ = options.ValueOrDefault("title", Browser::Get()->GetName());
  electromux::SetWindowTitle(window_->surface_id(), title_, false);
  InitWithArgs(args);
  if (!errors.HasCaught()) {
    if (auto* menu = Menu::application_menu()) SetMenuNatively(menu);
    bool show = true;
    options.Get("show", &show);
    bool frame = true;
    if (options.Get("frame", &frame) && !frame)
      electromux::ConfigureWindowTitleBar(window_->surface_id(), "", false);
    if (options.ValueOrDefault("alwaysOnTop", false)) SetAlwaysOnTop(true);
    if (show && !IsDestroyed()) Show();
  }
  if (errors.HasCaught()) {
    CloseImmediately();
    errors.ReThrow();
  }
}

BaseWindow* BaseWindow::FromNativeWindow(NativeWindow* native) {
  if (!native || native->IsClosed()) return nullptr;
  for (auto* window : GetAllNative())
    if (window->window() == native) return window;
  return nullptr;
}

v8::Local<v8::FunctionTemplate> BaseWindow::GetConstructorTemplate(v8::Isolate* isolate) {
  static bool created = false;
  if (!created) {
    created = true;
    SetConstructor(isolate, base::BindRepeating(&BaseWindow::New));
  }
  return GetConstructor(isolate);
}
v8::Local<v8::Object> BaseWindow::GetContentView(v8::Isolate* isolate) {
  return electromux::RootContentView(isolate, this);
}
void BaseWindow::BuildPrototype(v8::Isolate* isolate,
                                v8::Local<v8::FunctionTemplate> prototype) {
  prototype->SetClassName(gin::StringToV8(isolate, "BaseWindow"));
  prototype->Inherit(gin_helper::internal::GetEventEmitterTemplate(isolate));
  // Define each method only once. MakeDestroyable also installs a generic
  // delete handler, which cannot await Android's asynchronous AW teardown.
  prototype->PrototypeTemplate()->Set(gin::StringToSymbol(isolate, "isDestroyed"),
      v8::FunctionTemplate::New(isolate, IsWindowDestroyed));
  gin_helper::ObjectTemplateBuilder(isolate, prototype->PrototypeTemplate())
      .SetProperty<&BaseWindow::GetContentView>("contentView")
      .SetMethod<&BaseWindow::GetContentView>("getContentView")
      .SetMethod<&BaseWindow::GetBounds>("getBounds")
      .SetMethod<&BaseWindow::SetBounds>("setBounds")
      .SetMethod<&BaseWindow::GetContentSize>("getContentSize")
      .SetMethod<&BaseWindow::SetTitle>("setTitle")
      .SetMethod<&BaseWindow::GetTitle>("getTitle")
      .SetProperty<&BaseWindow::GetTitle, &BaseWindow::SetTitle>("title")
      .SetMethod<&BaseWindow::SetMenu>("setMenu")
      .SetMethod<&BaseWindow::RemoveMenu>("removeMenu")
      .SetMethod<&BaseWindow::SetMenuBarVisibility>("setMenuBarVisibility")
      .SetMethod<&BaseWindow::IsMenuBarVisible>("isMenuBarVisible")
      .SetMethod<&BaseWindow::Close>("close")
      .SetMethod<&BaseWindow::CloseImmediately>("destroy")
      .SetMethod<&BaseWindow::Show>("show")
      .SetMethod<&BaseWindow::Hide>("hide")
      .SetMethod<&BaseWindow::Focus>("focus")
      .SetMethod<&BaseWindow::Maximize>("maximize")
      .SetMethod<&BaseWindow::Unmaximize>("unmaximize")
      .SetMethod<&BaseWindow::IsFullscreen>("isFullScreen")
      .SetMethod<&BaseWindow::IsMaximized>("isMaximized")
      .SetMethod<&BaseWindow::SetAlwaysOnTop>("setAlwaysOnTop")
      .SetMethod<&BaseWindow::IsAlwaysOnTop>("isAlwaysOnTop")
      .SetMethod<&BaseWindow::SetCollapsedHeaderHeight>("_setCollapsedHeaderHeight")
      .SetMethod<&BaseWindow::SetResizable>("setResizable")
      .SetMethod<&BaseWindow::IsResizable>("isResizable")
      .SetProperty<&BaseWindow::IsResizable, &BaseWindow::SetResizable>("resizable")
      .SetMethod<&BaseWindow::SetMaximizable>("setMaximizable")
      .SetMethod<&BaseWindow::IsMaximizable>("isMaximizable")
      .SetProperty<&BaseWindow::IsMaximizable, &BaseWindow::SetMaximizable>("maximizable")
      .SetMethod<&BaseWindow::Minimize>("minimize")
      .SetMethod<&BaseWindow::Restore>("restore")
      .SetMethod<&BaseWindow::IsMinimized>("isMinimized")
      .SetMethod<&BaseWindow::IsVisible>("isVisible")
      .SetMethod<&BaseWindow::IsFocused>("isFocused")
      .SetMethod<&BaseWindow::GetParentWindow>("getParentWindow")
      .SetMethod<&BaseWindow::GetChildWindows>("getChildWindows")
      .SetProperty<&BaseWindow::GetID>("id");
}
}  // namespace electron::api
namespace {
void Initialize(v8::Local<v8::Object> exports, v8::Local<v8::Value>,
                v8::Local<v8::Context> context, void*) {
  using electron::api::BaseWindow;
  auto* isolate = v8::Isolate::GetCurrent();
  gin_helper::Dictionary constructor(isolate,
      BaseWindow::GetConstructorTemplate(isolate)->GetFunction(context).ToLocalChecked());
  constructor.SetMethod<&BaseWindow::FromWeakMapID>("fromId");
  constructor.SetMethod<&BaseWindow::GetAll>("getAllWindows");
  gin_helper::Dictionary(isolate, exports).Set("BaseWindow", constructor);
}
}
NODE_LINKED_BINDING_CONTEXT_AWARE(electron_browser_base_window, Initialize)
