// Copyright (c) 2026 Electromux contributors.
// Adapted from Chromium nested dispatch: Copyright 2013, 2020 The Chromium Authors.
// Chromium portions use the BSD license in shell/android/assets/CHROMIUM_DISPATCH_LICENSE.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/nested_message_pump.h"

#include <memory>
#include <utility>
#include "base/android/jni_android.h"
#include "base/auto_reset.h"
#include "base/check.h"
#include "base/message_loop/message_pump_android.h"
#include "electron/shell/android/draw_fn_jni/NestedUiDispatcher_jni.h"

namespace electromux {
namespace {
class NestedUiPump;
NestedUiPump* g_pump = nullptr;

// Preserve Android's attached root loop. All delegate work is relayed through
// Java so a native API invoked by that work can nest without reentering ALooper
// polling. This is the production analogue of the deferral in Chromium's
// content/public/test/nested_message_pump_android.cc.
class NestedUiPump final : public base::MessagePumpAndroid {
 public:
  NestedUiPump() { CHECK(!g_pump); g_pump = this; set_is_type_ui(true); }
  ~NestedUiPump() override { g_pump = nullptr; }

  void Run(Delegate* delegate) override {
    CHECK(CanRunNestedUiLoop());
    auto* previous_delegate = SetDelegate(delegate);
    const bool previous_quit = SetQuit(false);
    base::AutoReset<int> depth(&depth_, depth_ + 1);
    ScheduleWork();
    while (!ShouldQuit()) {
      CHECK(Java_NestedUiDispatcher_dispatchOne(base::android::AttachCurrentThread()));
    }
    SetDelegate(previous_delegate);
    SetQuit(previous_quit);
  }

  void Quit() override {
    if (depth_ == 0) {
      base::MessagePumpAndroid::Quit();
      return;
    }
    SetQuit(true);
    Java_NestedUiDispatcher_wake(base::android::AttachCurrentThread());
  }

  // Keep inherited Attach and terminal Quit semantics for the Android root.
  void DoDelayedLooperWork() override { QueueWork(false, true); }
  void DoNonDelayedLooperWork(bool idle) override { QueueWork(true, idle); }

  void DispatchWork() {
    posted_ = false;
    const int work = std::exchange(work_, 0);
    const bool idle = std::exchange(idle_, true);
    if (ShouldQuit()) return;
    if (work == 2) base::MessagePumpAndroid::DoNonDelayedLooperWork(idle);
    else if (work == 1) base::MessagePumpAndroid::DoDelayedLooperWork();
  }

 private:
  void QueueWork(bool immediate, bool idle) {
    if (ShouldQuit()) return;
    work_ = immediate ? 2 : (work_ == 0 ? 1 : work_);
    idle_ &= idle;
    if (posted_) return;
    posted_ = true;
    Java_NestedUiDispatcher_scheduleWork(base::android::AttachCurrentThread());
  }
  int depth_ = 0;
  int work_ = 0;
  bool idle_ = true;
  bool posted_ = false;
};

std::unique_ptr<base::MessagePump> CreatePump() {
  return std::make_unique<NestedUiPump>();
}
}  // namespace

bool CanRunNestedUiLoop() {
  return g_pump && Java_NestedUiDispatcher_available(base::android::AttachCurrentThread());
}
static void JNI_NestedUiDispatcher_Install(JNIEnv*) {
  base::MessagePump::OverrideMessagePumpForUIFactory(&CreatePump);
}
static void JNI_NestedUiDispatcher_RunWork(JNIEnv*) {
  if (g_pump) g_pump->DispatchWork();
}
}  // namespace electromux
DEFINE_JNI(NestedUiDispatcher)
