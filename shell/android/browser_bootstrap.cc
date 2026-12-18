// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/browser_bootstrap.h"
#include "base/files/file_util.h"
#include "shell/android/node_cli_bootstrap.h"
#include "shell/android/native_style_runtime.h"
#include "shell/browser/browser.h"
#include "shell/common/gin_converters/file_path_converter.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/event.h"
#include "shell/common/js2c_bundle_ids.h"
#include "shell/common/thread_restrictions.h"
void _register_electron_browser_ipc_dispatch();
void _register_electron_browser_app();
void _register_electron_browser_menu();
void _register_electron_browser_notification();
void _register_electron_browser_dialog();
void _register_electron_browser_screen();
void _register_electron_browser_native_theme();
void _register_electron_browser_base_window();
void _register_electron_browser_web_contents_view();
void _register_electron_browser_window();
void _register_electron_browser_web_contents();
void _register_electron_browser_web_frame_main();
void _register_electron_browser_session();
void _register_electron_browser_protocol();
void _register_electron_common_net();
void _register_electron_common_shell();
void _register_electron_common_native_image();
namespace electromux {
base::expected<std::optional<electron::AppPackage>, std::string> PrepareBrowserApp(const std::string& directory) {
  const auto resources = base::FilePath(directory).Append("resources");
  ConfigureBrowserResources(resources);
  electron::ScopedAllowBlockingForElectron allow_blocking;
  if (!base::PathExists(resources.Append("app/package.json")) &&
      !base::PathExists(resources.Append("app.asar")) &&
      !base::PathExists(resources.Append("default_app.asar")))
    return std::nullopt;
  auto package = electron::LoadAppPackage();
  if (!package)
    return base::unexpected("No valid Electron package.json in the configured resources directory");
  LoadNativeStyles(package->path);
  return package;
}
void RegisterBrowserBindings() {
  RegisterNodeCliBindings();
  _register_electron_browser_ipc_dispatch();
  _register_electron_browser_app();
  _register_electron_browser_menu();
  _register_electron_browser_notification();
  _register_electron_browser_dialog();
  _register_electron_browser_screen();
  _register_electron_browser_native_theme();
  _register_electron_browser_base_window();
  _register_electron_browser_web_contents_view();
  _register_electron_browser_window();
  _register_electron_browser_web_contents();
  _register_electron_browser_web_frame_main();
  _register_electron_browser_session();
  _register_electron_browser_protocol();
  _register_electron_common_net();
  _register_electron_common_shell();
  _register_electron_common_native_image();
}
v8::MaybeLocal<v8::Value> LoadBrowserApp(node::Environment* env,
                                      const electron::AppPackage& package) {
  auto* isolate = env->isolate();
  auto context = env->context();
  // Match NodeBindings::CreateEnvironment before browser events are emitted.
  gin_helper::internal::Event::GetConstructor(
      isolate, context, &gin_helper::internal::Event::kWrapperInfo);
  return node::LoadEnvironment(env, [&](const node::StartExecutionCallbackInfo& info) {
    gin_helper::Dictionary process(isolate, info.process_object);
    process.SetReadOnly("type", "browser");
    // Apply the same hidden package record consumed by Electron's browser_init.
    gin_helper::Dictionary manifest = gin_helper::Dictionary::CreateEmpty(isolate);
    manifest.Set("path", package.path);
    manifest.Set("main", package.main);
    manifest.Set("esm", package.esm);
    manifest.Set("v8Flags", package.v8_flags);
    const auto key = v8::Private::ForApi(isolate, gin::StringToV8(isolate, "appPackage"));
    std::ignore = context->Global()->SetPrivate(context, key, manifest.GetHandle());
    auto parameters = electron::js2c::MakeBundleParams(isolate, electron::js2c::kInitBundleParams);
    node::builtins::BuiltinLoader loader;
    v8::Local<v8::Function> bundle;
    if (!loader.LookupAndCompileFunction(context, electron::js2c::kBrowserInitId,
          &parameters, node::Realm::GetCurrent(context)).ToLocal(&bundle))
      return v8::MaybeLocal<v8::Value>();
    v8::Local<v8::Value> arguments[] = {info.process_object, env->principal_realm()->builtin_module_require()};
    return bundle->Call(context, v8::Null(isolate), std::size(arguments), arguments);
  }, &PreloadNodeCli);
}
}
