// Copyright (c) 2014 GitHub, Inc.
// Use of this source code is governed by the MIT license that can be
// found in the LICENSE file.
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/browser/api/electron_api_web_frame_main.h"
#include "shell/browser/api/web_contents_identity.h"
#include "v8/include/v8-function.h"
#include "content/public/browser/devtools_agent_host.h"
#include "content/public/browser/web_contents.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/handle.h"
#include "shell/common/gin_converters/std_converter.h"
namespace {
using electron::api::WebContents;
using electron::api::WebFrameMain;
using electron::api::GetAllWebContents;
gin_helper::Handle<WebContents> WebContentsFromID(v8::Isolate* isolate,
                                                  int32_t id) {
  WebContents* contents = WebContents::FromID(id);
  return contents ? gin_helper::CreateHandle(isolate, contents)
                  : gin_helper::Handle<WebContents>();
}

gin_helper::Handle<WebContents> WebContentsFromFrame(v8::Isolate* isolate,
                                                     WebFrameMain* web_frame) {
  content::RenderFrameHost* rfh = web_frame->render_frame_host();
  content::WebContents* source = content::WebContents::FromRenderFrameHost(rfh);
  WebContents* contents = WebContents::From(source);
  return contents ? gin_helper::CreateHandle(isolate, contents)
                  : gin_helper::Handle<WebContents>();
}

gin_helper::Handle<WebContents> WebContentsFromDevToolsTargetID(
    v8::Isolate* isolate,
    std::string target_id) {
  auto agent_host = content::DevToolsAgentHost::GetForId(target_id);
  WebContents* contents =
      agent_host ? WebContents::From(agent_host->GetWebContents()) : nullptr;
  return contents ? gin_helper::CreateHandle(isolate, contents)
                  : gin_helper::Handle<WebContents>();
}

std::vector<gin_helper::Handle<WebContents>> GetAllWebContentsAsV8(
    v8::Isolate* isolate) {
  std::vector<gin_helper::Handle<WebContents>> list;
  for (auto iter = base::IDMap<WebContents*>::iterator(&GetAllWebContents());
       !iter.IsAtEnd(); iter.Advance()) {
    list.push_back(gin_helper::CreateHandle(isolate, iter.GetCurrentValue()));
  }
  return list;
}

}  // namespace
namespace electron::api {
void InstallWebContentsLookupBindings(v8::Isolate* isolate, v8::Local<v8::Object> exports) {
  gin_helper::Dictionary dict(isolate, exports);
  dict.SetMethod<&WebContentsFromID>("fromId");
  dict.SetMethod<&WebContentsFromFrame>("fromFrame");
  dict.SetMethod<&WebContentsFromDevToolsTargetID>("fromDevToolsTargetId");
  dict.SetMethod<&GetAllWebContentsAsV8>("getAllWebContents");
}
}  // namespace electron::api
