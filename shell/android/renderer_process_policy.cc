// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/renderer_process_policy.h"
#include "content/public/common/url_constants.h"
#include "shell/android/app_scheme.h"
#include "shell/android/popup_window.h"
#include "shell/browser/api/electron_api_session.h"
#include "shell/browser/net/proxying_url_loader_factory.h"
#include "shell/browser/javascript_environment.h"
#include "services/network/public/cpp/url_loader_factory_builder.h"
#include "shell/browser/protocol_registry.h"
#include "shell/browser/api/electron_api_protocol.h"
#include <map>
#include "android_webview/browser/aw_content_browser_client.h"
#include "base/command_line.h"
#include "base/no_destructor.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/render_process_host.h"
#include "content/public/browser/site_instance.h"
#include "content/public/browser/web_contents.h"
#include "content/browser/site_instance_impl.h"  // nogncheck: explicit embedder process allocation.
#include "content/public/browser/process_allocation_context.h"
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/browser/api/electron_api_app.h"
#include "shell/common/options_switches.h"
#include "shell/common/node_bindings.h"
namespace electromux {
namespace {
std::optional<bool> creation_policy;
android_webview::AwBrowserContext* creation_profile = nullptr;
auto& Policies() {
  static base::NoDestructor<std::map<content::ChildProcessId, bool>> policies;
  return *policies;
}
class HostBrowserClient : public android_webview::AwContentBrowserClient {
 public:
  explicit HostBrowserClient(android_webview::AwFeatureListCreator* creator)
      : AwContentBrowserClient(creator) {}
  // Independent AW WebContents must not reuse a process with another launch
  // policy. Keep reuse within an existing SiteInstance, not across windows.
  void GetAdditionalWebUISchemes(std::vector<std::string>* schemes) override {
    AwContentBrowserClient::GetAdditionalWebUISchemes(schemes);
    schemes->push_back(content::kChromeDevToolsScheme);
  }
  std::string GetDefaultDownloadName() override { return "download"; }
  bool MayReuseHost(content::RenderProcessHost*) override { return false; }
  void OnWebContentsCreated(content::WebContents* contents) override {
    AwContentBrowserClient::OnWebContentsCreated(contents);
    auto id = contents->GetPrimaryMainFrame()->GetProcess()->GetID();
    auto [it, inserted] = Policies().try_emplace(id, creation_policy.value_or(true));
    CHECK(inserted || it->second == creation_policy.value_or(true));
  }
  bool ShouldUseSpareRenderProcessHost(content::BrowserContext*, const GURL&,
      std::optional<SpareProcessRefusedByEmbedderReason>& reason) override {
    reason = SpareProcessRefusedByEmbedderReason::DefaultDisabled;
    return false;
  }
  void RegisterPendingSiteInstance(content::RenderFrameHost* current,
                                   content::SiteInstance* pending) override {
    auto* contents = content::WebContents::FromRenderFrameHost(current);
    auto* wrapper = electron::api::WebContents::From(contents);
    bool sandboxed = !wrapper || wrapper->GetAndroidSandbox();
    auto* process = static_cast<content::SiteInstanceImpl*>(pending)->GetOrCreateProcess(
        content::ProcessAllocationContext{content::ProcessAllocationSource::kEmbedder});
    auto id = process->GetID();
    auto [it, inserted] = Policies().try_emplace(id, sandboxed);
    // A launched process's privilege can never change with a navigation.
    CHECK(inserted || it->second == sandboxed);
  }
  void WillCreateURLLoaderFactory(
    content::BrowserContext* browser_context,
    content::RenderFrameHost* frame,
    int render_process_id,
    URLLoaderFactoryType type,
    const url::Origin& request_initiator,
    const net::IsolationInfo& isolation_info,
    std::optional<int64_t> navigation_id,
    ukm::SourceIdObj ukm_source_id,
    network::URLLoaderFactoryBuilder& factory_builder,
    mojo::PendingRemote<network::mojom::TrustedURLLoaderHeaderClient>*
        header_client,
    bool* bypass_redirect_checks,
    bool* disable_secure_dns,
    network::mojom::URLLoaderFactoryOverridePtr* factory_override,
    scoped_refptr<base::SequencedTaskRunner> navigation_response_task_runner,
    bool is_for_network_service) override {
    AwContentBrowserClient::WillCreateURLLoaderFactory(browser_context, frame, render_process_id,
        type, request_initiator, isolation_info, navigation_id, ukm_source_id, factory_builder,
        header_client, bypass_redirect_checks, disable_secure_dns, factory_override,
        std::move(navigation_response_task_runner), is_for_network_service);
    if (!frame || !electron::api::WebContents::From(content::WebContents::FromRenderFrameHost(frame)))
      return;
    auto* cell = electron::api::Session::FromBrowserContext(browser_context);
    if (!cell || !cell->Get()) return;
    auto* isolate = electron::JavascriptEnvironment::GetIsolate();
    v8::HandleScope handles(isolate);
    auto wrapper = cell->Get()->GetWrapper(isolate).ToLocalChecked();
    v8::Context::Scope scope(wrapper->GetCreationContextChecked(isolate));
    auto* web_request = cell->Get()->WebRequest(isolate);
    auto [receiver, target] = factory_builder.Append();
    mojo::PendingReceiver<network::mojom::TrustedURLLoaderHeaderClient> headers;
    if (header_client && !header_client->is_valid())
      headers = header_client->InitWithNewPipeAndPassReceiver();
    new electron::ProxyingURLLoaderFactory(web_request, render_process_id, frame->GetRoutingID(),
        &next_request_id_, navigation_id, std::move(receiver), std::move(target),
        std::move(headers), type);
  }
  uint64_t next_request_id_ = 0;

  bool CanCreateWindow(
    content::RenderFrameHost* opener,
    const GURL& opener_url,
    const GURL& opener_top_level_frame_url,
    const url::Origin& source_origin,
    content::mojom::WindowContainerType container_type,
    const GURL& target_url,
    const content::Referrer& referrer,
    const std::string& frame_name,
    WindowOpenDisposition disposition,
    const blink::mojom::WindowFeatures& features,
    const std::string& raw_features,
    const scoped_refptr<network::ResourceRequestBody>& body,
    bool user_gesture,
    bool opener_suppressed,
    bool* no_javascript_access) override {
    if (!AwContentBrowserClient::CanCreateWindow(opener, opener_url, opener_top_level_frame_url,
            source_origin, container_type, target_url, referrer, frame_name, disposition, features,
            raw_features, body, user_gesture, opener_suppressed, no_javascript_access))
      return false;
    return AllowPopup(opener, target_url, frame_name, raw_features, disposition, referrer,
                      !opener_suppressed && !body);
  }
  bool IsHandledURL(const GURL& url) override {
    return (!DesktopScheme().empty() && url.SchemeIs(DesktopScheme())) ||
           AwContentBrowserClient::IsHandledURL(url);
  }

  mojo::PendingRemote<network::mojom::URLLoaderFactory> CreateNonNetworkNavigationURLLoaderFactory(
      const std::string& scheme, content::FrameTreeNodeId node) override {
    if (scheme == url::kFileScheme ||
        (!DesktopScheme().empty() && scheme == DesktopScheme() &&
         !electron::api::GetStandardSchemes().empty())) {
      auto* contents = content::WebContents::FromFrameTreeNodeId(node);
      if (contents && electron::api::WebContents::From(contents)) {
        auto* registry = electron::ProtocolRegistry::FromBrowserContext(contents->GetBrowserContext());
        if (registry) {
          auto factory = registry->CreateNonNetworkNavigationURLLoaderFactory(scheme);
          if (factory) return factory;
        }
      }
    }
    return AwContentBrowserClient::CreateNonNetworkNavigationURLLoaderFactory(scheme, node);
  }

  void RegisterNonNetworkSubresourceURLLoaderFactories(int process, int frame,
      const std::optional<url::Origin>& origin, NonNetworkURLLoaderFactoryMap* factories) override {
    AwContentBrowserClient::RegisterNonNetworkSubresourceURLLoaderFactories(process, frame, origin, factories);
    auto* host = content::RenderFrameHost::FromID(process, frame);
    if (!host) return;
    auto* contents = content::WebContents::FromRenderFrameHost(host);
    if (!contents || !electron::api::WebContents::From(contents)) return;
    auto* registry = electron::ProtocolRegistry::FromBrowserContext(contents->GetBrowserContext());
    if (!registry) return;
    // Only replace an existing file factory for local documents. Preserve
    // WebView's access decisions and Electron's file protocol fuse.
    auto file = factories->find(url::kFileScheme);
    if (file != factories->end() && origin && origin->scheme() == url::kFileScheme) {
      auto loader = registry->CreateNonNetworkNavigationURLLoaderFactory(url::kFileScheme);
      if (loader) file->second = std::move(loader);
    }
    const auto& scheme = DesktopScheme();
    if (scheme.empty() || !origin || origin->scheme() != scheme ||
        electron::api::GetStandardSchemes().empty()) return;
    auto factory = registry->CreateRegisteredFactory(scheme);
    if (factory) factories->emplace(scheme, std::move(factory));
  }
  void AppendExtraCommandLineSwitches(base::CommandLine* command, int process_id) override {
    AwContentBrowserClient::AppendExtraCommandLineSwitches(command, process_id);
    command->AppendSwitch("electromux-overscroll-after-movement");
    if (!DesktopScheme().empty()) {
      command->AppendSwitchASCII(kShellSchemeSwitch, DesktopScheme());
      command->AppendSwitchASCII(electron::switches::kFetchSchemes, DesktopScheme());
    }
    auto id = content::ChildProcessId::FromUnsafeValue(process_id);
    auto found = Policies().find(id);
    if (found != Policies().end() && !found->second) {
      command->AppendSwitchPath("electromux-resources-path", electron::GetResourcesPath());
      command->AppendSwitch("no-sandbox");
      command->AppendSwitchASCII("electromux-unsandboxed-renderer", "1");
      command->AppendSwitchPath(electron::switches::kAppPath, electron::api::App::Get()->GetAppPath());
    }
  }
};
}
ScopedRendererCreationPolicy::ScopedRendererCreationPolicy(bool sandboxed, android_webview::AwBrowserContext* profile)
    : reset_(&creation_policy, sandboxed), profile_reset_(&creation_profile, profile) {}
android_webview::AwBrowserContext* ScopedRendererCreationPolicy::Profile() {
  return creation_profile;
}
ScopedRendererCreationPolicy::~ScopedRendererCreationPolicy() = default;
std::unique_ptr<android_webview::AwContentBrowserClient> CreateHostBrowserClient(
    android_webview::AwFeatureListCreator* creator) {
  return std::make_unique<HostBrowserClient>(creator);
}
bool IsAndroidFrameSandboxed(content::RenderFrameHost* frame) {
  auto it = Policies().find(frame->GetProcess()->GetID());
  return it == Policies().end() || it->second;
}
bool IsAndroidContentsSandboxed(content::WebContents* contents) {
  auto* wrapper = electron::api::WebContents::From(contents);
  return !wrapper || wrapper->GetAndroidSandbox();
}
}
