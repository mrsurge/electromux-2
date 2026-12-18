// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_BROWSER_BOOTSTRAP_H_
#define ELECTRON_SHELL_ANDROID_BROWSER_BOOTSTRAP_H_
#include <optional>
#include <string>
#include "shell/browser/app_package.h"
#include "base/types/expected.h"
#include "shell/common/node_includes.h"
namespace electromux {
base::expected<std::optional<electron::AppPackage>, std::string> PrepareBrowserApp(const std::string& directory);
void RegisterBrowserBindings();
v8::MaybeLocal<v8::Value> LoadBrowserApp(node::Environment* env,
                                      const electron::AppPackage& package);
}
#endif
