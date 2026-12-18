// Copyright 2012 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in Chromium's LICENSE file. NativeInitializationHook follows
// android_webview/lib/webview_entry_point.cc; embedder extensions are below.

#include <iterator>
#include <string>

#include "shell/renderer/electron_api_service_impl.h"
#include "shell/renderer/electron_sandboxed_renderer_client.h"
#include "shell/renderer/electron_renderer_client.h"
#include "shell/android/renderer_process_policy.h"
#include "shell/android/app_scheme.h"
#include "android_webview/common/aw_content_client.h"
#include "android_webview/browser/aw_content_browser_client.h"
#include "shell/android/node_cli_bootstrap.h"
#include "base/command_line.h"
#include "android_webview/lib/aw_main_delegate.h"
#include "android_webview/renderer/aw_content_renderer_client.h"
#include "base/android/base_jni_init.h"
#include "base/android/library_loader/library_loader_hooks.h"
#include "base/logging.h"
#include "base/notreached.h"
#include "base/process/process_handle.h"
#include "content/public/app/content_jni_onload.h"
#include "content/public/app/content_main.h"
#include "content/public/renderer/render_frame.h"
#include "third_party/blink/public/web/web_local_frame.h"
#if defined(ELECTROMUX_ENABLE_RENDERER_PROBE)
#include "base/memory/weak_ptr.h"
#include "v8/include/v8-context.h"
#include "content/public/renderer/render_frame_observer.h"
#include "gin/converter.h"
#include "mojo/public/cpp/bindings/associated_remote.h"
#include "shell/common/v8_util.h"
#include "third_party/blink/public/common/associated_interfaces/associated_interface_provider.h"
#include "third_party/blink/public/platform/scheduler/web_agent_group_scheduler.h"
#include "third_party/blink/public/web/web_document.h"
#endif

namespace electromux {
namespace {
#if defined(ELECTROMUX_ENABLE_RENDERER_PROBE)
// Test-only native client of the real associated ElectronApiIPC interface.
// No page API is injected. This is not ipcRenderer/preload compatibility.
class FrameIpcProbe final : public content::RenderFrameObserver {
 public:
  explicit FrameIpcProbe(content::RenderFrame* frame)
      : content::RenderFrameObserver(frame) {}

  void DidCreateNewDocument() override {
    weak_factory_.InvalidateWeakPtrs();
    remote_.reset();
  }

  void DidFinishLoad() override {
    auto* frame = render_frame()->GetWebFrame();
    if (!frame->GetDocument().Url().GetString().Utf8().ends_with(
            "#electromux-native-ipc-probe-v1"))
      return;
    remote_.reset();
    render_frame()->GetRemoteAssociatedInterfaces()->GetInterface(&remote_);
    remote_.set_disconnect_handler(base::BindOnce(
        &FrameIpcProbe::Disconnected, weak_factory_.GetWeakPtr()));
    auto* isolate = frame->GetAgentGroupScheduler()->Isolate();
    v8::HandleScope handles(isolate);
    auto context = frame->MainWorldScriptContext();
    if (context.IsEmpty()) return;
    v8::Context::Scope context_scope(context);
    v8::Local<v8::Value> values[] = {
        v8::Integer::New(isolate, base::GetCurrentProcId()),
        gin::StringToV8(isolate, frame->GetLocalFrameToken().ToString())};
    electron::SerializedValue arguments;
    CHECK(electron::SerializeV8Value(
        isolate, v8::Array::New(isolate, values, std::size(values)), &arguments));
    remote_->Message(false, "electromux-probe:message", std::move(arguments));
    for (const char* channel : {"electromux-probe:invoke",
                                "electromux-probe:reject",
                                "electromux-probe:missing"}) {
      v8::Local<v8::Value> number = v8::Integer::New(isolate, 42);
      electron::SerializedValue request;
      CHECK(electron::SerializeV8Value(
          isolate, v8::Array::New(isolate, &number, 1), &request));
      remote_->Invoke(false, channel, std::move(request),
          base::BindOnce(&FrameIpcProbe::Reply, weak_factory_.GetWeakPtr(),
                         std::string(channel)));
    }
  }

  void OnDestruct() override { delete this; }

 private:
  void Reply(std::string channel, electron::SerializedValue reply) {
    auto* frame = render_frame()->GetWebFrame();
    auto* isolate = frame->GetAgentGroupScheduler()->Isolate();
    v8::HandleScope handles(isolate);
    auto context = frame->MainWorldScriptContext();
    if (context.IsEmpty()) return;
    v8::Context::Scope context_scope(context);
    v8::Local<v8::Value> values[] = {
        gin::StringToV8(isolate, channel),
        electron::DeserializeV8Value(isolate, reply)};
    electron::SerializedValue arguments;
    CHECK(electron::SerializeV8Value(
        isolate, v8::Array::New(isolate, values, std::size(values)), &arguments));
    remote_->Message(false, "electromux-probe:ack", std::move(arguments));
    LOG(INFO) << "ElectromuxIpcProbe phase=reply pid=" << base::GetCurrentProcId()
              << " token=" << frame->GetLocalFrameToken().ToString()
              << " channel=" << channel;
  }

  void Disconnected() {
    LOG(INFO) << "ElectromuxIpcProbe phase=disconnected pid="
              << base::GetCurrentProcId() << " token="
              << render_frame()->GetWebFrame()->GetLocalFrameToken().ToString();
  }

  mojo::AssociatedRemote<electron::mojom::ElectronApiIPC> remote_;
  base::WeakPtrFactory<FrameIpcProbe> weak_factory_{this};
};
#endif

// Composition point for the actual Electron renderer services. Always retain
// AW's content settings, observers, navigation and document-start behavior.
class HostRendererClient final : public android_webview::AwContentRendererClient {
 public:
  HostRendererClient() {
    bool unsandboxed = base::CommandLine::ForCurrentProcess()->HasSwitch("electromux-unsandboxed-renderer");
    if (unsandboxed) {
      ConfigureBrowserResources(base::CommandLine::ForCurrentProcess()->GetSwitchValuePath("electromux-resources-path"));
      electron_client_ = std::make_unique<electron::ElectronRendererClient>();
    } else electron_client_ = std::make_unique<electron::ElectronSandboxedRendererClient>();
  }
  void PostIOThreadCreated(base::SingleThreadTaskRunner* runner) override {
    android_webview::AwContentRendererClient::PostIOThreadCreated(runner);
    static_cast<content::ContentRendererClient*>(electron_client_.get())->PostIOThreadCreated(runner);
  }
  void RenderThreadStarted() override {
    android_webview::AwContentRendererClient::RenderThreadStarted();
    static_cast<content::ContentRendererClient*>(electron_client_.get())->RenderThreadStarted();
#if defined(ELECTROMUX_ENABLE_RENDERER_PROBE)
    LOG(INFO) << "ElectromuxAwRenderer phase=thread-start pid="
              << base::GetCurrentProcId();
#endif
  }

  void RenderFrameCreated(content::RenderFrame* frame) override {
#if defined(ELECTROMUX_ENABLE_RENDERER_PROBE)
    RecordFrame("frame-created", frame);
#endif
    android_webview::AwContentRendererClient::RenderFrameCreated(frame);
    static_cast<content::ContentRendererClient*>(electron_client_.get())->RenderFrameCreated(frame);
#if defined(ELECTROMUX_ENABLE_RENDERER_PROBE)
    new FrameIpcProbe(frame);
#endif
  }

  void RunScriptsAtDocumentStart(content::RenderFrame* frame) override {
#if defined(ELECTROMUX_ENABLE_RENDERER_PROBE)
    // Record before AW may run script that detaches the frame.
    RecordFrame("document-start", frame);
#endif
    static_cast<content::ContentRendererClient*>(electron_client_.get())->RunScriptsAtDocumentStart(frame);
    android_webview::AwContentRendererClient::RunScriptsAtDocumentStart(frame);
  }

  void RunScriptsAtDocumentEnd(content::RenderFrame* frame) override {
    static_cast<content::ContentRendererClient*>(electron_client_.get())->RunScriptsAtDocumentEnd(frame);
    android_webview::AwContentRendererClient::RunScriptsAtDocumentEnd(frame);
  }

 private:
  std::unique_ptr<electron::RendererClientBase> electron_client_;
#if defined(ELECTROMUX_ENABLE_RENDERER_PROBE)
  static void RecordFrame(const char* phase, content::RenderFrame* frame) {
    LOG(INFO) << "ElectromuxAwRenderer phase=" << phase
              << " pid=" << base::GetCurrentProcId()
              << " token=" << frame->GetWebFrame()->GetLocalFrameToken().ToString();
  }
#endif
};

class HostContentClient final : public android_webview::AwContentClient {
 public:
  void AddAdditionalSchemes(Schemes* schemes) override {
    AwContentClient::AddAdditionalSchemes(schemes);
    const auto& name = DesktopScheme();
    if (name.empty()) return;
    schemes->standard_schemes.push_back(name);
    schemes->secure_schemes.push_back(name);
    schemes->cors_enabled_schemes.push_back(name);
  }
};

class HostMainDelegate final : public android_webview::AwMainDelegate {
 public:
  content::ContentClient* CreateContentClient() override { return &content_client_; }
  std::unique_ptr<android_webview::AwContentBrowserClient> CreateBrowserClientForEmbedder(
      android_webview::AwFeatureListCreator* creator) override {
    return CreateHostBrowserClient(creator);
  }
  // Retain AW's browser feature-list ownership and initialization.
  // Its browser/GPU clients and other main-delegate behavior stay inherited.
  content::ContentRendererClient* CreateContentRendererClient() override {
    renderer_client_ = std::make_unique<HostRendererClient>();
    return renderer_client_.get();
  }

 private:
  HostContentClient content_client_;
  std::unique_ptr<HostRendererClient> renderer_client_;
};
}  // namespace
}  // namespace electromux

bool NativeInitializationHook(base::android::LibraryProcessType process_type) {
  switch (process_type) {
    case base::android::PROCESS_WEBVIEW:
    case base::android::PROCESS_WEBVIEW_CHILD:
      if (!content::android::OnJNIOnLoadInit()) return false;
      content::SetContentMainDelegate(new electromux::HostMainDelegate());
      return true;
    case base::android::PROCESS_WEBVIEW_NONEMBEDDED:
      return base::android::OnJNIOnLoadInit();
    case base::android::PROCESS_CHILD:
      LOG(FATAL) << "WebView cannot be started with a child process type.";
    case base::android::PROCESS_BROWSER:
      LOG(FATAL) << "WebView cannot be started with a browser process type.";
    default:
      NOTREACHED();
  }
}
