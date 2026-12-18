// Copyright (c) 2016 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_BROWSER_PERMISSION_CHECK_HANDLER_H_
#define ELECTRON_SHELL_BROWSER_PERMISSION_CHECK_HANDLER_H_
#include "base/functional/callback.h"
#include "base/values.h"
#include "third_party/blink/public/common/permissions/permission_utils.h"
class GURL;
namespace content {
class RenderFrameHost;
class WebContents;
}
namespace electron {
using PermissionCheckHandler = base::RepeatingCallback<bool(
    content::WebContents*, blink::PermissionType, const GURL&, const base::Value&)>;
// Shared callback attribution used by Electron and platform permission delegates.
bool RunPermissionCheckHandler(const PermissionCheckHandler& handler,
                              blink::PermissionType permission,
                              content::RenderFrameHost* frame,
                              const GURL& requesting_origin,
                              base::DictValue details);
}  // namespace electron
#endif
