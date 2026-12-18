// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_SESSION_SERVICES_H_
#define ELECTRON_SHELL_ANDROID_SESSION_SERVICES_H_

#include <memory>
#include "base/callback_list.h"
#include "base/supports_user_data.h"
#include "shell/browser/cookie_change_notifier.h"

namespace content {
class BrowserContext;
}
namespace electron {
class SessionPreferences;
class ProtocolRegistry;
}

namespace electromux {
class AndroidPermissionManager;
// Real Electron services attached to the existing native context. This is not
// the JS Session binding; that binding must be adapted before it can use AW.
class AndroidSessionServices final : public base::SupportsUserData::Data {
 public:
  static AndroidSessionServices* GetOrCreate(content::BrowserContext* context);
  static void Shutdown(content::BrowserContext* context);
  ~AndroidSessionServices() override;
  int cookie_change_events() const { return cookie_change_events_; }
  electron::CookieChangeNotifier& cookie_notifier() {
    return cookie_change_notifier_;
  }
  electron::SessionPreferences& preload_preferences();
  AndroidPermissionManager& permissions();
  using ProtocolRegistryOwner = std::unique_ptr<electron::ProtocolRegistry,
      void (*)(electron::ProtocolRegistry*)>;
  bool has_protocols() const { return protocol_registry_ != nullptr; }
  void InstallProtocols(ProtocolRegistryOwner registry);
  electron::ProtocolRegistry& protocols();

 private:
  explicit AndroidSessionServices(content::BrowserContext* context);
  void OnCookieChange(const net::CookieChangeInfo& change);

  // An explicit deleter keeps the context-only (no Node) host linkable.
  ProtocolRegistryOwner protocol_registry_{nullptr, nullptr};
  electron::CookieChangeNotifier cookie_change_notifier_;
  // Destroy the subscription before the notifier, on the browser UI thread.
  base::CallbackListSubscription cookie_subscription_;
  int cookie_change_events_ = 0;
};
}  // namespace electromux
#endif  // ELECTRON_SHELL_ANDROID_SESSION_SERVICES_H_
