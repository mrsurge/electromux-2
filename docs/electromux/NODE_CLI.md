# Termux Node-only entrypoint

The opt-in Node-enabled Termux APK now includes a small ARM64 launcher. It loads
`libelectromux.so` with `dlopen`, either directly from the standard APK or from
Android’s extracted ARM64 library directory for the compressed APK. It then invokes the
versioned C entrypoint `ElectromuxRunAsNodeV1`. Node and Chromium V8 remain in the
same existing library; there is no second Node binary/runtime or RPC service.
The launcher itself depends only on Android libc/libdl and is about 15 KiB.

The CLI executes Electron's original `lib/node/init.ts` bootstrap before user
code, using the existing native ASAR/features/V8 utility bindings. ASAR loading
and Electron's fork hook are device-verified. This is not complete desktop
`NodeMain` parity: Crashpad/process crash helpers and untested CLI modes remain
gaps. The GUI Electron bootstrap, BrowserWindow, preload and renderer IPC remain
separate work.

## Build and install

Use the existing `build/args/android_node_host.gn` profile and normal APK target.
Sign/install the Termux variant as described in [TERMUX_HOST.md](TERMUX_HOST.md).
No changes to Chromium, Node or V8 dependencies are needed for this entrypoint.
The implementation adds a generated Electron fuse wire, launcher executable asset
and a small source file/export in the existing shared library.

Copy `script/electromux/install_node_cli.py` to Termux and run it there using
Python 3.11 or newer. Neither installation nor execution requires a separate Node
installation. Python is an installer/test dependency, not a runtime dependency
of the resulting command.

```sh
python install_node_cli.py
~/.local/bin/electromux --run-as-node --version
~/.local/bin/electromux --run-as-node -p '6 * 7'
ELECTRON_RUN_AS_NODE=1 ~/.local/bin/electromux example.cjs arg1
printf 'console.log("stdin works")\n' | ~/.local/bin/electromux --run-as-node
```

Add `$HOME/.local/bin` to PATH if desired. The installer checks the actual shared
UID, discovers the installed APK using `pm path`, and stages the launcher, ICU data
and V8 snapshot under `~/.local/lib/electromux-node/`. The version directory uses
the APK's SHA-256 plus installation-path identity. An atomic symlink selects it;
previous versions are retained. The large runtime library stays inside the APK.
Use `--prefix PATH` to select a different installation prefix.

Re-run the installer after APK replacement, because Android can change its APK
path. There is no automatic updater in this prototype. The installer does not
overwrite an existing regular file at the command path or replace Termux's `node`.

Both the environment selector and the explicit leading `--run-as-node` selector
work. The latter is an Electromux launcher extension. Without either selector,
the command prints usage and exits2; it does not start a GUI. `process.execPath`
resolves to the real launcher ELF. Node-only children inherit the mode so
`spawn(process.execPath, ...)` and `child_process.fork()` re-enter the same packaged
runtime with native stdio/Node IPC. No Activity, renderer or Android service is
needed for CLI execution. Long-running background operation is still subject to
Android/Termux process management.

## Initialization and fuse behavior

This Node build has `NODE_USE_V8_PLATFORM=0`, so calling stock `node::Start()`
without an embedder platform aborts at V8 initialization (although `--version`
can exit before that). The entrypoint uses Node's process-initialization API,
creates its MultiIsolatePlatform, initializes V8/CppGC, and loads a normal Node
environment with an empty startup callback. That selects Node's existing CLI
dispatcher for scripts, eval, stdin and other CLI modes. It does not substitute
a hand-written JavaScript script runner. Original argument ordering is retained;
Chromium command-line normalization is not used as the Node argument source.

The generated Electron `runAsNode` fuse gates the C entrypoint before Node startup;
neither selector bypasses it. The NodeOptions fuse controls `NODE_OPTIONS` and
`NODE_EXTRA_CA_CERTS`; disabled-fuse behavior is tested using a disposable DSO.
The desktop and Android entries now share the same unsupported FIPS/OpenSSL
flag table and exit9 policy. The internal `--no-js-source-phase-imports` default
matches Electron while staying out of `process.execArgv`. Complete desktop
CLI equivalence is not yet claimed. Upstream Android Node platform gaps, including absent
`process.getuid()`, remain visible.

## Device acceptance

Run inside Termux with the installed launcher and a compatible C Node-API addon:

```sh
python test_node_cli.py --addon /absolute/path/to/napi_probe.node
```

The sample addon and on-device Clang recipe are in
[NODE_ANDROID.md](NODE_ANDROID.md). The regression script is
`script/electromux/test_node_cli.py`. It verifies version and both selectors,
eval/print, Unicode stdin, stderr, exit23, uncaught failure, ESM, native addon,
script arguments including spaces/switches, working directory, environment,
real `process.execPath`, synchronous child execution, fork IPC, and SIGTERM.
It also patches a disposable extracted library copy to disable the actual fuse
and verifies refusal, without modifying the installed APK.

Pixel acceptance passed with the GUI force-stopped; no host or renderer process
was created. Reopening the APK then passed the browser-process Node/addon checks,
Activity recreation and renderer-crash recovery. See
structured results. Interactive REPL/inspector,
workers and full Node conformance are not established by these checks. ASAR
acceptance is recorded separately below.

## Electron bootstrap and ASAR acceptance

The Android-only `node_cli_bootstrap` target reuses Electron's native
`electron_api_asar.cc`, `features.cc`, `electron_api_v8_util.cc`, archive code and
gin helpers. The preload adapter runs the unchanged embedded JS2C `node_init`
bundle with Node's process/internal require parameters. It preserves the principal
realm guard and cleanup for callback holders in isolates without gin data.
No replacement ASAR reader or fork implementation was introduced.

`process.resourcesPath` maps to the installed launcher's `resources` directory.
`process.versions.electron` comes from the pinned Electron build version and
`process.versions.chrome` from a header generated from Chromium's `chrome/VERSION`.
Do not call Android `version_info::GetVersionNumber()` from this JVM-free process:
it reads Java APK metadata and crashed during initial testing. The shared
unsigned-long converter also needs an Android LP64 exclusion because gin already
provides the same uint64_t specialization. Desktop converter behavior is retained.

Generate the fixture on the build host using the repository's pinned ASAR packer:

```sh
node script/electromux/make_node_asar_fixture.mjs /path/to/node-cli-test.asar
```

Copy the archive and `script/electromux/test_node_asar.py` to Termux, then run:

```sh
python test_node_asar.py --archive /path/to/node-cli-test.asar
```

Device evidence covers archive package/main
execution, packed require and `-r`, sync/async file reads, stat/readdir,
`original-fs`, `process.noAsar`, `ELECTRON_NO_ASAR`, missing-entry exit1,
readonly resourcesPath, versions and unsupported-flag exit9. A child script forks
from inside the archive with `ELECTRON_RUN_AS_NODE` explicitly cleared in its
options; Electron's actual fork hook restores it and Node child IPC succeeds.
The full CLI suite (including native addon, spawn/fork, signals and both disabled
fuse checks) passes again. GUI browser Node, Activity recreation and renderer
recovery also pass. Android GN header checks and desktop GN generation pass;
the desktop binary was not rebuilt. The ASAR implementation and these results are included in this checkpoint.
