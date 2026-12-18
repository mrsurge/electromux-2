// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/ipc_bridge.h"

#include "android_webview/browser/aw_content_browser_client.h"
#include "base/functional/bind.h"
#include "content/public/browser/web_contents.h"
#include "electron/fuses.h"
#include "shell/browser/electron_api_ipc_handler_impl.h"
#include "shell/browser/api/electron_api_web_contents.h"
#include "third_party/blink/public/common/web_preferences/web_preferences.h"
#include "third_party/blink/public/common/associated_interfaces/associated_interface_registry.h"

namespace electromux {
void RegisterHostFrameIpcBinder() {
  android_webview::AwContentBrowserClient::SetWebPreferencesOverrideForEmbedder(
      [](content::WebContents* contents, blink::web_pref::WebPreferences* prefs) {
        auto* wrapper = electron::api::WebContents::From(contents);
        if (!wrapper ||
            !wrapper->CanUseAndroidFrameApi(contents->GetPrimaryMainFrame()))
          return;
        // Content/AW can recompute defaults after commit and settings changes.
        // Retain the managed window's explicit context policy on every update.
        prefs->context_isolation = wrapper->GetAndroidContextIsolation();
        prefs->node_integration = false;
        prefs->node_integration_in_sub_frames = false;
        prefs->webview_tag = false;
        // Match ElectronBrowserClient's fuse-controlled local-file defaults.
        // Raw reference views never reach this managed-window override.
        prefs->allow_universal_access_from_file_urls =
            electron::fuses::IsGrantFileProtocolExtraPrivilegesEnabled();
        prefs->allow_file_access_from_file_urls =
            electron::fuses::IsGrantFileProtocolExtraPrivilegesEnabled();
      });
  android_webview::AwContentBrowserClient::SetAssociatedFrameBinderForEmbedder(
      [](content::RenderFrameHost& frame,
         blink::AssociatedInterfaceRegistry& registry) {
        // Authorize at bind time and on every message; speculative frames may
        // become eligible when they commit into a live managed window.
        registry.AddInterface<electron::mojom::ElectronApiIPC>(
            base::BindRepeating(&electron::ElectronApiIPCHandlerImpl::Create,
                                &frame));
      });
}
}  // namespace electromux
