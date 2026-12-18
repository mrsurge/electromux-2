// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_PERMISSION_MANAGER_H_
#define ELECTRON_SHELL_ANDROID_PERMISSION_MANAGER_H_
#include <map>
#include "base/callback_list.h"
#include "android_webview/browser/aw_permission_manager.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "shell/browser/permission_check_handler.h"

namespace android_webview {
class AwBrowserContext;
}
namespace content {
class BrowserContext;
}
namespace electromux {
// App policy can deny WebView permissions; approval still follows WebView's
// platform path. This remains an AwPermissionManager, never an Electron cast.
class AndroidPermissionManager final : public android_webview::AwPermissionManager {
 public:
  explicit AndroidPermissionManager(android_webview::AwBrowserContext& context);
  ~AndroidPermissionManager() override;
  static AndroidPermissionManager* FromBrowserContext(content::BrowserContext* context);
  void SetPermissionCheckHandler(electron::PermissionCheckHandler handler);

  using Decision = base::OnceCallback<void(content::PermissionResult)>;
  using RequestHandler = base::RepeatingCallback<void(content::WebContents*,
      blink::PermissionType, Decision, const base::Value&)>;
  using ManagedContents = base::RepeatingCallback<bool(content::WebContents*)>;
  using Completion = base::OnceCallback<void(const std::vector<content::PermissionResult>&)>;
  void SetRequestHandler(RequestHandler handler, ManagedContents managed);

  blink::mojom::PermissionStatus GetPermissionStatus(
      const blink::mojom::PermissionDescriptorPtr& descriptor,
      const GURL& requesting_origin, const GURL& embedding_origin) override;
  content::PermissionResult GetPermissionResultForCurrentDocument(
      const blink::mojom::PermissionDescriptorPtr& descriptor,
      content::RenderFrameHost* frame, bool include_device_status) override;
  content::PermissionResult GetPermissionResultForEmbeddedRequester(
      const blink::mojom::PermissionDescriptorPtr& descriptor,
      content::RenderFrameHost* frame, const url::Origin& requesting_origin) override;
  void RequestPermissionsFromCurrentDocument(
      content::RenderFrameHost* frame,
      const content::PermissionRequestDescription& description,
      base::OnceCallback<void(const std::vector<content::PermissionResult>&)> callback) override;

 private:
  bool AppAllows(const blink::mojom::PermissionDescriptorPtr& descriptor,
                 content::RenderFrameHost* frame, const GURL& requesting_origin,
                 const GURL& embedding_origin);
  struct Pending;
  bool Handles(content::RenderFrameHost* frame) const;
  void Answer(uint64_t id, size_t index, content::PermissionResult decision);
  void Cancel(uint64_t id);
  void ApplyDecisions(content::RenderFrameHost* frame,
                      const content::PermissionRequestDescription& description,
                      const std::vector<bool>& approvals, Completion callback);
  RequestHandler request_handler_;
  ManagedContents managed_;
  uint64_t next_id_ = 0;
  std::map<uint64_t, std::unique_ptr<Pending>> pending_;
  raw_ref<android_webview::AwBrowserContext> context_;
  electron::PermissionCheckHandler check_handler_;
  base::WeakPtrFactory<AndroidPermissionManager> weak_factory_{this};
};
}  // namespace electromux
#endif
