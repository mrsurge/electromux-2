// Copyright (c) 2016 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/permission_check_handler.h"
#include <utility>
#include "base/check.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "url/gurl.h"

namespace electron {
bool RunPermissionCheckHandler(const PermissionCheckHandler& handler,
                              blink::PermissionType permission,
                              content::RenderFrameHost* frame,
                              const GURL& requesting_origin,
                              base::DictValue details) {
  CHECK(!handler.is_null());
  auto* web_contents = frame ? content::WebContents::FromRenderFrameHost(frame)
                             : nullptr;
  if (frame)
    details.Set("requestingUrl", frame->GetLastCommittedURL().spec());
  details.Set("isMainFrame", frame && frame->GetParent() == nullptr);
  switch (permission) {
    case blink::PermissionType::AUDIO_CAPTURE:
      details.Set("mediaType", "audio");
      break;
    case blink::PermissionType::VIDEO_CAPTURE:
      details.Set("mediaType", "video");
      break;
    default:
      break;
  }
  return handler.Run(web_contents, permission, requesting_origin,
                     base::Value(std::move(details)));
}
}  // namespace electron
