// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_WINDOW_SURFACE_BRIDGE_H_
#define ELECTRON_SHELL_ANDROID_WINDOW_SURFACE_BRIDGE_H_
#include "base/functional/callback_forward.h"
namespace gin_helper { class ErrorThrower; class Dictionary; }
namespace electromux {
int CreateElectronWindowSurface(gin_helper::ErrorThrower thrower,
                                const gin_helper::Dictionary& options);
void OnWindowActivityState(bool ready);
void RunWhenWindowActivityReady(base::OnceClosure callback);
void RegisterWindowSurfaceProbe();
void RegisterWindowLifecycleProbe();
}
#endif
