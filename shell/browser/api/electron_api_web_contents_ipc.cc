// Copyright (c) 2014 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_web_contents.h"

#include <utility>

#include "content/public/browser/render_frame_host.h"
#include "shell/browser/api/electron_api_web_frame_main.h"
#include "shell/common/gin_helper/error_thrower.h"
#include "shell/common/node_includes.h"

namespace electron::api {
void WebContents::Send(gin::Arguments* args) {
  SendImpl(false, args);
}

void WebContents::SendInternal(gin::Arguments* args) {
  SendImpl(true, args);
}

void WebContents::SendImpl(bool internal, gin::Arguments* args) {
  v8::Isolate* isolate = args->isolate();
  std::string channel;
  electron::SerializedValue message;
  if (!ReadIPCSendArguments(args, "webContents", &channel, &message))
    return;
  content::RenderFrameHost* const rfh = web_contents()->GetPrimaryMainFrame();
  WebFrameMain* const frame = rfh ? WebFrameMain::From(isolate, rfh) : nullptr;
  if (!frame) {
    gin_helper::ErrorThrower(isolate).ThrowTypeError(
        "webContents has no main frame to send to");
    return;
  }
  frame->DeliverMessage(isolate, internal, "webContents", channel,
                        std::move(message));
}

}  // namespace electron::api
