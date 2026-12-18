// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/window_surface_jni.h"
#include <map>
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
#include "android_webview/browser/aw_browser_context.h"
#include "shell/android/menu_bridge.h"
#include "shell/android/popup_window.h"
#include "shell/android/notification_presenter.h"
#include "shell/android/native_style_runtime.h"
#include "base/json/json_writer.h"
#include "shell/android/dialog_bridge.h"
#include "shell/browser/native_window.h"
#include "shell/android/renderer_process_policy.h"
#endif
#include "content/public/browser/web_contents.h"
#include "base/android/jni_android.h"
#include "base/android/jni_array.h"
#include "base/android/jni_string.h"
#include "base/functional/callback.h"
#include "base/no_destructor.h"
#include "electron/shell/android/draw_fn_jni/WindowSurfaceManager_jni.h"
// Called on the libuv filesystem worker. Ownership of a successful fd passes
// directly to libuv; ordinary Node close and readFile cleanup apply.
extern "C" int electromux_open_selected_document(const char* path, int truncate_write) {
  auto* env = base::android::AttachCurrentThread();
  int result = electromux::Java_WindowSurfaceManager_openSelectedDocument(
      env, base::android::ConvertUTF8ToJavaString(env, path), truncate_write != 0);
  if (result >= 0) return result;
  errno = -result;
  return -1;
}
namespace electromux {
static base::android::ScopedJavaLocalRef<jobject>
JNI_WindowSurfaceManager_CreateRecoveryView(JNIEnv* env,
    const base::android::JavaRef<jobject>& activity,
    content::WebContents* old_contents) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  ScopedRendererCreationPolicy policy(IsAndroidContentsSandboxed(old_contents));
#endif
  return Java_WindowSurfaceManager_createRendererView(env, activity);
}
std::string OpenHostExternal(const std::string& url) {
  auto* env = base::android::AttachCurrentThread();
  return base::android::ConvertJavaStringToUTF8(env,
      Java_WindowSurfaceManager_openExternal(env, base::android::ConvertUTF8ToJavaString(env, url)));
}
static base::android::ScopedJavaLocalRef<jobject> CreationProfile() {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  if (auto* context = ScopedRendererCreationPolicy::Profile())
    return context->GetJavaBrowserContext();
#endif
  return {};
}
static bool JNI_WindowSurfaceManager_HasPopup(JNIEnv*, content::WebContents* owner) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  return HasPendingPopup(owner);
#else
  return false;
#endif
}
static bool JNI_WindowSurfaceManager_PresentPopup(JNIEnv*, content::WebContents* owner, int32_t source) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  return owner && PresentPopup(owner, source);
#else
  return false;
#endif
}
bool BindInspectorPane(int id) {
  return Java_WindowSurfaceManager_adoptPopup(base::android::AttachCurrentThread(), id, id);
}
bool AdoptPopupSurface(int id, int source) {
  bool adopted = Java_WindowSurfaceManager_adoptPopup(base::android::AttachCurrentThread(), id, source);
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  if (adopted) MarkPopupAdopted();
#endif
  return adopted;
}
int CreateChildPane() {
  return Java_WindowSurfaceManager_createChildPane(base::android::AttachCurrentThread(), CreationProfile());
}
void SetPaneBackground(int id, int color) {
  Java_WindowSurfaceManager_setPaneBackground(base::android::AttachCurrentThread(), id, color);
}
void DestroyChildPane(int id) {
  Java_WindowSurfaceManager_destroyChildPane(base::android::AttachCurrentThread(), id);
}
bool AttachChildPane(int id, int owner, int index) {
  return Java_WindowSurfaceManager_attachChildPane(base::android::AttachCurrentThread(), id, owner, index);
}
void ConfigureChildPane(int id, int x, int y, int w, int h, bool visible, int radius) {
  Java_WindowSurfaceManager_configureChildPane(base::android::AttachCurrentThread(), id, x, y, w, h, visible, radius);
}
void NotifyDownload(const std::string& guid, const std::u16string& name,
                    int64_t bytes, int percent, int state) {
  auto* env = base::android::AttachCurrentThread();
  Java_WindowSurfaceManager_notifyDownload(env,
      base::android::ConvertUTF8ToJavaString(env, guid),
      base::android::ConvertUTF16ToJavaString(env, name), bytes, percent, state);
}

std::string PostNotification(const std::string& token, const std::u16string& title,
                             const std::u16string& body, bool silent, const std::vector<uint8_t>& icon) {
  auto* env = base::android::AttachCurrentThread();
  return base::android::ConvertJavaStringToUTF8(env, Java_WindowSurfaceManager_postNotification(env,
      base::android::ConvertUTF8ToJavaString(env, token), base::android::ConvertUTF16ToJavaString(env, title),
      base::android::ConvertUTF16ToJavaString(env, body), silent, base::android::ToJavaByteArray(env, icon)));
}
namespace {
auto& WorkCallbacks() {
  static base::NoDestructor<std::map<std::string, base::OnceCallback<void(std::string)>>> callbacks;
  return *callbacks;
}
}
namespace {
auto& SessionStartupCallbacks() {
  static base::NoDestructor<std::map<std::string, base::OnceCallback<void(std::string)>>> callbacks;
  return *callbacks;
}
}
void StartAndroidSession(const std::string& token, const std::string& title, bool awake,
                         base::OnceCallback<void(std::string)> ready,
                         base::OnceCallback<void(std::string)> interrupted) {
  auto* env = base::android::AttachCurrentThread();
  auto err = base::android::ConvertJavaStringToUTF8(env, Java_WindowSurfaceManager_startSession(env,
      base::android::ConvertUTF8ToJavaString(env, token), base::android::ConvertUTF8ToJavaString(env, title), awake));
  if (!err.empty()) { std::move(ready).Run(err); return; }
  SessionStartupCallbacks().emplace(token, std::move(ready));
  WorkCallbacks().emplace(token, std::move(interrupted));
}
static void JNI_WindowSurfaceManager_SessionReady(JNIEnv* env,
    const base::android::JavaRef<jstring>& id, const base::android::JavaRef<jstring>& error) {
  auto token = base::android::ConvertJavaStringToUTF8(env, id);
  auto entry = SessionStartupCallbacks().extract(token);
  auto message = base::android::ConvertJavaStringToUTF8(env, error);
  if (!message.empty()) WorkCallbacks().erase(token);
  if (!entry.empty()) std::move(entry.mapped()).Run(message);
}
bool SetSessionAwake(const std::string& token, bool awake) {
  auto* env = base::android::AttachCurrentThread();
  return Java_WindowSurfaceManager_sessionAwake(env, base::android::ConvertUTF8ToJavaString(env, token), awake);
}
bool StopAndroidSession(const std::string& token) {
  auto* env = base::android::AttachCurrentThread();
  if (!Java_WindowSurfaceManager_stopSession(env, base::android::ConvertUTF8ToJavaString(env, token))) return false;
  WorkCallbacks().erase(token);
  return true;
}
std::string StartOngoingWork(const std::string& token, const std::string& title,
                             const std::string& body, int timeout_ms,
                             base::OnceCallback<void(std::string)> callback) {
  auto* env = base::android::AttachCurrentThread();
  auto result = base::android::ConvertJavaStringToUTF8(env, Java_WindowSurfaceManager_startWork(env,
      base::android::ConvertUTF8ToJavaString(env, token), base::android::ConvertUTF8ToJavaString(env, title),
      base::android::ConvertUTF8ToJavaString(env, body), timeout_ms));
  if (result.empty()) WorkCallbacks().emplace(token, std::move(callback));
  return result;
}
bool FinishOngoingWork(const std::string& token) {
  auto* env = base::android::AttachCurrentThread();
  if (!Java_WindowSurfaceManager_finishWork(env, base::android::ConvertUTF8ToJavaString(env, token))) return false;
  WorkCallbacks().erase(token);
  return true;
}
void FinishAllOngoingWork() {
  SessionStartupCallbacks().clear();
  WorkCallbacks().clear();
  Java_WindowSurfaceManager_finishAllWork(base::android::AttachCurrentThread());
}
static void JNI_WindowSurfaceManager_WorkInterrupted(JNIEnv* env,
    const base::android::JavaRef<jstring>& token, const base::android::JavaRef<jstring>& reason) {
  auto entry = WorkCallbacks().extract(base::android::ConvertJavaStringToUTF8(env, token));
  if (!entry.empty()) std::move(entry.mapped()).Run(base::android::ConvertJavaStringToUTF8(env, reason));
}
void CancelNotification(const std::string& token) {
  auto* env = base::android::AttachCurrentThread();
  Java_WindowSurfaceManager_cancelNotification(env, base::android::ConvertUTF8ToJavaString(env, token));
}
static void JNI_WindowSurfaceManager_NotificationInteraction(JNIEnv* env,
    const base::android::JavaRef<jstring>& token, bool clicked) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  OnNotificationInteraction(base::android::ConvertJavaStringToUTF8(env, token), clicked);
#endif
}
int QueryBatteryOptimizationExemption() {
  return Java_WindowSurfaceManager_batteryOptimizationExemption(base::android::AttachCurrentThread());
}
std::string QueryStorageAccess(std::string path) {
  auto* env = base::android::AttachCurrentThread();
  return base::android::ConvertJavaStringToUTF8(env,
      Java_WindowSurfaceManager_storageAccess(env, base::android::ConvertUTF8ToJavaString(env, path)));
}
std::string QueryNotificationDelivery(std::string channel_id) {
  auto* env = base::android::AttachCurrentThread();
  return base::android::ConvertJavaStringToUTF8(env,
      Java_WindowSurfaceManager_notificationDelivery(env, base::android::ConvertUTF8ToJavaString(env, channel_id)));
}
std::string QueryAndroidPermissions(std::vector<std::string> names) {
  auto* env = base::android::AttachCurrentThread();
  return base::android::ConvertJavaStringToUTF8(env,
      Java_WindowSurfaceManager_checkPermissions(env, base::android::ToJavaArrayOfStrings(env, names)));
}
void HostBeep() { Java_WindowSurfaceManager_beep(base::android::AttachCurrentThread()); }

namespace {
auto& ManagedCallback() {
  static base::NoDestructor<base::RepeatingCallback<bool(int)>> callback;
  return *callback;
}
auto& ActivityCallback() {
  static base::NoDestructor<base::RepeatingCallback<void(bool)>> callback;
  return *callback;
}
auto& RendererGoneCallback() {
  static base::NoDestructor<base::RepeatingCallback<void(int, content::WebContents*, bool)>> callback;
  return *callback;
}
auto& ReplaceCallback() {
  static base::NoDestructor<base::RepeatingCallback<bool(
      int, content::WebContents*, content::WebContents*)>> callback;
  return *callback;
}
auto& MoveCallback() {
  static base::NoDestructor<base::RepeatingCallback<void(int, bool)>> callback;
  return *callback;
}
auto& FocusCallback() {
  static base::NoDestructor<base::RepeatingCallback<void(int, bool)>> callback;
  return *callback;
}
auto& CloseCallback() {
  static base::NoDestructor<base::RepeatingCallback<bool(int)>> callback;
  return *callback;
}
}
static void JNI_WindowSurfaceManager_OnRendererGone(JNIEnv*, int id,
    content::WebContents* contents, bool crashed) {
  if (RendererGoneCallback()) RendererGoneCallback().Run(id, contents, crashed);
}
void SetWindowRendererGoneCallback(base::RepeatingCallback<void(
    int, content::WebContents*, bool)> callback) {
  CHECK(!RendererGoneCallback());
  RendererGoneCallback() = std::move(callback);
}
static bool JNI_WindowSurfaceManager_ReplaceContents(JNIEnv*, int id,
    content::WebContents* old_contents, content::WebContents* replacement) {
  return ReplaceCallback() && ReplaceCallback().Run(id, old_contents, replacement);
}
void SetWindowReplaceCallback(base::RepeatingCallback<bool(
    int, content::WebContents*, content::WebContents*)> callback) {
  CHECK(!ReplaceCallback());
  ReplaceCallback() = std::move(callback);
}
static bool JNI_WindowSurfaceManager_IsManaged(JNIEnv*, int id) {
  return ManagedCallback() && ManagedCallback().Run(id);
}
static std::string JNI_WindowSurfaceManager_FileInputStyles(JNIEnv*, int id, bool multiple) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  if (ManagedCallback() && ManagedCallback().Run(id)) {
    std::string json;
    base::JSONWriter::Write(ResolvePickerStyles({}, {}, false, false, multiple, true), &json);
    return json;
  }
#endif
  return "{}";
}
static std::string JNI_WindowSurfaceManager_ChromeStyles(JNIEnv*) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  return WindowChromeStyles();
#else
  return "{}";
#endif
}
static std::string JNI_WindowSurfaceManager_SelectStyles(JNIEnv*, int id, bool multiple) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  if (ManagedCallback() && ManagedCallback().Run(id)) {
    std::string json;
    base::JSONWriter::Write(ResolveSelectStyles(multiple), &json);
    return json;
  }
#endif
  return "{}";
}
void SetWindowManagedCallback(base::RepeatingCallback<bool(int)> callback) {
  CHECK(!ManagedCallback());
  ManagedCallback() = std::move(callback);
}
static void JNI_WindowSurfaceManager_OnMoved(JNIEnv*, int id, bool completed) {
  if (MoveCallback()) MoveCallback().Run(id, completed);
}
void SetWindowMoveCallback(base::RepeatingCallback<void(int, bool)> callback) {
  CHECK(!MoveCallback());
  MoveCallback() = std::move(callback);
}
static void JNI_WindowSurfaceManager_OnFocusChanged(JNIEnv*, int id, bool focused) {
  if (FocusCallback()) FocusCallback().Run(id, focused);
}
void SetWindowFocusCallback(base::RepeatingCallback<void(int, bool)> callback) {
  CHECK(!FocusCallback());
  FocusCallback() = std::move(callback);
}
static bool JNI_WindowSurfaceManager_OnCloseRequested(JNIEnv*, int id) {
  return CloseCallback() && CloseCallback().Run(id);
}
void SetWindowCloseCallback(base::RepeatingCallback<bool(int)> callback) {
  CHECK(!CloseCallback());
  CloseCallback() = std::move(callback);
}
bool RequestWindowSurfaceClose(int id) {
  return Java_WindowSurfaceManager_requestClose(base::android::AttachCurrentThread(), id);
}
bool OpenStandardDialog(int owner, int token, const std::string& settings) {
  auto* env = base::android::AttachCurrentThread();
  return Java_WindowSurfaceManager_openStandardDialog(env, owner, token,
      base::android::ConvertUTF8ToJavaString(env, settings));
}
void CloseStandardDialog(int token) {
  Java_WindowSurfaceManager_closeStandardDialog(base::android::AttachCurrentThread(), token);
}
static void JNI_WindowSurfaceManager_OnStandardDialogResult(JNIEnv*, int token, const std::string& json) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  CompleteAndroidDialog(token, json);
#endif
}
static void JNI_WindowSurfaceManager_OnNativeFallbackResult(JNIEnv*, int token, bool accepted) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  NotifyHostNativeFallbackResult(token, accepted);
#endif
}
static void JNI_WindowSurfaceManager_OnActivityState(JNIEnv*, bool ready) {
  if (ActivityCallback()) ActivityCallback().Run(ready);
}
void SetWindowActivityCallback(base::RepeatingCallback<void(bool)> callback) {
  CHECK(!ActivityCallback());
  ActivityCallback() = std::move(callback);
  ActivityCallback().Run(WindowActivityReady());
}
std::array<int, 4> GetWindowBounds(int id) {
  auto* env = base::android::AttachCurrentThread();
  auto bounds = Java_WindowSurfaceManager_getBounds(env, id);
  std::array<int, 4> result;
  env->GetIntArrayRegion(bounds.obj(), 0, result.size(), result.data());
  return result;
}

void SetWindowCollapsedHeaderHeight(int id, int height) {
  Java_WindowSurfaceManager_setCollapsedHeaderHeight(
      base::android::AttachCurrentThread(), id, height);
}

void SetWindowBounds(int id, int x, int y, int width, int height) {
  Java_WindowSurfaceManager_setBounds(base::android::AttachCurrentThread(), id,
                                      x, y, width, height);
}

std::array<int, 2> GetWindowContentSize(int id) {
  auto* env = base::android::AttachCurrentThread();
  auto size = Java_WindowSurfaceManager_getContentSize(env, id);
  std::array<int, 2> result;
  env->GetIntArrayRegion(size.obj(), 0, result.size(), result.data());
  return result;
}
void SetWindowTitle(int id, const std::string& title, bool from_api) {
  auto* env = base::android::AttachCurrentThread();
  Java_WindowSurfaceManager_setWindowTitle(env, id, base::android::ConvertUTF8ToJavaString(env, title), from_api);
}
bool ConfigureWindowTitleBar(int id, const std::string& title, bool visible) {
  auto* env = base::android::AttachCurrentThread();
  return Java_WindowSurfaceManager_configureTitleBar(env, id,
      base::android::ConvertUTF8ToJavaString(env, title), visible);
}
bool OpenWindowNativeFallback(int id, int token) {
  return Java_WindowSurfaceManager_openNativeFallback(base::android::AttachCurrentThread(), id, token);
}
static std::string JNI_WindowSurfaceManager_PrepareMenu(JNIEnv*, int id, int revision, const std::string& path) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  return PrepareAndroidMenu(id, revision, path);
#else
  return "";
#endif
}
static void JNI_WindowSurfaceManager_SelectMenu(JNIEnv*, int id, int session, const std::string& path, int key_meta_state) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  SelectAndroidMenu(id, session, path, key_meta_state);
#endif
}
static void JNI_WindowSurfaceManager_CloseMenu(JNIEnv*, int id, int session) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  CloseAndroidMenu(id, session);
#endif
}
static void JNI_WindowSurfaceManager_CancelContextMenu(JNIEnv*, int id, int session) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  CancelAndroidContextMenu(id, session);
#endif
}
bool SetWindowMenuData(int id, const std::string& json, bool visible) {
  auto* env = base::android::AttachCurrentThread();
  return Java_WindowSurfaceManager_setMenuData(env, id,
      base::android::ConvertUTF8ToJavaString(env, json), visible);
}
bool OpenWindowContextMenu(int id, const std::string& json, int x, int y) {
  return Java_WindowSurfaceManager_openContextMenu(base::android::AttachCurrentThread(), id,
      base::android::ConvertUTF8ToJavaString(base::android::AttachCurrentThread(), json), x, y);
}
void CloseWindowContextMenu(int id, int session) {
  Java_WindowSurfaceManager_closeContextMenu(base::android::AttachCurrentThread(), id, session);
}
bool IsWindowSurfacePresented(int id) {
  return Java_WindowSurfaceManager_isPresented(base::android::AttachCurrentThread(), id);
}
bool WindowActivityReady() {
  return Java_WindowSurfaceManager_isReady(base::android::AttachCurrentThread());
}
void FinishHostActivity() {
  Java_WindowSurfaceManager_finishHostActivity(base::android::AttachCurrentThread());
}
bool CreateWindowSurface(int id, int owner, bool modal, int width, int height,
                         const std::string& placement, const std::string& animation) {
  auto* env = base::android::AttachCurrentThread();
  return Java_WindowSurfaceManager_create(env, CreationProfile(), id, owner, modal, width, height,
      base::android::ConvertUTF8ToJavaString(env, placement),
      base::android::ConvertUTF8ToJavaString(env, animation));
}
bool ConfigureWindowPresentation(int id, const std::string& x, const std::string& y,
    const std::string& exit_animation, bool mobile_fill, double mobile_padding, double corner_radius, const std::string& timing, bool dialog_role, bool frameless) {
  auto* env = base::android::AttachCurrentThread();
  return Java_WindowSurfaceManager_configurePresentation(env, id,
      base::android::ConvertUTF8ToJavaString(env, x), base::android::ConvertUTF8ToJavaString(env, y),
      base::android::ConvertUTF8ToJavaString(env, exit_animation), mobile_fill, mobile_padding, corner_radius, base::android::ConvertUTF8ToJavaString(env, timing), dialog_role, frameless);
}
std::string WindowSurfaceError() {
  auto* env = base::android::AttachCurrentThread();
  return base::android::ConvertJavaStringToUTF8(env, Java_WindowSurfaceManager_lastError(env));
}
content::WebContents* WindowSurfaceContents(int id) {
  auto value = Java_WindowSurfaceManager_contents(base::android::AttachCurrentThread(), id);
  return value.is_null() ? nullptr : content::WebContents::FromJavaWebContents(value);
}
bool ConfigureWindowOverscroll(int id, const std::string& policy) {
  auto* env = base::android::AttachCurrentThread();
  return Java_WindowSurfaceManager_configureOverscroll(env, id,
      base::android::ConvertUTF8ToJavaString(env, policy));
}
bool ConfigureWindowDragging(int id, bool enabled) {
  return Java_WindowSurfaceManager_configureDragging(base::android::AttachCurrentThread(), id, enabled);
}
void SetWindowDraggableRegions(int id, const std::vector<int>& rectangles, const std::vector<int>& title) {
  auto* env = base::android::AttachCurrentThread();
  Java_WindowSurfaceManager_setDraggableRegions(env, id, base::android::ToJavaIntArray(env, rectangles), base::android::ToJavaIntArray(env, title));
}
double WindowPageZoom(int id, double level, bool set) {
  return Java_WindowSurfaceManager_pageZoom(base::android::AttachCurrentThread(), id, level, set);
}
void SetWindowAlwaysOnTop(int id, bool value) {
  Java_WindowSurfaceManager_setAlwaysOnTop(base::android::AttachCurrentThread(), id, value);
}
static void JNI_WindowSurfaceManager_OnTogglePin(JNIEnv*, int id) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  if (auto* window = electron::NativeWindow::FromAndroidSurfaceID(id))
    window->SetAlwaysOnTop(!window->IsAlwaysOnTop());
#endif
}
void ConfigureWindowShell(int id, bool eligible, bool floating, bool allow_floating,
    bool resizable, bool maximizable) {
  auto* env = base::android::AttachCurrentThread();
  Java_WindowSurfaceManager_configureShell(env, id, eligible, floating, allow_floating, resizable, maximizable);
}
bool SetWindowFilled(int id, bool filled) {
  return Java_WindowSurfaceManager_setFilled(base::android::AttachCurrentThread(), id, filled);
}
void SetWindowCapabilities(int id, bool resizable, bool maximizable) {
  Java_WindowSurfaceManager_setCapabilities(base::android::AttachCurrentThread(), id, resizable, maximizable);
}
static void JNI_WindowSurfaceManager_OnShellMode(JNIEnv*, int id, bool filled) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  if (auto* window = electron::NativeWindow::FromAndroidSurfaceID(id)) {
    if (filled) { if (window->IsMaximizable()) window->Maximize(); }
    else window->Unmaximize();
  }
#endif
}
static void JNI_WindowSurfaceManager_OnResized(JNIEnv*, int id, bool completed) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  if (auto* window = electron::NativeWindow::FromAndroidSurfaceID(id)) window->NotifyAndroidResized(completed);
#endif
}
bool MinimizeWindowSurface(int id) {
  return Java_WindowSurfaceManager_minimize(base::android::AttachCurrentThread(), id);
}
static void JNI_WindowSurfaceManager_OnShellAction(JNIEnv*, int id, bool restore) {
#if defined(ELECTROMUX_ENABLE_UI_NODE) && defined(ELECTROMUX_ENABLE_CONTEXT_BRIDGE)
  if (auto* window = electron::NativeWindow::FromAndroidSurfaceID(id)) {
    if (restore) window->Restore(); else window->Minimize();
  }
#endif
}
bool SetWindowDemoBackdrop(int id, const std::string& json) {
  auto* env = base::android::AttachCurrentThread();
  return Java_WindowSurfaceManager_setDemoBackdrop(env, id, base::android::ConvertUTF8ToJavaString(env, json));
}
bool ProbeWindowPageZoom(int id, double level) {
  return Java_WindowSurfaceManager_probePageZoom(base::android::AttachCurrentThread(), id, level);
}
bool WindowDragHit(int id, int x, int y) {
  return Java_WindowSurfaceManager_dragHit(base::android::AttachCurrentThread(), id, x, y);
}
std::string WindowDraggingState(int id) {
  auto* env = base::android::AttachCurrentThread();
  return base::android::ConvertJavaStringToUTF8(env, Java_WindowSurfaceManager_draggingState(env, id));
}
bool ShowWindowSurface(int id) { return Java_WindowSurfaceManager_show(base::android::AttachCurrentThread(), id); }
void PrepareWindowInitialPaint(int id) {
  Java_WindowSurfaceManager_prepareInitialPaint(base::android::AttachCurrentThread(), id);
}
void FocusWindowContents(int id) {
  Java_WindowSurfaceManager_focusContents(base::android::AttachCurrentThread(), id);
}
bool FocusWindowSurface(int id) { return Java_WindowSurfaceManager_focus(base::android::AttachCurrentThread(), id); }
bool HideWindowSurface(int id) { return Java_WindowSurfaceManager_hide(base::android::AttachCurrentThread(), id); }
bool DestroyWindowSurface(int id) { return Java_WindowSurfaceManager_destroy(base::android::AttachCurrentThread(), id); }
bool LoadWindowSurfaceURL(int id, const std::string& url) {
  auto* env = base::android::AttachCurrentThread();
  return Java_WindowSurfaceManager_loadUrl(env, id, base::android::ConvertUTF8ToJavaString(env, url));
}
}
DEFINE_JNI(WindowSurfaceManager)
