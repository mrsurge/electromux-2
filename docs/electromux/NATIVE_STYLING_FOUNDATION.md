# Native styling foundation

Status: implemented, built and installed. Host resolver tests plus ASan/UBSan and
five Android API groups pass. Stable light/dark captures inspected; user accepted the first-run proof of concept.

## Approved authoring boundary

An optional package.json field selects the startup-loaded master CSS sheet.
The field is `electromux.stylesheet`. Native Lexbor supplies the syntax parser;
the implementation contract below records its pinned vendored source subset.

Every host-owned presentation receives a semantic type automatically. Optional
app classes and IDs refine it. HTML, React and native/main-process callers use
the same presentation metadata contract; none requires a DOM node. React keys,
component names, Java implementation classes and translated labels are not
inferred selectors. Types such as `message-box` and `menu-item` illustrate the
direction; the complete catalog mapping remains to be specified.

Per-property precedence is explicit hints, ID, class, type, universal rule,
then system/built-in defaults. Original command IDs, Electron object identities,
cancellation tokens and lifecycle authority stay separate from styling.

See [the surface inventory](UI_SURFACE_INVENTORY.md) for ownership boundaries.
The first intended presentation is the native Electron message box, retaining
its exact response, checkbox, cancellation, owner and synchronous-call contracts.

## Source findings

- `MenuItem::Init` preserves app-supplied extra fields on its JS wrapper.
  App IDs and future style metadata therefore need not originate in HTML.
  Android's current menu snapshot does not transport styling metadata.
- `MessageBoxSettings::id` is a cancellation identifier, not a CSS ID.
  Message boxes currently have no general styling metadata path.
- Existing TE2-style fixtures explicitly map page requests to main-process
  window definitions. They do not automatically extract DOM IDs/classes.

## Standalone parser experiment

Read-only shallow reference: `/path/to/lexbor-reference`, upstream commit
`775b995f972ecc40ae5871f8870150d8692eb00f` (headers report 3.1.0).
Initially investigated at this revision; the implementation now pins the same
source revision. Android qualification remains separate.

Upstream `source/lexbor/css/config.cmake` declares only `core` as its module
dependency. The upstream syntax example `structure_parse_file.c` compiled with
49 core/CSS/POSIX C sources, C99, `-O2`, `LEXBOR_STATIC`, and libm. No HTML/DOM
module or external CSS runtime was linked. The source license is Apache-2.0;
vendoring must preserve applicable license/notices.

The executable exited successfully for a fixture containing universal-style
property declarations on types, classes, an escaped dotted ID, an unknown
Electromux-prefixed property, a dark-theme media rule, and a malformed declaration
followed by a valid declaration. Callback output retained the later valid rule
content. This proves structural parsing feasibility, not selector matching,
property validation, media evaluation, memory robustness or Android compatibility.

Consume token types and decoded values directly: the example's diagnostic
serialization displays `#dialog\.settings` as `#dialog.settings`. Re-parsing that
printed representation would lose the distinction between one escaped ID and
an ID-plus-class selector.

Local reproducibility artifacts are under
`/path/to/workspace/evidence/native-styling/`: `compile-command.txt`,
`compile.log`, `probe.css`, `probe.log`, and `lexbor-syntax-probe`. The host probe
is 430,928 bytes including the example and untrimmed modules; it is not an APK
size estimate. No source was added to Chromium or its dependency pins.

## Implementation sequence (first slice completed)

1. Fix the package field, catalog type mapping, supported selectors/properties,
   units, source-order ties and invalid-input diagnostics.
2. Pin/vendor the required parser sources and notices; add a bounded typed
   resolver with meaningful precedence, escape and error-recovery tests.
3. Load the sheet once at startup and retain theme conditions for re-resolution.
4. Apply the resolved descriptor to native message boxes, then qualify unchanged
   Electron results and visual light/dark behavior on Android.

Broader menu/picker/window styling follows the same resolver once this vertical
slice is verified. This work does not change app DOM CSS or external system UI.

## First implementation contract

The user approved this package entry and the four-property message-box scope:

```json
{ "electromux": { "stylesheet": "native.css" } }
```

The path is relative to the selected Electron application package, including
ASAR packages. Absolute paths and parent traversal are rejected with a warning.
A missing/unreadable/oversized stylesheet preserves system defaults; it does not
prevent the Electron app from starting. The loader runs during browser bootstrap,
before application main, and retains the parsed sheet for the process lifetime.
Stylesheet and manifest reads have a 1 MiB bound. No watcher is installed.

```css
message-box {
  background-color: #f4f4f4;
  color: #202124;
  border-radius: 12px;
  padding: 16px;
}
@media (prefers-color-scheme: dark) {
  message-box { background-color: #24262b; color: #eeeeee; }
}
.compact { padding: 8px 12px; }
#dialog\.settings { border-radius: 24px; }
```

Optional main-process metadata is independent of DOM or framework identities:

```js
await dialog.showMessageBox(owner, {
  message: 'Save these settings?',
  buttons: ['Save', 'Cancel'],
  presentationHints: {
    id: 'dialog.settings',
    classes: ['compact'],
    style: { 'border-radius': '16px' }
  }
});
```

Desktop ignores this Android extension. The optional augmentation in
`typings/electromux-native-style.d.ts` describes it for TypeScript consumers.
Malformed metadata throws a TypeError on Android before presenting a dialog;
unsupported CSS properties/values instead emit diagnostics and are ignored.

Supported selectors are universal, semantic type, class and ID, their compounds,
and comma-separated lists. No combinators, attributes or pseudo-classes are
implemented. Matching is against explicit presentation metadata, case-sensitive.
The implemented presenter type is `message-box`; accepting a selector for another
type does not imply that presenter is wired yet. Original Electron MenuItem IDs
are not yet transported to this resolver.

Specificity is the lexicographic ID/class/type count. The most specific matching
selector in a selector list counts once. Equal specificity uses source order;
later valid declarations win. Explicit in-code values overlay the resolved sheet
per property. An explicit zero overrides prior nonzero values. No automatic DOM
or native-widget tree inheritance is performed.

| Property | Initial values | Native application |
| --- | --- | --- |
| `background-color` | Hex RGB/RGBA, 3/4/6/8 digits; the 16 basic CSS colors and `transparent` | Message-box outer background; not individual button backgrounds |
| `color` | Same color forms | Native title, message/detail, checkbox text and button labels |
| `border-radius` | One finite nonnegative `px` length, maximum 256; unitless zero | Uniform outer corners; native content insets retained |
| `padding` | One to four lengths with the same unit/range, CSS top/right/bottom/left expansion | The custom message/detail/checkbox/action content column; native title spacing remains platform-owned |

Logical `px` maps to Android dp, independently of browser page zoom. The four
property names and padding shorthand follow the useful native-widget vocabulary
in [GTK 4 CSS properties](https://docs.gtk.org/gtk4/css-properties.html) (reference
snapshot: library 4.24.1). This is a bounded subset, not GTK feature parity.
Other color expressions, units, reset keywords, `!important`, `var()`, `calc()`,
layers and imports are diagnosed, not approximated.

Only `@media (prefers-color-scheme: light)` and `dark` are evaluated. Both typed
variants are resolved in native code, and Java selects the actual dialog Context's
current system theme when showing it. Activity replacement does not reparse the
sheet. Existing configuration-change cancellation of an open native dialog is
unchanged; the next dialog uses the new theme. This does not add live recoloring
of an already-open dialog or change `nativeTheme.themeSource` integration.

The host demo has a permanent **Styled native message box** button next to the
plain native fallback. It supplies a 24px radius and 16px padding in code, with
identity `demo-message` and class `demo`; colors remain system defaults unless
the application opted into a stylesheet. The six web-window examples are unchanged.

## Verification entry points

- `python3 script/electromux/test_native_style.py`: independent native resolver
  tests, including precedence, escaped IDs, invalid input, theme conditions and
  explicit zero values.
- Add `--sanitize` for AddressSanitizer and UndefinedBehaviorSanitizer.
- `spec/fixtures/electromux/native-style-app`: actual public Electron message-box
  calls with package-loaded CSS, optional metadata, and AbortSignal result checks.
  This is an API fixture; passing alone is not proof of visual styling.
- Existing native-dialog and sync-message fixtures cover unchanged result and
  nested synchronous-loop behavior. Device execution/visual acceptance must be
  recorded separately for the final APK.

Lexbor's unmodified core/CSS/POSIX source subset is now vendored at the exact
revision above under `third_party/lexbor`, with Apache-2.0 license and NOTICE.
Its notices also ship in `assets/LEXBOR_LICENSE`. GN separates source directories
to avoid duplicate object names and excludes only vendor targets from Chromium's
buffer-migration checker. No Chromium, V8 or Node pin or patch changes are needed.


## Qualified checkpoint

Final APK: `ElectromuxTermux-native-style-messagebox.apk`, 268,027,623 bytes,
SHA-256 `46ea458b5403d1a95ef1c581e2e4ec66a9d30175be6c07f023bafe06fa245751`.
Termux signer and ARM64-only contents verified. Installed APK hash and extracted
CLI runtime match. Native and asset build fingerprints are recorded in
evidence/m4-native-style-messagebox-build.json.

Runtime evidence records:

- native resolver precedence/escaping/theme/error tests, including ASan/UBSan;
- actual Android package-loaded CSS cases in light and dark mode;
- unchanged async message result/checkbox/abort behavior;
- unchanged sync integer results, renderer-IPC cancellation, nested loops,
  paused/resumed libuv, retained owner/frame/document, and owner destruction;
- browser alert/confirm policy and suppression regression checks;
- stable phase-checked screenshots for all five cases in both themes;
- original Calculator source tree restored byte-for-byte and night mode restored.

Earlier short-hold screenshots sometimes captured the next case or overlapping
entry/exit animations; those are excluded from case-specific visual acceptance.
The fixture was held longer and its progress checked before/after each retained
capture. No runtime change was made in response to these timing artifacts.

No manual button-tap acceptance, ASAR-packaged stylesheet device qualification,
live recoloring of open dialogs, or exhaustive device-version qualification is
claimed. Those limits do not change the passed public API regression results.

## Message-box button styling (next slice)

Implemented: real native buttons resolve as type `button`, with automatic
`.default` and `.cancel` classes from the original Electron result indexes.
Optional `presentationHints.buttons` is an array in the same order as `buttons`;
each entry accepts `id`, `classes`, and `style`. Labels remain ordinary Electron
strings and are never selectors. Dialog identity/styles do not propagate to
button geometry; universal rules match each surface independently.

Button states support `:active` (native pressed), `:focus`, and `:disabled`.
They count as classes for specificity and can be combined. Disabled appearance
support does not introduce an Electron API for disabling message-box buttons.
The adapter keeps the native Button's click/accessibility/focus handling.

The existing four properties apply to each button. Added border properties are
`border-width` (one bounded px length), `border-color` (supported CSS color), and
`border-style` (`solid` or `none`). Width defaults to zero, style to none, and
color to the button text color. Explicit none/zero overrides inherited values.
Button state descriptors are resolved natively for both system themes. Android
selects them from actual drawable states; Java does not parse CSS.

Box shadows are explicitly deferred to the following slice by user choice.


Button APK qualification: build and Java checks pass; host resolver/state tests
pass under ASan/UBSan. Styled light/dark fixtures and existing async, synchronous
(including nested-loop behavior) and browser-dialog groups all pass. Original
Calculator files and system theme were restored. Physical press/ripple acceptance
remains pending. See button runtime evidence.


The follow-up picker asset fix removes duplicate emoji generation (CSS pseudo
element plus asynchronous text icon) and gives each row one centered icon. The
user verified it live. It is packaged with the button checkpoint as
`ElectromuxTermux-buttons-picker-fixed.apk`, SHA-256
`61f2b104a22e0784e64c7a18c5d5242b5f8013a0261ee96f7b8d8da33e30c1f5`.
The native DSO is unchanged from the qualified button build; picker assets are
verified against the source in the signed APK.

## Single outer box shadow

Implementation built and installed; qualification is recorded below for the final APK.
User-approved scope is one outer shadow, for native message boxes and their
buttons. Example: `box-shadow: 0 4px 12px 2px #0008`. `none` explicitly overrides
a lower-priority shadow. The same selector, state, theme and inline cascade applies.

Accept two to four lengths (x, y, optional blur, optional spread), with an optional
supported color before or after the lengths. Unitless zero and px are supported.
Offsets/spread may be negative; blur must be nonnegative. Each magnitude is bounded
to 64 logical px for this first subset. Missing color/currentColor uses the
resolved native text color. Inset shadows, multiple shadows, unsupported units
and invalid colors are diagnosed and ignored. Existing normal length properties
retain their previous nonnegative 256px bound.

Rendering uses a rounded-box mask on a cached ARGB bitmap, then draws that bitmap
through the normal hardware-accelerated native View pipeline. The mask is blurred
on its small software Canvas; this does not switch the Activity, dialog, button
or Chromium content to a software layer. The Gaussian blur approximation is a
bounded native implementation, not a claim of pixel-identical browser output.
The original border-box interior is cut out, including for transparent surfaces.

The bitmap is regenerated on bounds/style/state changes, not on each frame.
Maximum bitmap dimension is 4096 physical px, with a four-million-pixel area
limit; a shadow outside those bounds is omitted. Retired bitmaps are left to
normal lifetime management because RenderThread may still reference them.

A shadow reserves native layout space around the surface. Buttons keep their
real click/accessibility identity and are hosted in a padding container; empty
shadow space is not an added button click target. A common maximum space across all buttons, both themes and all
resolved states is reserved so focus/press changes do not move siblings and
different shadow sizes do not create unequal visible button widths. This
can reduce available content width; it does not reinterpret CSS margins.
Explicit shadow policies remove toolkit elevation shadow/pressed-Z effects on
that surface, preventing two competing shadows. Missing box-shadow retains the
existing native behavior. No generic custom-window shadow API is implied.

Android's [hardware drawing support](https://developer.android.com/develop/ui/views/graphics/hardware-accel)
and [Paint reference](https://developer.android.com/reference/android/graphics/Paint)
differ on shadow-layer hardware support, so this implementation uses the explicit
cached bitmap path instead of relying on that discrepancy.


Initial shadow APK captures exposed content-padding loss when the window
background gained a shadow layer. The same APK reproduced this in light/dark
presentations; original captures are retained under `evidence/native-styling/
shadow-device` outside Git. Dialog padding now explicitly preserves original
insets plus reserved shadow space. API regressions passed on the initial build;
final corrected-APK visual/API qualification is recorded separately.


Final shadow APK: `ElectromuxTermux-native-shadow-insets-fixed.apk`, SHA-256
`468d04dffe7b9f45e518c217caa76cbd3e938e139791373e84fcbc82771aa1eb`.
Installed with original Termux signer, ARM64-only, CLI refreshed to exact hash.
Resolver ASan/UBSan and Android/Java checks pass. Final light/dark styled cases,
async message, nested synchronous message and browser-dialog groups all pass.
Corrected light/dark captures were inspected; original Calculator files and
system theme were restored. Physical user acceptance remains pending.
Shadow runtime evidence records
the final APK, captures, source fingerprints and scope limits.


User review caught unequal visible OK/Cancel widths: the initial implementation
reserved shadow space per button. The correction computes a group-wide maximum
across every button/theme/state, including buttons with no explicit shadow.
Each real button therefore receives the same available width; native hit bounds
remain the visible control. Native elevation is disabled only on controls with
an explicit CSS shadow policy. Final alignment captures/API evidence supersede
the earlier width-asymmetric checkpoint.


Alignment correction installed as `ElectromuxTermux-native-shadow-alignment-fixed.apk`,
SHA-256 `3c02a4e3c78c984d97b6f6b21916524d5612564ee91cb68d92caa855d631b61b`.
Native DSO is byte-identical to the prior five-group-qualified shadow build.
Java/Android checks and focused light/dark styled-dialog fixtures pass; captures
show aligned edges. Android's actual accessibility hierarchy reports both OK and
Cancel as 526 × 92 physical pixels in the captured case. Calculator files and
original night mode restored. Alignment evidence.

## Message-box template parts and typography

The next implementation adds these controlled native part types:

| `presentationHints.parts` key | CSS type | Owned native part |
| --- | --- | --- |
| `title` | `message-box-title` | Native title text; styled path keeps the system message-type icon alongside it |
| `message` | `message-box-message` | Message text |
| `detail` | `message-box-detail` | Detail text, present only when nonempty |
| `checkbox` | `message-box-checkbox` | Real CheckBox label/control, present only when configured |
| `content` | `message-box-content` | Content column below the title |
| `actions` | `message-box-actions` | Vertical native button group |

Each named part accepts optional `id`, `classes`, and `style`; the same
hint > ID > class > type > universal cascade applies independently to each part.
Unknown part names, nested part/button hints, or malformed metadata reject before
presentation. These types are independent of DOM/Java implementation identities.
No descendant selectors or generic Android widget-tree matching are added.

```js
presentationHints: {
  parts: {
    title: { id: 'settings-title', style: { 'font-size': '22px' } },
    detail: { classes: ['quiet'] },
    actions: { style: { padding: '8px', 'border-style': 'solid',
                        'border-width': '1px', 'border-color': '#808080' } }
  }
}
```

```css
message-box-title { font-size: 24px; font-weight: 700; }
message-box-detail { font-size: 14px; margin: 8px 0 12px; }
message-box-actions { padding: 8px; border-radius: 8px; }
```

Added declarations:

- `font-size`: finite positive px, at most 128. Logical CSS font px are applied as
  Android sp so system text scaling remains effective; page zoom is independent.
- `font-weight`: `normal` (400), `bold` (700), or integer 100–900, through native
  Typeface weight selection; no downloaded font engine or font-family support.
- `margin`: nonnegative one-to-four lengths using the existing 0–256px/zero
  grammar. CSS side expansion reserves an external decoration envelope around template parts;
  explicit margins replace pre-existing native part margins.
  Negative/auto margins and side-specific longhands are not implemented.

Existing color/background, padding, uniform radius and solid/none border
properties apply to these parts. Text properties inherit down the controlled
native template; a child's resolved properties supersede the inherited values.
Box geometry is applied to the target part only. Button rules still apply last
through the original per-button resolver and keep common shadow allowances.
Button font size/weight also support their existing state selectors, restoring
inherited native typography on leaving a state. New parts use their normal
state only in this slice; this does not add a checkbox state or checkmark-tint API.

When part styles are present, the presenter uses separate message/detail views,
a native custom-title row and an action container. The title remains an
accessibility heading, the type icon is retained, and checkbox state/results are
still provided by the actual CheckBox. Without part styles, the existing combined
message/detail and platform title remain. Empty optional content does not acquire
a placeholder view. Buttons retain their original order, click handling,
default focus, cancellation indexes and async/sync result paths.

The follow-up message-part slice supports normal-state box shadows and margins
on title, message, detail, checkbox, content and actions using the same bounded
decoration host as pickers. Controls and listeners remain native. Button margins
use their normal-state geometry; state-dependent margins are diagnosed and ignored.
Hierarchy preparation happens before first show. Outer-window margin sizing remains
a separate gap. Width/height, full layout CSS, part transitions, font shorthand and
arbitrary fonts remain outside this slice. Candidate device qualification is
recorded separately from the earlier template-part acceptance.

Template-part inheritance follows ordinary CSS intent: an inherited parent text
value is a fallback, while a matching declaration on the child is explicit.
For example, `message-box { color: white }` does not override `* { color: black }`
on its child parts. Define theme-appropriate universal text defaults or explicit
part rules. The first dark fixture exposed this exact contrast issue; its
universal dark text default was corrected without changing the resolver or APK.
Earlier captures are retained as before-fix evidence, and final styled captures
are recorded separately.


Template-parts APK: `ElectromuxTermux-native-message-parts.apk`, SHA-256
`1ca7a39a751a2baf9d197e46599d4c10ffed8aafa8f05ffb7695b1cceb16f281`,
268,048,349 bytes, ARM64-only, original Termux signer. Installed/CLI hash verified.
Host resolver tests with ASan/UBSan, Android TypeScript/Java checks, all five API
groups and corrected final light/dark style fixtures pass. Light/dark captures
were inspected, and Calculator files/system night mode were restored.
Template runtime evidence records
source fingerprints, captures, the fixture-only contrast correction and limits.
User physical interaction review and wider large-text/font-scale qualification
remain pending.


### Native check and radio accents

An explicit normal-state `accent-color` sets the checked indicator on Android
CompoundButton and CheckedTextView controls. Message-box checkboxes, the
filesystem picker's hidden toggle, checkable picker rows, menu check/radio
items and Chromium select choices use the same adapter. The presenter retains
the native indicator shape and restores the original tint when rebinding select
rows. Unspecified controls use their platform tint.
