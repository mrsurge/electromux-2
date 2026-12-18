// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/browser.h"
#include "base/no_destructor.h"
#include "base/process/process.h"
#include "base/functional/bind.h"
#include "base/task/single_thread_task_runner.h"
#include "shell/android/window_surface_jni.h"
#include "shell/browser/window_list.h"
#include "shell/browser/ui/message_box.h"
#include "shell/common/gin_helper/promise.h"
#include "shell/browser/browser_observer.h"
namespace electron {
namespace {
std::string& AppName() { static base::NoDestructor<std::string> value("Electron"); return *value; }
std::string& AppVersion() { static base::NoDestructor<std::string> value(ELECTROMUX_ELECTRON_VERSION); return *value; }
}
// AW owns the process loop; logical Electron windows use the original WindowList.
Browser::Browser() { WindowList::AddObserver(this); }
Browser::~Browser() { WindowList::RemoveObserver(this); }
Browser* Browser::Get() { static base::NoDestructor<Browser> browser; return browser.get(); }
std::string Browser::GetName() const { return AppName(); }
void Browser::SetName(const std::string& name) { AppName() = name; }
std::string Browser::GetVersion() const { return AppVersion(); }
void Browser::SetVersion(const std::string& version) { AppVersion() = version; }
void Browser::SetAboutPanelOptions(base::DictValue options) {
  about_panel_options_ = std::move(options);
}
void Browser::ShowAboutPanel() {
  MessageBoxSettings settings;
  settings.type = MessageBoxType::kInformation;
  settings.buttons = {"OK"};
  settings.default_id = 0;
  settings.cancel_id = 0;
  const auto* name = about_panel_options_.FindString("applicationName");
  settings.message = name ? *name : GetName();
  settings.title = "About " + settings.message;
  const auto* version = about_panel_options_.FindString("applicationVersion");
  settings.detail = version ? *version : GetVersion();
  for (const char* key : {"copyright", "website"}) {
    if (const auto* value = about_panel_options_.FindString(key)) {
      if (!settings.detail.empty()) settings.detail += "\n";
      settings.detail += *value;
    }
  }
  if (const auto* authors = about_panel_options_.FindList("authors")) {
    for (const auto& author : *authors) {
      if (!author.is_string()) continue;
      if (!settings.detail.empty()) settings.detail += "\n";
      settings.detail += author.GetString();
    }
  }
  ShowMessageBox(settings, base::BindOnce([](int, bool) {}));
}
void Browser::ExitWithCode(int code) {
  electromux::FinishAllOngoingWork();
  base::Process::TerminateCurrentProcessImmediately(code);
}
void Browser::Shutdown() {
  if (is_shutdown_) return;
  is_shutdown_ = true;
  is_quitting_ = true;
  observers_.Notify(&BrowserObserver::OnQuit);
  // Finish the Android presentation only after all cancellable Electron events.
  // Return through the current AW destruction callback before ending the process.
  electromux::FinishAllOngoingWork();
  electromux::FinishHostActivity();
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce([] { base::Process::TerminateCurrentProcessImmediately(0); }));
}
}  // namespace electron
