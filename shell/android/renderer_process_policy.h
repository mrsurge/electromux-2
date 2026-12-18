// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTROMUX_RENDERER_PROCESS_POLICY_H_
#define ELECTROMUX_RENDERER_PROCESS_POLICY_H_
#include <memory>
#include <optional>
#include "base/auto_reset.h"
namespace content { class RenderFrameHost; class WebContents; }
namespace android_webview { class AwBrowserContext; class AwContentBrowserClient; class AwFeatureListCreator; }
namespace electromux {
// Java constructs AwContents synchronously on the Chromium UI thread. Install
// the launch policy before its constructor may initialize a renderer process.
class ScopedRendererCreationPolicy {
 public:
  explicit ScopedRendererCreationPolicy(bool sandboxed, android_webview::AwBrowserContext* profile = nullptr);
  static android_webview::AwBrowserContext* Profile();
  ~ScopedRendererCreationPolicy();
 private:
  base::AutoReset<std::optional<bool>> reset_;
  base::AutoReset<android_webview::AwBrowserContext*> profile_reset_;
};
std::unique_ptr<android_webview::AwContentBrowserClient> CreateHostBrowserClient(
    android_webview::AwFeatureListCreator* creator);
bool IsAndroidFrameSandboxed(content::RenderFrameHost* frame);
bool IsAndroidContentsSandboxed(content::WebContents* contents);
}
#endif
