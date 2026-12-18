// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_BROWSER_SESSION_PROFILE_PREFERENCES_H_
#define ELECTRON_SHELL_BROWSER_SESSION_PROFILE_PREFERENCES_H_
#include <string>
#include <vector>
#include "base/files/file_path.h"
class PrefRegistrySimple;
class PrefService;
namespace electron {
// Registers existing Electron profile keys. Embedders with a selective backing
// store persist the returned names in that same profile store.
std::vector<std::string> RegisterSessionProfilePrefs(
    PrefRegistrySimple* registry, const base::FilePath& default_download_path);
void SetSessionDownloadPath(PrefService& prefs, const base::FilePath& path);
}  // namespace electron
#endif
