// Copyright (c) 2013 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_app.h"
#include "shell/common/api/electron_api_command_line.h"
#include "shell/browser/api/electron_api_menu.h"
#include "shell/browser/javascript_environment.h"
#include "base/no_destructor.h"
#include "shell/common/gin_converters/file_path_converter.h"
#include "shell/common/gin_converters/value_converter.h"
#include "v8/include/cppgc/allocation.h"
#if BUILDFLAG(IS_LINUX)
#include "media/audio/audio_manager.h"
#endif
namespace electron::api {
v8::Local<v8::Value> App::GetCommandLine(v8::Isolate* isolate) {
  if (command_line_.IsEmptyThreadSafe()) {
    auto command_line = gin_helper::Dictionary::CreateEmpty(isolate);
    FillCommandLine(&command_line);
    command_line_.Reset(isolate, command_line.GetHandle());
  }
  return command_line_.Get(isolate);
}


App* App::Get() {
  static base::NoDestructor<cppgc::Persistent<App>> instance([] {
    v8::Isolate* const isolate = JavascriptEnvironment::GetIsolate();
    return cppgc::Persistent<App>(cppgc::MakeGarbageCollected<App>(
        isolate->GetCppHeap()->GetAllocationHandle()));
  }());
  return instance->Get();
}

base::FilePath App::GetAppPath() const {
  return app_path_;
}

v8::Local<v8::String> App::GetNameString(v8::Isolate* isolate) {
  return name_string_.Get(isolate, Browser::Get()->GetName());
}

v8::Local<v8::String> App::GetVersionString(v8::Isolate* isolate) {
  return version_string_.Get(isolate, Browser::Get()->GetVersion());
}

v8::Local<v8::Value> App::GetAppPathValue(v8::Isolate* isolate) {
  if (app_path_value_.IsEmpty())
    app_path_value_.Reset(isolate, gin::ConvertToV8(isolate, app_path_));
  return app_path_value_.Get(isolate);
}

void App::SetAppPath(const base::FilePath& app_path) {
  app_path_ = app_path;
  app_path_value_.Reset();
}

void App::OnBeforeQuit(bool* prevent_default) {
  if (Emit("before-quit")) {
    *prevent_default = true;
  }
}

void App::OnWillQuit(bool* prevent_default) {
  if (Emit("will-quit")) {
    *prevent_default = true;
  }
}

void App::OnWindowAllClosed() {
  Emit("window-all-closed");
}

void App::OnOpenFile(bool* prevent_default, const std::string& file_path) {
  if (Emit("open-file", file_path)) {
    *prevent_default = true;
  }
}

void App::OnOpenURL(const std::string& url) {
  Emit("open-url", url);
}

void App::OnActivate(bool has_visible_windows) {
  Emit("activate", has_visible_windows);
}

void App::OnWillFinishLaunching() {
  Menu::InstallDefaultApplicationMenu(JavascriptEnvironment::GetIsolate());
  Emit("will-finish-launching");
}

void App::OnFinishLaunching(base::DictValue launch_info) {
#if BUILDFLAG(IS_LINUX)
  // Set the application name for audio streams shown in external
  // applications. Only affects pulseaudio currently.
  media::AudioManager::SetGlobalAppName(Browser::Get()->GetName());
#endif
  Emit("ready", base::Value(std::move(launch_info)));
}
}  // namespace electron::api
