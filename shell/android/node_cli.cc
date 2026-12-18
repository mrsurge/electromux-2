// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "base/at_exit.h"
#include "base/command_line.h"
#include "base/compiler_specific.h"
#include "base/containers/span.h"
#include "cppgc/platform.h"
#include "electron/fuses.h"
#include "node.h"
#include "electron/shell/android/node_cli_bootstrap.h"
#include "electron/shell/common/node_cli_flags.h"
#include "v8/include/v8.h"

// Versioned C boundary for the tiny Termux executable. This entry must only be
// called in a fresh process, never in the Android browser or renderer.
extern "C" __attribute__((visibility("default"))) int ElectromuxRunAsNodeV1(
    int argc,
    char** argv,
    const char* data_directory) {
  if (!electron::fuses::IsRunAsNodeEnabled()) {
    std::fprintf(stderr, "Electromux: runAsNode fuse is disabled\n");
    return 1;
  }
  base::AtExitManager at_exit;
  base::CommandLine::Init(argc, argv);
  if (!electron::fuses::IsNodeOptionsEnabled()) {
    unsetenv("NODE_OPTIONS");
    unsetenv("NODE_EXTRA_CA_CERTS");
  }
  const std::string directory(data_directory);
  if (!v8::V8::InitializeICUDefaultLocation(
          nullptr, (directory + "/icudtl.dat").c_str())) {
    std::fprintf(stderr, "Electromux: ICU data initialization failed\n");
    return 1;
  }
  v8::V8::InitializeExternalStartupDataFromFile(
      (directory + "/snapshot_blob.bin").c_str());
  // Keep Node's original argument ordering; base::CommandLine normalizes the
  // positions of switches, which would change arguments following a script.
  std::vector<std::string> arguments;
  // SAFETY: the versioned launcher passes main()'s argc/argv after removing at
  // most one selector, retaining the null terminator and exact element count.
  for (const char* argument :
       UNSAFE_BUFFERS(base::span(argv, static_cast<size_t>(argc)))) {
    arguments.emplace_back(argument);
  }
  for (const auto& argument : arguments) {
    const auto key = std::string_view(argument).substr(0, argument.find('='));
    if (electron::kDisallowedNodeCliFlags.contains(key)) {
      std::fprintf(stderr, "The Node.js cli flag %.*s is not supported in Electron\n",
                   static_cast<int>(key.size()), key.data());
      return 9;
    }
  }
  constexpr std::string_view kNoSourcePhaseImports =
      "--no-js-source-phase-imports";
  arguments.insert(arguments.begin() + 1, std::string(kNoSourcePhaseImports));
  electromux::RegisterNodeCliBindings();
  auto result = node::InitializeOncePerProcess(
      arguments,
      {node::ProcessInitializationFlags::kNoInitializeV8,
       node::ProcessInitializationFlags::kNoInitializeNodeV8Platform,
       node::ProcessInitializationFlags::kNoInitializeCppgc});
  for (const auto& error : result->errors())
    std::fprintf(stderr, "%s\n", error.c_str());
  if (result->early_return())
    return result->exit_code();
  auto exec_args = result->exec_args();
  std::erase(exec_args, kNoSourcePhaseImports);
  auto platform = node::MultiIsolatePlatform::Create(2);
  v8::V8::InitializePlatform(platform.get());
  cppgc::InitializeProcess(platform->GetPageAllocator());
  v8::V8::Initialize();
  int status = 1;
  {
    std::vector<std::string> errors;
    auto setup = node::CommonEnvironmentSetup::Create(
        platform.get(), &errors, result->args(), exec_args);
    for (const auto& error : errors)
      std::fprintf(stderr, "%s\n", error.c_str());
    if (setup) {
      v8::Isolate* isolate = setup->isolate();
      v8::Locker locker(isolate);
      v8::Isolate::Scope isolate_scope(isolate);
      v8::HandleScope handles(isolate);
      v8::Context::Scope context_scope(setup->context());
      // Electron's preload runs before Node's normal user-code CLI dispatch.
      auto loaded = node::LoadEnvironment(setup->env(),
                                          node::StartExecutionCallback{},
                                          electromux::PreloadNodeCli);
      if (!loaded.IsEmpty())
        status = node::SpinEventLoop(setup->env()).FromMaybe(1);
    }
  }
  cppgc::ShutdownProcess();
  v8::V8::Dispose();
  v8::V8::DisposePlatform();
  node::TearDownOncePerProcess();
  return status;
}
