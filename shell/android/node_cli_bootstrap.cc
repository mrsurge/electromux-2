// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.

#include "shell/android/node_cli_bootstrap.h"

#include <tuple>

#include "base/check.h"
#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/no_destructor.h"
#include "electron/shell/android/node_cli_version.h"
#include "shell/common/gin_converters/file_path_converter.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/function_template.h"
#include "shell/common/js2c_bundle_ids.h"
#include "shell/common/node_bindings.h"
#include "shell/common/node_includes.h"

void _register_electron_common_asar();
void _register_electron_common_features();
void _register_electron_common_v8_util();

namespace {
base::FilePath& BrowserResources() {
  static base::NoDestructor<base::FilePath> path;
  return *path;
}
}
namespace electron {
// Native Android CLI processes have no Java asset context. Match Electron's
// resources-beside-executable convention for the installed version directory.
base::FilePath GetResourcesPath() {
  if (!BrowserResources().empty())
    return BrowserResources();
  base::FilePath executable;
  CHECK(base::ReadSymbolicLink(base::FilePath("/proc/self/exe"), &executable));
  return executable.DirName().Append("resources");
}
}  // namespace electron

namespace electromux {
void ConfigureBrowserResources(const base::FilePath& path) {
  CHECK(BrowserResources().empty());
  CHECK(path.IsAbsolute());
  BrowserResources() = path;
}
void RegisterNodeCliBindings() {
  _register_electron_common_asar();
  _register_electron_common_features();
  _register_electron_common_v8_util();
}

void PreloadNodeCli(node::Environment* env,
                    v8::Local<v8::Value> process,
                    v8::Local<v8::Value> require) {
  if (node::Realm::GetCurrent(env->isolate()->GetCurrentContext()) !=
      env->principal_realm()) {
    return;
  }
  if (!gin::PerIsolateData::From(env->isolate())) {
    env->AddCleanupHook(
        [](void* isolate) {
          gin_helper::CallbackHolderBase::DisposeAllInIsolateWithoutGin(
              static_cast<v8::Isolate*>(isolate));
        },
        env->isolate());
  }
  v8::Isolate* isolate = env->isolate();
  gin_helper::Dictionary dictionary(isolate, process.As<v8::Object>());
  dictionary.SetReadOnly("resourcesPath", electron::GetResourcesPath());
  gin_helper::Dictionary versions;
  if (dictionary.Get("versions", &versions)) {
    versions.SetReadOnly("electron", ELECTROMUX_ELECTRON_VERSION);
    versions.SetReadOnly("chrome", ELECTROMUX_CHROME_VERSION);
  }

  // Execute the unchanged Electron bundle from the existing JS2C resources.
  // No generated startup code cache is available for this Android profile yet.
  node::builtins::BuiltinLoader loader;
  auto parameters = electron::js2c::MakeBundleParams(
      isolate, electron::js2c::kInitBundleParams);
  v8::Local<v8::Function> bundle;
  if (!loader.LookupAndCompileFunction(env->context(),
                                       electron::js2c::kNodeInitId,
                                       &parameters,
                                       node::Realm::GetCurrent(env->context()))
           .ToLocal(&bundle)) {
    return;
  }
  v8::LocalVector<v8::Value> arguments(isolate, {process, require});
  std::ignore = bundle->Call(env->context(), v8::Null(isolate),
                             arguments.size(), arguments.data());
}
}  // namespace electromux
