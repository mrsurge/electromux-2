# Session preload registry contract

Run with an Electron binary:

```sh
xvfb-run -a /path/to/electron --no-sandbox --disable-gpu \
  spec/fixtures/electromux/preload-registry-app/main.cjs
```

Uses only real Electron Session APIs. Registers metadata on an in-memory
partition, checks validation and repeated lookup, then unregisters it and exits.
No preload file is executed. Success prints `ELECTROMUX_PRELOAD_REGISTRY_BASELINE`.
The sandbox/GPU options are for the Linux headless test environment.

The initial pass used official Electron 45.2.3, establishing the upstream
contract. It does not verify the modified desktop binary. Android exercises the
shared native helper through `context_ownership_probe.py --preload-registry-test`;
ordinary Android Session/bootstrap and renderer preload execution remain pending.
