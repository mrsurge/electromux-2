// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root
// LICENSE file.
#include "shell/android/child_view.h"

#include <algorithm>
#include <map>
#include "base/files/file_path.h"
#include "base/no_destructor.h"
#include "android_webview/browser/aw_contents.h"
#include "content/browser/renderer_host/frame_tree_node.h"  // nogncheck
#include "content/browser/renderer_host/render_frame_host_impl.h"  // nogncheck
#include "content/browser/renderer_host/render_frame_host_manager.h"  // nogncheck
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/site_instance.h"
#include "content/public/browser/web_contents.h"
#include "shell/android/renderer_process_policy.h"
#include "shell/android/session_partition.h"
#include "shell/android/window_surface_jni.h"
#include "shell/browser/api/electron_api_base_window.h"
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/browser/native_window.h"
#include "shell/common/gin_converters/gfx_converter.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/error_thrower.h"
#include "shell/common/gin_helper/event_emitter.h"
#include "shell/common/gin_helper/event_emitter_template.h"
#include "shell/common/gin_helper/handle.h"
#include "shell/common/gin_helper/object_template_builder.h"
#include "shell/common/node_includes.h"

namespace electromux {
namespace {
using electron::api::BaseWindow;
using electron::api::WebContents;
class Pane;
WebContents* inspector_opener = nullptr;
auto& Panes() {
  static base::NoDestructor<std::map<int, Pane*>> panes;
  return *panes;
}
class Pane : public gin_helper::EventEmitter<Pane> {
 public:
  ~Pane() override { Panes().erase(id_); }
  static v8::Local<v8::FunctionTemplate> Template(v8::Isolate* isolate) {
    static base::NoDestructor<v8::Global<v8::FunctionTemplate>> cached;
    if (cached->IsEmpty())
      cached->Reset(
          isolate, gin_helper::CreateConstructorTemplate<Pane>(
                       isolate, base::BindRepeating(&Pane::New),
                       gin_helper::internal::GetEventEmitterTemplate(isolate)));
    return cached->Get(isolate);
  }
  static gin_helper::WrappableBase* New(gin::Arguments* args) {
    gin_helper::Dictionary options, prefs;
    if (args->Length() && (!args->GetNext(&options) ||
                           (options.Has("webPreferences") &&
                            !options.Get("webPreferences", &prefs)))) {
      args->ThrowTypeError("Invalid WebContentsView options");
      return nullptr;
    }
    android_webview::AwBrowserContext* profile = nullptr;
    std::optional<base::FilePath> preload;
    WebContents* target = inspector_opener;
    base::AutoReset<WebContents*> consume_opener(&inspector_opener, nullptr);
    if (!options.IsEmptyObject()) {
      if (options.Has("webContents")) {
        args->ThrowTypeError("Adopting existing webContents is unavailable");
        return nullptr;
      }
      if (options.Has("webPreferences")) {
        auto ctx = args->isolate()->GetCurrentContext();
        v8::Local<v8::Array> keys;
        if (!prefs.GetHandle()->GetOwnPropertyNames(ctx).ToLocal(&keys))
          return nullptr;
        for (uint32_t i = 0; i < keys->Length(); ++i) {
          v8::Local<v8::Value> k;
          std::string key;
          if (!keys->Get(ctx, i).ToLocal(&k) ||
              !gin::ConvertFromV8(args->isolate(), k, &key))
            return nullptr;
          v8::Local<v8::Value> value;
          if (!prefs.Get(key, &value))
            return nullptr;
          if (key == "partition") {
            std::string partition;
            if (!value->IsString() || !gin::ConvertFromV8(args->isolate(), value, &partition) ||
                !(profile = electromux::ResolvePartition(partition))) {
              args->ThrowTypeError("Android requires a persistent session partition");
              return nullptr;
            }
            continue;
          }
          if (key == "preload" && value->IsString()) {
            std::string path;
            prefs.Get(key, &path);
            preload = base::FilePath(path);
            if (preload->IsAbsolute())
              continue;
          }
          if (((key == "sandbox" || key == "contextIsolation") &&
               value->IsTrue()) ||
              (key == "nodeIntegration" && value->IsFalse()))
            continue;
          args->ThrowTypeError("Unsupported Android child webPreference: " +
                               key);
          return nullptr;
        }
      }
    }
    if (target) {
      profile = static_cast<android_webview::AwBrowserContext*>(
          target->web_contents()->GetBrowserContext());
    }
    const bool sandboxed = !target || target->GetAndroidSandbox();
    ScopedRendererCreationPolicy policy(sandboxed, profile);
    const int id = CreateChildPane();
    auto* contents = id ? WindowSurfaceContents(id) : nullptr;
    if (!contents) {
      args->ThrowTypeError("Android child view creation requires an available Activity");
      return nullptr;
    }
    if (target) {
      // A debugger-owned tool uses the inspected frame's SiteInstance and
      // profile. Its DOM can be mounted in the inspector without inheriting
      // the inspector's preload, opening an application popup, or replacing
      // any pending popup on the inspected AwContents.
      auto* frame = target->web_contents()->GetPrimaryMainFrame();
      content::WebContents::CreateParams params(profile, frame->GetSiteInstance());
      params.opener_id = frame->GetGlobalId();
      params.initially_hidden = true;
      auto related = content::WebContents::Create(params);
      auto* expected = related.get();
      auto* blank = android_webview::AwContents::FromWebContents(contents);
      blank->SetPendingWebContentsForPopup(std::move(related));
      if (!BindInspectorPane(id) || WindowSurfaceContents(id) != expected) {
        DestroyChildPane(id);
        args->ThrowTypeError("Unable to bind the inspector guest document");
        return nullptr;
      }
      contents = expected;
      // An initially empty browser-owned document has no pending URL load.
      // Use the same first-script initialization as WebContentsAndroid.
      auto* initial = static_cast<content::RenderFrameHostImpl*>(contents->GetPrimaryMainFrame());
      if (!initial->frame_tree_node()->render_manager()->InitializeMainRenderFrameForImmediateUse()) {
        DestroyChildPane(id);
        args->ThrowTypeError("Unable to initialize the inspector guest frame");
        return nullptr;
      }
    }
    auto wrapper = WebContents::ForAndroidHost(args->isolate(), contents);
    wrapper->SetAndroidChildSurface(id);
    if (target) {
      wrapper->SetAndroidSandbox(sandboxed);
      wrapper->SetAndroidContextIsolation(target->GetAndroidContextIsolation());
    }
    wrapper->SetAndroidPreloadPath(std::move(preload));
    auto* pane = new Pane();
    pane->id_ = id;
    Panes().emplace(id, pane);
    pane->contents_.Reset(args->isolate(), wrapper.ToV8());
    pane->InitWithArgs(args);
    wrapper->InitializeJS(args->isolate());
    return pane;
  }
  static Pane* Root(v8::Isolate* isolate, BaseWindow* window) {
    auto* pane = new Pane();
    pane->owner_ = window->GetAndroidWeakPtr();
    auto object = Template(isolate)
                      ->InstanceTemplate()
                      ->NewInstance(isolate->GetCurrentContext())
                      .ToLocalChecked();
    pane->InitWith(isolate, object);
    return pane;
  }
  void Add(v8::Local<v8::Value> obj,
           std::optional<size_t> index,
           gin::Arguments* args) {
    if (!owner_ || !Template(isolate())->HasInstance(obj)) {
      args->ThrowTypeError("Expected a live content root and WebContentsView");
      return;
    }
    Pane* child = nullptr;
    if (!gin::ConvertFromV8(isolate(), obj, &child) || !child || !child->id_ ||
        !WindowSurfaceContents(child->id_)) {
      args->ThrowTypeError("Expected a live child WebContentsView");
      return;
    }
    size_t pos = std::min(index.value_or(children_.size()), children_.size());
    if (!AttachChildPane(child->id_, owner_->window()->surface_id(), pos)) {
      args->ThrowTypeError("Unable to attach Android child view");
      return;
    }
    if (child->parent_)
      child->parent_->Forget(child);
    pos = std::min(pos, children_.size());
    children_.emplace(children_.begin() + pos, child,
                      v8::Global<v8::Object>(isolate(), obj.As<v8::Object>()));
    child->parent_ = this;
    auto* wrapper = WebContents::From(WindowSurfaceContents(child->id_));
    wrapper->SetOwnerWindow(nullptr);
    wrapper->SetOwnerWindow(owner_->window());
  }
  void ContentsDestroyed() {
    if (parent_)
      parent_->Forget(this);
  }
  void Forget(Pane* child) {
    std::erase_if(children_,
                  [child](const auto& item) { return item.first == child; });
    child->parent_ = nullptr;
  }
  void Remove(v8::Local<v8::Value> obj) {
    if (!Template(isolate())->HasInstance(obj))
      return;
    Pane* child = nullptr;
    if (!gin::ConvertFromV8(isolate(), obj, &child) || !child ||
        child->parent_ != this)
      return;
    DetachChild(child);
  }
  void DetachChild(Pane* child) {
    AttachChildPane(child->id_, 0, 0);
    if (auto* contents = WindowSurfaceContents(child->id_))
      WebContents::From(contents)->SetOwnerWindow(nullptr);
    Forget(child);
  }
  void Release() {
    while (!children_.empty())
      DetachChild(children_.back().first);
    owner_.reset();
  }
  std::vector<v8::Local<v8::Object>> Children() const {
    std::vector<v8::Local<v8::Object>> result;
    for (const auto& entry : children_)
      result.push_back(entry.second.Get(isolate()));
    return result;
  }
  void SetBounds(gfx::Rect rect) {
    bounds_ = rect;
    if (id_)
      ConfigureChildPane(id_, rect.x(), rect.y(), rect.width(), rect.height(),
                         visible_, border_radius_);
  }
  void SetBorderRadius(int radius) {
    border_radius_ = std::max(0, radius);
    SetBounds(bounds_);
  }
  gfx::Rect Bounds() const { return bounds_; }
  void SetVisible(bool value) {
    visible_ = value;
    SetBounds(bounds_);
  }
  bool Visible() const { return visible_; }
  void SetBackgroundColor(std::optional<WrappedSkColor> color) {
    int target = id_;
    if (!target && owner_)
      target = owner_->window()->surface_id();
    if (target)
      SetPaneBackground(target, color ? color->value : SK_ColorWHITE);
  }
  v8::Local<v8::Value> Contents() const {
    if (!contents_.IsEmpty())
      return contents_.Get(isolate());
    if (owner_) {
      if (auto* contents =
              WindowSurfaceContents(owner_->window()->surface_id()))
        return WebContents::From(contents)
            ->GetWrapper(isolate())
            .ToLocalChecked();
    }
    return v8::Null(isolate());
  }
  static void BuildPrototype(v8::Isolate* isolate,
                             v8::Local<v8::FunctionTemplate> tmpl) {
    tmpl->SetClassName(gin::StringToV8(isolate, "WebContentsView"));
    gin_helper::ObjectTemplateBuilder(isolate, tmpl->PrototypeTemplate())
        .SetProperty<&Pane::Contents>("webContents")
        .SetProperty<&Pane::Children>("children")
        .SetMethod<&Pane::Add>("addChildView")
        .SetMethod<&Pane::Remove>("removeChildView")
        .SetMethod<&Pane::SetBounds>("setBounds")
        .SetMethod<&Pane::Bounds>("getBounds")
        .SetMethod<&Pane::SetBackgroundColor>("setBackgroundColor")
        .SetMethod<&Pane::SetBorderRadius>("setBorderRadius")
        .SetMethod<&Pane::SetVisible>("setVisible")
        .SetMethod<&Pane::Visible>("getVisible");
  }

 private:
  int id_ = 0;
  bool visible_ = true;
  int border_radius_ = 0;
  gfx::Rect bounds_;
  base::WeakPtr<BaseWindow> owner_;
  raw_ptr<Pane> parent_ = nullptr;
  std::vector<std::pair<raw_ptr<Pane>, v8::Global<v8::Object>>> children_;
  v8::Global<v8::Value> contents_;
};
struct Root {
  raw_ptr<Pane> pane;
  v8::Global<v8::Object> object;
};
auto& Roots() {
  static base::NoDestructor<std::map<BaseWindow*, Root>> roots;
  return *roots;
}
void Initialize(v8::Local<v8::Object> exports,
                v8::Local<v8::Value>,
                v8::Local<v8::Context> context,
                void*) {
  auto* isolate = v8::Isolate::GetCurrent();
  gin_helper::Dictionary(isolate, exports)
      .Set("WebContentsView",
           Pane::Template(isolate)->GetFunction(context).ToLocalChecked());
}
}  // namespace
v8::Local<v8::Object> RootContentView(v8::Isolate* isolate,
                                      BaseWindow* window) {
  auto& root = Roots()[window];
  if (!root.pane) {
    root.pane = Pane::Root(isolate, window);
    root.object.Reset(isolate, root.pane->GetWrapper());
  }
  return root.object.Get(isolate);
}
v8::Local<v8::Value> CreateInspectorPane(v8::Isolate* isolate, WebContents* target) {
  if (!target->web_contents() ||
      !target->web_contents()->GetPrimaryMainFrame()->IsRenderFrameLive()) {
    gin_helper::ErrorThrower(isolate).ThrowError("Inspector target is no longer live");
    return v8::Undefined(isolate);
  }
  base::AutoReset<WebContents*> scope(&inspector_opener, target);
  auto context = isolate->GetCurrentContext();
  v8::Local<v8::Object> result;
  if (!Pane::Template(isolate)->GetFunction(context).ToLocalChecked()
           ->NewInstance(context).ToLocal(&result)) return v8::Undefined(isolate);
  return result;
}
void ChildContentsDestroyed(int id) {
  auto it = Panes().find(id);
  if (it != Panes().end())
    it->second->ContentsDestroyed();
}
void ReleaseContentView(BaseWindow* window) {
  auto it = Roots().find(window);
  if (it == Roots().end())
    return;
  it->second.pane->Release();
  Roots().erase(it);
}
}  // namespace electromux
NODE_LINKED_BINDING_CONTEXT_AWARE(electron_browser_web_contents_view,
                                  electromux::Initialize)
