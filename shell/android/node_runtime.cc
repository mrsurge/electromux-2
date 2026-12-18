// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include <string>

#include "base/android/jni_android.h"
#include "base/android/jni_string.h"

#if defined(ELECTROMUX_ENABLE_NODE)
#include <memory>
#include <vector>

#include "base/command_line.h"
#include "base/functional/bind.h"
#include "base/logging.h"
#include "base/no_destructor.h"
#include "base/task/single_thread_task_runner.h"
#include "base/threading/thread.h"
#include "gin/array_buffer.h"
#include "gin/public/cppgc.h"
#include "gin/public/isolate_holder.h"
#include "gin/public/v8_platform.h"
#include "gin/v8_platform_page_allocator.h"
#include "gin/v8_initializer.h"
#include "node.h"
#include "shell/android/node_runtime_probe.h"
#if defined(ELECTROMUX_ENABLE_UI_NODE)
#include "shell/android/node_ui_runtime.h"
#if defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
#include "shell/android/window_surface_jni.h"
#endif
#endif
#endif

// Must follow headers specializing JNI type conversion.
#include "electron/shell/android/draw_fn_jni/NodeRuntime_jni.h"

namespace electromux {
namespace {

#if defined(ELECTROMUX_ENABLE_NODE)
// Process lifetime: do not dispose Chromium's global V8 platform on Activity exit.
struct RuntimeState {
  bool attempted = false;
  bool started = false;
  std::unique_ptr<node::MultiIsolatePlatform> platform;
  std::unique_ptr<base::Thread> thread;
};

RuntimeState& Runtime() {
  static base::NoDestructor<RuntimeState> state;
  return *state;
}

#if !defined(ELECTROMUX_ENABLE_UI_NODE)
void RunNode(const std::vector<std::string>& args,
             const std::vector<std::string>& exec_args) {
  std::vector<std::string> errors;
  auto setup = node::CommonEnvironmentSetup::Create(
      Runtime().platform.get(), &errors, args, exec_args);
  if (!setup) {
    for (const auto& error : errors)
      LOG(ERROR) << "Node environment: " << error;
    return;
  }
  v8::Isolate* isolate = setup->isolate();
  v8::Locker locker(isolate);
  v8::Isolate::Scope isolate_scope(isolate);
  v8::HandleScope handles(isolate);
  v8::Context::Scope context_scope(setup->context());
  auto loaded = node::LoadEnvironment(setup->env(), kNodeRuntimeProbe);
  if (loaded.IsEmpty()) {
    LOG(ERROR) << "Node startup script failed";
    return;
  }
  int status = node::SpinEventLoop(setup->env()).FromMaybe(1);
  LOG(INFO) << "Node event loop exited: " << status;
}
#endif  // !ELECTROMUX_ENABLE_UI_NODE
#endif

}  // namespace

#if defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
bool OpenHostNativePicker(int token) {
  return Java_NodeRuntime_openNativePicker(base::android::AttachCurrentThread(), token);
}
void CancelHostNativePicker(int token) {
  Java_NodeRuntime_cancelNativePicker(base::android::AttachCurrentThread(), token);
}
void NotifyHostPresentationResult(const std::string& json) {
  Java_NodeRuntime_presentationResult(base::android::AttachCurrentThread(), json);
}
#endif
static void JNI_NodeRuntime_NativePickerResult(JNIEnv*, int token, const std::string& json) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  NotifyHostNativePickerResult(token, json);
#endif
}
static bool JNI_NodeRuntime_RequestPresentationDemo(JNIEnv*, const std::string& name) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  return RequestHostPresentationDemo(name);
#else
  return false;
#endif
}
static bool JNI_NodeRuntime_Start(JNIEnv* env, const std::string& directory, bool has_demo) {
#if defined(ELECTROMUX_ENABLE_NODE)
  if (base::CommandLine::ForCurrentProcess()->HasSwitch("type"))
    return false;
  auto& state = Runtime();
  if (state.attempted)
    return state.started;
  state.attempted = true;
  // Refuse to replace a platform already initialized by another browser user.
  if (gin::IsolateHolder::Initialized()) {
    LOG(ERROR) << "Node startup refused: browser V8 is already initialized";
    return false;
  }
#if defined(ELECTROMUX_ENABLE_UI_NODE)
  state.started = StartUiNode(directory, kNodeRuntimeProbe, has_demo);
  return state.started;
#else
  v8::V8::SetFatalErrorHandler([](const char* file, int line, const char* message) {
    LOG(FATAL) << "V8 fatal at " << (file ? file : "unknown") << ":" << line
               << ": " << message;
  });
  auto result = node::InitializeOncePerProcess(
      {"electromux", directory},
      {node::ProcessInitializationFlags::kLegacyInitializeNodeWithArgsBehavior,
       node::ProcessInitializationFlags::kNoICU,
       node::ProcessInitializationFlags::kDisableNodeOptionsEnv,
       node::ProcessInitializationFlags::kDisableCLIOptions});
  for (const auto& error : result->errors())
    LOG(ERROR) << "Node process setup: " << error;
  if (result->early_return())
    return false;
  state.platform = node::MultiIsolatePlatform::Create(
      2, nullptr, gin::V8Platform::Get()->GetPageAllocator());
  v8::V8::InitializePlatform(state.platform.get());
  gin::InitializeCppgcFromV8Platform();
#if defined(V8_USE_EXTERNAL_STARTUP_DATA)
  gin::V8Initializer::LoadV8Snapshot(gin::V8SnapshotFileType::kDefault);
#endif
  gin::IsolateHolder::Initialize(
      gin::IsolateHolder::kNonStrictMode,
      gin::ArrayBufferAllocator::SharedInstance(), nullptr, "", false,
      nullptr, nullptr, false);
  state.thread = std::make_unique<base::Thread>("ElectromuxNode");
  if (!state.thread->Start())
    return false;
  state.started = state.thread->task_runner()->PostTask(
      FROM_HERE, base::BindOnce(&RunNode, result->args(),
                               result->exec_args()));
  LOG(INFO) << "Browser Node worker scheduled: " << state.started;
  return state.started;
#endif  // ELECTROMUX_ENABLE_UI_NODE
#else
  return false;
#endif
}

}  // namespace electromux

DEFINE_JNI(NodeRuntime)
