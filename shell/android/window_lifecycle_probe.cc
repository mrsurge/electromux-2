// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "base/functional/bind.h"
#include "base/no_destructor.h"
#include "shell/android/window_surface_jni.h"
#include "shell/browser/native_window.h"
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/browser/window_list.h"
#include "shell/browser/window_list_observer.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/node_includes.h"

namespace electromux {
namespace {
// Diagnostics observe the real NativeWindow/WindowList contracts; they do not
// implement a BrowserWindow wrapper or dispatch synthetic Electron window events.
struct Record : electron::NativeWindowObserver {
  std::unique_ptr<electron::NativeWindow> window;
  bool prevent_close = false;
  int close_requests = 0;
  int close_buttons = 0;
  int closed = 0;
  int shown = 0;
  int hidden = 0;
  ~Record() override { window->RemoveObserver(this); }
  void WillCloseWindow(bool* prevent) override {
    ++close_requests;
    *prevent = prevent_close;
  }
  void OnCloseButtonClicked(bool*) override { ++close_buttons; }
  void OnWindowClosed() override { ++closed; }
  void OnWindowShow() override { ++shown; }
  void OnWindowHide() override { ++hidden; }
};
auto& Records() {
  static base::NoDestructor<std::map<int, std::unique_ptr<Record>>> records;
  return *records;
}
struct Audit : electron::WindowListObserver {
  int cancelled = 0;
  int all_closed = 0;
  void OnWindowCloseCancelled(electron::NativeWindow*) override { ++cancelled; }
  void OnWindowAllClosed() override { ++all_closed; }
};
Audit& AuditLog() { static base::NoDestructor<Audit> audit; return *audit; }

bool Adopt(int id, int parent_id) {
  auto* parent = electron::NativeWindow::FromAndroidSurfaceID(parent_id);
  if (Records().contains(id) || (parent_id && !parent)) return false;
  auto window = electron::NativeWindow::FromAndroidSurface(id, parent);
  if (!window) return false;
  auto record = std::make_unique<Record>();
  record->window = std::move(window);
  record->window->AddObserver(record.get());
  Records().emplace(id, std::move(record));
  return true;
}
bool SetPrevent(int id, bool prevent) {
  auto it = Records().find(id);
  if (it == Records().end()) return false;
  it->second->prevent_close = prevent;
  return true;
}
bool Close(int id, bool force) {
  auto* window = electron::NativeWindow::FromAndroidSurfaceID(id);
  if (!window || window->IsClosed()) return false;
  if (force) window->CloseImmediately();
  else window->Close();
  return true;
}
bool Show(int id) {
  auto* window = electron::NativeWindow::FromAndroidSurfaceID(id);
  return window && window->Show();
}
bool Hide(int id) {
  auto* window = electron::NativeWindow::FromAndroidSurfaceID(id);
  return window && window->Hide();
}
bool Release(int id) {
  auto it = Records().find(id);
  if (it == Records().end() || !it->second->window->IsClosed()) return false;
  Records().erase(it);
  return true;
}
v8::Local<v8::Value> State(v8::Isolate* isolate, int id) {
  auto it = Records().find(id);
  if (it == Records().end()) return v8::Null(isolate);
  const auto& r = *it->second;
  auto result = gin_helper::Dictionary::CreateEmpty(isolate);
  result.Set("closed", r.window->IsClosed());
  result.Set("visible", r.window->IsVisible());
  result.Set("closeRequests", r.close_requests);
  result.Set("closeButtons", r.close_buttons);
  result.Set("closedEvents", r.closed);
  result.Set("showEvents", r.shown);
  result.Set("hideEvents", r.hidden);
  result.Set("parent", r.window->parent() ? r.window->parent()->surface_id() : 0);
  result.Set("cancelled", AuditLog().cancelled);
  result.Set("allClosed", AuditLog().all_closed);
  std::vector<int> live;
  for (auto* window : electron::WindowList::GetWindows()) live.push_back(window->surface_id());
  result.Set("liveIds", live);
  return result.GetHandle();
}
void Initialize(v8::Local<v8::Object> exports, v8::Local<v8::Value>,
                v8::Local<v8::Context>, void*) {
  gin_helper::Dictionary dictionary(v8::Isolate::GetCurrent(), exports);
  dictionary.SetMethod("adopt", &Adopt);
  dictionary.SetMethod("setPreventClose", &SetPrevent);
  dictionary.SetMethod("requestAndroidClose", &RequestWindowSurfaceClose);
  dictionary.SetMethod("close", &Close);
  dictionary.SetMethod("show", &Show);
  dictionary.SetMethod("hide", &Hide);
  dictionary.SetMethod("state", &State);
  dictionary.SetMethod("release", &Release);
  dictionary.SetMethod("closeAll", &electron::WindowList::CloseAllWindows);
  dictionary.SetMethod("destroyAll", &electron::WindowList::DestroyAllWindows);
}
}  // namespace
}  // namespace electromux
NODE_LINKED_BINDING_CONTEXT_AWARE(electromux_window_lifecycle_probe, electromux::Initialize)
void _register_electromux_window_lifecycle_probe();
namespace electromux {
void RegisterWindowLifecycleProbe() {
  electron::WindowList::AddObserver(&AuditLog());
  SetWindowManagedCallback(base::BindRepeating([](int id) {
    auto* window = electron::NativeWindow::FromAndroidSurfaceID(id);
    return window && !window->IsClosed();
  }));
  SetWindowRendererGoneCallback(base::BindRepeating([](int id,
      content::WebContents* contents, bool crashed) {
    auto* window = electron::NativeWindow::FromAndroidSurfaceID(id);
    auto* wrapper = electron::api::WebContents::From(contents);
    if (window && wrapper) wrapper->NotifyAndroidRendererGone(window, crashed);
  }));
  SetWindowReplaceCallback(base::BindRepeating([](int id,
      content::WebContents* old_contents, content::WebContents* replacement) {
    auto* window = electron::NativeWindow::FromAndroidSurfaceID(id);
    return window && window->RebindAndroidContents(old_contents, replacement);
  }));
  SetWindowMoveCallback(base::BindRepeating([](int id, bool completed) {
    auto* window = electron::NativeWindow::FromAndroidSurfaceID(id);
    if (window) window->NotifyAndroidMoved(completed);
  }));
  SetWindowFocusCallback(base::BindRepeating([](int id, bool focused) {
    auto* window = electron::NativeWindow::FromAndroidSurfaceID(id);
    if (window) window->NotifyAndroidFocusChanged(focused);
  }));
  SetWindowCloseCallback(base::BindRepeating([](int id) {
    auto* window = electron::NativeWindow::FromAndroidSurfaceID(id);
    if (!window) return false;
    window->Close();
    return true;
  }));
  _register_electromux_window_lifecycle_probe();
}
}  // namespace electromux
