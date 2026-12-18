// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_WEB_CONTENTS_BRIDGE_H_
#define ELECTRON_SHELL_ANDROID_WEB_CONTENTS_BRIDGE_H_
namespace content { class WebContents; }
namespace node { class Environment; }
namespace electromux {
void ObserveHostWebContents(content::WebContents* contents);
void EnableHostWebContents(node::Environment* environment);
void RegisterWebContentsProbe();
}
#endif
