// Copyright (c) 2017 GitHub, Inc.
// Use of this source code is governed by the MIT license that can be
// found in the LICENSE file.

#include "shell/browser/session_preferences.h"

#include <algorithm>
#include <utility>

#include "base/check.h"
#include "base/logging.h"
#include "base/memory/ptr_util.h"
#include "content/public/browser/browser_context.h"
#include "third_party/abseil-cpp/absl/strings/str_format.h"

namespace electron {

// static
int SessionPreferences::kLocatorKey = 0;

// static
void SessionPreferences::CreateForBrowserContext(
    content::BrowserContext* context) {
  CHECK(context);
  // Session can attach after an embedder has already registered preloads.
  if (FromBrowserContext(context))
    return;
  context->SetUserData(&kLocatorKey,
                       base::WrapUnique(new SessionPreferences{}));
}

SessionPreferences::SessionPreferences() = default;
SessionPreferences::~SessionPreferences() = default;

base::expected<std::string, std::string>
SessionPreferences::RegisterPreloadScript(PreloadScript script) {
  auto it = std::find_if(preload_scripts_.begin(), preload_scripts_.end(),
                         [&script](const PreloadScript& existing) {
                           return existing.id == script.id;
                         });
  if (it != preload_scripts_.end()) {
    return base::unexpected(absl::StrFormat(
        "Cannot register preload script with existing ID '%s'", script.id));
  }
  if (!script.file_path.IsAbsolute()) {
    if (script.deprecated) {
      LOG(ERROR) << "preload script must have absolute path: " << script.file_path;
    } else {
      return base::unexpected(absl::StrFormat(
          "Preload script must have absolute path: %s", script.file_path.value()));
    }
  }
  if (std::string error; !script.ParseUrlPatterns(&error))
    return base::unexpected(std::move(error));
  preload_scripts_.push_back(std::move(script));
  // Worker startup reads this registry afresh; no cached copy to invalidate.
  return base::ok(preload_scripts_.back().id);
}

base::expected<void, std::string> SessionPreferences::UnregisterPreloadScript(
    const std::string& script_id) {
  auto it = std::find_if(preload_scripts_.begin(), preload_scripts_.end(),
                         [&script_id](const PreloadScript& script) {
                           return script.id == script_id;
                         });
  if (it == preload_scripts_.end()) {
    return base::unexpected(absl::StrFormat(
        "Cannot unregister preload script with non-existing ID '%s'", script_id));
  }
  preload_scripts_.erase(it);
  return base::ok();
}

// static
SessionPreferences* SessionPreferences::FromBrowserContext(
    content::BrowserContext* context) {
  return static_cast<SessionPreferences*>(context->GetUserData(&kLocatorKey));
}

bool SessionPreferences::HasServiceWorkerPreloadScript(const GURL& scope) {
  const auto& preloads = preload_scripts();
  auto it = std::find_if(
      preloads.begin(), preloads.end(), [&scope](const PreloadScript& script) {
        return script.script_type ==
                   PreloadScript::ScriptType::kServiceWorker &&
               script.MatchesURL(scope);
      });
  return it != preloads.end();
}

}  // namespace electron
