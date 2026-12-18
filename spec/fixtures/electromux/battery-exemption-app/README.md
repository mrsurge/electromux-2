# Battery exemption fixture

Stage this fixture as the active app in a writable directory on the test host.
Create an empty `request` file beside `main.cjs` for each sample. The fixture
consumes the request and atomically publishes `result.json` containing the
main PID, the boolean exemption, and the effective WAKE_LOCK permission.
Remove the previous result before requesting the next sample.

For the Termux APK, capture the original package membership with
`adb shell cmd deviceidle whitelist =org.electromux.termux`. Sample once,
change only that package's user allowlist entry using the corresponding
`+org.electromux.termux` or `-org.electromux.termux` argument, and sample
again. Restore the initial entry even if an assertion fails, then check that
the third sample matches the first. The PID and WAKE_LOCK result should stay
constant across all three samples.
