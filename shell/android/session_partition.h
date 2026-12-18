// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_SESSION_PARTITION_H_
#define ELECTRON_SHELL_ANDROID_SESSION_PARTITION_H_

#include "android_webview/browser/aw_browser_context.h"
#include "android_webview/browser/aw_browser_context_store.h"

namespace electromux {
inline int kPersistentSessionKey;

inline android_webview::AwBrowserContext* ResolvePartition(
    const std::string& partition) {
  if (partition.empty() || partition == "persist:")
    return android_webview::AwBrowserContext::GetDefault();
  if (!partition.starts_with("persist:"))
    return nullptr;
  auto* context = android_webview::AwBrowserContextStore::GetInstance()->Get(
      "electromux:" + partition, true);
  if (context && !context->GetUserData(&kPersistentSessionKey))
    context->SetUserData(&kPersistentSessionKey,
                         std::make_unique<base::SupportsUserData::Data>());
  return context;
}

inline bool IsSessionContext(content::BrowserContext* context) {
  return context && (context == android_webview::AwBrowserContext::GetDefault() ||
                     context->GetUserData(&kPersistentSessionKey));
}
}  // namespace electromux
#endif  // ELECTRON_SHELL_ANDROID_SESSION_PARTITION_H_
