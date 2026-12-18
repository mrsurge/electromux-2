// Copyright (c) 2026 Electromux contributors. MIT license.
#ifndef ELECTRON_SHELL_ANDROID_APP_SCHEME_H_
#define ELECTRON_SHELL_ANDROID_APP_SCHEME_H_
#include <string>
#include "base/command_line.h"
#include "base/no_destructor.h"
#include "base/strings/string_util.h"

namespace electromux {
inline constexpr char kShellSchemeSwitch[] = "electromux-desktop-scheme";

// Snapshot at ContentClient startup in each process. Never reinterpret changes
// made later through app.commandLine as registered Chromium schemes.
inline const std::string& DesktopScheme() {
  static const base::NoDestructor<std::string> scheme([] {
    auto name = base::CommandLine::ForCurrentProcess()->GetSwitchValueASCII(kShellSchemeSwitch);
    // Reserve a deployment namespace for this one fixed privilege profile.
    if (!name.ends_with("-desktop") || !base::IsAsciiLower(name.front()) ||
        name.starts_with("chrome-") || name.starts_with("android-") ||
        !base::ContainsOnlyChars(name, "abcdefghijklmnopqrstuvwxyz0123456789-"))
      return std::string();
    return name;
  }());
  return *scheme;
}
}
#endif
