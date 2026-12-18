// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/session_profile_preferences.h"
#include "base/check.h"
#include "chrome/common/pref_names.h"
#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"

namespace electron {
std::vector<std::string> RegisterSessionProfilePrefs(
    PrefRegistrySimple* registry, const base::FilePath& default_download_path) {
  CHECK(registry);
  std::vector<std::string> names = {prefs::kSelectFileLastDirectory,
                                   prefs::kDownloadDefaultDirectory,
                                   prefs::kDevToolsFileSystemPaths};
  for (const auto& name : names)
    CHECK(!registry->GetRegisteredPrefType(name).has_value());
  registry->RegisterFilePathPref(prefs::kSelectFileLastDirectory, base::FilePath());
  registry->RegisterFilePathPref(prefs::kDownloadDefaultDirectory,
                                 default_download_path);
  registry->RegisterDictionaryPref(prefs::kDevToolsFileSystemPaths);
  return names;
}

void SetSessionDownloadPath(PrefService& prefs, const base::FilePath& path) {
  prefs.SetFilePath(prefs::kDownloadDefaultDirectory, path);
}
}  // namespace electron
