// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/menu_bridge.h"
#include <algorithm>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>
#include "base/auto_reset.h"
#include "components/input/native_web_keyboard_event.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/weak_document_ptr.h"
#include "ui/events/blink/blink_event_util.h"
#include "base/base64.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/no_destructor.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/single_thread_task_runner.h"
#include "shell/android/window_surface_jni.h"
#include "shell/android/native_style_runtime.h"
#include "shell/browser/api/electron_api_base_window.h"
#include "shell/browser/api/electron_api_menu.h"
#include "shell/browser/api/electron_api_menu_item.h"
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/browser/javascript_environment.h"
#include "shell/browser/native_window.h"
#include "shell/common/gin_helper/node_entry_scope.h"
#include "ui/events/event_constants.h"
#include "ui/events/android/event_flags_android.h"
#include "skia/ext/image_operations.h"
#include "ui/gfx/codec/png_codec.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/gfx/image/image_skia_rep.h"
#include "v8/include/cppgc/persistent.h"
namespace electromux {
namespace {
content::WebContents* g_selection_menu_contents = nullptr;
struct PendingSelectionMenu {
  content::WeakDocumentPtr document;
  int surface = 0;
};

PendingSelectionMenu& PendingSelection() {
  static base::NoDestructor<PendingSelectionMenu> pending;
  return *pending;
}
using electron::api::BaseWindow;
using electron::api::Menu;
using electron::api::MenuItem;
struct Registration {
  base::WeakPtr<BaseWindow> owner;
  cppgc::Persistent<Menu> menu;
  int revision = 0;
  bool visible = true;
  std::string snapshot;
  bool context_popup = false;
  int session = 0;
  base::OnceClosure close_callback;
};
struct Session {
  int surface;
  int revision;
  std::shared_ptr<Registration> registration;
  cppgc::Persistent<Menu> menu;
  std::vector<int> prefix;
};
auto& Menus() { static base::NoDestructor<std::map<int, std::shared_ptr<Registration>>> v; return *v; }
auto& ContextMenus() { static base::NoDestructor<std::map<int, std::shared_ptr<Registration>>> v; return *v; }
auto& Sessions() { static base::NoDestructor<std::map<int, std::shared_ptr<Session>>> v; return *v; }
int g_sequence = 0;
bool g_refresh_pending = false;
bool g_serializing = false;
int NextSequence() { CHECK_LT(g_sequence, std::numeric_limits<int>::max()); return ++g_sequence; }
std::vector<int> Path(const std::string& json) {
  auto v = base::JSONReader::Read(json, base::JSON_PARSE_RFC);
  if (!v || !v->is_list() || v->GetList().size() > 32) return {-1};
  std::vector<int> result;
  for (const auto& part : v->GetList()) {
    if (!part.is_int() || part.GetInt() <= 0) return {-1};
    result.push_back(part.GetInt());
  }
  return result;
}
bool Current(int surface, const std::shared_ptr<Registration>& reg) {
  auto& registrations = reg->context_popup ? ContextMenus() : Menus();
  auto it = registrations.find(surface);
  return it != registrations.end() && it->second == reg && reg->owner && BaseWindow::IsLive(reg->owner.get())
      && !reg->owner->window()->IsClosed();
}
MenuItem* Resolve(Menu* root, const std::vector<int>& path) {
  if (path.empty()) return nullptr;
  Menu* menu = root;
  for (size_t i = 0; i < path.size(); ++i) {
    int index = menu->GetIndexOfCommandId(path[i]);
    if (index < 0) return nullptr;
    auto* item = menu->ItemAt(index);
    if (!item->IsVisible() || !item->IsEnabled()) return nullptr;
    if (i + 1 == path.size()) return item;
    menu = item->submenu();
    if (!menu) return nullptr;
  }
  return nullptr;
}
std::string MenuIcon(MenuItem* item) {
  const auto model = item->GetIcon();
  if (!model.IsImage() || model.IsEmpty()) return {};
  const auto image = model.GetImage();
  const auto skia_image = image.AsImageSkia();
  const auto bitmap = skia_image.GetRepresentation(3.0f).GetBitmap();
  if (bitmap.drawsNothing()) return {};
  // Native presenters use a 20dp slot. Bound transport/decoding work regardless
  // of the source image size, retaining aspect ratio and alpha.
  const double scale = std::min(1.0, 64.0 / std::max(bitmap.width(), bitmap.height()));
  auto resized = skia::ImageOperations::Resize(bitmap, skia::ImageOperations::RESIZE_BEST,
      std::max(1, static_cast<int>(bitmap.width() * scale)),
      std::max(1, static_cast<int>(bitmap.height() * scale)));
  auto png = gfx::PNGCodec::EncodeBGRASkBitmap(resized, false);
  return png ? base::Base64Encode(*png) : std::string();
}
base::ListValue Items(Menu* menu, std::set<Menu*>* stack, int* count, bool bar = false) {
  base::ListValue result;
  if (stack->contains(menu) || stack->size() >= 32) return result;
  stack->insert(menu);
  for (size_t i = 0; i < menu->GetItemCount() && ++*count <= 1024; ++i) {
    auto* item = menu->ItemAt(i);
    base::DictValue entry;
    entry.Set("command", item->command_id());
    const auto& hints = item->android_style();
    if (!hints.id.empty()) entry.Set("id", hints.id);
    std::vector<std::string> classes{bar ? "bar" : "popup"};
    if (item->type() == MenuItem::Type::kCheckbox) classes.push_back("checkbox");
    if (item->type() == MenuItem::Type::kRadio) classes.push_back("radio");
    if (item->submenu()) classes.push_back("submenu");
    if (!item->role_name().empty()) classes.push_back("role-" + item->role_name());
    auto style = ResolveMenuStyle(item->type() == MenuItem::Type::kSeparator ? "menu-separator" : "menu-item",
                                 hints, item->IsChecked(), classes);
    if (!style.empty()) entry.Set("nativeStyle", std::move(style));
    entry.Set("label", base::UTF16ToUTF8(item->GetLabel()));
    entry.Set("type", static_cast<int>(item->type()));
    entry.Set("group", item->group_id());
    entry.Set("enabled", item->IsEnabled() && item->type() != MenuItem::Type::kHeader
                                      && item->type() != MenuItem::Type::kPalette);
    entry.Set("visible", item->IsVisible());
    entry.Set("checked", item->IsChecked());
    ui::Accelerator accelerator;
    if (item->GetAccelerator(&accelerator))
      entry.Set("accelerator", base::UTF16ToUTF8(accelerator.GetShortcutText()));
    if (auto icon = MenuIcon(item); !icon.empty()) entry.Set("iconPng", std::move(icon));
    if (item->submenu()) entry.Set("items", Items(item->submenu(), stack, count));
    result.Append(std::move(entry));
  }
  stack->erase(menu);
  return result;
}
base::DictValue Snapshot(const std::shared_ptr<Registration>& reg) {
  base::AutoReset<bool> guard(&g_serializing, true);
  std::set<Menu*> stack; int count = 0;
  base::DictValue data; data.Set("items", Items(reg->menu.Get(), &stack, &count, !reg->context_popup));
  auto bar_style = ResolveMenuStyle("menu-bar");
  auto panel_style = reg->context_popup
                         ? ResolveMenuStyle("menu-panel", {}, false, {"context"})
                         : ResolveMenuStyle("menu-panel");
  if (!bar_style.empty()) data.Set("barStyle", std::move(bar_style));
  if (!panel_style.empty()) data.Set("panelStyle", std::move(panel_style));
  std::string text; CHECK(base::JSONWriter::Write(data, &text));
  if (text != reg->snapshot) { reg->snapshot = text; reg->revision = NextSequence(); }
  data.Set("revision", reg->revision);
  return data;
}
void Push(int surface, const std::shared_ptr<Registration>& reg, bool force) {
  if (!Current(surface, reg)) return;
  auto* isolate = electron::JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Local<v8::Object> wrapper;
  if (!reg->menu->GetWrapper(isolate).ToLocal(&wrapper)) return;
  v8::Context::Scope context(wrapper->GetCreationContextChecked(isolate));
  int before = reg->revision;
  auto data = Snapshot(reg);
  if (force || before != reg->revision) {
    std::string text; CHECK(base::JSONWriter::Write(data, &text));
    SetWindowMenuData(surface, text, reg->visible);
  }
}
void RetireContext(int surface, const std::shared_ptr<Registration>& reg);
void Refresh() {
  g_refresh_pending = false;
  auto copy = Menus();
  for (const auto& [surface, reg] : copy) Push(surface, reg, false);
  auto contexts = ContextMenus();
  for (const auto& [surface, reg] : contexts) {
    if (!Current(surface, reg) || !reg->visible) continue;
    auto* isolate = electron::JavascriptEnvironment::GetIsolate();
    v8::HandleScope handles(isolate); v8::Local<v8::Object> wrapper;
    if (!reg->menu->GetWrapper(isolate).ToLocal(&wrapper)) continue;
    v8::Context::Scope context(wrapper->GetCreationContextChecked(isolate));
    int before = reg->revision;
    Snapshot(reg);
    if (before != reg->revision) RetireContext(surface, reg);
  }
}
void FinishSession(int surface, int token) {
  auto it = Sessions().find(token);
  if (it == Sessions().end() || it->second->surface != surface) return;
  auto session = it->second; Sessions().erase(it);
  auto reg = session->registration;
  if (reg->context_popup) {
    reg->visible = false;
    auto current = ContextMenus().find(surface);
    if (current != ContextMenus().end() && current->second == reg) ContextMenus().erase(current);
  }
  auto* isolate = electron::JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate); v8::Local<v8::Object> wrapper;
  if (!session->menu->GetWrapper(isolate).ToLocal(&wrapper)) return;
  v8::Context::Scope context(wrapper->GetCreationContextChecked(isolate));
  gin_helper::NodeEntryScope callbacks(isolate->GetCurrentContext(), wrapper);
  session->menu->model()->MenuWillClose();
  if (reg->context_popup && reg->close_callback) std::move(reg->close_callback).Run();
}
void RetireContext(int surface, const std::shared_ptr<Registration>& reg) {
  reg->visible = false; // Reject already queued input immediately.
  CloseWindowContextMenu(surface, reg->session);
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(FROM_HERE,
      base::BindOnce(&FinishSession, surface, reg->session));
}
}  // namespace
base::AutoReset<content::WebContents*> ScopeAndroidSelectionMenu(
    content::WebContents* contents, content::RenderFrameHost* selected_frame, int surface) {
  // A handler may await a frame operation before calling Menu.popup(). Keep
  // only the latest request; a point request supersedes a selection request.
  PendingSelection() = selected_frame
      ? PendingSelectionMenu{selected_frame->GetWeakDocumentPtr(), surface}
      : PendingSelectionMenu{};
  return base::AutoReset<content::WebContents*>(&g_selection_menu_contents,
                                              selected_frame ? contents : nullptr);
}
void ScheduleAndroidMenuRefresh() {
  if (g_serializing || g_refresh_pending || (Menus().empty() && ContextMenus().empty())) return;
  g_refresh_pending = true;
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(FROM_HERE, base::BindOnce(&Refresh));
}
void SetAndroidWindowMenu(BaseWindow* owner, Menu* menu) {
  if (!menu) return RemoveAndroidWindowMenu(owner);
  int surface = owner->window()->surface_id();
  auto reg = std::make_shared<Registration>(); reg->owner = owner->GetAndroidWeakPtr();
  reg->menu = menu;
  if (auto it = Menus().find(surface); it != Menus().end()) reg->visible = it->second->visible;
  Menus()[surface] = reg; Push(surface, reg, true);
}
void RemoveAndroidWindowMenu(BaseWindow* owner) {
  if (!owner->window()) return;
  int surface = owner->window()->surface_id();
  if (Menus().erase(surface)) SetWindowMenuData(surface, "", false);
}
void SetAndroidMenuBarVisible(BaseWindow* owner, bool visible) {
  auto it = Menus().find(owner->window()->surface_id());
  if (it == Menus().end()) return;
  if (it->second->visible == visible) return;
  it->second->visible = visible;
  it->second->revision = NextSequence();  // A hidden-then-shown bar retires old popup input.
  Push(it->first, it->second, true);
}
bool IsAndroidMenuBarVisible(BaseWindow* owner) {
  auto it = Menus().find(owner->window()->surface_id());
  if (it == Menus().end() || !it->second->visible) return false;
  for (size_t i = 0; i < it->second->menu->GetItemCount(); ++i) {
    auto* item = it->second->menu->ItemAt(i);
    if (item->IsVisible() && item->type() != MenuItem::Type::kSeparator) return true;
  }
  return false;
}
std::string PrepareAndroidMenu(int surface, int revision, const std::string& json) {
  auto it = Menus().find(surface);
  if (it == Menus().end()) return "";
  auto reg = it->second;
  if (!Current(surface, reg) || !IsWindowSurfacePresented(surface) ||
      revision != reg->revision || !reg->visible) return "";
  auto path = Path(json);
  Menu* menu = reg->menu.Get();
  if (!path.empty()) {
    auto* item = Resolve(menu, path);
    if (!item || !item->submenu()) return "";
    menu = item->submenu();
  }
  cppgc::Persistent<Menu> pin(menu);
  auto* isolate = electron::JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate); v8::Local<v8::Object> wrapper;
  if (!menu->GetWrapper(isolate).ToLocal(&wrapper)) return "";
  v8::Context::Scope context(wrapper->GetCreationContextChecked(isolate));
  gin_helper::NodeEntryScope callbacks(isolate->GetCurrentContext(), wrapper);
  menu->model()->MenuWillShow();
  if (!Current(surface, reg) || !IsWindowSurfacePresented(surface) || !reg->visible) { menu->model()->MenuWillClose(); return ""; }
  auto data = Snapshot(reg);
  // Recheck the path after menu-will-show app callbacks, including replacement.
  if (!path.empty()) {
    auto* item = Resolve(reg->menu.Get(), path);
    if (!item || item->submenu() != menu) { menu->model()->MenuWillClose(); return ""; }
  }
  int token = NextSequence();
  auto session = std::make_shared<Session>();
  session->surface = surface; session->revision = reg->revision;
  session->registration = reg; session->menu = menu; session->prefix = path;
  Sessions()[token] = session;
  std::set<Menu*> stack; int count = 0;
  { base::AutoReset<bool> guard(&g_serializing, true);
    data.Set("popupItems", Items(menu, &stack, &count)); }
  data.Set("session", token);
  std::string text; CHECK(base::JSONWriter::Write(data, &text)); return text;
}
bool HandleAndroidMenuAccelerator(content::WebContents* source,
    const input::NativeWebKeyboardEvent& event, bool execute) {
  if ((event.GetType() != blink::WebInputEvent::Type::kRawKeyDown &&
       event.GetType() != blink::WebInputEvent::Type::kKeyDown) || event.skip_if_unhandled ||
      electron::api::WebContents::ShouldIgnoreMenuShortcutsFor(source)) return false;
  auto* contents = electron::api::WebContents::From(source);
  if (!contents || !contents->CanUseAndroidFrameApi(source->GetPrimaryMainFrame())) return false;
  // Use the source owner, never the globally focused window or a popup's stale model.
  std::shared_ptr<Registration> reg;
  for (const auto& [surface, candidate] : Menus()) {
    if (WindowSurfaceContents(surface) == source && Current(surface, candidate) &&
        IsWindowSurfacePresented(surface) && candidate->owner->window()->IsFocused()) {
      reg = candidate; break;
    }
  }
  if (!reg) return false;
  const int flags = ui::WebEventModifiersToEventFlags(event.GetModifiers());
  const ui::Accelerator pressed(static_cast<ui::KeyboardCode>(event.windows_key_code), flags);
  // Match desktop accelerator table traversal: last duplicate wins, hidden menu
  // bars/items remain registered, and only leaf enabled state gates activation.
  MenuItem* match = nullptr;
  std::set<Menu*> stack;
  int count = 0;
  auto visit = [&](auto&& self, Menu* menu) -> void {
    if (stack.contains(menu) || stack.size() >= 32) return;
    stack.insert(menu);
    for (size_t i = 0; i < menu->GetItemCount() && ++count <= 1024; ++i) {
      auto* item = menu->ItemAt(i);
      if (item->submenu()) self(self, item->submenu());
      else {
        ui::Accelerator accelerator;
        if (item->ShouldRegisterAccelerator() && item->GetAccelerator(&accelerator) &&
            accelerator == pressed) match = item;
      }
    }
    stack.erase(menu);
  };
  visit(visit, reg->menu.Get());
  if (!match || !match->IsEnabled() || match->type() == MenuItem::Type::kSeparator ||
      match->type() == MenuItem::Type::kHeader || match->type() == MenuItem::Type::kPalette) return false;
  if (execute) {
    match->Activate(reg->owner.get(), contents, pressed.MaskOutKeyEventFlags(flags));
    ScheduleAndroidMenuRefresh();
  }
  return true;
}

void SelectAndroidMenu(int surface, int token, const std::string& json, int key_meta_state) {
  auto path = Path(json);
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(FROM_HERE,
      base::BindOnce([](int surface, int token, std::vector<int> path, int key_meta_state) {
    auto it = Sessions().find(token);
    if (it == Sessions().end() || it->second->surface != surface) return;
    auto session = it->second; auto reg = session->registration;
    if (!Current(surface, reg) || !IsWindowSurfacePresented(surface) || reg->revision != session->revision || !reg->visible ||
        path.size() <= session->prefix.size() ||
        !std::equal(session->prefix.begin(), session->prefix.end(), path.begin())) return;
    auto* isolate = electron::JavascriptEnvironment::GetIsolate();
    v8::HandleScope handles(isolate); v8::Local<v8::Object> wrapper;
    if (!reg->menu->GetWrapper(isolate).ToLocal(&wrapper)) return;
    v8::Context::Scope context(wrapper->GetCreationContextChecked(isolate));
    gin_helper::NodeEntryScope callbacks(isolate->GetCurrentContext(), wrapper);
    auto* item = Resolve(reg->menu.Get(), path);
    if (!item || item->submenu() || item->type() == MenuItem::Type::kSeparator ||
        item->type() == MenuItem::Type::kHeader || item->type() == MenuItem::Type::kPalette) return;
    auto* contents = electron::api::WebContents::From(WindowSurfaceContents(surface));
    if (contents && contents->GetType() != "window") contents = nullptr;
    // Negative is a pointer selection; nonnegative is Android keyboard metadata.
    const int flags = key_meta_state < 0 ? ui::EF_LEFT_MOUSE_BUTTON
        : ui::EventFlagsFromAndroidMetaState(key_meta_state);
    item->Activate(reg->owner.get(), contents, flags);
    ScheduleAndroidMenuRefresh();
  }, surface, token, std::move(path), key_meta_state));
}
void CloseAndroidMenu(int surface, int token) {
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(FROM_HERE,
      base::BindOnce(&FinishSession, surface, token));
}
void CancelAndroidContextMenu(int surface, int token) {
  auto it = Sessions().find(token);
  if (it != Sessions().end() && it->second->surface == surface &&
      it->second->registration->context_popup)
    it->second->registration->visible = false;
}
void PopupAndroidMenu(BaseWindow* owner, Menu* menu, int x, int y, base::OnceClosure callback) {
  const int surface = owner->window()->surface_id();
  auto pending = std::exchange(PendingSelection(), PendingSelectionMenu{});
  if (auto old = ContextMenus().find(surface); old != ContextMenus().end())
    RetireContext(surface, old->second);
  auto reg = std::make_shared<Registration>();
  reg->owner = owner->GetAndroidWeakPtr(); reg->menu = menu;
  reg->context_popup = true; reg->close_callback = std::move(callback);
  reg->session = NextSequence();
  ContextMenus()[surface] = reg;
  auto session = std::make_shared<Session>();
  session->surface = surface; session->registration = reg; session->menu = menu;
  Sessions()[reg->session] = session;
  auto* isolate = electron::JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate); v8::Local<v8::Object> wrapper;
  CHECK(menu->GetWrapper(isolate).ToLocal(&wrapper));
  v8::Context::Scope context(wrapper->GetCreationContextChecked(isolate));
  gin_helper::NodeEntryScope callbacks(isolate->GetCurrentContext(), wrapper);
  menu->model()->MenuWillShow();
  if (!Current(surface, reg) || !reg->visible || !IsWindowSurfacePresented(surface)) {
    RetireContext(surface, reg); return;
  }
  auto data = Snapshot(reg); session->revision = reg->revision;
  data.Set("session", reg->session);
  data.Set("selectionExpected", x == -1 && y == -1 &&
      g_selection_menu_contents && g_selection_menu_contents == WindowSurfaceContents(surface));
  if (x == -1 && y == -1) {
    if (auto* frame = pending.document.AsRenderFrameHostIfValid();
        frame && frame->IsActive() && frame->IsRenderFrameLive()) {
      auto* source = content::WebContents::FromRenderFrameHost(frame);
      if (source && source->GetFocusedFrame() == frame)
        data.Set("selectionSourceSurface", pending.surface);
    }
  }
  std::string json; CHECK(base::JSONWriter::Write(data, &json));
  if (!OpenWindowContextMenu(surface, json, x, y)) RetireContext(surface, reg);
}
void CloseAndroidContextMenu(Menu* menu, int32_t window_id) {
  auto copy = ContextMenus();
  for (const auto& [surface, reg] : copy)
    if (reg->menu.Get() == menu && (window_id == -1 ||
        (reg->owner && reg->owner->weak_map_id() == window_id))) RetireContext(surface, reg);
}
}  // namespace electromux
