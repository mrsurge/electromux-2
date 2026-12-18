// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "base/at_exit.h"
#include "base/command_line.h"
#include "cppgc/platform.h"
#include "node.h"
#include "v8/include/v8.h"

namespace {

int RunProbe(node::MultiIsolatePlatform* platform,
             const std::vector<std::string>& args,
             const std::vector<std::string>& exec_args) {
  std::vector<std::string> errors;
  auto setup = node::CommonEnvironmentSetup::Create(platform, &errors, args,
                                                   exec_args);
  if (!setup) {
    for (const auto& error : errors)
      std::fprintf(stderr, "%s\n", error.c_str());
    return 1;
  }
  v8::Isolate* isolate = setup->isolate();
  v8::Locker locker(isolate);
  v8::Isolate::Scope isolate_scope(isolate);
  v8::HandleScope handles(isolate);
  v8::Context::Scope context_scope(setup->context());
  auto loaded = node::LoadEnvironment(setup->env(), R"JS(
    const publicRequire = require('module').createRequire(process.cwd() + '/');
    const fs = publicRequire('node:fs');
    const path = publicRequire('node:path');
    const crypto = publicRequire('node:crypto');
    const assert = publicRequire('node:assert/strict');
    const dir = process.argv[1];
    fs.mkdirSync(dir, {recursive: true});
    const marker = path.join(dir, 'probe-' + process.pid + '.txt');
    fs.writeFileSync(marker, 'electromux-node-v8');
    (async () => {
      const text = await fs.promises.readFile(marker, 'utf8');
      assert.equal(text, 'electromux-node-v8');
      const started = process.hrtime.bigint();
      await new Promise(resolve => setTimeout(resolve, 25));
      const timerMs = Number(process.hrtime.bigint() - started) / 1e6;
      assert(timerMs >= 20);
      const report = {
        success: true, pid: process.pid, platform: process.platform,
        arch: process.arch, versions: process.versions,
        filesystem: 'sync write + async read passed', timerMs,
        sha256: crypto.createHash('sha256').update(text).digest('hex'),
        url: new URL('https://example.org/probe').pathname
      };
      if (process.argv[2]) {
        const addon = publicRequire(process.argv[2]);
        assert.equal(addon.status, 'napi-ok');
        report.nativeAddon = addon.status;
      }
      assert.equal(report.platform, 'android');
      assert.equal(report.arch, 'arm64');
      fs.unlinkSync(marker);
      await fs.promises.writeFile(path.join(dir, 'result.json'),
                                  JSON.stringify(report, null, 2) + '\n');
      console.log(JSON.stringify(report));
    })().catch(error => { console.error(error); process.exitCode = 1; });
  )JS");
  if (loaded.IsEmpty())
    return 1;
  return node::SpinEventLoop(setup->env()).FromMaybe(1);
}

}  // namespace

int main(int argc, char** argv) {
  base::AtExitManager at_exit;
  base::CommandLine::Init(argc, argv);
  const auto& arguments = base::CommandLine::ForCurrentProcess()->argv();
  if (arguments.size() < 2 || arguments.size() > 3) {
    std::fprintf(stderr, "Usage: node_probe OUTPUT_DIRECTORY [NAPI_ADDON]\n");
    return 2;
  }
  if (!v8::V8::InitializeICUDefaultLocation(arguments[0].c_str())) {
    std::fprintf(stderr, "ICU data initialization failed\n");
    return 1;
  }
  // Chromium's external snapshot is deployed beside this diagnostic executable.
  v8::V8::InitializeExternalStartupData(arguments[0].c_str());
  auto result = node::InitializeOncePerProcess(
      arguments,
      {node::ProcessInitializationFlags::kNoInitializeV8,
       node::ProcessInitializationFlags::kNoInitializeNodeV8Platform,
       node::ProcessInitializationFlags::kNoInitializeCppgc,
       node::ProcessInitializationFlags::kDisableNodeOptionsEnv});
  for (const auto& error : result->errors())
    std::fprintf(stderr, "%s\n", error.c_str());
  if (result->early_return())
    return result->exit_code();
  auto platform = node::MultiIsolatePlatform::Create(2);
  v8::V8::InitializePlatform(platform.get());
  cppgc::InitializeProcess(platform->GetPageAllocator());
  v8::V8::Initialize();
  int status = RunProbe(platform.get(), result->args(), result->exec_args());
  v8::V8::Dispose();
  v8::V8::DisposePlatform();
  node::TearDownOncePerProcess();
  return status;
}
