// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_BROWSER_API_ELECTRON_API_BROWSER_WINDOW_ANDROID_H_
#define ELECTRON_SHELL_BROWSER_API_ELECTRON_API_BROWSER_WINDOW_ANDROID_H_

#include "shell/browser/api/electron_api_base_window.h"

namespace electron::api {
class BrowserWindow : public BaseWindow {
 public:
  static v8::Local<v8::Value> From(v8::Isolate* isolate, NativeWindow* window);
  static gin_helper::WrappableBase* New(gin::Arguments* args);
  static void BuildPrototype(v8::Isolate* isolate,
                             v8::Local<v8::FunctionTemplate> prototype);
 protected:
  BrowserWindow(gin::Arguments* args, std::unique_ptr<NativeWindow> window,
                BaseWindow* parent);
  ~BrowserWindow() override;
  void OnCloseButtonClicked(bool* prevent_default) override;
  v8::Local<v8::Value> GetWebContents(v8::Isolate* isolate);
 private:
  v8::Global<v8::Value> web_contents_;
};
}  // namespace electron::api
#endif
