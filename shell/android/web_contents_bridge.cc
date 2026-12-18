// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/web_contents_bridge.h"
#include "shell/android/menu_bridge.h"
#include "components/input/native_web_keyboard_event.h"
#include "content/public/browser/keyboard_event_processing_result.h"
#include <vector>
#include "android_webview/browser/aw_contents.h"
#include "android_webview/browser/aw_web_contents_delegate.h"
#include "android_webview/browser/aw_javascript_dialog_manager.h"
#include "base/no_destructor.h"
#include "content/public/browser/browser_thread.h"
#include "content/public/browser/web_contents.h"
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/handle.h"
#include "shell/common/node_includes.h"
namespace electromux {
namespace {
node::Environment* g_environment = nullptr;
class ManagedDialogs final : public content::JavaScriptDialogManager {
 public:
  void RunJavaScriptDialog(content::WebContents* contents,
      content::RenderFrameHost* frame, content::JavaScriptDialogType type,
      const std::u16string& message, const std::u16string& default_prompt,
      DialogClosedCallback callback, bool* suppressed) override {
    auto* wrapper = electron::api::WebContents::From(contents);
    if (!wrapper) { std::move(callback).Run(false, std::u16string()); return; }
    wrapper->RunJavaScriptDialog(contents, frame, type, message, default_prompt,
                                std::move(callback), suppressed);
  }
  void RunBeforeUnloadDialog(content::WebContents* contents, content::RenderFrameHost* frame,
      bool reload, DialogClosedCallback callback) override {
    auto* wrapper = electron::api::WebContents::From(contents);
    if (!wrapper) { std::move(callback).Run(false, std::u16string()); return; }
    wrapper->RunBeforeUnloadDialog(contents, frame, reload, std::move(callback));
  }
  void CancelDialogs(content::WebContents* contents, bool reset) override {
    if (auto* wrapper = electron::api::WebContents::From(contents))
      wrapper->CancelDialogs(contents, reset);
  }
};
auto& Contents() {
  static base::NoDestructor<std::vector<base::WeakPtr<content::WebContents>>> contents;
  return *contents;
}
void Attach(content::WebContents* contents) {
  if (!g_environment)
    return;
  auto* isolate = g_environment->isolate();
  v8::HandleScope handles(isolate);
  v8::Context::Scope context(g_environment->context());
  node::CallbackScope callbacks(isolate, g_environment->process_object(), {0, 0});
  auto* delegate = contents->GetDelegate();
  auto first = electron::api::WebContents::ForAndroidHost(isolate, contents);
  auto second = electron::api::WebContents::ForAndroidHost(isolate, contents);
  CHECK_EQ(first.get(), second.get());
  CHECK_EQ(delegate, contents->GetDelegate());
  CHECK(android_webview::AwContents::FromWebContents(contents));
}
v8::Local<v8::Array> GetWrappers(v8::Isolate* isolate) {
  auto list = electron::api::WebContents::GetWebContentsList();
  auto array = v8::Array::New(isolate, list.size());
  uint32_t index = 0;
  for (auto* contents : list)
    array->Set(isolate->GetCurrentContext(), index++, contents->GetWrapper(isolate).ToLocalChecked()).Check();
  return array;
}
void Initialize(v8::Local<v8::Object> exports, v8::Local<v8::Value>,
                v8::Local<v8::Context>, void*) {
  auto* isolate = v8::Isolate::GetCurrent();
  gin_helper::Dictionary dictionary(isolate, exports);
  dictionary.SetMethod("getWrappers", &GetWrappers);
  dictionary.SetMethod("collectGarbage", base::BindRepeating([](v8::Isolate* isolate) {
    isolate->LowMemoryNotification();
  }));
}
}
void ObserveHostWebContents(content::WebContents* contents) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  CHECK(android_webview::AwContents::FromWebContents(contents));
  std::erase_if(Contents(), [](const auto& value) { return !value; });
  bool found = false;
  for (const auto& value : Contents())
    found |= value.get() == contents;
  if (!found)
    Contents().push_back(contents->GetWeakPtr());
  Attach(contents);
}
void EnableHostWebContents(node::Environment* environment) {
  CHECK(!g_environment);
  g_environment = environment;
  for (const auto& contents : Contents())
    if (contents) Attach(contents.get());
}
}  // namespace electromux
NODE_LINKED_BINDING_CONTEXT_AWARE(electromux_web_contents_probe, electromux::Initialize)
void _register_electromux_web_contents_probe();
namespace electromux {
void RegisterWebContentsProbe() {
  android_webview::AwWebContentsDelegate::SetKeyboardHandlersForEmbedder(
      [](content::WebContents* contents, const input::NativeWebKeyboardEvent& event) {
        auto* wrapper = electron::api::WebContents::From(contents);
        if (!g_environment || !wrapper || !wrapper->CanUseAndroidFrameApi(contents->GetPrimaryMainFrame()))
          return content::KeyboardEventProcessingResult::NOT_HANDLED;
        auto weak = contents->GetWeakPtr();
        auto* isolate = g_environment->isolate();
        v8::HandleScope handles(isolate);
        v8::Context::Scope context(g_environment->context());
        node::CallbackScope callbacks(isolate, g_environment->process_object(), {0, 0});
        // Android combines keydown/character delivery; normalize only the
        // Electron callback copy to its desktop raw-keydown entry convention.
        input::NativeWebKeyboardEvent key(event);
        if (key.GetType() == blink::WebInputEvent::Type::kKeyDown)
          key.SetType(blink::WebInputEvent::Type::kRawKeyDown);
        auto result = wrapper->PreHandleKeyboardEvent(contents, key);
        if (!weak || result == content::KeyboardEventProcessingResult::HANDLED)
          return content::KeyboardEventProcessingResult::HANDLED;
        return HandleAndroidMenuAccelerator(contents, event, false)
            ? content::KeyboardEventProcessingResult::NOT_HANDLED_IS_SHORTCUT : result;
      },
      [](content::WebContents* contents, const input::NativeWebKeyboardEvent& event) {
        return HandleAndroidMenuAccelerator(contents, event, true);
      });
  android_webview::AwWebContentsDelegate::SetCloseHandlersForEmbedder(
      [](content::WebContents* contents, bool proceed, bool* fire_unload) {
        auto* wrapper = electron::api::WebContents::From(contents);
        if (!wrapper || !wrapper->CanUseAndroidFrameApi(contents->GetPrimaryMainFrame()))
          return false;
        wrapper->BeforeUnloadFired(contents, proceed, fire_unload);
        return true;
      },
      [](content::WebContents* contents) {
        auto* wrapper = electron::api::WebContents::From(contents);
        if (!wrapper || !wrapper->CanUseAndroidFrameApi(contents->GetPrimaryMainFrame()))
          return false;
        wrapper->CloseContents(contents);
        return true;
      });
  android_webview::AwWebContentsDelegate::SetContextMenuHandlerForEmbedder(
      [](content::RenderFrameHost& frame, const content::ContextMenuParams& params) {
        auto* wrapper = electron::api::WebContents::From(
            content::WebContents::FromRenderFrameHost(&frame));
        return wrapper && wrapper->HandleContextMenu(frame, params);
      });
  android_webview::AwJavaScriptDialogManager::SetEmbedderResolver(
      [](content::WebContents* contents) -> content::JavaScriptDialogManager* {
        auto* wrapper = electron::api::WebContents::From(contents);
        if (!wrapper || !wrapper->CanUseAndroidFrameApi(contents->GetPrimaryMainFrame()))
          return nullptr;
        static base::NoDestructor<ManagedDialogs> manager;
        return manager.get();
      });
  android_webview::AwWebContentsDelegate::SetDraggableRegionsObserverForEmbedder(
      [](content::WebContents* contents,
         const std::vector<blink::mojom::DraggableRegionPtr>& regions) {
        auto* wrapper = electron::api::WebContents::From(contents);
        if (wrapper) wrapper->UpdateAndroidDraggableRegions(regions);
      });
  _register_electromux_web_contents_probe();
}
}
