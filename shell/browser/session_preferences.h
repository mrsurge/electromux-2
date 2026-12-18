// Copyright (c) 2017 GitHub, Inc.
// Use of this source code is governed by the MIT license that can be
// found in the LICENSE file.

#ifndef ELECTRON_SHELL_BROWSER_SESSION_PREFERENCES_H_
#define ELECTRON_SHELL_BROWSER_SESSION_PREFERENCES_H_

#include <string>
#include <vector>

#include "base/supports_user_data.h"
#include "base/types/expected.h"
#include "shell/browser/preload_script.h"

class GURL;

namespace content {
class BrowserContext;
}

namespace electron {

class SessionPreferences : public base::SupportsUserData::Data {
 public:
  static SessionPreferences* FromBrowserContext(
      content::BrowserContext* context);

  static void CreateForBrowserContext(content::BrowserContext* context);

  ~SessionPreferences() override;

  std::vector<PreloadScript>& preload_scripts() { return preload_scripts_; }

  // Shared native registry used by Session and platform embedders. Validation
  // is independent of the JavaScript wrapper and never executes a script.
  base::expected<std::string, std::string> RegisterPreloadScript(
      PreloadScript script);
  base::expected<void, std::string> UnregisterPreloadScript(
      const std::string& script_id);

  // Whether any service worker preload's URL filters match |scope|.
  bool HasServiceWorkerPreloadScript(const GURL& scope);

 private:
  SessionPreferences();

  // The user data key.
  static int kLocatorKey;

  std::vector<PreloadScript> preload_scripts_;
};

}  // namespace electron

#endif  // ELECTRON_SHELL_BROWSER_SESSION_PREFERENCES_H_
