// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/node_ui_runtime.h"

#include <sys/epoll.h>
#include <unistd.h>

#include <memory>
#include <vector>

#include "base/check.h"
#include "base/auto_reset.h"
#include "base/files/scoped_file.h"
#include "base/functional/bind.h"
#include "base/logging.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/task/single_thread_task_runner.h"
#include "base/time/time.h"
#include "content/public/browser/browser_thread.h"
#include "gin/v8_initializer.h"
#include "shell/browser/javascript_environment.h"
#include "shell/common/node_includes.h"
#if defined(ELECTROMUX_ENABLE_COOKIE_PROBE)
#include "shell/android/cookie_runtime_probe.h"
#include "shell/android/browser_bootstrap.h"
#include "shell/android/web_contents_bridge.h"
#include "shell/android/window_surface_bridge.h"
#include "shell/browser/browser.h"
#include "shell/common/api/electron_bindings.h"
#include "shell/common/gin_helper/dictionary.h"
#endif

namespace electromux {
namespace {
int g_modal_pause_depth = 0;
base::OnceClosure& DeferredUvWakeup() {
  static base::NoDestructor<base::OnceClosure> wakeup;
  return *wakeup;
}

// Same handshake as NodeBindingsLinux: the helper polls, while only the UI
// thread runs libuv/Node callbacks. No periodic UI timer or second V8 platform.
class UiNodeRuntime {
 public:
  UiNodeRuntime() = default;
  // Android owns process termination; Activity replacement never disposes Node.
  // An orderly environment shutdown is a separate integration gate.
  ~UiNodeRuntime() = delete;

  bool Start(const std::string& directory, const char* source, bool has_demo) {
    CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
    CHECK_EQ(getpid(), gettid());
#if defined(ELECTROMUX_ENABLE_COOKIE_PROBE)
    RegisterCookieRuntimeProbe();
    RegisterBrowserBindings();
    RegisterWebContentsProbe();
    RegisterWindowSurfaceProbe();
    RegisterWindowLifecycleProbe();
    auto package = PrepareBrowserApp(directory);
    if (!package.has_value()) {
      LOG(ERROR) << package.error();
      return false;
    }
    browser_app_ = std::move(package.value());
#endif
    std::vector<std::string> arguments = {"electromux", directory, "browser-ui"};
#if defined(ELECTROMUX_ENABLE_COOKIE_PROBE)
    if (browser_app_)
      arguments = {"electromux", browser_app_->path.value()};
    else
      arguments.emplace_back("cookies");
#endif
    auto result = node::InitializeOncePerProcess(
        arguments,
        {node::ProcessInitializationFlags::kNoInitializeV8,
         node::ProcessInitializationFlags::kNoInitializeNodeV8Platform,
         node::ProcessInitializationFlags::kNoInitializeCppgc,
         node::ProcessInitializationFlags::kNoICU,
         node::ProcessInitializationFlags::kDisableNodeOptionsEnv,
         node::ProcessInitializationFlags::kDisableCLIOptions});
    for (const auto& error : result->errors())
      LOG(ERROR) << "UI Node setup: " << error;
    if (result->early_return())
      return false;

    CHECK_EQ(0, uv_loop_init(&loop_));
    CHECK_EQ(0, uv_loop_configure(&loop_, UV_LOOP_INTERRUPT_ON_IO_CHANGE));
    gin::V8Initializer::LoadV8Snapshot(gin::V8SnapshotFileType::kDefault);
    javascript_ = std::make_unique<electron::JavascriptEnvironment>(&loop_);
    auto* isolate = javascript_->isolate();
    v8::HandleScope handles(isolate);
    // Cross-compiled Android uses the real node_snapshot_stub, not an embedded
    // Node snapshot. Refuse a configuration whose context ownership differs.
    CHECK_EQ(nullptr, electron::JavascriptEnvironment::NodeSnapshot());
    node::IsolateSettings settings;
    settings.policy = v8::MicrotasksPolicy::kExplicit;
    node::SetIsolateUpForNode(isolate, settings);
    isolate_data_ = node::CreateIsolateData(isolate, &loop_, javascript_->platform());
    CHECK(isolate_data_);
    environment_ = node::CreateEnvironment(
        isolate_data_, isolate->GetCurrentContext(), result->args(),
        result->exec_args());
    CHECK(environment_);
#if defined(ELECTROMUX_ENABLE_COOKIE_PROBE)
    if (browser_app_) {
      electron_bindings_ = std::make_unique<electron::ElectronBindings>(&loop_);
      electron_bindings_->BindTo(isolate, environment_->process_object());
      gin_helper::Dictionary process(isolate, environment_->process_object());
      process.SetMethod("appCodeLoaded", base::BindRepeating(
          &UiNodeRuntime::AppCodeLoaded, base::Unretained(this)));
    }
    const bool loaded = browser_app_
        ? !LoadBrowserApp(environment_, *browser_app_).IsEmpty()
        : !node::LoadEnvironment(environment_, source).IsEmpty();
#else
    const bool loaded = !node::LoadEnvironment(environment_, source).IsEmpty();
#endif
    if (!loaded) {
      LOG(ERROR) << "UI Node startup script failed";
      return false;
    }
    #if defined(ELECTROMUX_ENABLE_COOKIE_PROBE)
    if (browser_app_ && has_demo) {
      auto context = environment_->context();
      v8::Context::Scope scope(context);
      v8::Local<v8::Script> script;
      v8::Local<v8::Value> value;
      const char* demo_source = "(function(requireBuiltin, filename) { requireBuiltin('module').createRequire(filename)(filename).install(); })";
      if (!v8::Script::Compile(context, gin::StringToV8(isolate, demo_source).As<v8::String>()).ToLocal(&script) ||
          !script->Run(context).ToLocal(&value)) return false;
      v8::Local<v8::Value> args[] = {environment_->principal_realm()->builtin_module_require(),
          gin::StringToV8(isolate, directory + "/host-demo/presentation_demo_main.cjs")};
      if (value.As<v8::Function>()->Call(context, v8::Null(isolate), 2, args).IsEmpty()) return false;
    }
#endif
    javascript_->CreateMicrotasksRunner();

    task_runner_ = base::SingleThreadTaskRunner::GetCurrentDefault();
    epoll_.reset(epoll_create1(EPOLL_CLOEXEC));
    PCHECK(epoll_.is_valid());
    epoll_event event = {};
    event.events = EPOLLIN;
    event.data.fd = uv_backend_fd(&loop_);
    PCHECK(epoll_ctl(epoll_.get(), EPOLL_CTL_ADD, event.data.fd, &event) == 0);
    CHECK_EQ(0, uv_async_init(&loop_, &keep_alive_, nullptr));
    CHECK_EQ(0, uv_sem_init(&semaphore_, 0));
    // Obtain WeakPtr on UI; the helper merely transports the callback.
    wake_ui_ = base::BindRepeating(&UiNodeRuntime::RunOnce,
                                  weak_factory_.GetWeakPtr());
    CHECK_EQ(0, uv_thread_create(&poll_thread_, Poll, this));
    RunOnce();
#if defined(ELECTROMUX_ENABLE_COOKIE_PROBE)
    if (!browser_app_)
#endif
    task_runner_->PostDelayedTask(
        FROM_HERE, base::BindOnce(&UiNodeRuntime::CheckUiWakeup,
                                 weak_factory_.GetWeakPtr()),
        base::Milliseconds(750));
    LOG(INFO) << "Electron JavascriptEnvironment/Node running on browser UI thread";
    return true;
  }

 private:
#if defined(ELECTROMUX_ENABLE_COOKIE_PROBE)
  void AppCodeLoaded() {
    if (app_code_loaded_)
      return;
    app_code_loaded_ = true;
    RunWhenWindowActivityReady(base::BindOnce(&UiNodeRuntime::NotifyBrowserReady,
                                 weak_factory_.GetWeakPtr()));
  }
  void NotifyBrowserReady() {
    auto* isolate = javascript_->isolate();
    v8::HandleScope handles(isolate);
    v8::Context::Scope context(environment_->context());
    node::CallbackScope callbacks(isolate, environment_->process_object(), {0, 0});
    EnableHostWebContents(environment_);
    electron::Browser::Get()->WillFinishLaunching();
    electron::Browser::Get()->DidFinishLaunching(base::DictValue());
  }
  std::optional<electron::AppPackage> browser_app_;
  std::unique_ptr<electron::ElectronBindings> electron_bindings_;
  bool app_code_loaded_ = false;
#endif
  void CheckUiWakeup() {
    CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
    CHECK_EQ(getpid(), gettid());
    auto* isolate = javascript_->isolate();
    v8::HandleScope handles(isolate);
    auto context = environment_->context();
    v8::Context::Scope context_scope(context);
    auto source = v8::String::NewFromUtf8Literal(
        isolate, "globalThis.__electromuxUiLoopProbe()");
    auto script = v8::Script::Compile(context, source).ToLocalChecked();
    CHECK(!script->Run(context).IsEmpty());
  }

  void RunOnce() {
    CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
    if (g_modal_pause_depth > 0) {
      CHECK(!DeferredUvWakeup());
      DeferredUvWakeup() = base::BindOnce(&UiNodeRuntime::RunOnce,
                                          weak_factory_.GetWeakPtr());
      // Do not release the poll helper until the deferred uv_run completes.
      return;
    }
    CHECK(!running_uv_);
    base::AutoReset<bool> running(&running_uv_, true);
    auto* isolate = javascript_->isolate();
    v8::HandleScope handles(isolate);
    v8::Context::Scope context(environment_->context());
    uv_loop_interrupt_suspend(&loop_);
    uv_run(&loop_, UV_RUN_NOWAIT);
    uv_loop_interrupt_resume(&loop_);
    uv_sem_post(&semaphore_);
  }

  static void Poll(void* pointer) {
    auto* self = static_cast<UiNodeRuntime*>(pointer);
    while (true) {
      uv_sem_wait(&self->semaphore_);
      int timeout = uv_backend_timeout(&self->loop_);
      epoll_event event;
      int status;
      do {
        status = epoll_wait(self->epoll_.get(), &event, 1, timeout);
      } while (status < 0 && errno == EINTR);
      PCHECK(status >= 0);
      if (!self->task_runner_->PostTask(FROM_HERE, self->wake_ui_))
        return;
    }
  }

  // Process lifetime, independent of Activity and renderer replacement.
  uv_loop_t loop_{};
  bool running_uv_ = false;
  std::unique_ptr<electron::JavascriptEnvironment> javascript_;
  raw_ptr<node::IsolateData> isolate_data_ = nullptr;
  raw_ptr<node::Environment> environment_ = nullptr;
  base::ScopedFD epoll_;
  uv_async_t keep_alive_{};
  uv_sem_t semaphore_{};
  uv_thread_t poll_thread_{};
  scoped_refptr<base::SingleThreadTaskRunner> task_runner_;
  base::RepeatingClosure wake_ui_;
  base::WeakPtrFactory<UiNodeRuntime> weak_factory_{this};
};

}  // namespace

ScopedPauseUiNode::ScopedPauseUiNode() {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  ++g_modal_pause_depth;
}
ScopedPauseUiNode::~ScopedPauseUiNode() {
  if (--g_modal_pause_depth == 0 && DeferredUvWakeup()) {
    base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, std::move(DeferredUvWakeup()));
  }
}

bool StartUiNode(const std::string& directory, const char* source, bool has_demo) {
  static base::NoDestructor<UiNodeRuntime> runtime;
  return runtime->Start(directory, source, has_demo);
}
}  // namespace electromux
