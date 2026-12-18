// Copyright (c) 2013 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/browser.h"
#include "base/files/file_util.h"
#include "base/path_service.h"
#include "base/strings/string_util.h"
#if !BUILDFLAG(IS_ANDROID)
#include "chrome/common/chrome_paths.h"  // nogncheck: desktop profile paths
#endif
#include "shell/browser/browser_observer.h"
#include "shell/browser/window_list.h"
#if BUILDFLAG(IS_ANDROID)
#include "shell/browser/api/electron_api_app.h"
#include "shell/common/gin_helper/node_entry_scope.h"
#endif
#include "shell/common/gin_helper/promise.h"
#include "shell/common/thread_restrictions.h"
namespace electron {
void Browser::AddObserver(BrowserObserver* obs) {
  observers_.AddObserver(obs);
}

void Browser::RemoveObserver(BrowserObserver* obs) {
  observers_.RemoveObserver(obs);
}

void Browser::WillFinishLaunching() {
  observers_.Notify(&BrowserObserver::OnWillFinishLaunching);
}

void Browser::DidFinishLaunching(base::DictValue launch_info) {
#if !BUILDFLAG(IS_ANDROID)
  // Make sure the userData directory is created.
  ScopedAllowBlockingForElectron allow_blocking;
  base::FilePath user_data;
  if (base::PathService::Get(chrome::DIR_USER_DATA, &user_data)) {
    base::CreateDirectoryAndGetError(user_data, nullptr);
#if BUILDFLAG(IS_WIN)
    base::SetExtraNoExecuteAllowedPath(chrome::DIR_USER_DATA);
#endif
  }

#endif  // Android AW creates its profile before starting Node.
  is_ready_ = true;
  if (ready_promise_)
    ready_promise_->Resolve();

  for (BrowserObserver& observer : observers_)
    observer.OnFinishLaunching(launch_info.Clone());
}

v8::Local<v8::Value> Browser::WhenReady(v8::Isolate* isolate) {
  if (!ready_promise_) {
    ready_promise_ = std::make_unique<gin_helper::Promise<void>>(isolate);
    if (is_ready()) {
      ready_promise_->Resolve();
    }
  }
  return ready_promise_->GetHandle();
}
bool Browser::IsValidProtocolScheme(const std::string& scheme) {
  // RFC 3986 Section 3.1:
  // scheme = ALPHA *( ALPHA / DIGIT / "+" / "-" / "." )
  if (scheme.empty()) {
    LOG(ERROR) << "Protocol scheme must not be empty";
    return false;
  }
  if (!base::IsAsciiAlpha(scheme[0])) {
    LOG(ERROR) << "Protocol scheme must start with an ASCII letter";
    return false;
  }
  for (size_t i = 1; i < scheme.size(); ++i) {
    const char c = scheme[i];
    if (!base::IsAsciiAlpha(c) && !base::IsAsciiDigit(c) && c != '+' &&
        c != '-' && c != '.') {
      LOG(ERROR) << "Protocol scheme contains invalid character: '" << c << "'";
      return false;
    }
  }
  return true;
}
void Browser::Quit() {
  if (is_quitting_)
    return;

  is_quitting_ = HandleBeforeQuit();
  if (!is_quitting_)
    return;

  if (electron::WindowList::IsEmpty())
    NotifyAndShutdown();
  else
    electron::WindowList::CloseAllWindows();
}

void Browser::NotifyAndShutdown() {
  if (is_shutdown_)
    return;

  bool prevent_default = false;
  observers_.Notify(&BrowserObserver::OnWillQuit, &prevent_default);
  if (prevent_default) {
    is_quitting_ = false;
    return;
  }

  Shutdown();
}

bool Browser::HandleBeforeQuit() {
  bool prevent_default = false;
  observers_.Notify(&BrowserObserver::OnBeforeQuit, &prevent_default);
  return !prevent_default;
}

void Browser::OnWindowCloseCancelled(NativeWindow* window) {
  if (is_quitting_)
    // Once a beforeunload handler has prevented the closing, we think the quit
    // is cancelled too.
    is_quitting_ = false;
}

void Browser::OnWindowAllClosed() {
#if BUILDFLAG(IS_ANDROID)
  // AW destroys contents outside a Node callback. Enter the real application
  // context before notifying App observers or draining their microtasks.
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  auto wrapper = api::App::Get()->GetWrapper(isolate).ToLocalChecked();
  auto context = wrapper->GetCreationContextChecked();
  v8::Context::Scope context_scope(context);
  gin_helper::NodeEntryScope callbacks(context, wrapper);
#endif
  if (is_exiting_) {
    Shutdown();
  } else if (is_quitting_) {
    NotifyAndShutdown();
  } else {
    observers_.Notify(&BrowserObserver::OnWindowAllClosed);
  }
}
}  // namespace electron
