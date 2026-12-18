// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_BROWSER_API_ELECTRON_API_BASE_WINDOW_ANDROID_H_
#define ELECTRON_SHELL_BROWSER_API_ELECTRON_API_BASE_WINDOW_ANDROID_H_

#include "ui/gfx/geometry/rect.h"
#include <array>
#include <memory>
#include "shell/browser/native_window_observer.h"
#include "shell/common/gin_helper/trackable_object.h"

namespace content { class WebContents; }
namespace gin { class Arguments; }
namespace gin_helper { class Dictionary; }
namespace electron {
class NativeWindow;
namespace api {
class Menu;
// Android backend of the original TrackableObject-based native BaseWindow.
class BaseWindow : public gin_helper::TrackableObject<BaseWindow>,
                   private NativeWindowObserver {
 public:
  static gin_helper::WrappableBase* New(gin::Arguments* args);
  static void BuildPrototype(v8::Isolate* isolate,
                             v8::Local<v8::FunctionTemplate> prototype);
  static v8::Local<v8::FunctionTemplate> GetConstructorTemplate(v8::Isolate* isolate);
  static BaseWindow* FromValue(v8::Isolate* isolate, v8::Local<v8::Value> value);
  NativeWindow* window() { return window_.get(); }
  int32_t GetID() const { return weak_map_id(); }
  static BaseWindow* FromNativeWindow(NativeWindow* window);
  base::WeakPtr<BaseWindow> GetAndroidWeakPtr() { return weak_factory_.GetWeakPtr(); }
  static BaseWindow* GetFocusedWindow();
  static bool IsLive(const BaseWindow* window);
  void SetMenuNatively(Menu* menu);
  void RemoveMenu();
  void OnAndroidPageTitleUpdated(const std::u16string& title, bool explicit_set,
                                 bool same_document_history);

 protected:
  BaseWindow(gin::Arguments* args, std::unique_ptr<NativeWindow> window,
             BaseWindow* parent);
  ~BaseWindow() override;
  static std::unique_ptr<NativeWindow> CreateAndroidWindow(
      gin::Arguments* args, const gin_helper::Dictionary& options, BaseWindow** parent,
      int popup_source = 0, content::WebContents* guest = nullptr);
  void FinishInit(gin::Arguments* args, const gin_helper::Dictionary& options);
  void InitWith(v8::Isolate* isolate, v8::Local<v8::Object> wrapper) override;
  void WillCloseWindow(bool* prevent_default) override;
  void OnWindowClosed() override;
  void EmitWindowEventSoon(const char* event);
  void OnWindowMove() override;
  void OnWindowMoved() override;
  void OnWindowFocus() override;
  void OnWindowBlur() override;
  void OnWindowShow() override;
  void OnWindowHide() override;
  void OnWindowMinimize() override;
  void OnWindowRestore() override;
  void OnWindowMaximize() override;
  void OnWindowUnmaximize() override;
  void OnWindowResize() override;
  void OnWindowResized() override;
  gfx::Rect GetBounds() const;
  void SetBounds(v8::Local<v8::Object> partial, gin::Arguments* args);
  std::array<int, 2> GetContentSize() const;
  void SetTitle(const std::string& title);
  const std::string& GetTitle() const { return title_; }
  void Close();
  void CloseImmediately();
  void Show();
  void Hide();
  void Focus();
  void Maximize();
  void Unmaximize();
  bool IsFullscreen() const;
  bool IsMaximized() const;
  void SetAlwaysOnTop(bool value);
  bool IsAlwaysOnTop() const;
  void OnWindowAlwaysOnTopChanged(bool value) override;
  void SetCollapsedHeaderHeight(int height);
  void SetResizable(bool value);
  bool IsResizable() const;
  void SetMaximizable(bool value);
  bool IsMaximizable() const;
  void Minimize();
  void Restore();
  bool IsMinimized() const;
  bool IsVisible() const;
  bool IsFocused() const;
  v8::Local<v8::Object> GetContentView(v8::Isolate*);
  void SetMenu(v8::Isolate*, v8::Local<v8::Value>);
  void SetMenuBarVisibility(bool visible);
  bool IsMenuBarVisible() const;
  v8::Local<v8::Value> GetParentWindow(v8::Isolate* isolate);
  std::vector<v8::Local<v8::Object>> GetChildWindows(v8::Isolate* isolate);

  std::string title_;
  bool title_set_from_api_ = false;
  bool menu_bar_visible_ = true;
  std::unique_ptr<NativeWindow> window_;
  v8::Global<v8::Context> host_context_;
  v8::Global<v8::Value> parent_window_;
  v8::Global<v8::Value> self_ref_;
  base::WeakPtrFactory<BaseWindow> weak_factory_{this};
};
}  // namespace api
}  // namespace electron
#endif
