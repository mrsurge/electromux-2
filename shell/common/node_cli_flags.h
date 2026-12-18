// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_COMMON_NODE_CLI_FLAGS_H_
#define ELECTRON_SHELL_COMMON_NODE_CLI_FLAGS_H_

#include <string_view>

#include "base/containers/fixed_flat_set.h"

namespace electron {
// Shared by the desktop and Android Node-only entrypoints. These OpenSSL/FIPS
// switches are unsupported by Electron's Chromium BoringSSL configuration.
inline constexpr auto kDisallowedNodeCliFlags =
    base::MakeFixedFlatSet<std::string_view>({
        "--enable-fips",
        "--force-fips",
        "--openssl-config",
        "--use-bundled-ca",
        "--use-openssl-ca",
    });
}  // namespace electron
#endif  // ELECTRON_SHELL_COMMON_NODE_CLI_FLAGS_H_
