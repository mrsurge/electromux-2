// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include <node_api.h>

static napi_value Init(napi_env env, napi_value exports) {
  napi_value status;
  if (napi_create_string_utf8(env, "napi-ok", NAPI_AUTO_LENGTH, &status) != napi_ok)
    return NULL;
  if (napi_set_named_property(env, exports, "status", status) != napi_ok)
    return NULL;
  return exports;
}

NAPI_MODULE(electromux_probe, Init)
