// Copyright 2017 The Chromium Authors
// Use of this source code is governed by a BSD-style license.
#ifndef ELECTRON_SHELL_ANDROID_WEB_REQUEST_INFO_H_
#define ELECTRON_SHELL_ANDROID_WEB_REQUEST_INFO_H_
#include "content/public/browser/global_routing_id.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/mojom/url_response_head.mojom.h"

namespace electromux::request_types {
// Android WebView builds without extensions. Keep the network metadata consumed
// by Electron's listeners, using Chromium's WebRequestInfo classification.
enum class WebRequestResourceType : uint8_t {
  MAIN_FRAME,
  SUB_FRAME,
  STYLESHEET,
  SCRIPT,
  IMAGE,
  FONT,
  OBJECT,
  XHR,
  PING,
  CSP_REPORT,
  MEDIA,
  WEB_SOCKET,
  WEB_TRANSPORT,
  WEBBUNDLE,

  OTHER,  // The type is unknown, or differs from all the above.
};

struct WebRequestInfo {
  WebRequestInfo(uint64_t id, content::GlobalRenderFrameHostId frame,
                 const network::ResourceRequest& request);
  ~WebRequestInfo();
  uint64_t id;
  GURL url;
  content::GlobalRenderFrameHostId global_id;
  std::string method;
  std::optional<url::Origin> initiator;
  WebRequestResourceType web_request_type;
  scoped_refptr<net::HttpResponseHeaders> response_headers;
  int response_code = -1;
  std::string response_ip;
  bool response_from_cache = false;
  void AddResponseInfoFromResourceResponse(const network::mojom::URLResponseHead& response);
};
}  // namespace electromux::request_types
#endif
