# Native filesystem-picker styling

Status: built, Termux-signed and installed. The latest row/checkbox/filter-popup
and button-margin slice passes 15 real-View checks, six main integration groups,
both light/dark IME groups, unstyled fallback and bounded physical selection/
scrolling/checkbox checks. The current picker is deliberately left open for the
user's further review. Earlier sections retain prior-stage evidence scopes.

The shared startup stylesheet styles Electromux's real-filesystem picker behind
Electron `dialog.showOpenDialog[Sync]` and `showSaveDialog[Sync]`. These optional
Android hints do not change the original result, cancellation, owner, filters,
folder/multiple-selection or overwrite contracts. Desktop ignores the extension.
See [the CSS foundation](NATIVE_STYLING_FOUNDATION.md).

## Identities and metadata

The root type is `file-picker`. Named parts use `file-picker-<name>`:

| Part | Host-owned presentation |
| --- | --- |
| `title` | Picker heading |
| `navigation` | Bookmark/navigation row |
| `home`, `shared`, `up`, `path-toggle`, `navigate` | Existing navigation buttons |
| `path`, `filename` | Native single-line path and save-name fields |
| `status` | Listing/selection/error text |
| `list`, `row` | Flexible ListView and its native text rows |
| `hidden` | Show-hidden checkbox |
| `actions`, `cancel`, `accept` | Footer and existing action buttons |
| `filter` | Spinner container and selected label |
| `filter-panel`, `filter-row` | Native Spinner popup background/padding and dropdown rows |

Automatic classes are `open` or `save`, plus `directory` and `multiple` when the
selection mode permits them. They are available on root/part identities. Row
kinds additionally receive `folder` or `file`; these distinguish entry types
without confusing folder entries with directory-selection mode. Accept has
`default`, Cancel has `cancel`. Each row shares its part presentation identity;
filesystem names/paths are not inferred CSS IDs or classes.

```js
await dialog.showOpenDialog(owner, {
  properties: ['openFile', 'multiSelections'],
  presentationHints: {
    id: 'import-files', classes: ['compact'],
    parts: {
      title: { style: { 'font-weight': '700' } },
      row: { classes: ['entries'] },
      accept: { id: 'import-action' }
    }
  }
});
```

```css
file-picker { background-color: #f8fafc; border-radius: 16px; }
file-picker-row { color: #202124; padding: 12px 8px; }
file-picker-row.folder { font-weight: 700; }
file-picker-row:checked { background-color: #dbeafe; }
file-picker-path:focus { border-color: #2458a6; }
file-picker-accept { background-color: #2458a6; color: white; }
@media (prefers-color-scheme: dark) {
  file-picker { background-color: #20242c; color: #e5e7eb; }
  file-picker-row { color: #e5e7eb; }
  file-picker-row:checked { background-color: #1e40af; color: white; }
}
```

Hints override ID/class/type/universal rules per property. Root and container
text appearance supplies inherited text defaults; explicit part text wins.
`presentationHints.parts` accepts the table's names and bounded id/classes/style
metadata. Buttons use named parts, rather than positional message-box buttons.

## Layout and interaction boundary

Supported appearance uses the existing bounded colors, typography, padding,
borders and uniform corners. `:active`, `:focus`, `:disabled` and `:checked` use
actual native states on controls/rows; checked maps actual checkbox/activated-row
selection, not mere keyboard selection. Containers use normal appearance only.
Fonts and padding are frozen from normal state to avoid interaction layout jumps.
Card/navigation/actions/list/path/name/filter-control normal-state margins and
shadows are implemented. Row, hidden-toggle and filter-popup shadows plus normal
margins for all named picker parts, including buttons/title/status, now have
bounded device checks recorded below. Further user review remains open. Native disabled fading remains
when a picker control only overrides its normal text color; a distinct disabled
color takes precedence.

Optional decoration hosts preserve the real native Views and their original
outer layout parameters, including the flexible list weight. Margins and cached
shadow envelopes surround the border box independently of CSS padding. Fixed
template content and a minimum list/field region constrain extreme allowances;
the root also retains a 240dp minimum width when the viewport permits it. Safe/IME
insets and the existing 10dp outer clearance remain separate. Normal-state
decoration is frozen across interaction states; this slice does not interpolate
shadows or geometry. No row recycling, popup or filesystem callback is replaced.

The first decoration APK passed six main picker/interaction/API groups, but the
dedicated keyboard geometry check reproduced a 2px path-field/arrow center offset
twice. The native path row now reserves space above/below the real controls and
aligns their border centers independently of asymmetric wrapper envelopes. The
corrected build was installed and held as requested; the user then authorized
continuing. Both final light/dark IME geometry/cancellation groups pass, with
field and arrow sharing y453..545 and footer bottom1368 above IME top1441. The
file list remains visible and shrinks between fixed header/footer content.
Native library and demo assets are byte-identical between these two APKs; the
six main groups were run on the first APK, not repeated on the Java-only correction.
Extreme spacing/narrow bounds and long-list decoration remain broader qualification.
An observed warm-start self-exit before picker invocation remains unexplained;
the fresh cold retry stayed live. See
staged runtime evidence.

The file list remains the flexible viewport between fixed header/footer content.
Style padding stays inside the card; safe-system/IME insets and the outer 10dp
clearance remain separate. Native minimum control sizes, existing navigation,
scrolling, long-press selection, Back handling and asynchronous IO remain in place.
Styles do not create filesystem permissions or write the selected save destination.
Extreme typography/padding and keyboard behavior require device qualification.

Filter popup, overwrite confirmation and Chromium file-input transport now have
adapters and bounded runtime qualification described below. External
Android DocumentsUI cannot be styled here. The TE2-derived HTML picker continues
to use its own page CSS.

## Demo and checks

The permanent `file:///android_asset/index.html` page has a **Style native
filesystem pickers** checkbox. It applies explicit hints to the existing open,
folder, multiple and save controls; turning it off retains default examples.
The checkbox uses per-call hints and does not modify the Calculator's HTML/CSS.

## Row, checkbox and filter-popup completion

File/folder and filter rows keep their original native labels/checkmarks inside
an optional checkable decoration host. Android ListView still owns item positions,
selection, long press, keyboard routing and scrolling. Its item checked/activated,
pressed and enabled states reach the original label; accessibility exposes the
current text and checked state on the item host. Recycling unwraps the original
label only for the same style identity and does not stack another renderer.
Native `getHitRect` confines item hit testing to that label's border box, keeping
decorative gaps from selecting a file/filter. Checkbox callbacks and focus remain
on the original CheckBox. Native hit-test checks and bounded physical selection
pass; TalkBack and broader accessibility qualification remain separate.

Row and checkbox shadow changes snap to the resolved native state. Their maximum
shadow envelope across the current theme's states is reserved before measurement,
so checked/focused/pressed states cannot resize a row. Color transitions retain
their existing controller; shadows are not interpolated or rebuilt per animation
frame. Margins, fonts and padding remain frozen from normal state and diagnose
state-dependent geometry. Button margins surround the existing shared shadow
hosts; native path alignment accounts for nested margin/shadow hosts.

The user selected native placement for the filter popup. Its normal margins and
shadow are background allowances within Android's existing popup window, separate
from CSS content padding. Android retains anchor alignment, overflow direction,
clamping, selection and dismissal; margins do not introduce a new facing anchor
gap. Allowances are constrained against the viewport, anchor content width and
available vertical region. Explicit `box-shadow` (including `none`) selects a
popup-only public theme overlay with zero native elevation; a margin-only rule
keeps native elevation. The Spinner itself keeps its original theme. No hidden
API or replacement popup presenter is used.

The [AOSP Spinner](https://android.googlesource.com/platform/frameworks/base/+/refs/heads/main/core/java/android/widget/Spinner.java)
and [ListPopupWindow](https://android.googlesource.com/platform/frameworks/base/+/refs/heads/main/core/java/android/widget/ListPopupWindow.java)
background-padding paths informed this integration. The reference is not a claim
that every Android release has identical geometry.

The permanent styled-picker checkbox and dedicated CSS fixture include subtle
row/toggle/popup shadows and button margins. Unstyled controls keep the original
hierarchy. Popup shadow-area physical behavior, extreme/narrow geometry, RTL and
TalkBack remain separate qualification scopes.

```sh
# Builds real-View checks only; no device access or installation.
python3 script/electromux/test_android_picker_decorations.py \
  --compile-only --output /path/to/check-build
```

With separate authorization, omit `--compile-only` and supply `--serial` to install
and remove a disposable test APK. It exercises checked/pressed/enabled propagation,
native item hit testing, checkbox callbacks, original views/weights, nested path
alignment and popup elevation/allowances. Compilation alone is not test execution.

The real-View harness was subsequently executed: all 15 checks pass and its
disposable package was removed. On the exact installed APK, all six main
picker/interaction/API groups and both light/dark path/IME groups pass. Path field
and arrow share y453..545; footer bottom1368 stays above keyboard top1441.
Automated fixture runs restored the original combined app byte-identically and
the original dark theme before the manual review began.

In a dedicated temporary folder, the user long-pressed Alpha and selected Beta,
scrolled through 80 additional rows to the end, returned and opened both files.
Native checked rows and the two-selection count agreed; recycled bottom rows had
no stale checked state. Open/Cancel bounds remained exactly unchanged, and the
real Electron IPC result returned the two expected paths. A separate physical
Show hidden toggle produced a checked CheckBox and a visible hidden sample.
The initial combined prompt had left the checkbox off and was not counted as a
checkbox pass. Default native TextView rows and the original cancellation result
also pass without decoration. No source fixes were needed during this run.

At the user's request, the row-stage styled picker was left open at the sample
folder with Show hidden enabled. Its sample files and guarded cleanup manifest
remain retained. The user subsequently authorized replacing that scene with the
[picker-details](ANDROID_PICKER_DETAILS.md) APK, then standing by. Do not remove
the sample folder until directed; the latest install/standby gate owns device work.
See runtime evidence.

Host parser/resolver tests cover picker selectors, folder/checked/focus states
and dark media rules. The public native-dialog fixture additionally checks
invalid picker metadata. Build/typecheck/Java checks and device qualification
are recorded separately; source support alone is not runtime acceptance.

Build, signing, source fingerprints and the install/standby gate are recorded in
build evidence. No post-install
launch or device tests are authorized until the user gives the next go-ahead.

## Bounded device qualification

On the installed APK, light/dark open, directory, multiple and save cases pass
real owner-destruction cancellation checks. Eight stable screenshots were retained;
inspected open/light/dark, save/dark and directory/light images show themed cards,
readable rows, bold folders, action styling, outlined filename entry and explicit
zero-radius override. Original metadata validation and sync-file owner/IPC/libuv
regressions pass with the picker stylesheet loaded. No native input was injected.
Calculator files were restored byte-identically, along with the original theme.
The CLI was refreshed to the installed APK before the run.

See runtime evidence. The four
passing groups do not establish successful selection, long-press/checked-state
interaction, overwrite interaction or IME behavior. Those remain physical checks.
The earlier install/standby gate was lifted by the user's request to run tests.

## Physical acceptance

The user confirmed successful single/multiple file and folder selection, new-save
paths, overwrite confirm/cancel and path/filename keyboard resizing with styling
enabled. This supplements the automated cancellation checks above; it is user
physical validation, not injected-input automation.

## Picker styling follow-up (installed; bounded device checks pass)

The Spinner keeps its original adapter/selection/navigation behavior. New
`file-picker-filter-panel` and `file-picker-filter-row` types accept optional
`parts['filter-panel']` / `parts['filter-row']` metadata. The popup background
supports colors, borders, corners and padding; rows support the same normal-size
and native interaction-state policy as other picker controls. The actual native
popup owns scrolling/measurement. Background rounding does not claim arbitrary
clipping of opaque row backgrounds or GTK pixel parity. Popup text inherits its
popup panel's text values, independently of the picker card.

Overwrite confirmation uses existing `message-box`, `message-box-title`,
`message-box-message`, `message-box-content`, `message-box-actions` and `button`
styles with an automatic `overwrite` class. Replace has `default`; Cancel has
`cancel`. No new public dialog API or nested result token is introduced. The
existing save generation/owner guards and confirm/cancel callbacks remain intact.
Absent stylesheet rules preserve the original platform prompt. Checkbox/detail
parts are absent because this prompt does not contain those controls.

Managed Chromium `<input type="file">` single/multiple choosers receive the same
process stylesheet through a native JNI adapter. They have `open` and `browser`
classes, plus `multiple` as appropriate. Actual input accept filtering, selected
file completion and owner/navigation checks remain unchanged. HTML attributes,
DOM classes/IDs and webpage CSS are not translated into native style identities;
this path has automatic semantic types only. Raw unmanaged views do not obtain
this managed styling path or Electron privileges.

The permanent demo's styling checkbox now includes filter-popup hints. Overwrite
and browser-file-input examples use the app's master stylesheet; per-call picker
hints are not silently copied to an unrelated message-box identity. Qualification
must separately inspect both themes, filter changes, overwrite confirm/cancel and
single/multiple Chromium chooser completion before claiming this follow-up works.

The follow-up APK is installed with the original Termux signer and ARM64 ABI.
Native/TypeScript/JNI/Java ErrorProne and host sanitizer checks pass. No app launch
or device tests followed installation; the user-review gate remains in force.
See follow-up build evidence.

## Navigation demo and interactive qualification

The permanent styling checkbox also styles Home/Shared storage/Up with outlined
6px corners and compact padding/type, and Go/path-entry arrow with blue backgrounds
and white labels. The normal demo stays unchanged when the checkbox is off.

`test_android_picker_style.py` now includes the staged `picker-interaction-app`
and `test_android_picker_interaction.py` driver. This opt-in driver requires
explicit permission for OS Tab/arrow/Enter/Back and programmatic HTML file-input
activation. It uses real Electron/HTML calls and read-only native accessibility
snapshots, with no taps or scroll gestures. Intended checks cover filter popup
selection/list reload, nested overwrite cancellation and confirmation without a
picker-side write, and managed single/multiple browser chooser cancellation.
The staging runner restores the original app/theme. Results are recorded only
after the final installed APK completes the suite.

## Final navigation/follow-up qualification

On `ElectromuxTermux-picker-navigation-demo.apk` (SHA-256
`27401f4fbe157fcb83fd072d9cb93af3d072dff690c43fdb70c1dae2a7fc8044`),
six clean groups pass: light/dark picker owner-cancellation/captures, light/dark
keyboard interaction, original dialog metadata/API checks and synchronous-file
IPC/libuv checks. The native DSO is byte-identical to the preceding follow-up APK.
Representative captures show the outlined top row/blue Go, both themed filter
popups and overwrite prompts, and themed browser single/multiple choosers.
Keyboard filtering exposes the previously filtered file; overwrite Back leaves
the save picker open, and Replace returns the original file without writing it.
HTML chooser tests cover cancellation and a live owner, not successful file delivery.

The initial test compared `/data/user/0` literally with canonical `/data/data`.
The corrected fixture verifies dev/inode identity and unchanged bytes. Another
initial light run failed its short owner wait; the user reported possible cat
input. Clean diagnostic runs measured light owner closure at 35–44ms; the cause
of the interrupted run is not proven. Neither retry required a runtime change.
Original evidence remains retained separately. The runner now records teardown
timestamps with a bounded 10-second observation window.

Calculator files and the original theme were restored byte-identically after
each clean group batch. The CLI matches the installed APK. See
runtime evidence and
final build evidence.

## Picker-button shadow expansion (review pending)

Navigation and action Button types now retain outer `box-shadow` descriptors and
reuse the message-box button shadow renderer. Other picker types still diagnose
unsupported shadows; margins remain pending. Stable shadow groups, native Button
state handling and adaptive footer behavior are specified in the
[baseline contract](NATIVE_STYLING_BASELINE.md). The permanent styling checkbox
mixes Shared storage/Go/path-arrow/accept shadows and shadowless siblings. This
new slice needs device review; prior six-group evidence covers the pre-shadow APK.

## Path-row alignment, icon and list demo

A user capture exposed different visible border boxes: the path field was 69px
high at y=413..482, while the arrow button was 92px high at y=433..525 and only
52px wide. Its shadow host consumed part of the original fixed 48dp width.
The fix disables row baseline alignment, centers both controls vertically, gives
them matching minimum/actual heights, and reserves 48dp **plus** the button shadow
allowance horizontally. Text is explicitly centered vertically in the path field.
The original editor-action/navigation/keyboard callbacks remain unchanged.

The Unicode arrow is replaced by `res/drawable/ic_picker_navigate.xml`, a bundled
Android vector loaded through the generic Drawable API in a real Button. It keeps
its accessibility label, native ripple/input, style-derived tint, aspect ratio and
RTL mirroring. A porter can replace the XML with a PNG of the same resource base
name and update the corresponding GN resource input; no Java/JNI change or SVG
parser is required. Icons are monochrome/tinted glyph resources in this slice,
not a new runtime image-selection API.

The permanent styling checkbox now gives `file-picker-list` a subtle translucent
gray background, border, rounded corners and padding. This uses the existing list
part and leaves scrolling/row selection and the flexible viewport intact.
The same styling is included in the qualification fixture.

The user approved focused post-install keyboard/API geometry checks with the IME
open in both themes. `test_android_picker_style.py --geometry-only` stages the
owned fixture, checks field/action height and center, verifies the button has no
text glyph and retains its full width, captures the list/footer and restores the
original app/theme. This focused run does not replace full shadow/menu regression
qualification. Results are recorded after the final APK completes it.

### Verified alignment checkpoint

The user physically confirmed the correction. On the installed final APK, both
light/dark IME checks report field `[50,437,826,529]` and icon button
`[846,437,938,529]`: matching 92px heights/centers, with the full 92px action width.
Footer bottoms are 1387px, above the native IME content top of 1441px. Both
screenshots show the vector icon and list frame. Original cancellation results,
Calculator source hashes and the original theme are preserved. No taps/scrolls
were injected. These are focused checks; broader new-shadow/menu qualification
remains separate. See runtime evidence
and build evidence.

### Permanent demo dark palette

The bundled demo's “Style native filesystem pickers” toggle now also applies
its test fixture's dark slate palette: `#20242c` card, `#e5e7eb` text,
`#94a3b8` field borders and `#252a33` filter panel. The demo reads
`nativeTheme.shouldUseDarkColors` on each open and copies its hints before
applying the palette, preserving the existing light presentation. This is demo
configuration; app stylesheet media/state rules remain the reusable styling
path. It does not copy the fixture's checked-state rules into inline hints.
