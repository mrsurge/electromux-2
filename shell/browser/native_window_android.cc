// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/native_window.h"

#include <map>

#include "base/auto_reset.h"
#include "base/no_destructor.h"
#include "content/public/browser/browser_thread.h"
#include "shell/android/window_surface_jni.h"
#include "shell/browser/window_list.h"
#include "shell/browser/api/electron_api_web_contents.h"

namespace electron {
namespace {
auto& SurfaceWindows() {
  static base::NoDestructor<std::map<int, base::WeakPtr<NativeWindow>>> windows;
  return *windows;
}
}  // namespace

std::unique_ptr<NativeWindow> NativeWindow::FromAndroidSurface(
    int surface_id, NativeWindow* parent) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  auto* contents = electromux::WindowSurfaceContents(surface_id);
  if (!contents || FromAndroidSurfaceID(surface_id) ||
      (parent && parent->IsClosed()))
    return nullptr;
  return std::unique_ptr<NativeWindow>(
      new NativeWindow(surface_id, contents, parent));
}

NativeWindow* NativeWindow::FromAndroidSurfaceID(int surface_id) {
  auto it = SurfaceWindows().find(surface_id);
  return it == SurfaceWindows().end() ? nullptr : it->second.get();
}

NativeWindow::NativeWindow(int surface_id, content::WebContents* contents,
                           NativeWindow* parent)
    : content::WebContentsObserver(contents), surface_id_(surface_id) {
  if (parent) parent_ = parent->GetWeakPtr();
  SurfaceWindows().emplace(surface_id_, GetWeakPtr());
  WindowList::AddWindow(this);
}

NativeWindow::~NativeWindow() {
  Observe(nullptr);
  SurfaceWindows().erase(surface_id_);
  electromux::DestroyWindowSurface(surface_id_);
  NotifyWindowClosed();
}

bool NativeWindow::RebindAndroidContents(content::WebContents* old_contents,
                                         content::WebContents* replacement) {
  if (is_closed_ || close_committed_ || web_contents() != old_contents)
    return false;
  auto* wrapper = api::WebContents::From(old_contents);
  if (!wrapper || !wrapper->RebindAndroidHost(replacement, this)) return false;
  Observe(replacement);
  return true;
}

void NativeWindow::Close() {
  if (is_closed_ || closing_ || close_committed_) return;
  base::AutoReset<bool> guard(&closing_, true);
  NotifyWindowCloseButtonClicked();
}

void NativeWindow::CloseImmediately() {
  if (is_closed_ || close_committed_) return;
  close_committed_ = true;
  // AW posts native destruction. Its real observer callback closes the logical
  // window; do not delete or transfer ownership of the borrowed WebContents.
  visible_ = false;
  electromux::DestroyWindowSurface(surface_id_);
}

void NativeWindow::WebContentsDestroyed() {
  Observe(nullptr);
  SurfaceWindows().erase(surface_id_);
  visible_ = false;
  NotifyWindowClosed();
}

void NativeWindow::NotifyAndroidMoved(bool completed) {
  if (is_closed_ || close_committed_) return;
  for (auto& observer : observers_) {
    if (completed) observer.OnWindowMoved();
    else observer.OnWindowMove();
  }
}

void NativeWindow::NotifyAndroidFocusChanged(bool focused) {
  if (is_closed_ || close_committed_ || focused_ == focused) return;
  focused_ = focused;
  for (auto& observer : observers_) {
    if (focused) observer.OnWindowFocus();
    else observer.OnWindowBlur();
  }
}

bool NativeWindow::ConfigureDragging(bool enabled) {
  if (!electromux::ConfigureWindowDragging(surface_id_, enabled)) return false;
  draggable_ = enabled;
  return true;
}

bool NativeWindow::Show() {
  if (minimized_) { Restore(); return !minimized_; }
  if (is_closed_ || close_committed_ || !electromux::ShowWindowSurface(surface_id_)) return false;
  if (!visible_) {
    visible_ = true;
    NotifyWindowShow();
  }
  return true;
}

void NativeWindow::ConfigureShell(bool eligible, bool floating, bool allow_floating,
    bool resizable, bool maximizable) {
  shell_eligible_ = eligible; floating_ = eligible && floating;
  allow_floating_ = allow_floating; resizable_ = resizable; maximizable_ = maximizable;
  electromux::ConfigureWindowShell(surface_id_, eligible, floating_, allow_floating, resizable, maximizable);
}
void NativeWindow::Maximize() {
  if (is_closed_ || close_committed_ || !shell_eligible_) return;
  const bool changed = floating_;
  if (changed && !electromux::SetWindowFilled(surface_id_, true)) return;
  floating_ = false;
  if (minimized_) Restore(); else if (!visible_) Show();
  if (changed) for (auto& observer : observers_) observer.OnWindowMaximize();
}
void NativeWindow::Unmaximize() {
  if (is_closed_ || close_committed_ || !shell_eligible_ || floating_ || !allow_floating_ ||
      !electromux::SetWindowFilled(surface_id_, false)) return;
  floating_ = true;
  if (minimized_) Restore();
  for (auto& observer : observers_) observer.OnWindowUnmaximize();
}
void NativeWindow::SetAlwaysOnTop(bool value) {
  if (is_closed_ || !shell_eligible_ || always_on_top_ == value) return;
  always_on_top_ = value;
  electromux::SetWindowAlwaysOnTop(surface_id_, value);
  for (auto& observer : observers_) observer.OnWindowAlwaysOnTopChanged(value);
}

void NativeWindow::SetResizable(bool value) {
  resizable_ = value;
  electromux::SetWindowCapabilities(surface_id_, resizable_, maximizable_);
}
void NativeWindow::SetMaximizable(bool value) {
  maximizable_ = value;
  electromux::SetWindowCapabilities(surface_id_, resizable_, maximizable_);
}
void NativeWindow::NotifyAndroidResized(bool completed) {
  if (is_closed_ || close_committed_) return;
  for (auto& observer : observers_) {
    if (completed) observer.OnWindowResized(); else observer.OnWindowResize();
  }
}

void NativeWindow::Minimize() {
  if (is_closed_ || close_committed_ || minimized_ || !visible_ ||
      !electromux::MinimizeWindowSurface(surface_id_)) return;
  minimized_ = true; visible_ = false;
  for (auto& observer : observers_) observer.OnWindowMinimize();
}

void NativeWindow::Restore() {
  if (is_closed_ || close_committed_ || !minimized_ ||
      !electromux::ShowWindowSurface(surface_id_)) return;
  minimized_ = false; visible_ = true;
  for (auto& observer : observers_) observer.OnWindowRestore();
}

void NativeWindow::Focus() {
  if (is_closed_ || close_committed_ || !visible_) return;
  electromux::FocusWindowSurface(surface_id_);
}

bool NativeWindow::Hide() {
  if (is_closed_ || close_committed_ || !electromux::HideWindowSurface(surface_id_)) return false;
  minimized_ = false;
  if (visible_) {
    visible_ = false;
    NotifyWindowHide();
  }
  return true;
}
}  // namespace electron
