# Calculator and dropdown reference demo

Overlay `demo-main.cjs` on a local copy of Electron Calculator 1.1.4, copy
`browser-select-styling-app` into `dropdown/`, and retain the Calculator package's
name/version/dependencies. Set that local package's `main` to `demo-main.cjs` and
`electromux.stylesheet` to `dropdown/native.css`.

The wrapper runs the original Calculator `app.js` and the separate native-select
fixture in the same real Electron runtime, alongside the bundled host demo.
Calculator source/assets/dependencies remain byte-identical; package metadata
selects this demonstration entry point. Calculator is not vendored into this
fixture. This composition is a demo harness, not an unchanged-package acceptance
claim. The striped menu geometry fixture remains available for regression tests
but is not part of this active demonstration.
