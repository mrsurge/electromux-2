// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/browser/window_list.h"
#include <limits>
#include "third_party/blink/public/common/page/page_zoom.h"
#include "third_party/blink/public/common/web_preferences/web_preferences.h"
#include "net/base/net_errors.h"
#include "url/origin.h"
#include "content/browser/renderer_host/render_frame_host_impl.h"  // nogncheck
#include "shell/browser/api/electron_api_web_frame_main.h"
#include "shell/common/gin_converters/frame_converter.h"
#include "base/auto_reset.h"
#include "base/functional/bind.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/render_view_host.h"
#include "content/public/browser/render_widget_host_view.h"
#include "content/public/browser/render_process_host.h"
#include "net/base/net_errors.h"
#include "shell/android/window_surface_jni.h"
#include "shell/android/child_view.h"
#include "shell/android/popup_window.h"
#include "base/task/single_thread_task_runner.h"
#include "shell/browser/ui/drag_util.h"
#include "third_party/blink/public/mojom/page/draggable_region.mojom.h"
#include "third_party/skia/include/core/SkRegion.h"
#include "shell/browser/api/electron_api_base_window.h"
#include "shell/browser/native_window.h"
#include "shell/browser/api/web_contents_identity.h"
#include "shell/browser/api/electron_api_session.h"
#include "shell/browser/javascript_environment.h"
#include "shell/common/gin_converters/gurl_converter.h"
#include "shell/common/gin_converters/navigation_entry_converter.h"
#include "shell/common/gin_helper/destroyable.h"
#include "shell/common/gin_helper/error_thrower.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/handle.h"
#include "shell/common/gin_helper/object_template_builder.h"
#include "shell/common/node_includes.h"
#include "content/public/browser/browser_thread.h"
#include "content/public/browser/web_contents.h"
#include "shell/common/gin_helper/node_entry_scope.h"
#include "shell/android/devtools.h"
namespace electron::api {
WebContents::WebContents(v8::Isolate* isolate, content::WebContents* contents)
    : content::WebContentsObserver(contents),
      host_context_(isolate, isolate->GetCurrentContext()),
      session_(Session::FromOrCreate(isolate, contents->GetBrowserContext())),
      id_(GetAllWebContents().Add(this)) {
  CHECK(session_);
  contents->SetUserData(kElectronApiWebContentsKey,
                       std::make_unique<UserDataLink>(GetWeakPtr()));
  // Match Electron's remote wrapper lifetime: AW owns and destroys contents.
  Pin(isolate);
  auto wrapper = GetWrapper(isolate).ToLocalChecked();
  wrapper->DefineOwnProperty(isolate->GetCurrentContext(),
      gin::StringToSymbol(isolate, "id"), v8::Integer::New(isolate, id_),
      static_cast<v8::PropertyAttribute>(v8::ReadOnly | v8::DontEnum | v8::DontDelete)).Check();
}
WebContents::~WebContents() { Detach(); }
void WebContents::Detach() {
  if (!GetAllWebContents().Lookup(id_))
    return;
  if (web_contents()) CancelDialogs(web_contents(), false);
  if (web_contents()) {
    WebFrameMain::DestroyAllForWebContents(web_contents());
    web_contents()->RemoveUserData(kElectronApiWebContentsKey);
  }
  Observe(nullptr);
  weak_factory_.InvalidateWeakPtrs();
  GetAllWebContents().Remove(id_);
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Local<v8::Object> wrapper;
  if (GetWrapper(isolate).ToLocal(&wrapper))
    wrapper->SetAlignedPointerInInternalField(0, nullptr, v8::kEmbedderDataTypeTagDefault);
  Unpin();
  session_.Clear();
}
void WebContents::WebContentsDestroyed() {
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(host_context_.Get(isolate));
  destroying_ = true;
  if (android_child_surface_) electromux::ChildContentsDestroyed(android_child_surface_);
  load_url_promises_.DidStopLoading(true);
  Detach();
  Emit("destroyed");
}
gin_helper::Handle<WebContents> WebContents::ForAndroidHost(
    v8::Isolate* isolate, content::WebContents* contents) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  CHECK_EQ(isolate, JavascriptEnvironment::GetIsolate());
  if (auto* existing = From(contents))
    return gin_helper::CreateHandle(isolate, existing);
  GetConstructor(isolate, isolate->GetCurrentContext());
  return gin_helper::CreateHandle(isolate, new WebContents(isolate, contents));
}
gin_helper::Handle<WebContents> WebContents::New(v8::Isolate* isolate,
    const gin_helper::Dictionary&) {
  gin_helper::ErrorThrower(isolate).ThrowError("Android WebContents creation requires the native surface adapter");
  return {};
}
void WebContents::Focus() {
  int surface = android_child_surface_;
  if (!surface && owner_window_ && !owner_window_->IsClosed())
    surface = owner_window_->surface_id();
  if (surface)
    electromux::FocusWindowContents(surface);
}

v8::Local<v8::Value> WebContents::CreateAndroidInspectorView(v8::Isolate* isolate) {
  return electromux::CreateInspectorPane(isolate, this);
}

void WebContents::ConnectAndroidDevTools(WebContents* target) {
  if (target && target != this && target->web_contents() && web_contents())
    electromux::ConnectDevToolsFrontend(web_contents(), target->web_contents());
}
bool WebContents::IsDevToolsFocused() { return false; }

WebContents* WebContents::GetFocusedWebContents() {
  for (auto* contents : GetWebContentsList()) {
    if (contents->android_child_surface_ && contents->web_contents() &&
        contents->web_contents()->GetRenderWidgetHostView() &&
        contents->web_contents()->GetRenderWidgetHostView()->HasFocus()) return contents;
  }
  for (auto* contents : GetWebContentsList()) {
    if (!contents->android_child_surface_ && contents->owner_window_ && contents->owner_window_->IsFocused() &&
        contents->web_contents() && contents->type_ == Type::kBrowserWindow)
      return contents;
  }
  return nullptr;
}

void WebContents::SetAndroidContextIsolation(bool isolated) {
  android_context_isolation_ = isolated;
  auto prefs = web_contents()->GetOrCreateWebPreferences();
  prefs.context_isolation = isolated;
  web_contents()->SetWebPreferences(prefs);
}
void WebContents::SetOwnerWindow(NativeWindow* window) {
  CHECK(!owner_window_ || !window || owner_window_.get() == window);
  owner_window_ = window ? window->GetWeakPtr() : base::WeakPtr<NativeWindow>();
  type_ = (window || android_child_surface_) ? Type::kBrowserWindow : Type::kRemote;
  // The title menu and edge-effect policy also apply when movement is disabled.
  web_contents()->SetSupportsDraggableRegions(window || android_child_surface_);
  if (window) {
    auto prefs = web_contents()->GetOrCreateWebPreferences();
    prefs.context_isolation = android_context_isolation_;
    prefs.node_integration = false;
    prefs.node_integration_in_sub_frames = false;
    prefs.webview_tag = false;
    web_contents()->SetWebPreferences(prefs);
  }
}
v8::Local<v8::Value> WebContents::GetOwnerBrowserWindow(v8::Isolate* isolate) {
  auto* owner = BaseWindow::FromNativeWindow(owner_window_.get());
  return owner ? v8::Local<v8::Value>(owner->GetWrapper()) : v8::Null(isolate);
}
v8::Local<v8::Value> WebContents::GetLastWebPreferences(v8::Isolate* isolate) const {
  auto preferences = gin_helper::Dictionary::CreateEmpty(isolate);
  preferences.Set("sandbox", android_sandbox_);
  preferences.Set("contextIsolation", android_context_isolation_);
  preferences.Set("nodeIntegration", false);
  // Android accepts the request as a no-op and reports the effective policy.
  preferences.Set("experimentalFeatures", false);
  preferences.Set("offscreen", false);
  preferences.Set("disableDialogs", android_disable_dialogs_);
  preferences.Set("safeDialogs", android_safe_dialogs_);
  preferences.Set("safeDialogsMessage", android_safe_dialogs_message_);
  if (android_preload_path_) preferences.Set("preload", android_preload_path_->value());
  return preferences.GetHandle();
}
std::string WebContents::GetType() const {
  return type_ == Type::kBrowserWindow ? "window" : "remote";
}
content::RenderFrameHost* WebContents::MainFrame() const {
  return web_contents()->GetPrimaryMainFrame();
}
void WebContents::SetNextChildWebPreferences(const gin_helper::Dictionary prefs) {
  electromux::ValidatePopupPreferences(this, prefs);
}
void WebContents::DidOpenRequestedURL(content::WebContents* child, content::RenderFrameHost* opener,
    const GURL&, const content::Referrer&, WindowOpenDisposition, ui::PageTransition, bool, bool) {
  electromux::TrackPopup(web_contents(), child, opener);
}

bool WebContents::IsActiveAndroidDocumentFrame(content::RenderFrameHost* frame) const {
  return frame && frame->IsRenderFrameLive() && frame->IsActive() &&
         CanUseAndroidFrameApi(frame->GetMainFrame()) &&
         content::WebContents::FromRenderFrameHost(frame) == web_contents();
}

void WebContents::Undo() {
  web_contents()->Undo();
}

void WebContents::Redo() {
  web_contents()->Redo();
}

void WebContents::Delete() {
  web_contents()->Delete();
}

void WebContents::Cut() {
  web_contents()->Cut();
}

void WebContents::Copy() {
  web_contents()->Copy();
}

void WebContents::Paste() {
  web_contents()->Paste();
}

void WebContents::PasteAndMatchStyle() {
  web_contents()->PasteAndMatchStyle();
}

void WebContents::SelectAll() {
  web_contents()->SelectAll();
}

bool WebContents::CanUseAndroidFrameApi(content::RenderFrameHost* frame) const {
  return type_ == Type::kBrowserWindow && !destroying_ &&
         (android_child_surface_ || (owner_window_ && !owner_window_->IsClosed())) && web_contents() &&
         web_contents()->GetPrimaryMainFrame() == frame;
}
void WebContents::UpdateAndroidDraggableRegions(
    const std::vector<blink::mojom::DraggableRegionPtr>& regions) {
  auto* frame = web_contents() ? web_contents()->GetPrimaryMainFrame() : nullptr;
  if (!frame || !frame->IsRenderFrameLive() || !CanUseAndroidFrameApi(frame)) return;
  std::vector<int> drag;
  const auto mask = DraggableRegionsToSkRegion(regions);
  for (SkRegion::Iterator it(mask); !it.done(); it.next()) {
    const auto& r = it.rect();
    drag.insert(drag.end(), {r.left(), r.top(), r.right(), r.bottom()});
  }
  std::vector<int> title;
  for (const auto& region : regions) {
    if (!region->draggable) continue;
    const auto& r = region->bounds;
    title.insert(title.end(), {r.x(), r.y(), r.right(), r.bottom()});
  }
  electromux::SetWindowDraggableRegions(android_child_surface_ ? android_child_surface_ : owner_window_->surface_id(), drag, title);
}
void WebContents::ClearAndroidDraggableRegions() {
  if (android_child_surface_ || owner_window_)
    electromux::SetWindowDraggableRegions(android_child_surface_ ? android_child_surface_ : owner_window_->surface_id(), {}, {});
}
bool WebContents::BeginAndroidRendererRecovery(base::TerminationStatus status, int exit_code) {
  if (type_ != Type::kBrowserWindow || destroying_ || !owner_window_ ||
      owner_window_->IsClosed())
    return false;
  ClearAndroidDraggableRegions();
  android_exit_status_ = status;
  android_exit_code_ = exit_code;
  if (android_recovering_) return true;
  CancelDialogs(web_contents(), false);
  android_recovering_ = true;
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(host_context_.Get(isolate));
  load_url_promises_.DidStopLoading(true);
  WebFrameMain::DestroyAllForWebContents(web_contents());
  return true;
}
void WebContents::NotifyAndroidRendererGone(NativeWindow* owner, bool crashed) {
  if (owner_window_.get() != owner || destroying_ || owner->IsClosed() || android_gone_posted_)
    return;
  if (!android_recovering_)
    BeginAndroidRendererRecovery(base::TERMINATION_STATUS_NORMAL_TERMINATION, 0);
  android_gone_posted_ = true;
  auto status = android_exit_status_;
  if (status == base::TERMINATION_STATUS_NORMAL_TERMINATION ||
      status == base::TERMINATION_STATUS_STILL_RUNNING)
    status = crashed ? base::TERMINATION_STATUS_PROCESS_CRASHED
                     : base::TERMINATION_STATUS_PROCESS_WAS_KILLED;
  content::GetUIThreadTaskRunner({})->PostTask(FROM_HERE,
      base::BindOnce(&WebContents::EmitRenderProcessGone, GetWeakPtr(), status, android_exit_code_));
}
bool WebContents::RebindAndroidHost(content::WebContents* replacement,
                                    NativeWindow* owner) {
  if (!android_recovering_ || destroying_ || !web_contents() || !replacement ||
      owner_window_.get() != owner || owner->IsClosed() || From(replacement) ||
      replacement->GetBrowserContext() != web_contents()->GetBrowserContext())
    return false;
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(host_context_.Get(isolate));
  // AW retains both native owners. Transfer only the stable Electron identity;
  // old native IPC receivers remain attached to the old contents until teardown.
  replacement->GetController().CopyStateFrom(&web_contents()->GetController(), false);
  WebFrameMain::DestroyAllForWebContents(web_contents());
  web_contents()->RemoveUserData(kElectronApiWebContentsKey);
  Observe(replacement);
  replacement->SetUserData(kElectronApiWebContentsKey,
      std::make_unique<UserDataLink>(GetWeakPtr()));
  SetOwnerWindow(owner);
  // Java publishes its new view before this task drains handler-requested loads.
  content::GetUIThreadTaskRunner({})->PostTask(FROM_HERE,
      base::BindOnce(&WebContents::FinishAndroidRendererRecovery, GetWeakPtr()));
  return true;
}
void WebContents::FinishAndroidRendererRecovery() {
  android_recovering_ = false;
  android_gone_posted_ = false;
  auto pending = std::move(android_recovery_navigations_);
  for (auto& navigate : pending) {
    if (destroying_ || !owner_window_ || owner_window_->IsClosed()) break;
    std::move(navigate).Run();
  }
}
void WebContents::RenderFrameCreated(content::RenderFrameHost* frame) {
  // Match Electron's speculative-frame filter before accessing public lifecycle
  // state. AW retains its embedder setup; Electron renderer services are separate.
  auto* impl = static_cast<content::RenderFrameHostImpl*>(frame);
  if (impl->lifecycle_state() ==
      content::RenderFrameHostImpl::LifecycleStateImpl::kSpeculative)
    return;
  if (frame->GetLifecycleState() != content::RenderFrameHost::LifecycleState::kActive)
    return;
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(host_context_.Get(isolate));
  auto details = gin_helper::Dictionary::CreateEmpty(isolate);
  details.SetGetter("frame", frame);
  Emit("frame-created", details);
}
void WebContents::RenderFrameDeleted(content::RenderFrameHost* frame) {
  if (auto* web_frame = WebFrameMain::FromRenderFrameHost(frame)) {
    if (web_frame->frame_token_ == frame->GetGlobalFrameToken())
      web_frame->MarkRenderFrameDisposed();
  }
}
void WebContents::RenderFrameHostChanged(content::RenderFrameHost*,
                                        content::RenderFrameHost* new_host) {
  if (auto* frame = WebFrameMain::FromFrameTreeNodeId(new_host->GetFrameTreeNodeId()))
    frame->UpdateRenderFrameHost(new_host);
}
void WebContents::FrameDeleted(content::FrameTreeNodeId id) {
  if (auto* frame = WebFrameMain::FromFrameTreeNodeId(id))
    frame->Destroyed();
}
v8::Local<v8::Promise> WebContents::LoadURL(gin::Arguments* args,
                                          const std::string& url_string) {
  auto promise = load_url_promises_.Add(args->isolate(), url_string);
  GURL url(url_string);
  if (!url.is_valid() || url.spec().size() > url::kMaxURLChars) {
    EmitLoadFailure(net::ERR_INVALID_URL, net::ErrorToShortString(net::ERR_INVALID_URL), url, true);
    return promise;
  }
  auto options = gin_helper::Dictionary::CreateEmpty(args->isolate());
  if (args->GetNext(&options) && !options.IsEmptyObject()) {
    EmitLoadFailure(net::ERR_NOT_IMPLEMENTED, net::ErrorToShortString(net::ERR_NOT_IMPLEMENTED), url, true);
    return promise;
  }
  if (!PostNavigationInRendererTeardown(
          base::BindOnce(&WebContents::StartAndroidURL, GetWeakPtr(), url)))
    StartAndroidURL(url);
  return promise;
}
void WebContents::StartAndroidURL(const GURL& url) {
  auto weak_this = GetWeakPtr();
  if (web_contents() && web_contents()->NeedToFireBeforeUnloadOrUnloadEvents())
    pending_unload_url_ = url;
  int surface = android_child_surface_;
  if (!surface && owner_window_ && !owner_window_->IsClosed()) surface = owner_window_->surface_id();
  if (destroying_ || !surface || !electromux::LoadWindowSurfaceURL(surface, url.spec()))
    EmitLoadFailure(net::ERR_FAILED, net::ErrorToShortString(net::ERR_FAILED), url, true);
  // Match upstream LoadURLWithParams, including its synchronous destruction guard.
  if (weak_this && web_contents())
    NotifyUserActivation();
}

void WebContents::EmitLoadFailure(int code, const std::string& description,
                                 const GURL& url, bool main_frame) {
  load_url_promises_.DidFailLoad(code, description, url.possibly_invalid_spec(), main_frame);
  Emit("did-fail-load", code, description, url.possibly_invalid_spec(), main_frame);
}
void WebContents::ReadyToCommitNavigation(content::NavigationHandle* handle) {
  auto* frame = handle->GetRenderFrameHost();
  if (type_ != Type::kBrowserWindow || destroying_ ||
      (!android_child_surface_ && (!owner_window_ || owner_window_->IsClosed())) || !handle->IsInPrimaryMainFrame() ||
      !frame || !frame->IsRenderFrameLive() ||
      content::WebContents::FromRenderFrameHost(frame) != web_contents())
    return;
  // A committing cross-process frame can still be speculative. Authorize its
  // actual navigation/owner, not equality to the old committed primary frame.
  auto prefs = web_contents()->GetOrCreateWebPreferences();
  prefs.context_isolation = android_context_isolation_;
  prefs.node_integration = false;
  prefs.node_integration_in_sub_frames = false;
  prefs.webview_tag = false;
  web_contents()->SetWebPreferences(prefs);
  const auto& url = handle->GetURL();
  const auto& base = handle->GetBaseURLForDataURL();
  bool data_with_base = handle->GetNetErrorCode() == net::OK &&
                        url.SchemeIs("data") && base.is_valid();
  SendRendererStartupData(frame, data_with_base ? base : url,
                          handle->GetOriginToCommit().value_or(url::Origin()));
}
void WebContents::DidStartNavigation(content::NavigationHandle* handle) {
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(host_context_.Get(isolate));
  load_url_promises_.DidStartNavigation(handle->GetURL().possibly_invalid_spec(),
      handle->IsSameDocument(), handle->IsInMainFrame());
}
void WebContents::DidFinishNavigation(content::NavigationHandle* handle) {
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(host_context_.Get(isolate));
  if (!handle->HasCommitted()) return;
  if (handle->IsInPrimaryMainFrame() && !handle->IsSameDocument())
    ClearAndroidDraggableRegions();
  if (!handle->IsErrorPage() && handle->IsInPrimaryMainFrame() && handle->GetNavigationEntry() &&
      (handle->GetPageTransition() & ui::PAGE_TRANSITION_FORWARD_BACK)) {
    auto weak = GetWeakPtr();
    NotifyPageTitleUpdated(handle->GetNavigationEntry(), handle->IsSameDocument());
    if (!weak || destroying_) return;
  }
  if (handle->IsSameDocument() && !handle->IsErrorPage()) {
    load_url_promises_.DidNavigateInPage();
  } else if (handle->IsErrorPage() && handle->GetNetErrorCode() != net::ERR_ABORTED) {
    EmitLoadFailure(handle->GetNetErrorCode(), net::ErrorToShortString(handle->GetNetErrorCode()),
        handle->GetURL(), handle->IsInMainFrame());
  }
}
void WebContents::DOMContentLoaded(content::RenderFrameHost* frame) {
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(host_context_.Get(isolate));
  auto weak_this = GetWeakPtr();
  if (auto* web_frame = WebFrameMain::FromRenderFrameHost(frame))
    web_frame->DOMContentLoaded();
  if (!weak_this || frame->GetParent()) return;
  Emit("dom-ready");
}
void WebContents::DidFinishLoad(content::RenderFrameHost* frame, const GURL&) {
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(host_context_.Get(isolate));
  bool main_frame = !frame->GetParent();
  auto weak_this = GetWeakPtr();
  Emit("did-frame-finish-load", main_frame,
      frame->GetProcess()->GetID().GetUnsafeValue(), frame->GetRoutingID());
  if (main_frame && weak_this && web_contents()) {
    load_url_promises_.DidFinishLoad();
    Emit("did-finish-load");
  }
}
void WebContents::DidFailLoad(content::RenderFrameHost* frame, const GURL& url, int code) {
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(host_context_.Get(isolate));
  EmitLoadFailure(code, net::ErrorToShortString(code), url, !frame->GetParent());
}
void WebContents::DidStartLoading() {
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(host_context_.Get(isolate));
  Emit("did-start-loading");
}
void WebContents::DidStopLoading() {
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(host_context_.Get(isolate));
  auto* frame = web_contents() ? web_contents()->GetPrimaryMainFrame() : nullptr;
  base::AutoReset<bool> teardown(&in_renderer_teardown_,
      !frame || !frame->GetProcess()->IsInitializedAndNotDead());
  load_url_promises_.DidStopLoading(in_renderer_teardown_);
  Emit("did-stop-loading");
}
void WebContents::SetZoomLevel(double level) {
  if (android_child_surface_) electromux::WindowPageZoom(android_child_surface_, level, true);
  else if (owner_window_) electromux::WindowPageZoom(owner_window_->surface_id(), level, true);
}
double WebContents::GetZoomLevel() const {
  if (android_child_surface_) return electromux::WindowPageZoom(android_child_surface_, 0, false);
  return owner_window_ ? electromux::WindowPageZoom(owner_window_->surface_id(), 0, false) : 0;
}
void WebContents::SetZoomFactor(gin_helper::ErrorThrower thrower, double factor) {
  if (factor < std::numeric_limits<double>::epsilon()) {
    thrower.ThrowError("'zoomFactor' must be a double greater than 0.0");
    return;
  }
  SetZoomLevel(blink::ZoomFactorToZoomLevel(factor));
}
double WebContents::GetZoomFactor() const {
  return blink::ZoomLevelToZoomFactor(GetZoomLevel());
}
void WebContents::FillObjectTemplate(v8::Isolate* isolate, v8::Local<v8::ObjectTemplate> templ) {
  gin::InvokerOptions options;
  options.holder_is_first_argument = true;
  options.holder_type = GetClassName();
  templ->Set(gin::StringToSymbol(isolate, "isDestroyed"),
      gin::CreateFunctionTemplate(isolate,
          base::BindRepeating(&gin_helper::Destroyable::IsDestroyed), options));
  gin_helper::ObjectTemplateBuilder(isolate, templ)
      .SetMethod<&WebContents::CloseAndroidContents>("close")
      .SetMethod<&WebContents::Destroy>("destroy")
      .SetMethod<&WebContents::Send>("send")
      .SetMethod<&WebContents::SendInternal>("_sendInternal")
      .SetMethod<&WebContents::SetIgnoreMenuShortcuts>("setIgnoreMenuShortcuts")
      .SetMethod<&WebContents::SetZoomLevel>("setZoomLevel")
      .SetMethod<&WebContents::GetZoomLevel>("getZoomLevel")
      .SetProperty<&WebContents::GetZoomLevel, &WebContents::SetZoomLevel>("zoomLevel")
      .SetMethod<&WebContents::SetZoomFactor>("setZoomFactor")
      .SetMethod<&WebContents::GetZoomFactor>("getZoomFactor")
      .SetProperty<&WebContents::GetZoomFactor, &WebContents::SetZoomFactor>("zoomFactor")
      .SetMethod<&WebContents::GetURL>("getURL")
      .SetMethod<&WebContents::GetTitle>("getTitle")
      .SetMethod<&WebContents::GetOwnerBrowserWindow>("getOwnerBrowserWindow")
      .SetMethod<&WebContents::SetNextChildWebPreferences>("_setNextChildWebPreferences")
      .SetMethod<&WebContents::GetLastWebPreferences>("getLastWebPreferences")
      .SetMethod<&WebContents::GetType>("getType")
      .SetMethod<&WebContents::SetAndroidContextMenuObserved>("_setAndroidContextMenuObserved")
      .SetMethod<&WebContents::Undo>("undo")
      .SetMethod<&WebContents::Redo>("redo")
      .SetMethod<&WebContents::Delete>("delete")
      .SetMethod<&WebContents::Cut>("cut")
      .SetMethod<&WebContents::Copy>("copy")
      .SetMethod<&WebContents::Paste>("paste")
      .SetMethod<&WebContents::PasteAndMatchStyle>("pasteAndMatchStyle")
      .SetMethod<&WebContents::SelectAll>("selectAll")
      .SetMethod<&WebContents::Focus>("focus")
      .SetMethod<&electromux::PrepareDevToolsFrontend>("_prepareAndroidDevTools")
      .SetMethod<&WebContents::CreateAndroidInspectorView>("_createAndroidInspectorView")
      .SetMethod<&WebContents::ConnectAndroidDevTools>("_connectAndroidDevTools")
      .SetMethod<&WebContents::IsDevToolsFocused>("isDevToolsFocused")
      .SetProperty("mainFrame", &WebContents::MainFrame)
      .SetMethod<&WebContents::DownloadURL>("downloadURL")
      .SetMethod<&WebContents::LoadURL>("loadURL")
      .SetMethod<&WebContents::Reload>("reload")
      .SetMethod<&WebContents::ReloadIgnoringCache>("reloadIgnoringCache")
      .SetMethod<&WebContents::IsLoadingMainFrame>("isLoadingMainFrame")
      .SetMethod<&WebContents::ExecuteJavaScriptInRenderer>("_executeJavaScript")
      .SetMethod<&WebContents::CanGoBack>("_canGoBack")
      .SetMethod<&WebContents::GoBack>("_goBack")
      .SetMethod<&WebContents::CanGoForward>("_canGoForward")
      .SetMethod<&WebContents::GoForward>("_goForward")
      .SetMethod<&WebContents::CanGoToOffset>("_canGoToOffset")
      .SetMethod<&WebContents::GoToOffset>("_goToOffset")
      .SetMethod<&WebContents::GoToIndex>("_goToIndex")
      .SetMethod<&WebContents::GetActiveIndex>("_getActiveIndex")
      .SetMethod<&WebContents::GetNavigationEntryAtIndex>(
          "_getNavigationEntryAtIndex")
      .SetMethod<&WebContents::GetHistoryLength>("_historyLength")
      .SetMethod<&WebContents::RemoveNavigationEntryAtIndex>(
          "_removeNavigationEntryAtIndex")
      .SetMethod<&WebContents::GetHistory>("_getHistory")
      .SetMethod<&WebContents::ClearHistory>("_clearHistory")
      .SetMethod<&WebContents::RestoreHistory>("_restoreHistory")
      .SetProperty<&WebContents::Debugger>("debugger")
      .SetProperty("session", &WebContents::session);
}
}  // namespace electron::api

namespace {
void InitializeWebContents(v8::Local<v8::Object> exports, v8::Local<v8::Value>,
                           v8::Local<v8::Context> context, void*) {
  auto* isolate = v8::Isolate::GetCurrent();
  gin_helper::Dictionary(isolate, exports).Set("WebContents",
      electron::api::WebContents::GetConstructor(isolate, context));
  electron::api::InstallWebContentsLookupBindings(isolate, exports);
}
}  // namespace
NODE_LINKED_BINDING_CONTEXT_AWARE(electron_browser_web_contents, InitializeWebContents)

namespace electron::api {
void WebContents::BeforeUnloadDialogCancelled() {
  if (owner_window_) WindowList::WindowCloseCancelled(owner_window_.get());
}
void WebContents::Destroy() {
  auto runner = base::SingleThreadTaskRunner::GetCurrentDefault();
  if (android_child_surface_) {
    runner->PostTask(FROM_HERE, base::BindOnce(&electromux::DestroyChildPane, android_child_surface_));
  } else if (owner_window_) {
    runner->PostTask(FROM_HERE, base::BindOnce(&NativeWindow::CloseImmediately, owner_window_));
  }
}

void WebContents::RenderViewDeleted(content::RenderViewHost* host) {
  if (!js_initialized_ || destroying_) return;
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  auto context = host_context_.Get(isolate);
  v8::Context::Scope scope(context);
  gin_helper::NodeEntryScope callbacks(context, context->Global());
  auto weak = GetWeakPtr();
  int id = host->GetProcess()->GetID().GetUnsafeValue();
  bool current = web_contents()->GetRenderViewHost() == host;
  Emit("render-view-deleted", id);
  if (current && weak && !destroying_) Emit("current-render-view-deleted", id);
}

void WebContents::CloseAndroidContents(gin::Arguments* args) {
  if (args->Length()) {
    args->ThrowTypeError("Android close options are unavailable");
    return;
  }
  if (android_child_surface_) {
    electromux::DestroyChildPane(android_child_surface_);
  } else if (owner_window_) {
    owner_window_->Close();
  }
}
void WebContents::CloseContents(content::WebContents* source) {
  if (source != web_contents() || !CanUseAndroidFrameApi(source->GetPrimaryMainFrame())) return;
  auto owner = owner_window_;
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  auto context = host_context_.Get(isolate);
  v8::Context::Scope context_scope(context);
  gin_helper::NodeEntryScope callbacks(context, context->Global());
  int pane = android_child_surface_;
  Emit("close");
  if (pane) base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&electromux::DestroyChildPane, pane));
  else if (owner && !owner->IsClosed()) owner->CloseImmediately();
}
}  // namespace electron::api
