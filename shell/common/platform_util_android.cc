// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/common/platform_util.h"

#include "base/functional/callback.h"
#include "shell/common/gin_helper/error_thrower.h"
#include "url/gurl.h"
#include "v8/include/v8-isolate.h"
#include "shell/android/window_surface_jni.h"

namespace platform_util {
void ShowItemInFolder(const base::FilePath&) {
  gin_helper::ErrorThrower(v8::Isolate::GetCurrent()).ThrowError(
      "shell.showItemInFolder is not supported on Android");
}
void OpenPath(const base::FilePath&, OpenCallback callback) {
  std::move(callback).Run("shell.openPath is not supported on Android");
}
void OpenExternal(const GURL& url, const OpenExternalOptions&, OpenCallback callback) {
  if (!url.is_valid()) {
    std::move(callback).Run("Invalid external URL");
    return;
  }
  std::move(callback).Run(electromux::OpenHostExternal(url.spec()));
}
void TrashItem(const base::FilePath&,
               base::OnceCallback<void(bool, const std::string&)> callback) {
  std::move(callback).Run(false, "shell.trashItem is not supported on Android");
}
void Beep() {
  electromux::HostBeep();
}
}  // namespace platform_util
