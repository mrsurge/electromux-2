// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/common/node_bindings.h"
#include "shell/common/node_includes.h"

#define ANDROID_RENDERER_BINDINGS(V) \
  V(electron_renderer_context_bridge) \
  V(electron_renderer_ipc) \
  V(electron_common_native_image) \
  V(electron_common_asar) \
  V(electron_common_command_line) \
  V(electron_common_environment) \
  V(electron_common_events) \
  V(electron_common_features) \
  V(electron_common_v8_util) \
  V(electron_renderer_web_frame) \
  V(electron_renderer_web_utils)
#define V(name) void _register_##name(); node::node_module* get_linked_module_##name();
ANDROID_RENDERER_BINDINGS(V)
#undef V
namespace electron {
void NodeBindings::RegisterBuiltinBindings() {
#define V(name) _register_##name();
  ANDROID_RENDERER_BINDINGS(V)
#undef V
}
node::node_module* NodeBindings::GetLinkedBinding(std::string_view name) {
#define V(modname) if (name == #modname) return get_linked_module_##modname();
  ANDROID_RENDERER_BINDINGS(V)
#undef V
  return nullptr;
}
}  // namespace electron
