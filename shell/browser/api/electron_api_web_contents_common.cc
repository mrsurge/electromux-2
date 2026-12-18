// Copyright (c) 2014 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/browser/api/electron_api_session.h"
#include "shell/browser/api/web_contents_identity.h"
#include "base/no_destructor.h"
#include "content/public/browser/web_contents.h"
#include "components/input/native_web_keyboard_event.h"
#include "content/public/browser/keyboard_event_processing_result.h"
#include "shell/common/gin_converters/content_converter.h"
#include "base/strings/utf_string_conversions.h"
#include "content/public/browser/navigation_entry.h"
#if BUILDFLAG(IS_ANDROID)
#include "shell/browser/api/electron_api_base_window.h"
#include "shell/browser/native_window.h"
#include "shell/browser/javascript_environment.h"
#include "shell/common/gin_helper/node_entry_scope.h"
#endif
namespace electron::api {
void WebContents::NotifyPageTitleUpdated(
    const content::NavigationEntry* entry,
    bool from_same_document_history_navigation) {
#if BUILDFLAG(IS_ANDROID)
  if (!js_initialized_ || destroying_) return;
  auto* isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  auto context = host_context_.Get(isolate);
  v8::Context::Scope scope(context);
  gin_helper::NodeEntryScope callbacks(context, context->Global());
#endif
  std::u16string final_title;
  bool explicit_set = true;
  if (entry) {
    const auto& title = entry->GetTitle();
    const auto& url = entry->GetURL();
    if (url.SchemeIsFile() && title.empty()) {
      final_title = base::UTF8ToUTF16(url.ExtractFileName());
      explicit_set = false;
    } else {
      final_title = title;
    }
  } else {
    final_title = web_contents()->GetTitle();
  }
#if BUILDFLAG(IS_ANDROID)
  auto weak = GetWeakPtr();
  if (!android_child_surface_) {
    if (auto* window = BaseWindow::FromNativeWindow(owner_window_.get()))
      window->OnAndroidPageTitleUpdated(final_title, explicit_set,
                                        from_same_document_history_navigation);
  }
  if (!weak || destroying_) return;
#else
  observers_.Notify(&ExtendedWebContentsObserver::OnPageTitleUpdated,
                    final_title, explicit_set,
                    from_same_document_history_navigation);
#endif
  Emit("page-title-updated", final_title, explicit_set);
}

void WebContents::TitleWasSet(content::NavigationEntry* entry) {
  NotifyPageTitleUpdated(entry, false);
}


content::KeyboardEventProcessingResult WebContents::PreHandleKeyboardEvent(
    content::WebContents* source,
    const input::NativeWebKeyboardEvent& event) {
// Android does not instantiate the desktop exclusive-access manager.
#if !BUILDFLAG(IS_ANDROID)
  if (exclusive_access_manager_.HandleUserKeyEvent(event))
    return content::KeyboardEventProcessingResult::HANDLED;
#endif

  if (event.GetType() == blink::WebInputEvent::Type::kRawKeyDown ||
      event.GetType() == blink::WebInputEvent::Type::kKeyUp) {
    // For backwards compatibility, pretend that `kRawKeyDown` events are
    // actually `kKeyDown`.
    input::NativeWebKeyboardEvent tweaked_event(event);
    if (event.GetType() == blink::WebInputEvent::Type::kRawKeyDown)
      tweaked_event.SetType(blink::WebInputEvent::Type::kKeyDown);
    bool prevent_default = Emit("before-input-event", tweaked_event);
    if (prevent_default) {
      return content::KeyboardEventProcessingResult::HANDLED;
    }
  }

  return content::KeyboardEventProcessingResult::NOT_HANDLED;
}

bool WebContents::ShouldIgnoreMenuShortcutsFor(
    content::WebContents* const source) {
  const auto* source_contents = From(source);
  return source_contents && source_contents->ignore_menu_shortcuts_;
}

void WebContents::SetIgnoreMenuShortcuts(const bool ignore) {
  ignore_menu_shortcuts_ = ignore;
}

v8::Local<v8::Value> WebContents::Session(v8::Isolate* isolate) {
  v8::Local<v8::Object> wrapper;
  if (!session_->GetWrapper(isolate).ToLocal(&wrapper)) {
    return v8::Null(isolate);
  }
  return v8::Local<v8::Value>::New(isolate, wrapper);
}

UserDataLink::UserDataLink(base::WeakPtr<WebContents> contents) : web_contents(contents) {}
UserDataLink::~UserDataLink() = default;
const void* kElectronApiWebContentsKey = &kElectronApiWebContentsKey;
base::IDMap<WebContents*>& GetAllWebContents() {
  static base::NoDestructor<base::IDMap<WebContents*>> s_all_web_contents;
  return *s_all_web_contents;
}
gin::DeprecatedWrapperInfo WebContents::kWrapperInfo = {
    gin::kEmbedderNativeGin};

WebContents* WebContents::From(content::WebContents* web_contents) {
  if (!web_contents)
    return nullptr;
  auto* data = static_cast<UserDataLink*>(
      web_contents->GetUserData(kElectronApiWebContentsKey));
  return data ? data->web_contents.get() : nullptr;
}

WebContents* WebContents::FromID(int32_t id) {
  return GetAllWebContents().Lookup(id);
}

std::list<WebContents*> WebContents::GetWebContentsList() {
  std::list<WebContents*> list;
  for (auto iter = base::IDMap<WebContents*>::iterator(&GetAllWebContents());
       !iter.IsAtEnd(); iter.Advance()) {
    list.push_back(iter.GetCurrentValue());
  }
  return list;
}

GURL WebContents::GetURL() const {
  return web_contents()->GetLastCommittedURL();
}

std::u16string WebContents::GetTitle() const {
  return web_contents()->GetTitle();
}

const char* WebContents::GetTypeName() {
  return GetClassName();
}

void WebContents::WillBeDestroyed() {
  ClearWeak();
}
}  // namespace electron::api
