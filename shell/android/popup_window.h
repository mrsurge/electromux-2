// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_POPUP_WINDOW_H_
#define ELECTRON_SHELL_ANDROID_POPUP_WINDOW_H_
#include "content/public/browser/web_contents_observer.h"
#include "content/public/common/referrer.h"
#include "shell/common/gin_helper/dictionary.h"
namespace electron::api { class WebContents; }
namespace electromux {
bool AllowPopup(content::RenderFrameHost* opener, const GURL& url,
                const std::string& name, const std::string& features,
                WindowOpenDisposition disposition, const content::Referrer& referrer,
                bool supported);
void ValidatePopupPreferences(electron::api::WebContents* source,
                              const gin_helper::Dictionary& preferences);
void TrackPopup(content::WebContents* owner, content::WebContents* child,
                content::RenderFrameHost* opener);
bool HasPendingPopup(content::WebContents* owner);
bool PresentPopup(content::WebContents* owner, int source_id);
void MarkPopupAdopted();
int PopupSourceFor(electron::api::WebContents* guest);
}  // namespace electromux
#endif
