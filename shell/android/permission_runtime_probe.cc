// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/permission_runtime_probe.h"
#include "android_webview/browser/aw_browser_context.h"
#include "base/functional/bind.h"
#include "base/no_destructor.h"
#include "base/notreached.h"
#include "content/public/browser/permission_request_description.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "shell/android/permission_manager.h"
#include "shell/android/session_services.h"
#include "shell/browser/javascript_environment.h"
#include "shell/common/gin_converters/value_converter.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/promise.h"
#include "shell/common/node_includes.h"
#include "url/origin.h"

void _register_electromux_permission_probe();
namespace {
struct ProbeState {
  int checks = 0;
  int request_callbacks = 0;
  bool saw_current_document = false;
  bool saw_audio_details = false;
  std::optional<content::GlobalRenderFrameHostId> frame;
  std::string mode = "none";
};
ProbeState& State() {
  static base::NoDestructor<ProbeState> state;
  return *state;
}
electromux::AndroidPermissionManager& Manager() {
  return electromux::AndroidSessionServices::GetOrCreate(
      android_webview::AwBrowserContext::GetDefault())->permissions();
}
auto Descriptor(blink::mojom::PermissionName name) {
  auto descriptor = blink::mojom::PermissionDescriptor::New();
  descriptor->name = name;
  return descriptor;
}
std::string StatusName(blink::mojom::PermissionStatus status) {
  switch (status) {
    case blink::mojom::PermissionStatus::GRANTED: return "granted";
    case blink::mojom::PermissionStatus::DENIED: return "denied";
    case blink::mojom::PermissionStatus::ASK: return "prompt";
  }
  NOTREACHED();
}
// Native fixture predicates only; this does not expose Session's JS handler
// until its real WebContents callback conversion is integrated.
void Configure(gin_helper::ErrorThrower thrower, const std::string& mode) {
  if (mode != "none" && mode != "allow" && mode != "deny-sensors") {
    thrower.ThrowTypeError("Unknown permission probe mode");
    return;
  }
  auto& state = State();
  state.mode = mode;
  state.checks = 0;
  state.saw_current_document = false;
  state.saw_audio_details = false;
  if (mode == "none") {
    Manager().SetPermissionCheckHandler({});
    return;
  }
  Manager().SetPermissionCheckHandler(base::BindRepeating(
      [](const std::string& mode, content::WebContents* contents, blink::PermissionType permission,
             const GURL&, const base::Value& details) {
        auto& state = State();
        ++state.checks;
        const auto& values = details.GetDict();
        if (contents && values.FindBool("isMainFrame").value_or(false) &&
            values.FindString("requestingUrl")) {
          state.saw_current_document = true;
          state.frame = contents->GetPrimaryMainFrame()->GetGlobalId();
        }
        if (permission == blink::PermissionType::AUDIO_CAPTURE) {
          const auto* media_type = values.FindString("mediaType");
          state.saw_audio_details |= media_type && *media_type == "audio";
        }
        return mode != "deny-sensors" || permission != blink::PermissionType::SENSORS;
      }, mode));
}
base::DictValue GetState() {
  auto& manager = Manager();
  const GURL origin("https://electromux-permission.test/");
  base::DictValue result;
  result.Set("sensors", StatusName(manager.GetPermissionStatus(
      Descriptor(blink::mojom::PermissionName::SENSORS), origin, origin)));
  result.Set("notifications", StatusName(manager.GetPermissionStatus(
      Descriptor(blink::mojom::PermissionName::NOTIFICATIONS), origin, origin)));
  result.Set("audio", StatusName(manager.GetPermissionStatus(
      Descriptor(blink::mojom::PermissionName::AUDIO_CAPTURE), origin, origin)));
  result.Set("mode", State().mode);
  result.Set("checks", State().checks);
  result.Set("requestCallbacks", State().request_callbacks);
  result.Set("sawCurrentDocument", State().saw_current_document);
  result.Set("sawAudioDetails", State().saw_audio_details);
  return result;
}
v8::Local<v8::Promise> TestRequests(v8::Isolate* isolate) {
  gin_helper::Promise<base::DictValue> promise(isolate);
  auto handle = promise.GetHandle();
  auto* frame = State().frame ? content::RenderFrameHost::FromID(*State().frame) : nullptr;
  if (!frame || !frame->IsActive() || frame->GetBrowserContext() !=
      android_webview::AwBrowserContext::GetDefault()) {
    promise.RejectWithErrorMessage("No live diagnostic renderer frame");
    return handle;
  }
  std::vector<blink::mojom::PermissionDescriptorPtr> descriptors;
  descriptors.push_back(Descriptor(blink::mojom::PermissionName::SENSORS));
  descriptors.push_back(Descriptor(blink::mojom::PermissionName::MIDI));
  descriptors.push_back(Descriptor(blink::mojom::PermissionName::NOTIFICATIONS));
  content::PermissionRequestDescription description(std::move(descriptors), false,
                                                   frame->GetLastCommittedOrigin().GetURL());
  Manager().RequestPermissionsFromCurrentDocument(frame, description, base::BindOnce(
      [](gin_helper::Promise<base::DictValue> promise,
         const std::vector<content::PermissionResult>& results) {
        ++State().request_callbacks;
        base::ListValue statuses;
        for (const auto& result : results) statuses.Append(StatusName(result.status));
        base::DictValue report;
        report.Set("results", std::move(statuses));
        report.Set("callbacks", 1);
        promise.Resolve(report);
      }, std::move(promise)));
  return handle;
}
void Initialize(v8::Local<v8::Object> exports, v8::Local<v8::Value>,
                v8::Local<v8::Context>, void*) {
  gin_helper::Dictionary dictionary(electron::JavascriptEnvironment::GetIsolate(), exports);
  dictionary.SetMethod("configure", &Configure);
  dictionary.SetMethod("getState", &GetState);
  dictionary.SetMethod("testRequests", &TestRequests);
}
}  // namespace
NODE_LINKED_BINDING_CONTEXT_AWARE(electromux_permission_probe, Initialize)
namespace electromux {
void RegisterPermissionRuntimeProbe() { _register_electromux_permission_probe(); }
}
