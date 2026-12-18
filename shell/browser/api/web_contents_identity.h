// Copyright (c) 2014 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_BROWSER_API_WEB_CONTENTS_IDENTITY_H_
#define ELECTRON_SHELL_BROWSER_API_WEB_CONTENTS_IDENTITY_H_
#include "base/containers/id_map.h"
#include "v8/include/v8-forward.h"
#include "base/memory/weak_ptr.h"
#include "base/supports_user_data.h"
namespace electron::api {
class WebContents;
void InstallWebContentsLookupBindings(v8::Isolate* isolate, v8::Local<v8::Object> exports);
struct UserDataLink : base::SupportsUserData::Data {
  explicit UserDataLink(base::WeakPtr<WebContents> contents);
  ~UserDataLink() override;
  base::WeakPtr<WebContents> web_contents;
};
extern const void* kElectronApiWebContentsKey;
base::IDMap<WebContents*>& GetAllWebContents();
}
#endif
