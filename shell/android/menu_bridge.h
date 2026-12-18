// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_MENU_BRIDGE_H_
#define ELECTRON_SHELL_ANDROID_MENU_BRIDGE_H_
#include <string>
#include <cstdint>
#include "base/functional/callback_forward.h"
#include "base/auto_reset.h"
namespace input { struct NativeWebKeyboardEvent; }
namespace content { class WebContents; class RenderFrameHost; }
namespace electron::api { class BaseWindow; class Menu; }
namespace electromux {
base::AutoReset<content::WebContents*> ScopeAndroidSelectionMenu(
    content::WebContents* contents, content::RenderFrameHost* selected_frame, int surface);
void SetAndroidWindowMenu(electron::api::BaseWindow*, electron::api::Menu*);
void RemoveAndroidWindowMenu(electron::api::BaseWindow*);
void SetAndroidMenuBarVisible(electron::api::BaseWindow*, bool);
bool IsAndroidMenuBarVisible(electron::api::BaseWindow*);
void ScheduleAndroidMenuRefresh();
bool HandleAndroidMenuAccelerator(content::WebContents*, const input::NativeWebKeyboardEvent&, bool execute);
std::string PrepareAndroidMenu(int surface, int revision, const std::string& path);
void SelectAndroidMenu(int surface, int session, const std::string& path, int key_meta_state);
void CloseAndroidMenu(int surface, int session);
void CancelAndroidContextMenu(int surface, int session);
void PopupAndroidMenu(electron::api::BaseWindow*, electron::api::Menu*,
                      int x, int y, base::OnceClosure callback);
void CloseAndroidContextMenu(electron::api::Menu*, int32_t window_id);
}
#endif
