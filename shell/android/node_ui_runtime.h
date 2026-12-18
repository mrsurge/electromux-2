// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_NODE_UI_RUNTIME_H_
#define ELECTRON_SHELL_ANDROID_NODE_UI_RUNTIME_H_
#include <string>
namespace electromux {
// Browser UI thread only, before any other V8 platform initialization.
bool StartUiNode(const std::string& directory, const char* source, bool has_demo);
// Pauses libuv entry while Chromium/Java continue a synchronous modal loop.
class ScopedPauseUiNode {
 public:
  ScopedPauseUiNode();
  ~ScopedPauseUiNode();
  ScopedPauseUiNode(const ScopedPauseUiNode&) = delete;
  ScopedPauseUiNode& operator=(const ScopedPauseUiNode&) = delete;
};
}  // namespace electromux
#endif
