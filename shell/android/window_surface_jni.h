// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_WINDOW_SURFACE_JNI_H_
#define ELECTRON_SHELL_ANDROID_WINDOW_SURFACE_JNI_H_
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "base/functional/callback_forward.h"
namespace content { class WebContents; }
namespace electromux {
void NotifyDownload(const std::string& guid, const std::u16string& name,
                    int64_t bytes, int percent, int state);
std::string OpenHostExternal(const std::string& url);
int QueryBatteryOptimizationExemption();
std::string QueryStorageAccess(std::string path);
std::string QueryNotificationDelivery(std::string channel_id);
std::string QueryAndroidPermissions(std::vector<std::string> names);
std::string PostNotification(const std::string& token, const std::u16string& title,
                             const std::u16string& body, bool silent, const std::vector<uint8_t>& icon);
void StartAndroidSession(const std::string& token, const std::string& title, bool awake,
                         base::OnceCallback<void(std::string)> ready,
                         base::OnceCallback<void(std::string)> interrupted);
bool SetSessionAwake(const std::string& token, bool awake);
bool StopAndroidSession(const std::string& token);
std::string StartOngoingWork(const std::string& token, const std::string& title,
                             const std::string& body, int timeout_ms,
                             base::OnceCallback<void(std::string)> callback);
bool FinishOngoingWork(const std::string& token);
void FinishAllOngoingWork();
void CancelNotification(const std::string& token);
void HostBeep();
bool BindInspectorPane(int id);
bool AdoptPopupSurface(int id, int source);
int CreateChildPane();
void SetPaneBackground(int id, int color);
void DestroyChildPane(int id);
bool AttachChildPane(int id, int owner, int index);
void ConfigureChildPane(int id, int x, int y, int width, int height, bool visible, int radius);
bool OpenStandardDialog(int owner, int token, const std::string& settings);
void CloseStandardDialog(int token);
bool OpenWindowNativeFallback(int id, int token);
void NotifyHostNativeFallbackResult(int token, bool accepted);
std::array<int, 4> GetWindowBounds(int id);
void SetWindowCollapsedHeaderHeight(int id, int height);
void SetWindowBounds(int id, int x, int y, int width, int height);
std::array<int, 2> GetWindowContentSize(int id);
void SetWindowTitle(int id, const std::string& title, bool from_api);
bool ConfigureWindowTitleBar(int id, const std::string& title, bool visible);
bool OpenHostNativePicker(int token);
void CancelHostNativePicker(int token);
void NotifyHostNativePickerResult(int token, const std::string& json);
bool RequestHostPresentationDemo(const std::string& name);
void NotifyHostPresentationResult(const std::string& json);
void SetWindowManagedCallback(base::RepeatingCallback<bool(int)> callback);
void SetWindowActivityCallback(base::RepeatingCallback<void(bool)> callback);
void SetWindowRendererGoneCallback(base::RepeatingCallback<void(int, content::WebContents*, bool)> callback);
void SetWindowReplaceCallback(base::RepeatingCallback<bool(int, content::WebContents*, content::WebContents*)> callback);
void SetWindowMoveCallback(base::RepeatingCallback<void(int, bool)> callback);
void SetWindowFocusCallback(base::RepeatingCallback<void(int, bool)> callback);
void SetWindowCloseCallback(base::RepeatingCallback<bool(int)> callback);
bool RequestWindowSurfaceClose(int id);
bool WindowActivityReady();
void FinishHostActivity();
bool IsWindowSurfacePresented(int id);
bool SetWindowMenuData(int id, const std::string& json, bool visible);
bool OpenWindowContextMenu(int id, const std::string& json, int x, int y);
void CloseWindowContextMenu(int id, int session);
bool CreateWindowSurface(int id, int owner, bool modal, int width, int height,
                         const std::string& placement, const std::string& animation);
bool ConfigureWindowPresentation(int id, const std::string& x, const std::string& y,
    const std::string& exit_animation, bool mobile_fill, double mobile_padding, double corner_radius, const std::string& timing, bool dialog_role, bool frameless);
std::string WindowSurfaceError();
content::WebContents* WindowSurfaceContents(int id);
bool ConfigureWindowOverscroll(int id, const std::string& policy);
bool ConfigureWindowDragging(int id, bool enabled);
void SetWindowDraggableRegions(int id, const std::vector<int>& rectangles, const std::vector<int>& title);
bool WindowDragHit(int id, int x, int y);
std::string WindowDraggingState(int id);
void SetWindowAlwaysOnTop(int id, bool value);
void ConfigureWindowShell(int id, bool eligible, bool floating, bool allow_floating,
                          bool resizable, bool maximizable);
bool SetWindowFilled(int id, bool filled);
void SetWindowCapabilities(int id, bool resizable, bool maximizable);
bool MinimizeWindowSurface(int id);
bool SetWindowDemoBackdrop(int id, const std::string& json);
bool ProbeWindowPageZoom(int id, double level);
double WindowPageZoom(int id, double level, bool set);
bool ShowWindowSurface(int id);
bool HideWindowSurface(int id);
void PrepareWindowInitialPaint(int id);
void FocusWindowContents(int id);
bool FocusWindowSurface(int id);
bool DestroyWindowSurface(int id);
bool LoadWindowSurfaceURL(int id, const std::string& url);
}
#endif
