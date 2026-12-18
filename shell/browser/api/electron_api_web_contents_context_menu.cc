// Copyright (c) 2015 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_web_contents.h"
#include "content/public/browser/context_menu_params.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/weak_document_ptr.h"
#include "shell/browser/javascript_environment.h"
#include "shell/common/gin_converters/content_converter.h"
#include "shell/common/gin_helper/node_entry_scope.h"
#include "ui/base/clipboard/clipboard.h"
#if BUILDFLAG(IS_ANDROID)
#include "shell/android/menu_bridge.h"
#include "shell/browser/native_window_android.h"
#endif
#if !BUILDFLAG(IS_ANDROID)
#include "content/public/common/url_constants.h"
#include "shell/browser/ui/devtools_context_menu.h"
#include "ui/views/widget/widget.h"
#endif
namespace electron::api {
bool WebContents::HandleContextMenu(content::RenderFrameHost& render_frame_host,
                                    const content::ContextMenuParams& params) {
#if !BUILDFLAG(IS_ANDROID)
  // A WebContents hosting a DevTools frontend directly (e.g. one passed to
  // webContents.setDevToolsWebContents()) keeps its own delegate, so menu
  // requests from InspectorFrontendHost.showContextMenuAtPoint() arrive here
  // instead of at InspectableWebContents. Such requests are recognizable by
  // carrying menu items in |params.custom_items| or by the kNone source type
  // (the request is programmatic, not a user gesture). Show them as a native
  // menu anchored to whichever widget hosts this WebContents; emitting
  // 'context-menu' would drop the items and leave the frontend waiting for a
  // selection forever. Ordinary right-clicks in the frontend still emit
  // 'context-menu' below.
  if (render_frame_host.GetMainFrame()->GetLastCommittedURL().SchemeIs(
          content::kChromeDevToolsScheme) &&
      (!params.custom_items.empty() ||
       params.source_type == ui::mojom::MenuSourceType::kNone)) {
    devtools_context_menu_ =
        std::make_unique<DevToolsContextMenu>(web_contents(), params);
    devtools_context_menu_->RunMenuAt(
        views::Widget::GetTopLevelWidgetForNativeView(
            web_contents()->GetNativeView()));
    return true;
  }

#else
  // Let Chromium present its Android selection ActionMode when the app has
  // no custom context menu for this WebContents.
  if (!android_context_menu_observed_ || !js_initialized_ || !render_frame_host.IsRenderFrameLive() ||
      !IsActiveAndroidDocumentFrame(&render_frame_host)) return false;
#endif
#if BUILDFLAG(IS_ANDROID)
  ui::Clipboard::GetForCurrentThread()->ReadAvailableTypes(
      ui::ClipboardBuffer::kCopyPaste, std::nullopt,
      base::BindOnce([](base::WeakPtr<WebContents> self,
                        content::WeakDocumentPtr document,
                        content::ContextMenuParams params,
                        std::vector<std::u16string> types) {
        auto* frame = document.AsRenderFrameHostIfValid();
        if (self && frame)
          self->OnReadAvailableTypes(params, frame->GetGlobalId(), std::move(types));
      }, GetWeakPtr(), render_frame_host.GetWeakDocumentPtr(), params));
#else
  ui::Clipboard::GetForCurrentThread()->ReadAvailableTypes(
      ui::ClipboardBuffer::kCopyPaste, std::nullopt,
      base::BindOnce(&WebContents::OnReadAvailableTypes, GetWeakPtr(), params,
                     render_frame_host.GetGlobalId()));
#endif

  return true;
}

void WebContents::OnReadAvailableTypes(
    const content::ContextMenuParams& params,
    content::GlobalRenderFrameHostId render_frame_host_id,
    std::vector<std::u16string> types) {
  content::RenderFrameHost* render_frame_host =
      content::RenderFrameHost::FromID(render_frame_host_id);
  if (!render_frame_host) {
    return;
  }

#if BUILDFLAG(IS_ANDROID)
  if (!js_initialized_ || !render_frame_host->IsRenderFrameLive() ||
      !IsActiveAndroidDocumentFrame(render_frame_host)) return;
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  auto context = host_context_.Get(isolate);
  v8::Context::Scope scope(context);
  gin_helper::NodeEntryScope callbacks(context, context->Global());
#endif
  ContextMenuParamsWithRenderFrameHost event_data{
      params,
      render_frame_host,
      !types.empty(),
  };
#if BUILDFLAG(IS_ANDROID)
  auto selection_scope = electromux::ScopeAndroidSelectionMenu(
      web_contents(), params.selection_text.empty() ? nullptr : render_frame_host,
      android_child_surface_ ? android_child_surface_ : owner_window_->surface_id());
#endif
  Emit("context-menu", event_data);
}

}
