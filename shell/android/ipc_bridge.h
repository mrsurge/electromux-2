// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_IPC_BRIDGE_H_
#define ELECTRON_SHELL_ANDROID_IPC_BRIDGE_H_
namespace electromux {
// Install before AW browser startup; the original client and feature state remain owned by AW.
void RegisterHostFrameIpcBinder();
}  // namespace electromux
#endif
