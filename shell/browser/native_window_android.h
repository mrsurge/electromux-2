// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_BROWSER_NATIVE_WINDOW_ANDROID_H_
#define ELECTRON_SHELL_BROWSER_NATIVE_WINDOW_ANDROID_H_

#include <memory>
#include <string>

#include "base/memory/weak_ptr.h"
#include "base/observer_list.h"
#include "content/public/browser/web_contents_observer.h"
#include "shell/browser/native_window_observer.h"

namespace electron {

// Android backend for Electron's native window lifecycle. AW retains ownership
// of WebContents; this object owns the associated Android surface resource.
class NativeWindow : private content::WebContentsObserver {
 public:
  static std::unique_ptr<NativeWindow> FromAndroidSurface(int surface_id,
                                                       NativeWindow* parent);
  static NativeWindow* FromAndroidSurfaceID(int surface_id);
  ~NativeWindow() override;
  NativeWindow(const NativeWindow&) = delete;
  NativeWindow& operator=(const NativeWindow&) = delete;

  bool RebindAndroidContents(content::WebContents* old_contents,
                             content::WebContents* replacement);
  void Close();
  void CloseImmediately();
  bool IsClosed() const;
  bool Show();
  bool Hide();
  void Focus();
  void ConfigureShell(bool eligible, bool floating, bool allow_floating,
                      bool resizable, bool maximizable);
  void Maximize();
  void Unmaximize();
  bool IsMaximized() const { return shell_eligible_ && !floating_ && !is_closed_; }
  bool IsAlwaysOnTop() const { return always_on_top_; }
  void SetAlwaysOnTop(bool value);
  void SetResizable(bool value);
  bool IsResizable() const { return resizable_; }
  void SetMaximizable(bool value);
  bool IsMaximizable() const { return maximizable_; }
  void NotifyAndroidResized(bool completed);
  void Minimize();
  void Restore();
  bool IsMinimized() const { return minimized_ && !is_closed_; }
  bool ConfigureDragging(bool enabled);
  bool IsDraggable() const { return draggable_; }
  bool IsFocused() const { return focused_ && !is_closed_; }
  void NotifyAndroidFocusChanged(bool focused);
  void NotifyAndroidMoved(bool completed);
  bool IsVisible() const { return visible_ && !is_closed_; }
  int surface_id() const { return surface_id_; }
  NativeWindow* parent() const { return parent_.get(); }
  base::WeakPtr<NativeWindow> GetWeakPtr() { return weak_factory_.GetWeakPtr(); }
  void AddObserver(NativeWindowObserver* observer) {
    observers_.AddObserver(observer);
  }
  void RemoveObserver(NativeWindowObserver* observer) {
    observers_.RemoveObserver(observer);
  }

  // Shared with desktop NativeWindow, including cancellation and WindowList.
  void NotifyWindowCloseButtonClicked();
  void NotifyWindowClosed();
  void NotifyWindowShow();
  void NotifyWindowHide();

 private:
  NativeWindow(int surface_id, content::WebContents* contents,
               NativeWindow* parent);
  void WebContentsDestroyed() override;

  const int surface_id_;
  bool is_closed_ = false;
  bool visible_ = false;
  bool always_on_top_ = false;
  bool minimized_ = false;
  bool shell_eligible_ = false;
  bool floating_ = false;
  bool allow_floating_ = true;
  bool resizable_ = true;
  bool maximizable_ = true;
  bool focused_ = false;
  bool draggable_ = false;
  bool closing_ = false;
  bool close_committed_ = false;
  base::WeakPtr<NativeWindow> parent_;
  base::ObserverList<NativeWindowObserver, false,
                    base::ObserverListReentrancyPolicy::kAllowReentrancy>
      observers_;
  base::WeakPtrFactory<NativeWindow> weak_factory_{this};
};
}  // namespace electron
#endif
