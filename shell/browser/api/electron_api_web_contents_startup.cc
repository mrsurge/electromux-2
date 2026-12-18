// Copyright (c) 2014 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_web_contents.h"
#include "content/public/browser/render_frame_host.h"
#include "shell/browser/renderer_startup_data.h"
#include "shell/common/thread_restrictions.h"
#include "third_party/blink/public/common/associated_interfaces/associated_interface_provider.h"
namespace electron::api {
void WebContents::SendRendererStartupData(content::RenderFrameHost* rfh,
                                          const GURL& url,
                                          const url::Origin& origin) {
  if (!rfh || !rfh->IsRenderFrameLive())
    return;

  mojom::RendererStartupDataPtr data;
  {
    // We're on the UI thread. The asar is mmap'd and offset-indexed so warm
    // reads are fast; cold reads block briefly. Crucially the renderer is NOT
    // parked waiting on us here — we haven't sent CommitNavigation yet — so
    // unlike the old sync IPC handler this can't amplify under contention.
    ScopedAllowBlockingForElectron allow_blocking;
    data = renderer_startup_data::BuildForFrame(rfh, url, origin);
  }

  // GetRemoteAssociatedInterfaces() routes over the same channel as
  // content.mojom.Frame (the navigation channel), so a push from
  // ReadyToCommitNavigation is ordered before the CommitNavigation that the
  // browser sends right after it returns, and a push from HandleNewRenderFrame
  // is ordered before anything else on the frame. The renderer's
  // ElectronApiServiceImpl — created in RenderFrameCreated, before any
  // navigation — will have cached it by the time DidCreateScriptContext fires.
  mojo::AssociatedRemote<mojom::ElectronFrame> frame_startup;
  rfh->GetRemoteAssociatedInterfaces()->GetInterface(&frame_startup);
  frame_startup->SetStartupData(std::move(data));
}

}  // namespace electron::api
