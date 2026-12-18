// Copyright (c) 2014 GitHub, Inc.
// Use of this source code is governed by the MIT license that can be
// found in the LICENSE file.
#include "shell/browser/api/electron_api_web_contents.h"
#include "shell/browser/api/electron_api_app.h"
#include "gin/dictionary.h"
#include "shell/common/gin_helper/event.h"
#include "shell/common/gin_helper/event_emitter_caller.h"
#include "shell/common/node_includes.h"
namespace electron::api {
void WebContents::InitializeJS(v8::Isolate* const isolate) {
#if BUILDFLAG(IS_ANDROID)
  if (js_initialized_) return;
  js_initialized_ = true;
#endif
  base::WeakPtr<WebContents> weak_this = GetWeakPtr();
  v8::HandleScope handle_scope(isolate);
  v8::Local<v8::Object> wrapper;
  if (!GetWrapper(isolate).ToLocal(&wrapper))
    return;
  // An own data property, so it stays readable after the WebContents is
  // destroyed.
  wrapper
      ->DefineOwnProperty(isolate->GetCurrentContext(),
                          gin::StringToSymbol(isolate, "id"),
                          v8::Integer::New(isolate, ID()),
                          static_cast<v8::PropertyAttribute>(
                              v8::ReadOnly | v8::DontEnum | v8::DontDelete))
      .Check();
  // 'web-contents-created' used to be emitted from inside _init: same scope.
  node::CallbackScope callback_scope{isolate, wrapper,
                                     node::async_context{0, 0}};
  {
    v8::TryCatch try_catch(isolate);
    gin_helper::CallMethod(isolate, this, "_init");
    if (try_catch.HasCaught())
      node::errors::TriggerUncaughtException(isolate, try_catch);
  }
  v8::Local<v8::Object> app;
  if (!weak_this || !App::Get()->GetWrapper(isolate).ToLocal(&app))
    return;
  v8::Local<v8::Object> event = gin_helper::internal::Event::New(isolate)
                                    ->GetWrapper(isolate)
                                    .ToLocalChecked();
  gin::Dictionary(isolate, event).Set("sender", wrapper);
  gin_helper::EmitEvent(isolate, app, "web-contents-created", event, wrapper);
}

}  // namespace electron::api
