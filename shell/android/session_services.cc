// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/session_services.h"

#include "base/functional/bind.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/browser_thread.h"
#include "shell/browser/session_preferences.h"
#include "shell/android/permission_manager.h"

namespace electromux {
namespace {
int kSessionServicesKey;
}

AndroidSessionServices* AndroidSessionServices::GetOrCreate(
    content::BrowserContext* context) {
  DCHECK_CURRENTLY_ON(content::BrowserThread::UI);
  if (!context->GetUserData(&kSessionServicesKey)) {
    context->SetUserData(
        &kSessionServicesKey,
        std::unique_ptr<AndroidSessionServices>(new AndroidSessionServices(context)));
  }
  return static_cast<AndroidSessionServices*>(
      context->GetUserData(&kSessionServicesKey));
}

void AndroidSessionServices::Shutdown(content::BrowserContext* context) {
  DCHECK_CURRENTLY_ON(content::BrowserThread::UI);
  context->RemoveUserData(&kSessionServicesKey);
}

AndroidSessionServices::AndroidSessionServices(content::BrowserContext* context)
    : cookie_change_notifier_(context),
      cookie_subscription_(cookie_change_notifier_.RegisterCookieChangeCallback(
          base::BindRepeating(&AndroidSessionServices::OnCookieChange,
                             base::Unretained(this)))) {
  electron::SessionPreferences::CreateForBrowserContext(context);
}

electron::SessionPreferences& AndroidSessionServices::preload_preferences() {
  DCHECK_CURRENTLY_ON(content::BrowserThread::UI);
  auto* preferences = electron::SessionPreferences::FromBrowserContext(
      cookie_change_notifier_.browser_context());
  CHECK(preferences);
  return *preferences;
}

AndroidSessionServices::~AndroidSessionServices() = default;
void AndroidSessionServices::InstallProtocols(ProtocolRegistryOwner registry) {
  CHECK(!protocol_registry_ && registry && registry.get_deleter());
  protocol_registry_ = std::move(registry);
}
electron::ProtocolRegistry& AndroidSessionServices::protocols() {
  CHECK(protocol_registry_);
  return *protocol_registry_;
}

AndroidPermissionManager& AndroidSessionServices::permissions() {
  auto* context = cookie_change_notifier_.browser_context();
  auto* delegate = context->GetPermissionControllerDelegate();
  auto* manager = AndroidPermissionManager::FromBrowserContext(context);
  CHECK(manager && delegate == manager);
  return *manager;
}

void AndroidSessionServices::OnCookieChange(const net::CookieChangeInfo& change) {
  DCHECK_CURRENTLY_ON(content::BrowserThread::UI);
  // Diagnostic count only: do not log cookie names, values or browsing data.
  ++cookie_change_events_;
}
}  // namespace electromux
