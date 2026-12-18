// Copyright (c) 2026 Electromux contributors. MIT license.
#include "shell/android/devtools.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

#include "base/android/apk_assets.h"
#include "base/files/file.h"
#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/strings/string_view_util.h"
#include "base/strings/utf_string_conversions.h"
#include "shell/common/thread_restrictions.h"
#include "content/public/browser/devtools_agent_host.h"
#include "content/public/browser/devtools_agent_host_client.h"
#include "content/public/browser/devtools_frontend_host.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/url_data_source.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_observer.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/web_ui_controller_factory.h"
#include "shell/browser/ui/devtools_ui_bundle_data_source.h"
#include "ui/base/resource/resource_bundle.h"

namespace electromux {
namespace {
constexpr char kDocument[] = "devtools://devtools/bundled/inspector.html";
const int kBindingsKey = 0;

class FrontendUI : public content::WebUIController {
 public:
  explicit FrontendUI(content::WebUI* ui) : WebUIController(ui) {
    ui->SetBindings(content::BindingsPolicySet());
    content::URLDataSource::Add(ui->GetWebContents()->GetBrowserContext(),
                                std::make_unique<electron::BundledDataSource>());
  }
};
class Factory : public content::WebUIControllerFactory {
 public:
  bool UseWebUIForURL(content::BrowserContext*, const GURL& url) override {
    return url == GURL(kDocument);
  }
  content::WebUI::TypeID GetWebUIType(content::BrowserContext* context,
                                      const GURL& url) override {
    return UseWebUIForURL(context, url) ? this : content::WebUI::kNoWebUI;
  }
  std::unique_ptr<content::WebUIController> CreateWebUIControllerForURL(
      content::WebUI* ui, const GURL& url) override {
    if (url != GURL(kDocument)) return {};
    return std::make_unique<FrontendUI>(ui);
  }
};

// Only the designated frontend document receives a Mojo channel. The inspected
// WebContents is chosen by Electron main before navigation to the frontend.
class Bindings : public base::SupportsUserData::Data,
                 public content::WebContentsObserver,
                 public content::DevToolsAgentHostClient {
 public:
  Bindings(content::WebContents* frontend, content::WebContents* target)
      : WebContentsObserver(frontend), target_(target->GetWeakPtr()) {}
  ~Bindings() override { Disconnect(); }

  void ReadyToCommitNavigation(content::NavigationHandle* nav) override {
    if (!nav->IsInPrimaryMainFrame()) return;
    Disconnect();
    if (!target_ || nav->IsErrorPage() || nav->GetURL() != GURL(kDocument)) return;
    host_ = content::DevToolsFrontendHost::Create(
        nav->GetRenderFrameHost(),
        base::BindRepeating(&Bindings::OnMessage, base::Unretained(this)));
  }
  bool IsTrusted() override { return false; }
  bool MayReadLocalFiles() override { return false; }
  bool MayWriteLocalFiles() override { return false; }
  bool MayAttachToRenderFrameHost(content::RenderFrameHost* frame) override {
    return target_ && content::WebContents::FromRenderFrameHost(frame) == target_.get();
  }
  void AgentHostClosed(content::DevToolsAgentHost*) override {
    agent_.reset();
    host_.reset();
  }
  void DispatchProtocolMessage(content::DevToolsAgentHost*,
                               base::span<const uint8_t> bytes) override {
    auto message = base::as_string_view(bytes);
    constexpr size_t kChunk = 64 * 1024;
    if (message.size() <= kChunk) {
      Call("dispatchMessage", base::ListValue().Append(std::string(message)));
      return;
    }
    // The frontend assembles chunks using JavaScript string.length (UTF-16).
    const double units = base::UTF8ToUTF16(message).size();
    for (size_t pos = 0; pos < message.size();) {
      size_t end = std::min(pos + kChunk, message.size());
      while (end < message.size() && (message[end] & 0xc0) == 0x80) --end;
      if (end == pos) return;
      Call("dispatchMessageChunk", base::ListValue()
          .Append(std::string(message.substr(pos, end - pos)))
          .Append(pos ? 0.0 : units));
      pos = end;
    }
  }

 private:
  void Disconnect() {
    host_.reset();
    if (agent_) agent_->DetachClient(this);
    agent_.reset();
  }
  void Call(std::string_view method, base::ListValue args) {
    if (!host_ || web_contents()->GetLastCommittedURL() != GURL(kDocument)) return;
    auto* frame = web_contents()->GetPrimaryMainFrame();
    frame->ExecuteJavaScriptMethod(u"DevToolsAPI", base::ASCIIToUTF16(method),
                                   std::move(args), {});
  }
  void OnMessage(base::DictValue message) {
    if (!target_ || web_contents()->GetLastCommittedURL() != GURL(kDocument)) return;
    const auto* method = message.FindString("method");
    if (!method) return;
    auto* params = message.FindList("params");
    base::DictValue reply;
    if (*method == "dispatchProtocolMessage") {
      if (!params || params->size() != 1 || !(*params)[0].is_string()) return;
      if (!agent_) {
        agent_ = content::DevToolsAgentHost::GetOrCreateFor(target_.get());
        if (!agent_->AttachClient(this)) { agent_.reset(); return; }
      }
      agent_->DispatchProtocolMessage(this, base::as_byte_span((*params)[0].GetString()));
    } else if (*method == "loadNetworkResource") {
      reply.Set("statusCode", 404);
    } else if (*method == "getPreferences") {
      reply = preferences_.Clone();
    } else if (*method == "setPreference" && params && params->size() == 2 &&
               (*params)[0].is_string() && (*params)[1].is_string()) {
      preferences_.Set((*params)[0].GetString(), (*params)[1].GetString());
    } else if (*method == "removePreference" && params && params->size() == 1 &&
               (*params)[0].is_string()) {
      preferences_.Remove((*params)[0].GetString());
    } else if (*method == "loadCompleted") {
      Call("setUseSoftMenu", base::ListValue().Append(true));
    } else if (*method == "requestFileSystems") {
      Call("fileSystemsLoaded", base::ListValue().Append(base::ListValue()));
    }
    if (int id = message.FindInt("id").value_or(0))
      Call("embedderMessageAck", base::ListValue().Append(id).Append(std::move(reply)));
  }
  base::WeakPtr<content::WebContents> target_;
  scoped_refptr<content::DevToolsAgentHost> agent_;
  std::unique_ptr<content::DevToolsFrontendHost> host_;
  base::DictValue preferences_;
};
}  // namespace

bool PrepareDevToolsFrontend() {
  static const bool available = [] {
    electron::ScopedAllowBlockingForElectron allow_blocking;
    base::MemoryMappedFile::Region region;
    base::File file(base::android::OpenApkAsset("assets/electromux_devtools.pak", &region));
    if (!file.IsValid()) return false;
    ui::ResourceBundle::GetSharedInstance().AddDataPackFromFileRegion(
        std::move(file), region, ui::kScaleFactorNone);
    static base::NoDestructor<Factory> factory;
    content::WebUIControllerFactory::RegisterFactory(factory.get());
    return true;
  }();
  return available;
}
void ConnectDevToolsFrontend(content::WebContents* frontend, content::WebContents* inspected) {
  frontend->SetUserData(&kBindingsKey, std::make_unique<Bindings>(frontend, inspected));
}
}  // namespace electromux
