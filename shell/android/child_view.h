// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root
// LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_CHILD_VIEW_H_
#define ELECTRON_SHELL_ANDROID_CHILD_VIEW_H_
#include "v8/include/v8-forward.h"
namespace electron::api {
class BaseWindow;
class WebContents;
}
namespace electromux {
v8::Local<v8::Object> RootContentView(v8::Isolate*, electron::api::BaseWindow*);
v8::Local<v8::Value> CreateInspectorPane(v8::Isolate*, electron::api::WebContents*);
void ChildContentsDestroyed(int id);
void ReleaseContentView(electron::api::BaseWindow*);
}  // namespace electromux
#endif
