// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#ifndef ELECTRON_SHELL_ANDROID_NODE_RUNTIME_PROBE_H_
#define ELECTRON_SHELL_ANDROID_NODE_RUNTIME_PROBE_H_
namespace electromux {
inline constexpr char kNodeRuntimeProbe[] = R"JS(
    const requirePublic = require('module').createRequire(process.cwd() + '/');
    const fs = requirePublic('node:fs');
    const path = requirePublic('node:path');
    const crypto = requirePublic('node:crypto');
    const assert = requirePublic('node:assert/strict');
    const directory = process.argv[1];
    fs.mkdirSync(directory, {recursive: true});
    process.on('uncaughtExceptionMonitor', error => {
      fs.writeFileSync(path.join(directory, 'error.txt'), String(error.stack));
    });
    if (process.argv[2] === 'browser-ui') {
      fs.rmSync(path.join(directory, 'ui-loop.json'), {force: true});
      // Called later by a Chromium UI task, after libuv has gone back to poll.
      globalThis.__electromuxUiLoopProbe = () => {
        delete globalThis.__electromuxUiLoopProbe;
        const started = performance.now();
        setTimeout(() => {
          const latencyMs = performance.now() - started;
          Promise.resolve().then(() => process.nextTick(() => {
            fs.writeFileSync(path.join(directory, 'ui-loop.json'), JSON.stringify({
              pid: process.pid, nativeUiTask: true, timer: true,
              promiseAndNextTick: true, latencyMs, success: latencyMs < 1500
            }));
          }));
        }, 25);
      };
    }
    for (const name of ['error.txt', 'result.json', 'heartbeat.json']) {
      fs.rmSync(path.join(directory, name), {force: true});
    }
    const marker = path.join(directory, 'probe.txt');
    fs.writeFileSync(marker, 'electromux-browser-node');
    (async () => {
      assert.equal(await fs.promises.readFile(marker, 'utf8'),
                   'electromux-browser-node');
      await new Promise(resolve => setTimeout(resolve, 25));
      fs.unlinkSync(marker);
      const report = {success: true, pid: process.pid, directoryUid: fs.statSync(directory).uid,
        getuidAvailable: typeof process.getuid === 'function',
        executionThread: process.argv[2] || "worker",
        platform: process.platform, arch: process.arch, versions: process.versions,
        filesystem: 'sync/async passed', timer: 'passed', startedAt: Date.now(),
        sha256: crypto.createHash('sha256').update('host-node').digest('hex')};
      let preloadRegistry = null;
      let sessionProbe = null;
      let permissionProbe = null;
      let permissionGeneration = null;
      let permissionRequestResult = null;
      const addonPath = path.join(directory, 'napi_probe.node');
      if (fs.existsSync(addonPath)) {
        const addon = requirePublic(addonPath);
        assert.equal(addon.status, 'napi-ok');
        report.nativeAddon = addon.status;
      }
      if (process.argv[3] === 'cookies') {
        // Exactly the upstream EventEmitter setup; no JS implementation of
        // Cookies or Session is supplied by this diagnostic.
        const {EventEmitter} = requirePublic('node:events');
        process._linkedBinding('electron_browser_event_emitter')
          .setEventEmitterPrototype(EventEmitter.prototype);
        const binding = process._linkedBinding('electromux_cookie_probe');
        const {cookies} = binding;
        const session = binding.session;
        assert.equal(session.constructor.name, 'Session');
        assert(session instanceof EventEmitter);
        assert.strictEqual(binding.getDefaultSession(), session);
        assert.strictEqual(session.cookies, cookies);
        assert.strictEqual(session.cookies, session.cookies);
        assert(session.isPersistent());
        assert(path.isAbsolute(session.storagePath));
        assert.equal(session.storagePath, session.getStoragePath());
        assert.throws(() => new session.constructor(), /cannot be created with 'new'/);
        sessionProbe = binding;
        report.nativeSession = {success:true, actualNativeClass:true,
          stableIdentity:true, stableCookies:true, persistentDefaultProfile:true,
          storagePath:true, constructorRejected:true, browserBootstrap:false};
        // Read-only on normal launches. Cache clearing and connection closure
        // require an explicit local diagnostic marker staged before restart.
        const cachePromise = session.getCacheSize();
        assert(cachePromise instanceof Promise);
        const cacheSize = await cachePromise;
        assert(Number.isSafeInteger(cacheSize) && cacheSize >= 0);
        assert.equal(session.flushStorageData(), undefined);
        report.nativeSessionNetwork = {success:true, cacheSize, promise:true,
          flushStorageData:true, clearCache:false, closeAllConnections:false};
        const networkMarker = path.join(directory, 'session-network-probe.json');
        if (fs.existsSync(networkMarker)) {
          assert.equal(JSON.parse(fs.readFileSync(networkMarker)).run, true);
          fs.unlinkSync(networkMarker); // One launch only, including on failure.
          const clearPromise = session.clearCache();
          assert(clearPromise instanceof Promise);
          assert.equal(await clearPromise, undefined);
          const clearedSize = await session.getCacheSize();
          assert(Number.isSafeInteger(clearedSize) && clearedSize >= 0);
          const closePromise = session.closeAllConnections();
          assert(closePromise instanceof Promise);
          assert.equal(await closePromise, undefined);
          Object.assign(report.nativeSessionNetwork, {clearCache:true,
            closeAllConnections:true, clearedSize});
        }
        const protocol = session.protocol;
        assert.equal(protocol.constructor.name, 'Protocol');
        assert.strictEqual(session.protocol, protocol);
        assert.throws(() => new protocol.constructor(), /cannot be created/);
        const loadProtocol = url => new Promise((resolve, reject) => {
          const chunks = [];
          const loader = binding.createURLLoader({url, method:'GET', session});
          assert(loader instanceof EventEmitter);
          const timeout = setTimeout(() => {loader.cancel(); reject(new Error('Protocol diagnostic timed out: ' + url));}, 15000);
          loader.on('data', (_event, buffer, resume) => {
            chunks.push(Buffer.from(buffer));
            resume();
          });
          loader.once('error', (_event, error) => {clearTimeout(timeout); reject(new Error(error));});
          loader.once('complete', () => {clearTimeout(timeout); resolve(Buffer.concat(chunks).toString());});
        });
        const schemePrefix = `electromux-protocol-${process.pid}-`;
        const {Readable} = requirePublic('node:stream');
        const protocolFile = path.join(directory, 'owned-protocol-probe.txt');
        fs.writeFileSync(protocolFile, 'protocol-file');
        const registrations = [
          ['string', 'registerStringProtocol', (_req, callback) => callback('protocol-string')],
          ['buffer', 'registerBufferProtocol', (_req, callback) => callback(Buffer.from('protocol-buffer'))],
          ['file', 'registerFileProtocol', (_req, callback) => callback(protocolFile)],
          ['stream', 'registerStreamProtocol', (_req, callback) => callback(Readable.from([Buffer.from('protocol-'), Buffer.from('stream')]))]
        ];
        const registeredSchemes = [];
        try {
          for (const [kind, method, handler] of registrations) {
            fs.writeFileSync(path.join(directory, 'protocol-progress.json'), JSON.stringify({pid:process.pid, kind}));
            const scheme = schemePrefix + kind;
            assert(protocol[method](scheme, handler));
            registeredSchemes.push(scheme);
            assert(protocol.isProtocolRegistered(scheme));
            assert.equal(await loadProtocol(scheme + '://host/test'), 'protocol-' + kind);
            assert.equal(protocol[method](scheme, handler), false);
          }
          report.nativeProtocol = {success:true, actualNativeClass:true,
            string:true, buffer:true, file:true, stream:true,
            browserProcessFactory:true, rendererIntegration:false,
            publicModuleBootstrap:false};
        } finally {
          for (const scheme of registeredSchemes) {
            assert(protocol.unregisterProtocol(scheme));
            assert.equal(protocol.isProtocolRegistered(scheme), false);
          }
          fs.rmSync(protocolFile, {force:true});
        }
        assert(cookies instanceof EventEmitter);
        const url = 'https://electromux-cookie-binding.test/';
        const name = `electromux-binding-${process.pid}`;
        const changes = [];
        const onChanged = (event, cookie, cause, removed) => {
          if (cookie.name !== name) return;
          changes.push({cause, removed,
            eventHasPreventDefault: typeof event.preventDefault === 'function'});
        };
        cookies.on('changed', onChanged);
        try {
          const setPromise = cookies.set({url, name, value:'owned-diagnostic',
            secure:true, httpOnly:true, sameSite:'lax'});
          assert(setPromise instanceof Promise);
          await setPromise;
          const found = await cookies.get({url, name});
          assert.equal(found.length, 1);
          assert.equal(found[0].value, 'owned-diagnostic');
          assert(found[0].secure && found[0].httpOnly && found[0].session);
          assert.equal(found[0].sameSite, 'lax');
          await cookies.flushStore();
          await cookies.remove(url, name);
          assert.equal((await cookies.get({url, name})).length, 0);
          await assert.rejects(cookies.set({url:'invalid-url', name, value:'x'}));
          const deadline = Date.now() + 2500;
          while (changes.length < 2 && Date.now() < deadline)
            await new Promise(resolve => setTimeout(resolve, 10));
          assert(changes.some(c => c.cause === 'inserted' && !c.removed));
          assert(changes.some(c => c.cause === 'explicit' && c.removed));
          assert(changes.every(c => c.eventHasPreventDefault));
          report.nativeCookies = {success:true, promise:true, getSetRemove:true,
            flushStore:true, invalidUrlRejected:true, eventEmitter:true,
            changedEvents:changes};
        } finally {
          await cookies.remove(url, name);
          cookies.removeListener('changed', onChanged);
        }
        const filePath = path.join(directory, 'not-executed-preload.cjs');
        const prefix = `electromux-preload-${process.pid}-`;
        const owned = [];
        const add = options => {
          const id = session.registerPreloadScript({type:'frame', filePath, ...options});
          owned.push(id);
          return id;
        };
          const baseline = session.getPreloadScripts().length;
        try {
          const id = add({id:prefix+'frame', matches:['https://electromux-preload.test/*'],
            excludeMatches:['https://electromux-preload.test/private/*'],
            excludeGlobs:['*blocked*'], matchOriginAsFallback:true});
          assert.equal(id, prefix+'frame');
          assert.throws(() => add({id}), /existing ID/);
          assert.throws(() => add({id:prefix+'relative', filePath:'relative.cjs'}),
                        /absolute path/);
          assert.throws(() => add({matches:[]}), /must not be empty/);
          assert.throws(() => add({includeGlobs:[]}), /must not be empty/);
          assert.throws(() => add({matches:['not-a-pattern']}), /Invalid URL pattern/);
          assert.throws(() => add({matches:['https://electromux-preload.test/path'],
            matchOriginAsFallback:true}), /path must be/);
          assert.throws(() => add({matches:'not-an-array'}));
          assert.throws(() => add({type:'invalid-type'}));
          assert(binding.matchesDocument(id,'https://electromux-preload.test/ok',
                                         'https://electromux-preload.test/'));
          assert(!binding.matchesDocument(id,'https://electromux-preload.test/private/a',
                                          'https://electromux-preload.test/'));
          assert(!binding.matchesDocument(id,'https://electromux-preload.test/blocked',
                                          'https://electromux-preload.test/'));
          assert(binding.matchesDocument(id,'about:blank','https://electromux-preload.test/'));
          assert(!binding.matchesDocument(id,'about:blank','https://other.test/'));
          const worker = add({type:'service-worker', id:prefix+'worker',
            matches:['https://electromux-worker.test/*']});
          assert(binding.matchesServiceWorker('https://electromux-worker.test/scope/'));
          binding.unregisterPreloadScript(worker);
          owned.splice(owned.indexOf(worker), 1);
          assert(!binding.matchesServiceWorker('https://electromux-worker.test/scope/'));
          const generated = add({includeGlobs:['*electromux-generated.test*']});
          assert.match(generated, /^[0-9a-f-]{36}$/);
          const legacy = add({id:prefix+'legacy', filePath:'relative.cjs', _deprecated:true});
          assert(binding.getPreloadScripts().some(s => s.id === legacy));
          const saved = binding.getPreloadScripts();
          binding.ensurePreloadRegistry();
          assert.deepEqual(binding.getPreloadScripts(), saved);
          for (const key of [...owned]) binding.unregisterPreloadScript(key);
          owned.length = 0;
          assert.throws(() => binding.unregisterPreloadScript(prefix+'missing'),
                        /non-existing ID/);
          assert.equal(binding.getPreloadScripts().length, baseline);
          // In-memory, filtered metadata only, retained to test recovery.
          const sentinel = add({id:prefix+'sentinel',
            matches:['https://electromux-preload-sentinel.test/*']});
          owned.length = 0;
          preloadRegistry = binding;
          report.nativePreloads = {success:true, validation:true, urlFilters:true,
            originFallback:true, workerScopeMatching:true, generatedId:true,
            legacyValidation:true, idempotentAttach:true, unregister:true,
            sentinel, expectedCount:baseline+1, scriptsExecuted:false};
          permissionProbe = process._linkedBinding('electromux_permission_probe');
          try {
            permissionProbe.configure('none');
            const baseline = permissionProbe.getState();
            assert.equal(baseline.sensors, 'granted');
            assert.equal(baseline.notifications, 'denied');
            assert.equal(baseline.audio, 'prompt');
            permissionProbe.configure('deny-sensors');
            assert.equal(permissionProbe.getState().sensors, 'denied');
            permissionProbe.configure('allow');
            const approved = permissionProbe.getState();
            assert.equal(approved.sensors, baseline.sensors);
            assert.equal(approved.notifications, baseline.notifications);
            assert.equal(approved.audio, baseline.audio);
            assert(approved.sawAudioDetails);
            report.nativePermissionChecks = {success:true, noHandlerFallback:true,
              appDenial:true, noPlatformElevation:true, mediaDetails:true,
              nativeFixtureCallbacks:true, javascriptSessionHandler:false};
          } finally {
            permissionProbe.configure('none');
          }
          const prefs = binding.getSessionProfilePrefs();
          assert(prefs.sameProfilePrefService && !prefs.downloadManaged);
          report.nativeProfilePrefs = {registered:true, sameProfilePrefService:true};
          // Explicit external test control only. Normal launches do not mutate
          // user preferences. Save the original state before the test write.
          const controlPath = path.join(directory, 'profile-pref-probe.json');
          if (fs.existsSync(controlPath)) {
            const control = JSON.parse(fs.readFileSync(controlPath, 'utf8'));
            if (control.action === 'write') {
              fs.writeFileSync(controlPath, JSON.stringify({
                action:'restore', original:prefs, expected:control.expected}));
              binding.setDownloadPath(control.expected);
              await binding.flushProfilePrefs();
              assert.equal(binding.getSessionProfilePrefs().downloadPath, control.expected);
              report.profilePrefsProbe = {phase:'written', commitCompleted:true};
            } else if (control.action === 'restore') {
              try {
                assert.equal(prefs.downloadPath, control.expected);
                assert(prefs.downloadHasUserValue);
                report.profilePrefsProbe = {phase:'verified', survivedProcessRestart:true};
              } finally {
                if (control.original.downloadHasUserValue)
                  binding.setDownloadPath(control.original.downloadPath);
                else
                  binding.clearDownloadPath();
                await binding.flushProfilePrefs();
                const restored = binding.getSessionProfilePrefs();
                assert.equal(restored.downloadPath, control.original.downloadPath);
                assert.equal(restored.downloadHasUserValue, control.original.downloadHasUserValue);
                fs.rmSync(controlPath);
              }
              report.profilePrefsProbe.originalRestored = true;
            } else {
              throw new Error('Unknown preference probe action');
            }
          }
        } finally {
          for (const id of owned) binding.unregisterPreloadScript(id);
        }
      }
      await fs.promises.writeFile(path.join(directory, 'result.json'),
                                  JSON.stringify(report, null, 2) + '\n');
      let ticks = 0;
      let heartbeatPending = false;
      setInterval(async () => {
        if (heartbeatPending) return;
        heartbeatPending = true;
        try {
          const control = path.join(directory, 'permission-probe.json');
          if (permissionProbe && fs.existsSync(control)) {
            const command = JSON.parse(fs.readFileSync(control, 'utf8'));
            if (command.generation !== permissionGeneration) {
              permissionProbe.configure(command.mode);
              permissionGeneration = command.generation;
              permissionRequestResult = command.requests
                ? await permissionProbe.testRequests() : null;
            }
            fs.writeFileSync(path.join(directory, 'permission-probe-result.json'),
              JSON.stringify({generation:permissionGeneration,
                ...permissionProbe.getState(), request:permissionRequestResult}));
          }
          fs.writeFileSync(path.join(directory, 'heartbeat.json'),
            JSON.stringify({pid: process.pid, ticks: ++ticks,
              ...(sessionProbe ? {sessionStable:sessionProbe.getDefaultSession() === sessionProbe.session,
                sessionCookiesStable:sessionProbe.session.cookies === sessionProbe.cookies} : {}),
              ...(preloadRegistry ? {preloadIds:preloadRegistry.getPreloadScripts().map(s=>s.id)} : {})}));
        } catch (error) {
          fs.writeFileSync(path.join(directory, 'permission-probe-result.json'),
            JSON.stringify({generation:permissionGeneration,error:String(error.stack)}));
        } finally {
          heartbeatPending = false;
        }
      }, 5000);
    })().catch(error => {
      fs.writeFileSync(path.join(directory, 'error.txt'), String(error.stack));
      process.exitCode = 1;
    });
  )JS";
}  // namespace electromux
#endif
