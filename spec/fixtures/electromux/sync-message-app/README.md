# Standard synchronous message-box fixture

## Upstream-derived API contract checks

`upstream-contract.cjs` adapts six invalid-options cases from
`spec/api-dialog.spec.ts`'s async message-box validation group to the shared
synchronous entry point. It checks thrown TypeError and exact error text for
invalid type, buttons, title, message, detail and checkboxLabel.

The invalid `type: 'foo'` parented/parentless calls and valid info/parented and
error/parentless runtime calls follow `spec/ts-smoke/electron/main.ts` examples.
This tests the corresponding runtime behavior; it does not run the upstream
TypeScript compiler suite or claim upstream had these sync runtime tests.
Both runtimes must produce identical validation records and integer cancellation
results. Android's nested dispatch/lifecycle checks below remain separate.

## Runtime and Android integration checks

Ordinary Electron app using BrowserWindow, isolated preload, real IPC and
showMessageBoxSync with the original dialog module's AbortSignal handling.
Renderer timers drive cancellation through main-process IPC so the result does
not rely on Node timers being dispatched inside the synchronous call.

Checks integer cancellation response, three sequential calls, retained owner/
WebContents/frame/DOM, and Node timer progress after each return. Android also
asserts its paused libuv timer did not run before the call returned. No native
touch injection or test-only Electron binding. Writes result.json under userData/
electromux-sync-message-test. Use an external timeout when running this fixture;
failure to dispatch IPC can leave the sync call blocked.

Stock Linux GTK comparison needs external native dialog cancellation (Escape),
because the first renderer-IPC-only comparison timed out while GTK was modal.
Compare response/identity/progress, not identical nested IPC scheduling across
platforms; record IPC delivery separately.
Desktop does not schedule renderer cancellation or pass a signal. Combining late
abort with external dismissal crashed stock GTK in the initial experiment; its
sync destructor does not erase the abort-ID map entry. A gdb trace landed in
g_type_check_instance_cast; stale-ID use is the source-supported explanation,
not a fully symbolized upstream crash diagnosis.

Android additionally checks nested synchronous calls on distinct owners and
owner destruction (waiting for AW's asynchronous teardown). Physical button
results, Activity configuration/loss and other Android versions require separate
qualification.
