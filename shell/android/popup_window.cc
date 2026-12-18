// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/popup_window.h"

#include "base/auto_reset.h"
#include "base/memory/raw_ptr.h"
#include "shell/android/renderer_process_policy.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/weak_document_ptr.h"
#include "content/public/browser/web_contents.h"
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/browser/javascript_environment.h"
#include "shell/common/gin_converters/content_converter.h"
#include "shell/common/gin_converters/gurl_converter.h"
#include "shell/common/gin_helper/handle.h"
#include "shell/common/gin_helper/node_entry_scope.h"

namespace electromux {
namespace {
using Wrapper = electron::api::WebContents;
int kPopupKey;

struct Request : base::SupportsUserData::Data {
  content::WeakDocumentPtr opener;
  base::WeakPtr<content::WebContents> child;
  std::string name;
  std::string features;
  std::string disposition;
  content::Referrer referrer;
  GURL url;
  bool approved = false;
};

struct Claim {
  raw_ptr<Wrapper> guest;
  int source;
  bool claimed = false;
  bool adopted = false;
};
Claim* current_claim = nullptr;

Request* Pending(content::WebContents* owner) {
  return owner ? static_cast<Request*>(owner->GetUserData(&kPopupKey)) : nullptr;
}
}  // namespace

bool AllowPopup(content::RenderFrameHost* opener, const GURL& url,
                const std::string& name, const std::string& features,
                WindowOpenDisposition disposition, const content::Referrer& referrer,
                bool supported) {
  auto* owner = content::WebContents::FromRenderFrameHost(opener);
  auto* source = Wrapper::From(owner);
  if (!source || !source->CanUseAndroidFrameApi(owner->GetPrimaryMainFrame()) ||
      !opener->IsActive() || opener->IsNestedWithinFencedFrame() ||
      opener->GetMainFrame() != owner->GetPrimaryMainFrame()) return false;
  supported = supported && IsAndroidFrameSandboxed(opener);
  // AW holds one pending guest per opener. Never overwrite its Electron options.
  if (auto* existing = Pending(owner); existing &&
      existing->opener.AsRenderFrameHostIfValid()) return false;
  auto request = std::make_unique<Request>();
  auto* pending = request.get();
  pending->opener = opener->GetWeakDocumentPtr();
  pending->name = name;
  pending->url = url.is_empty() ? GURL("about:blank") : url;
  pending->referrer = referrer;
  pending->features = features;
  switch (disposition) {
    case WindowOpenDisposition::NEW_FOREGROUND_TAB: pending->disposition = "foreground-tab"; break;
    case WindowOpenDisposition::NEW_BACKGROUND_TAB: pending->disposition = "background-tab"; break;
    case WindowOpenDisposition::NEW_WINDOW:
    case WindowOpenDisposition::NEW_POPUP: pending->disposition = "new-window"; break;
    default: return false;
  }
  auto owner_weak = owner->GetWeakPtr();
  owner->SetUserData(&kPopupKey, std::move(request));
  auto* isolate = electron::JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  auto wrapper = source->GetWrapper(isolate).ToLocalChecked();
  v8::Context::Scope scope(wrapper->GetCreationContextChecked(isolate));
  gin_helper::NodeEntryScope callbacks(isolate->GetCurrentContext(), wrapper);
  v8::TryCatch errors(isolate);
  bool denied = source->Emit("-will-add-new-contents", pending->url, name, features,
                             pending->disposition, referrer, v8::Null(isolate).As<v8::Value>());
  if (!owner_weak || Pending(owner) != pending) return false;
  if (denied || errors.HasCaught() || !supported || !pending->approved ||
      !pending->opener.AsRenderFrameHostIfValid() || !pending->url.IsAboutBlank()) {
    owner->RemoveUserData(&kPopupKey);
    return false;
  }
  return true;
}

void ValidatePopupPreferences(Wrapper* source, const gin_helper::Dictionary& prefs) {
  auto owner = source->web_contents()->GetWeakPtr();
  auto* pending = Pending(owner.get());
  if (!pending) return;
  // Only adopt a sandboxed, isolated blank document. Never accept an option
  // which requires changing process privileges or installing a late preload.
  auto* isolate = electron::JavascriptEnvironment::GetIsolate();
  auto ctx = isolate->GetCurrentContext();
  v8::Local<v8::Array> keys;
  if (!prefs.GetHandle()->GetOwnPropertyNames(ctx).ToLocal(&keys)) return;
  for (uint32_t i = 0; i < keys->Length(); ++i) {
    v8::Local<v8::Value> key, value;
    std::string name;
    if (!keys->Get(ctx, i).ToLocal(&key) || !gin::ConvertFromV8(isolate,key,&name) ||
        !prefs.Get(name,&value)) return;
    if ((name=="sandbox" || name=="contextIsolation") && value->IsTrue()) continue;
    if ((name=="nodeIntegration" || name=="nodeIntegrationInWorker" ||
         name=="nodeIntegrationInSubFrames" || name=="webviewTag" ||
         name=="enableWebSQL") && value->IsFalse()) continue;
    if ((name=="backgroundColor" || name=="transparent") &&
        (value->IsUndefined() || (name=="backgroundColor" && value->IsString()) ||
         (name=="transparent" && value->IsFalse()))) continue;
    return;
  }
  if (owner && Pending(owner.get()) == pending)
    pending->approved = source->GetAndroidSandbox() && source->GetAndroidContextIsolation();
}

void TrackPopup(content::WebContents* owner, content::WebContents* child,
                content::RenderFrameHost* opener) {
  if (auto* request = Pending(owner); request && request->approved &&
      request->opener.AsRenderFrameHostIfValid()==opener && !request->child)
    request->child = child->GetWeakPtr();
}

bool HasPendingPopup(content::WebContents* owner) {
  auto* request = Pending(owner);
  return request && request->child && request->opener.AsRenderFrameHostIfValid();
}

bool PresentPopup(content::WebContents* owner, int source_id) {
  auto data = owner->TakeUserData(&kPopupKey);
  auto* request = static_cast<Request*>(data.get());
  auto* source = Wrapper::From(owner);
  if (!source || !request || !request->child ||
      !request->opener.AsRenderFrameHostIfValid()) return false;
  auto* isolate = electron::JavascriptEnvironment::GetIsolate();
  v8::HandleScope handles(isolate);
  auto wrapper = source->GetWrapper(isolate).ToLocalChecked();
  v8::Context::Scope scope(wrapper->GetCreationContextChecked(isolate));
  gin_helper::NodeEntryScope callbacks(isolate->GetCurrentContext(), wrapper);
  auto guest = Wrapper::ForAndroidHost(isolate, request->child.get());
  Claim claim{guest.get(), source_id};
  base::AutoReset<Claim*> reset(&current_claim, &claim);
  source->Emit("-add-new-contents", guest.ToV8(), request->disposition, false,
               0, 0, 0, 0, request->url, request->name, request->referrer,
               request->features, v8::Null(isolate).As<v8::Value>());
  return claim.adopted;
}

void MarkPopupAdopted() {
  CHECK(current_claim && current_claim->claimed);
  current_claim->adopted = true;
}

int PopupSourceFor(Wrapper* guest) {
  if (!current_claim || current_claim->guest != guest || current_claim->claimed)
    return 0;
  current_claim->claimed = true;
  return current_claim->source;
}
}  // namespace electromux
