# Isolated Android dispatcher probe

Separate ordinary APKs, target SDK 37, min SDK 29. Java only, no native libraries,
no shared UID, no permissions, no instrumentation or hidden-API exemptions.
Debug and release packages differ only in their package ID/label/debuggable flag;
release here means non-debuggable, not R8-optimized.

`build.py --sdk SDK --java-home JDK --output EXTERNAL_DIRECTORY` creates unsigned
APKs with installed build-tools 37.0.0 and platform android-37.0. Sign/verify before
installing; signing credentials and outputs must stay outside the repository.
Local candidates use the established Termux signer, without adopting its UID.

Launch `org.electromux.dispatchprobe.ProbeActivity` in either
`org.electromux.dispatchprobe.debug` or `.release`. The default screen waits for
the Run button. An explicitly requested automated launch may pass the boolean
`runTests=true` extra. Results appear onscreen and in logcat under
`ElectromuxDispatchProbe`, including the actual SDK, target and debug flag.
`run.py --serial DEVICE --output EXTERNAL_DIRECTORY` launches both installed
variants with that extra, records their results/logs/screenshots and reads current
hidden-API policy settings without modifying them. It stops on a failed check.

Checks reflection of MessageQueue.next/Message.target/Message.flags, public target
equivalence, 25 repeated scopes, two nested scopes, delayed completion, Java
heartbeat/Choreographer callbacks, programmatic native dialog completion and return
to the original outer loop. Queue wakeups bound each wait to 2.5 seconds while
the queue remains operational. This is not an external watchdog for arbitrary
platform deadlock. Background/stop aborts the active test.

This adapts Chromium's test-only LooperUtils dispatch/recycling algorithm; its
BSD license is in CHROMIUM_LICENSE and packaged in assets. It is not a complete
replacement for Android Looper dispatch bookkeeping, Chromium's native nested
pump, or a production synchronous-dialog implementation. Passing does not establish
native-poll reentrancy, Node/libuv safety, physical input, animation smoothness,
configuration retention or compatibility with other Android versions/OEMs.
