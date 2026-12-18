// Copyright (c) 2014 GitHub, Inc.
// Use of this source code is governed by the MIT license that can be
// found in the LICENSE file.
#include "shell/browser/api/electron_api_web_contents.h"
#include "content/browser/renderer_host/render_frame_host_impl.h"  // nogncheck
#include "content/public/browser/web_contents.h"
#include "shell/browser/api/electron_api_web_frame_main.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/promise.h"
#include "shell/common/gin_converters/std_converter.h"
namespace electron::api {
mojom::ElectronFrame* WebContents::MainFrameRenderer(
    v8::Isolate* isolate,
    gin_helper::PromiseBase& promise) {
  content::RenderFrameHost* rfh = web_contents()->GetPrimaryMainFrame();
  WebFrameMain* frame = rfh ? WebFrameMain::From(isolate, rfh) : nullptr;
  mojom::ElectronFrame* api = frame ? frame->GetFrameApi() : nullptr;
  if (!api) {
    promise.RejectWithErrorMessage(
        "Render frame was disposed before WebFrameMain could be accessed");
  }
  return api;
}

v8::Local<v8::Promise> WebContents::ExecuteJavaScriptInRenderer(
    v8::Isolate* isolate,
    int world_id,
    const std::vector<gin_helper::Dictionary>& sources,
    bool has_user_gesture) {
  gin_helper::Promise<v8::Local<v8::Value>> promise(isolate);
  v8::Local<v8::Promise> handle = promise.GetHandle();

  std::vector<mojom::ScriptSourcePtr> script_sources;
  script_sources.reserve(sources.size());
  for (const auto& source : sources) {
    auto script = mojom::ScriptSource::New();
    if (!source.Get("code", &script->code)) {
      promise.RejectWithErrorMessage("Invalid 'code'");
      return handle;
    }
    source.Get("url", &script->url);
    script_sources.push_back(std::move(script));
  }

  if (auto* renderer = MainFrameRenderer(isolate, promise)) {
    if (has_user_gesture) {
      // Activate the frame in the browser before the script runs, as
      // RenderFrameHostImpl::ExecuteJavaScriptForTests() does. The renderer
      // reports the activation too, but on the frame's channel-associated
      // interfaces, so a request the script makes on its own Mojo pipe (such
      // as FileSystemFileHandle.createWritable()) can reach the browser first
      // and be refused for lacking user activation.
      static_cast<content::RenderFrameHostImpl*>(
          web_contents()->GetPrimaryMainFrame())
          ->UpdateUserActivationState(
              blink::mojom::UserActivationUpdateType::kNotifyActivation,
              blink::mojom::UserActivationNotificationType::kWebScriptExec);
    }
    renderer->ExecuteJavaScript(
        world_id, std::move(script_sources), has_user_gesture,
        WebFrameMain::BindPromiseToReply(std::move(promise)));
  }
  return handle;
}

bool WebContents::IsLoadingMainFrame() const {
  return web_contents()->ShouldShowLoadingUI();
}

}  // namespace electron::api
