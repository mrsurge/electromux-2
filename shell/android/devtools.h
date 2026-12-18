// Copyright (c) 2026 Electromux contributors. MIT license.
#ifndef ELECTRON_SHELL_ANDROID_DEVTOOLS_H_
#define ELECTRON_SHELL_ANDROID_DEVTOOLS_H_

namespace content {
class WebContents;
}

namespace electromux {
bool PrepareDevToolsFrontend();
void ConnectDevToolsFrontend(content::WebContents* frontend,
                             content::WebContents* inspected);
}
#endif
