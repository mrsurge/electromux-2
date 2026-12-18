// Copyright (c) 2014 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_web_contents.h"
#include "base/command_line.h"
#include "base/environment.h"
#include "base/functional/bind.h"
#include "base/strings/strcat.h"
#include "content/public/browser/browser_thread.h"
#include "content/public/browser/web_contents.h"
#include "shell/browser/api/electron_api_app.h"
#include "shell/browser/javascript_environment.h"
#include "shell/common/gin_converters/base_converter.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/event.h"
#include "shell/common/gin_helper/event_emitter_caller.h"
#include "shell/common/node_includes.h"
namespace electron::api {
void WebContents::PrimaryMainFrameRenderProcessGone(
    base::TerminationStatus status) {
#if BUILDFLAG(IS_ANDROID)
  // AW has the authoritative Android crash classification after content's
  // early notification, which can report clean-exit for an actual crash.
  if (BeginAndroidRendererRecovery(status, web_contents()->GetCrashedErrorCode()))
    return;
#endif
  // This fires while RenderProcessHostImpl is still notifying observers of
  // the process death. Emit asynchronously so app code (e.g. a synchronous
  // reload() in the handler) can't re-launch the renderer from inside that
  // loop, which trips a CHECK in extensions::RendererStartupHelper. The exit
  // code is captured now because a navigation in the interim could reset it.
  content::GetUIThreadTaskRunner({})->PostTask(
      FROM_HERE, base::BindOnce(&WebContents::EmitRenderProcessGone,
                                weak_factory_.GetWeakPtr(), status,
                                web_contents()->GetCrashedErrorCode()));
}

void WebContents::EmitRenderProcessGone(base::TerminationStatus status,
                                        int exit_code) {
  v8::Isolate* const isolate = JavascriptEnvironment::GetIsolate();
  v8::HandleScope handle_scope(isolate);
#if BUILDFLAG(IS_ANDROID)
  v8::Context::Scope host_context(host_context_.Get(isolate));
#endif
  auto details = gin_helper::Dictionary::CreateEmpty(isolate);
  details.Set("reason", status);
  details.Set("exitCode", exit_code);

  v8::Local<v8::Object> wrapper;
  v8::Local<v8::Object> app;
  if (!GetWrapper(isolate).ToLocal(&wrapper) ||
      !App::Get()->GetWrapper(isolate).ToLocal(&app)) {
    return;
  }
  v8::Local<v8::Object> event = gin_helper::internal::Event::New(isolate)
                                    ->GetWrapper(isolate)
                                    .ToLocalChecked();
  // app first: it always was the WebContents' first listener. One callback
  // scope around both emits so that ticks and microtasks run once, after
  // both, as when one emit nested the other. The WebContents' own listeners
  // run off the saved wrapper even if an app listener destroyed it, as the
  // rest of an emit in progress did; nothing of |this| is used from here.
  node::CallbackScope callback_scope{isolate, wrapper,
                                     node::async_context{0, 0}};
  gin_helper::EmitEvent(isolate, app, "render-process-gone", event, wrapper,
                        details);
  if (base::Environment::Create()->HasVar("ELECTRON_ENABLE_LOGGING") ||
      base::CommandLine::ForCurrentProcess()->HasSwitch("enable-logging")) {
    // A hint for people debugging renderer crashes.
    v8::Local<v8::Context> context = isolate->GetCurrentContext();
    v8::Local<v8::Value> console;
    if (context->Global()
            ->Get(context, gin::StringToV8(isolate, "console"))
            .ToLocal(&console) &&
        console->IsObject()) {
      gin_helper::CallMethod(
          isolate, console.As<v8::Object>(), "info",
          base::StrCat(
              {"Renderer process ",
               gin::V8ToString(isolate, gin::ConvertToV8(isolate, status)),
               " - see "
               "https://www.electronjs.org/docs/tutorial/"
               "application-debugging for potential debugging "
               "information."}));
    }
  }
  gin_helper::EmitEvent(isolate, wrapper, "render-process-gone", event,
                        details);
}

}  // namespace electron::api
