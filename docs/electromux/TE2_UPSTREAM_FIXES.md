# TE2 upstream fixes exposed by Electromux

Two confirmed fixes belong in the shared TE2 sources. Both are applied to the local TE2 0.2.356 implementation and were verified on a Pixel. Upstream merge is pending. Paths below are relative to the TE2 source root.

## 1. Measure the dialog card’s border box when fitting its window

**File** `desktop_client/electron/src/dialog/index.ts`, function `desiredSize()`.

Replace `Math.max(180, Math.ceil(card.scrollHeight))` with `Math.max(180, Math.round(card.getBoundingClientRect().height))`. Keep the existing width policy and minimum height.

The card fills the window. Its scroll height excludes its borders. The resize observer previously measured 319 CSS pixels in a 320-pixel window and asked Electron to resize to 319. Each subsequent resize lost another pixel until the dialog reached 180. Measuring the full border box makes the feedback loop settle at the requested height.

**Verified on Pixel.** The corrected prompt stayed at 479 × 320 throughout a 3.5-second observation, returned the edited Unicode string, closed, and restored editor focus. TE2 TypeScript checks passed. Rebuild the dialog renderer bundle and source map from the updated source.

**Desktop regression check.** Exercise an actual prompt on a desktop session that runs `fitWindow()`, including at fractional display scaling. Sample the height across multiple observer callbacks and check that it stays stable. The Wayland guard in `desktop_client/electron/src/main/dialog-host.ts` bypasses the native resize call, so a Wayland run alone cannot exercise this feedback loop. X11, Windows and macOS results are still open.

## 2. Mirror the opener’s viewport policy into Settings and Projects popups

**File** `app/static/js/te_modal_surface_portal.mjs`, function `mirrorDocumentStyles()`.

Include `meta[name="viewport" i]` in the existing selector for copied style and stylesheet nodes. Reuse the existing clone, mirror marker and cleanup so each refresh picks up the opener’s current declaration. An opener with no viewport declaration continues to use browser defaults.

The named blank child has its own document head. Copying styles alone produced the same computed 13.6px font in both documents, yet Chromium laid the child out at 980 CSS pixels and scaled it to 0.489×. Mirroring the viewport brought the same open window to 479 × 760 CSS pixels at 1×, matching the editor. Publish the updated static module through the normal TE2 asset packaging and refresh existing editor sessions to load it.

**Regression check.** On a narrow viewport, open both Settings and Projects. Compare the opener and child visual viewport scales, inspect readable controls, and exercise scrolling with enough content to overflow. Reopen a surface and check that mirror refreshes do not accumulate viewport tags. The corrected geometry and served asset were verified on Pixel; the long-content case and desktop matrix remain open.

## Related work and ownership

TE2’s extension and sidebar windows also need a way to return from fullscreen. The TE2 maintainer is handling that control separately.

The Electron screen and window-bounds bindings, first paint for initially hidden modals, popup adoption, focus restoration, Termux PATH, and native drag regions are Electromux runtime changes. Their implementation stays in the fork. Dialog qualification · Popup, process and drag qualification
