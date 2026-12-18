// Copyright (c) 2019 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_protocol.h"
#include <algorithm>
#include "gin/object_template_builder.h"
#include "shell/browser/net/protocol_source.h"
#include "shell/browser/protocol_registry.h"
#include "shell/common/gin_converters/callback_converter.h"
#include "shell/common/gin_converters/net_converter.h"
#include "shell/common/gin_converters/value_converter.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/promise.h"
#include "shell/common/gin_helper/wrappable_pointer_tags.h"
#include "shell/common/node_util.h"
#include "v8/include/cppgc/allocation.h"

namespace electron::api {
const gin::WrapperInfo Protocol::kWrapperInfo =
    electron::MakeWrapperInfo(electron::kElectronProtocol);

namespace {

const char* const kBuiltinSchemes[] = {
    "about", "file", "http", "https", "data", "filesystem",
};

}  // namespace

Protocol::Protocol(ProtocolRegistry* protocol_registry)
    : protocol_registry_{protocol_registry} {}

Protocol::~Protocol() = default;

// Convert error code to string.
// static
std::string_view Protocol::ErrorCodeToString(Error error) {
  switch (error) {
    case Error::kRegistered:
      return "The scheme has been registered";
    case Error::kNotRegistered:
      return "The scheme has not been registered";
    case Error::kIntercepted:
      return "The scheme has been intercepted";
    case Error::kNotIntercepted:
      return "The scheme has not been intercepted";
    default:
      return "Unexpected error";
  }
}

Protocol::Error Protocol::RegisterProtocol(ProtocolType type,
                                           const std::string& scheme,
                                           const ProtocolHandler& handler) {
  bool added = protocol_registry_->RegisterProtocol(type, scheme, handler);
  return added ? Error::kOK : Error::kRegistered;
}

bool Protocol::UnregisterProtocol(const std::string& scheme,
                                  gin::Arguments* args) {
  bool removed = protocol_registry_->UnregisterProtocol(scheme);
  HandleOptionalCallback(args, removed ? Error::kOK : Error::kNotRegistered);
  return removed;
}

bool Protocol::IsProtocolRegistered(const std::string& scheme) {
  return protocol_registry_->FindRegistered(scheme) != nullptr;
}

void Protocol::RegisterSource(gin_helper::ErrorThrower thrower,
                              const std::string& scheme,
                              const base::DictValue& options) {
  if (ProtocolRegistry::IsBuiltinScheme(scheme)) {
    thrower.ThrowError("Cannot register a source for built-in scheme " +
                       scheme);
    return;
  }
  std::string error;
  scoped_refptr<const ProtocolSource> source =
      ProtocolSource::Create(options, &error);
  if (!source) {
    thrower.ThrowTypeError(error);
    return;
  }
  if (!protocol_registry_->RegisterSource(scheme, std::move(source)))
    thrower.ThrowError("Scheme " + scheme + " is already handled");
}

bool Protocol::UnregisterSource(const std::string& scheme) {
  return protocol_registry_->UnregisterSource(scheme);
}

v8::Local<v8::Value> Protocol::GetSource(v8::Isolate* isolate,
                                         const std::string& scheme) {
  const ProtocolSource* source = protocol_registry_->FindSource(scheme);
  if (!source)
    return v8::Null(isolate);
  return gin::ConvertToV8(isolate, base::ValueView(source->spec()));
}

Protocol::Error Protocol::InterceptProtocol(ProtocolType type,
                                            const std::string& scheme,
                                            const ProtocolHandler& handler) {
  bool added = protocol_registry_->InterceptProtocol(type, scheme, handler);
  return added ? Error::kOK : Error::kIntercepted;
}

bool Protocol::UninterceptProtocol(const std::string& scheme,
                                   gin::Arguments* args) {
  bool removed = protocol_registry_->UninterceptProtocol(scheme);
  HandleOptionalCallback(args, removed ? Error::kOK : Error::kNotIntercepted);
  return removed;
}

bool Protocol::IsProtocolIntercepted(const std::string& scheme) {
  return protocol_registry_->FindIntercepted(scheme) != nullptr;
}

v8::Local<v8::Promise> Protocol::IsProtocolHandled(v8::Isolate* const isolate,
                                                   const std::string& scheme) {
  util::EmitWarning(isolate,
                    "The protocol.isProtocolHandled API is deprecated, "
                    "use protocol.isProtocolRegistered "
                    "or protocol.isProtocolIntercepted instead.",
                    "ProtocolDeprecateIsProtocolHandled");
  return gin_helper::Promise<bool>::ResolvedPromise(
      isolate, IsProtocolRegistered(scheme) || IsProtocolIntercepted(scheme) ||
                   // The |isProtocolHandled| should return true for builtin
                   // schemes, however with NetworkService it is impossible to
                   // know which schemes are registered until a real network
                   // request is sent.
                   // So we have to test against a hard-coded builtin schemes
                   // list make it work with old code. We should deprecate
                   // this API with the new |isProtocolRegistered| API.
                   std::ranges::contains(kBuiltinSchemes, scheme));
}

void Protocol::HandleOptionalCallback(gin::Arguments* args, Error error) {
  base::RepeatingCallback<void(v8::Local<v8::Value>)> callback;
  if (args->GetNext(&callback)) {
    util::EmitWarning(
        args->isolate(),
        "The callback argument of protocol module APIs is no longer needed.",
        "ProtocolDeprecateCallback");
    if (error == Error::kOK)
      callback.Run(v8::Null(args->isolate()));
    else
      callback.Run(v8::Exception::Error(
          gin::StringToV8(args->isolate(), ErrorCodeToString(error))));
  }
}

// static
Protocol* Protocol::Create(v8::Isolate* isolate,
                           ProtocolRegistry* protocol_registry) {
  return cppgc::MakeGarbageCollected<Protocol>(
      isolate->GetCppHeap()->GetAllocationHandle(), protocol_registry);
}

// static
Protocol* Protocol::New(gin_helper::ErrorThrower thrower) {
  thrower.ThrowError("Protocol cannot be created from JS");
  return {};
}

// static
void Protocol::FillObjectTemplate(v8::Isolate* isolate,
                                  v8::Local<v8::ObjectTemplate> tmpl) {
  gin::ObjectTemplateBuilder(isolate, GetClassName(), tmpl)
      .SetMethod("registerStringProtocol",
                 &Protocol::RegisterProtocolFor<ProtocolType::kString>)
      .SetMethod("registerBufferProtocol",
                 &Protocol::RegisterProtocolFor<ProtocolType::kBuffer>)
      .SetMethod("registerFileProtocol",
                 &Protocol::RegisterProtocolFor<ProtocolType::kFile>)
      .SetMethod("registerHttpProtocol",
                 &Protocol::RegisterProtocolFor<ProtocolType::kHttp>)
      .SetMethod("registerStreamProtocol",
                 &Protocol::RegisterProtocolFor<ProtocolType::kStream>)
      .SetMethod("registerProtocol",
                 &Protocol::RegisterProtocolFor<ProtocolType::kFree>)
      .SetMethod("unregisterProtocol", &Protocol::UnregisterProtocol)
      .SetMethod("isProtocolRegistered", &Protocol::IsProtocolRegistered)
      .SetMethod("isProtocolHandled", &Protocol::IsProtocolHandled)
      .SetMethod("registerSource", &Protocol::RegisterSource)
      .SetMethod("unregisterSource", &Protocol::UnregisterSource)
      .SetMethod("getSource", &Protocol::GetSource)
      .SetMethod("interceptStringProtocol",
                 &Protocol::InterceptProtocolFor<ProtocolType::kString>)
      .SetMethod("interceptBufferProtocol",
                 &Protocol::InterceptProtocolFor<ProtocolType::kBuffer>)
      .SetMethod("interceptFileProtocol",
                 &Protocol::InterceptProtocolFor<ProtocolType::kFile>)
      .SetMethod("interceptHttpProtocol",
                 &Protocol::InterceptProtocolFor<ProtocolType::kHttp>)
      .SetMethod("interceptStreamProtocol",
                 &Protocol::InterceptProtocolFor<ProtocolType::kStream>)
      .SetMethod("interceptProtocol",
                 &Protocol::InterceptProtocolFor<ProtocolType::kFree>)
      .SetMethod("uninterceptProtocol", &Protocol::UninterceptProtocol)
      .SetMethod("isProtocolIntercepted", &Protocol::IsProtocolIntercepted)
      .Build();
}

const gin::WrapperInfo* Protocol::wrapper_info() const {
  return &kWrapperInfo;
}

const char* Protocol::GetHumanReadableName() const {
  return "Electron / Protocol";
}

}  // namespace electron::api
