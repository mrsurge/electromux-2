// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_DIALOG_BRIDGE_H_
#define ELECTRON_SHELL_ANDROID_DIALOG_BRIDGE_H_
#include <string>
namespace electromux {
void CompleteAndroidDialog(int token, const std::string& json);
}
#endif
