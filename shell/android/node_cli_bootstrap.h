// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_NODE_CLI_BOOTSTRAP_H_
#define ELECTRON_SHELL_ANDROID_NODE_CLI_BOOTSTRAP_H_

#include "v8/include/v8-forward.h"

namespace base {
class FilePath;
}
namespace node {
class Environment;
}

namespace electromux {
void RegisterNodeCliBindings();
void ConfigureBrowserResources(const base::FilePath& path);
void PreloadNodeCli(node::Environment* env,
                    v8::Local<v8::Value> process,
                    v8::Local<v8::Value> require);
}  // namespace electromux
#endif  // ELECTRON_SHELL_ANDROID_NODE_CLI_BOOTSTRAP_H_
