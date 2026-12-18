# Upstream prompt rejection

Same ordinary fixture for stock Electron 45.2.3 and Electromux. Asserts exact
synchronous Error name/message in the first page script and isolated preload,
with/without preload, after reload and in a new BrowserWindow. Renderer Node
remains unavailable. No Android input is injected. Results are written to
userData/electromux-prompt-compat-test/result.json.

This does not qualify subframes, initial about:blank, raw reference views or
renderer-loss recovery; those remain separately scoped.
