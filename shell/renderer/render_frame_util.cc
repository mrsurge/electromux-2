// Copyright (c) 2015 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "content/public/renderer/render_frame.h"
#include "third_party/blink/public/web/web_local_frame.h"
#include "v8/include/v8-context.h"
#include "v8/include/v8-object.h"
namespace electron {
content::RenderFrame* GetRenderFrame(v8::Isolate* const isolate,
                                     v8::Local<v8::Object> value) {
  v8::Local<v8::Context> context = value->GetCreationContextChecked(isolate);
  if (context.IsEmpty())
    return nullptr;
  blink::WebLocalFrame* frame = blink::WebLocalFrame::FrameForContext(context);
  if (!frame)
    return nullptr;
  return content::RenderFrame::FromWebFrame(frame);
}

}  // namespace electron
