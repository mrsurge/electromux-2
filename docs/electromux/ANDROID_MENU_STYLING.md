# Native menu styling

Status: built and installed; six automated device groups and inspected light/dark
captures pass. User visually accepted the held light-mode demo.
Uses the startup stylesheet and bounded CSS resolver described in
[NATIVE_STYLING_FOUNDATION.md](NATIVE_STYLING_FOUNDATION.md).

## Native identities

| CSS type | Native presentation | Automatic classes/state |
| --- | --- | --- |
| `menu-bar` | Application/per-window horizontal bar | Normal state |
| `menu-panel` | Root/nested popup panel, with the `.context` class on Electron context menus | Normal state |
| `menu-item` | Native label/check/radio/submenu row | `.bar` or `.popup`; `.checkbox`, `.radio`, `.submenu`, `.role-<role>` when applicable |
| `menu-separator` | Existing native divider | Normal state; native height retained |

The existing app-defined `MenuItem.id` supplies its CSS presentation ID.
It remains separate from command IDs, revisions and popup session tokens.
Constructor-time `presentationHints` accepts optional classes and supported
CSS strings. No HTML node, label-derived selector or Java-class mapping is needed.

```js
new MenuItem({
  id: 'export-action',
  label: 'Export',
  presentationHints: {
    classes: ['accent'],
    style: { 'font-weight': '700' }
  },
  click: exportDocument
});
```

Metadata is captured and validated during construction. Mutating the JS
`presentationHints` object or `id` later does not update native styling in this
slice; rebuild the item/menu when changing its presentation identity. Original
supported live fields such as label, enabled, visible, checked and icon retain
their existing refresh and command contracts. Desktop ignores this extension.
Per-item hints outrank matching ID/class/type/universal rules per property.

```css
menu-bar { background-color: #20242c; padding: 2px 4px; }
menu-panel { background-color: #252a33; padding: 6px; border-radius: 12px; }
menu-item { color: #e5e7eb; font-size: 16px; padding: 10px 14px; }
menu-item.bar { font-weight: 600; }
menu-item.popup.accent { font-weight: 700; }
menu-item:focus { background-color: #1e40af; color: white; }
menu-item:disabled { color: #6b7280; }
menu-item:checked { color: #6ee7b7; background-color: #064e3b; }
menu-separator { background-color: #64748b; }
```

Use light/dark media rules as for dialogs. A parent bar/panel supplies text
fallbacks; an explicit item declaration wins over inherited text. Optional IDs
may match multiple instances by design; they never authorize activation.

## Property and state boundary

Menu bar/panel styling supports colors, typography, padding and uniform
borders/corners. Rows keep native minimum touch heights and platform popup bounds.
The shared menu layout still clamps panels to the available viewport and scrolls
long menus. Separators keep their native line height; background color is their
primary visual property. No arbitrary menu layout engine is added.

Items support `:active`, `:focus`, `:disabled` and `:checked`. Checked comes from
the actual Electron model, including radio normalization; pressed/focused/enabled
come from the real native row. Font size/weight and padding always resolve from
normal state. State-dependent layout declarations are diagnosed and ignored;
state rules may change text/background colors, borders and corners. Missing
style values preserve the existing theme, disabled alpha and selectable feedback.
Explicit state colors are not additionally faded by the old disabled alpha.

Menu-item margins and item shadows are diagnosed and ignored. Normal-state
menu-bar/menu-panel margins are implemented in the pending review slice below. Menu-bar/popup outer
shadows have the source expansion below, awaiting new qualification; native
elevation remains the default when no explicit shadow is supplied. State layout
changes remain outside this contract. Panel clipping follows its selected radius.
The native overflow fallback Back row currently retains its built-in appearance.

The style adapter observes native drawable states; it does not replace key,
click, focus, selection-anchor, session or lifecycle handlers. Accelerator text
uses the item text appearance while remaining a separate native label; an item
background covers the entire row including that label. Check/radio indicators
and icons remain native drawables, with existing ownership and command behavior.

## Snapshot and lifecycle boundary

Electron's actual Menu/MenuItem model remains authoritative. The existing guarded
snapshot transports typed light/dark descriptors. It reads no presentation getters
from app JS during snapshot/dispatch: constructor-captured native metadata is used.
The no-sheet/no-inline-style path skips the resolver and keeps native defaults.
Model changes still retire stale popup sessions; styling never changes command
paths, enabled/visible authorization, callbacks, radio groups or menu-will events.
Configuration replacement creates fresh presenters selecting their current theme
from the retained process stylesheet. No stylesheet watcher or live metadata API
is introduced.

## Reproducible checks

- `python3 script/electromux/test_native_style.py --sanitize`: checked-state
  selectors, ID/class specificity and existing parser/resolver contracts.
- `script/electromux/test_android_menu_style.py`: explicit opt-in device runner;
  stages owned fixtures, runs styled light/dark keyboard qualification and existing
  model/icon/role/lifetime fixtures, then restores the original app and night mode.
  OS arrow/Enter/Back events require authorization; no touch gestures are injected.
- The lifetime fixture requires an actual Activity recreation handshake. The
  runner clears only its old test sentinels, performs the theme configuration
  change and then signals completion. It also deliberately crashes/reloads a
  renderer as part of the existing recovery test.

The permanent host demo File menu includes **Styled native menu item**, using
constructor hints and the original action/IPC readout. App stylesheets can target
its `native-style-demo` ID or `demo-accent` class. This does not enable a stylesheet
for the user's installed Calculator package.

## Findings before final qualification

Initial styled captures showed check/radio text truncation despite available
screen width. Applying a background/state observer after initial measurement
changed CheckedTextView indicator padding. The correction restores declared
padding rather than feeding the indicator allowance back as user padding, then
measures the fully styled rows before choosing popup width. Initial images remain
in external `evidence/native-styling/menu-device` as before-fix evidence.

The initial new harness omitted the lifetime fixture's Activity recreation
handshake and encountered an old completion sentinel. The corrected runner passes
the lifetime case on the same initial APK, establishing that timeout as a harness
issue. Final device qualification is recorded separately.

Dark-theme captures then exposed a parser integration defect: pseudo-class rules
inside a media body were being interpreted as declarations by Lexbor's mixed
block grammar. The media block was discarded, so both typed theme variants used
the light palette. The snapshot confirmed the wrong resolved values before Java
presentation. The correction uses Lexbor-recorded block boundaries and its
list-of-rules entry point for media bodies, retaining shared token/node/depth
limits and leaving vendor code unchanged. Host regressions cover dark normal,
focus and checked rules, nested theme conditions and the depth bound. The device
runner now checks actual typed light/dark colors as well as API behavior.
Before-fix images and descriptors remain in external `menu-fixed-device` evidence.

## Qualified checkpoint

The final Termux-signed ARM64 APK is `ElectromuxTermux-native-menu-theme-fixed.apk`
(SHA-256 `b0756c6b828224ee85245c890717a1c460d78b79fce5497a36e6477ea3a0c033`).
Six groups pass: light/dark styled keyboard navigation, original unstyled model,
styled icons, popup lifetime/recovery and roles. Typed theme descriptors are
asserted independently of screenshots. Nested-menu captures show complete
check/radio labels and readable light/dark palettes; the long-menu capture shows
native keyboard focus scrolling to the last eligible item. Host ASan/UBSan checks
and Android native/Java build checks pass. The original Calculator package was
restored byte-identically and night mode restored to `yes`.

See runtime evidence and
final build evidence. No automated
touch/scroll input was injected; physical press/ripple acceptance is not claimed.

The user reviewed the light-mode menu demo and accepted its appearance. The
optional `--cleanup-delay 2` replay pauses before activation/dismissal. Its later
inspection-connection loss near Back is retained as a failed replay, separate from
the successful full qualification above. The review demo remains staged on device
at the user’s request; its original app and theme restoration manifest is retained
externally under `evidence/native-styling/menu-light-review/restore.json`.

## Menu-surface shadow expansion (review pending)

`menu-bar` and `menu-panel` now retain outer shadows, reserving bounded layout space
and replacing native elevation when the property is explicit (including `none`).
Menu-item shadows and margins are covered by the later entry-decoration section. Bar/panel margin support is described below. The previous qualified checkpoint
above did not include this expansion. Current semantics, geometry/model-refresh
invariants and review gates are in the [baseline contract](NATIVE_STYLING_BASELINE.md).

## Per-edge shadow clearance, explicit margins and owner backing

Menu renderers now compute separate physical left/top/right/bottom shadow
extents. Popup windows reserve this allowance within their physical window;
menu bars draw it as overflow without changing their measured layout. Ordinary blur bounds come from the same Android
`BlurMaskFilter(blur / 2)` used by the renderer, using a cached 1x1 alpha-mask
probe. Offsets and spread then determine each edge's allowance; no fixed extra
2dp gap is added. A centered zero-offset/zero-spread shadow derives clearance
from blur alone. Unblurred downward/rightward offsets do not reserve matching
space above/left. Negative spread reduces clearance. Extremely large physical
blurs (>1024px) use a conservative bounded fallback rather than a large probe;
viewport-constrained popups may still clip an extreme shadow to retain usable
content. This is native renderer-aware clearance, not browser pixel parity.

The existing symmetric message-box/picker/button allowance is retained. This
slice does not change picker layout. Explicit `none` still disables native
popup elevation; an omitted shadow preserves platform elevation.

```css
menu-bar {
  margin: 0;
  padding: 2px 4px;
  box-shadow: 0 3px 3px 0 #0005;
}
menu-panel {
  margin: 4px 6px;
  padding: 6px;
  box-shadow: 0 3px 5px 0 #0007;
}
```

`margin` uses the existing nonnegative 1–4 value logical-px shorthand (Android dp).
Bar margins become actual native layout margins and remain independent of its
inner padding and shadow drawing. Initial attachment and later model refresh
apply/reset margins. Shadow extents never become menu-bar layout padding. Popup margins reserve
viewport clearance and introduce an anchor gap: top for below/aligned panels,
left for right-opening panels, right for left-opening panels. Selection popups
retain their finger/selection policy with top/bottom margin clearance added.
Large margins and shadows are constrained proportionally per axis to keep usable
native content. Overflow fallback, clamping, scrolling and keyboard lifetimes
remain native. Normal-state margins are frozen; state-dependent margins are
ignored/diagnosed, as are all menu-item margins.

Each window chrome now owns an opaque theme-colored menu slot, including
deliberate margins around its bar. This prevents that margin area exposing a
lower window's content when a floating window is visible. The backing is limited
to the menu slot; borrowed Chromium content and intentionally transparent dialog
surfaces are unaffected by that backing. No new styling token or window-style
API is added.

The existing read-only presentation diagnostics expose physical bar margins,
shadow insets and popup outer bounds for later geometry qualification. Android
build/Java/ErrorProne, host parser sanitizer tests and new drawable test compilation
pass. Initial validation compiled the new Android pixel checks without executing them
under the install/stand-by gate. The subsequent authorized device qualification
is recorded below; selection-menu physical acceptance remains separate.

### Anchored menu-bar shadow overflow correction

User clarified that a downward bar shadow should overlay the content below it,
not push that content away. The owning `FallbackTitleBar` now draws the bar's
cached `NativeShadow` after its children, translated from the actual bar border
box. Only CSS/native padding, explicit margins and row sizes affect layout.
Side/upward overflow is clipped at the owning window boundary when no margin
provides space, rather than shrinking the bar. The shadow has no View or input
region. Menu refresh invalidates its owner, and removal disconnects that host.

Popup windows still need physical shadow bounds, with border-box anchoring and
noninteractive shadow-envelope handling; their existing per-edge logic is retained.
The opaque owner-themed menu slot remains restricted to actual layout/margin
space. This source/build correction supersedes the earlier menu-bar reservation
approach. Visible overflow and underlying input acceptance were initially deferred under
the install/stand-by gate, then qualified in the runs below.

User visually accepted the installed paint-overflow correction and authorized
publication. That initial visual acceptance preceded the expanded automated qualification
recorded below.

## Shadow/margin device qualification

The unchanged installed APK passes the Android shadow renderer checks, including
seven pixel-for-pixel comparisons between tight per-edge renders and generously
padded reference renders. Positive/negative offsets, blur, spread, fractional
values and proportional constraints are covered alongside the earlier ripple and
radius regressions. All six existing menu groups pass: light/dark keyboard pane
navigation, defaults, icons, lifetime and roles.

The new `menu-spacing-app` fixture and `test_android_menu_spacing.py` driver use
actual Electron windows, isolated preload/IPC, native hierarchy bounds and PNG
samples. Eight geometry profiles pass: none, centered shadow, downward shadow and
explicit margins in both themes. Bar bounds remain `[0,241,1008,323]` and page
height 932 CSS px across all three shadow profiles. Adding
`margin:4px 8px 12px 16px` changes bar bounds to `[31,249,993,331]` at the tested
density and page height to 916 CSS px, without changing bar height. Four menu-model
refreshes per profile preserve geometry/document state. Context popup border
coordinates remain aligned with requested anchors after subtracting their
per-edge shadow allowance. Pixel samples show the bar shadow darkening web
content below it. Native menu margins on both main and floating windows remain
opaque over an intentionally bright striped page.

Keyboard activation beneath the shadow reaches Electron IPC. A separate user
tap also passed with `isTrusted:true`, `pointerType:touch`, and IPC counter 1→2.
A user-opened native File dropdown starts at its item anchor's bottom/left:
item bounds `[8,245,102,319]`, popup border `[8,319,195,489]`. The keep-open retry
retained PID 28402, window ID and document nonce, and left the dropdown open.

```sh
python3 script/electromux/test_android_transition_drawables.py --serial DEVICE
python3 script/electromux/test_android_menu_spacing.py \
  --serial DEVICE --ssh USER@HOST --output /path/to/evidence
# Optional user-tap scene (one-hour wait):
python3 script/electromux/test_android_menu_spacing.py \
  --serial DEVICE --ssh USER@HOST --input-only --manual-input --output /path/to/input
# User-opened File anchor; intentionally leave the fixture/menu active after success:
python3 script/electromux/test_android_menu_spacing.py \
  --serial DEVICE --ssh USER@HOST --bar-anchor-only --manual-bar --keep-open \
  --output /path/to/review
```

The host driver requires Pillow and websocket-client as well as adb/Termux SSH.
It injects keyboard/API actions, never touch/scroll gestures; physical taps come
from the user. Fixture focus is acquired after the bundled owner's startup.
Its mobile viewport is locked for stable geometry. Native title labels are
matched independently of duplicate taskbar labels; HTML accessibility nodes are
matched by physical position rather than assuming the native chrome subtree
contains Chromium's virtual accessibility tree.

Runtime evidence separates completed
geometry cases from harness setup failures and the initial manual-wait timeout.
The eight-case enclosing run restored the app when its four-minute manual wait
expired; its completed geometry checks remain valid. Subsequent input-only and
native-bar manual runs passed separately. Default cleanup deliberately force-stops
the test app to restore source files/theme; this briefly looked like an exit to
the user. The explicit `--keep-open` retry disables that cleanup after success,
keeps immutable restoration hashes and leaves the scene active.

The menu-review app and original Calculator backup were verified unchanged.
Current test-review staging is intentional; restoration paths/hashes are in its
external qualification manifest. Supplemental Tab traversal to the native File
item was inconclusive in the multi-window setup and is not claimed qualified;
File anchoring above used a physical user tap. Fresh selection-handle/menu touch
behavior, extreme blur fallback and additional OS/device combinations are outside
this result. No product runtime changes or host rebuild were needed for these tests.

## Entry decorations

Bar labels and popup commands support normal-state margins and one outer shadow. A popup command with an accelerator decorates the entire row, including its shortcut label. The native command View owns focus, keyboard activation, the submenu anchor and the Electron callback. The presenter reserves the largest shadow extent across the resolved interaction states before measuring the popup. Focus and press can change the shadow within those bounds. Separators use normal styling and keep their native divider thickness inside the decoration. Explicit margins replace the default divider spacing.

The [slate menu reference](themes/slate-menu/README.md) preserves the light and dark qualification styles and the two item-specific hints.
