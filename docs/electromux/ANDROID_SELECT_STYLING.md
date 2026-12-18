# Chromium native select styling

Ordinary HTML `<select>` popups can use the application's startup native
stylesheet. Chromium still owns option indices, disabled/group eligibility,
single-choice completion, multiple-choice confirmation, cancellation, scrolling,
accessibility and frame lifetime. This does not change inline HTML listboxes or
introduce an Electron dialog API. Page CSS continues to style the HTML element.

## Native template parts

| Type | Native target |
| --- | --- |
| `browser-select-panel` | Phone dialog/list panel or tablet anchored list |
| `browser-select-row` | Option label and its native checked/interaction state |
| `browser-select-group` | Nonselectable option-group heading |
| `browser-select-accept` | Multiple-choice OK button |
| `browser-select-cancel` | Multiple-choice Cancel button |

Every part receives `.browser` and either `.single` or `.multiple`. DOM IDs and
classes are not copied into these native identities. The existing stylesheet
resolver handles universal/type/class rules and system light/dark variants;
only typed descriptors reach Java. No CSS parser is added to Chromium or Java.

Solid backgrounds, colors, typography, padding, borders and corner radii use the
shared native adapters. Rows use the existing color transition controller and
`:active`, `:focus`, `:disabled`, and `:checked` states where meaningful. Selected
tablet options map to the same checked appearance; group headings remain
nonselectable. Fonts/padding are resolved from normal state to keep scrolling and
measurement stable. Native touch-target minima and accessibility wrappers remain.

Panel margins and one outer `box-shadow` are implemented for the phone dialog
and tablet anchored dropdown. Their device geometry/input qualification is pending.
Only `browser-select-panel` supports these declarations in this slice; row/group/
button shadows and margins remain diagnosed and omitted. Static panel transitions
are not implemented.

Margins reserve nonnegative per-edge viewport clearance. Phone dialogs center
within that remaining area. Tablet dropdowns also use the facing margin as the
anchor gap (top when below the control, bottom when above). Native overflow
orientation stays authoritative. Normal-state margins/shadows are frozen for
measurement; interaction states cannot resize a popup.

The shared cached native shadow renderer supplies independent left/top/right/
bottom overflow allowances. Shadow pixels occupy a native drawing envelope,
not CSS padding or row space. Touches in that envelope dismiss rather than
selecting an option. Explicit `box-shadow: none` suppresses the platform shadow;
a margin-only rule retains the platform background/elevation. Extreme margins
and shadow allowances are constrained to retain usable content. A clipped or
constrained extreme shadow is preferable to an unusable popup.

The usable minimum is measured from a native option row and list padding. Phone
dialogs also reserve the original decor padding and the measured confirmation
button bar. Decorative margins are reduced first, then shadow allowances, to
retain that minimum within the available viewport. This prevents maximum margins
from compressing the options and confirmation buttons into a narrow strip.

Tablet shadow compensation must also leave a nonempty anchor rectangle. Vertical
shadow allowances are capped against the anchor height plus its facing margins;
otherwise an oversized shadow can invert that rectangle and displace the popup.
This cap can clip a deliberately extreme vertical shadow while preserving native
above/below placement and the requested facing margin.

The phone presenter stores its initial native geometry and padding once, then
recomputes bounded window dimensions/position from the current visible frame.
The tablet path extends Chromium's existing anchored popup with an optional
background and per-edge viewport inset hook. Background padding is the shadow
envelope; the visible border is compensated back to its anchor, independently of
the native scroll list. Other Chromium embedders receive no new behavior unless
they call the optional hook.

## Integration and qualification

An optional, per-WebContents Chromium `SelectPopup.StyleProvider` supplies an
appearance adapter at popup creation. Its default is absent; other Chromium
embedders retain original behavior. Existing dialog/dropdown constructors remain
available. The adapter never receives a selection callback or frame capability.
The host installs it for managed surfaces; each popup obtains a fresh resolved
snapshot. Existing Chromium navigation/hide/destroy routing remains authoritative.
Recycled labels restore native defaults before rebinding, and group/disabled
phone rows use separate recycling types. No extra row click listeners are added.

The reference app is
[the select fixture](../../spec/fixtures/electromux/browser-select-styling-app/).
It exercises light/dark styles, Unicode, disabled options/groups, single/multiple
selection, an 80-item scrolling list and actual Electron IPC acknowledgements of
`input`/`change` events. Bounded Pixel acceptance now covers phone keyboard/physical selection, multiple-choice OK and Back, long-list keyboard recycling, light/dark palette pixels, navigation/window-close retirement, and physical single-choice selection in the temporarily widened tablet branch. See runtime evidence.

Review both phone and tablet presentations: selection/OK, Cancel/Back preserving
values, disabled/group exclusion, checked appearance, no duplicate browser events,
long-list recycling, light/dark recreation, and popup retirement on navigation or
window destruction. Passing compilation does not qualify these runtime behaviors.


Tablet keyboard-only selection remains inconclusive: MOVE_HOME/Enter did not
change the value in that probe. A subsequent user tap selected Alpha and produced
the exact trusted event pair and IPC acknowledgement. Neither a real tablet nor
TalkBack was tested. Physical multi-selection retained Alpha and added Beta to
Gamma; evidence records those actual values rather than the suggested exercise.
The original display override/density/theme and prior app plus both backups were
restored with hash checks. No runtime source changes were made during testing.

The same installed APK also passes all six existing menu regression groups and
a default native-select check without matching select CSS. The default check used
a temporary select on the restored managed app page; no app files changed.


## Panel shadow/margin review gate

The reference stylesheet now requests `margin: 12px 16px` and
`box-shadow: 0 8px 12px 0 #0008`. Preserve the active combined Calculator/dropdown
package and its backups when deploying that stylesheet. The user selected
install then stand by for this build: no post-install launch, CDP, or device tests
until authorized. Earlier acceptance below/above applies to the appearance-only
APK, not this new geometry implementation.

Pending checks: light/dark and no-shadow baselines; asymmetric shadow extents and
margins; above/below anchor gaps; extreme viewport constraints; long-list scrolling
with visible OK/Cancel footer; shadow-envelope input dismissal; repeated layout
without cumulative padding; native single/multiple events and lifecycle teardown.


## Delayed shift after native elevation removal

The first panel-geometry APK exposed a post-open rendering defect: the native
Alpha row remained at `[128,678,879,800]`, but its painted rectangle moved to
`[190,740,941,862]`. The 62px translation in both axes clipped the card against its
new window surface. The user independently observed the delayed onset.

The custom-shadow path had removed native window/decor elevation from a layout
callback after initial attachment. Android window elevation changes surface
insets; the observed pixels match the original root drawing translation outliving
the crop change. The optional `prepareDialog` hook now sets zero native elevation
before `AlertDialog.show()` creates the initial attached surface. The post-layout
geometry callback no longer changes elevation.

The corrected Termux-signed APK passes a direct paint/layout regression: both
settled captures have Alpha bounds `[128,678,879,800]` in native hierarchy and
pixels, with zero delta on all four edges. This qualifies the reported phone
single-select defect, not the rest of the new geometry matrix. See
diagnosis and evidence.

Run with the installed fixture and authorized programmatic popup/Back input:

```sh
python3 script/electromux/test_android_select_geometry.py \
  --serial 192.0.2.10:5555 --output /path/to/evidence
```

The runner uses the existing selected-color fixture, requires an explicit
light/dark mode, waits for the select DOM, preserves its selection, and removes
its own ADB forwarding/XML artifacts. It does not stage apps or inject gestures.


## Initial geometry before the first visible frame

A subsequent user report exposed a smaller, separate 18px snap left after opening.
Native videos captured the card at full width from x102..942 and then x84..924 in
both single/multiple cases. The earlier settled-frame test passed because it only
measured the final state.

The preparation hook now receives the real attached select anchor, creates the
ordinary native dialog hierarchy without showing it, applies its appearance,
measures its natural size, and sets shadow padding/window dimensions/position
before `show()`. The native preferred-dialog-width pass is retained using the
optional configuration resource via public Resources lookup; missing configuration
falls back to available width. This avoids widening the existing native card.
The layout listener handles later viewport changes instead of completing initial
setup after a visible frame. Native opening animations remain enabled.

The startup regression fails against the previous installed APK and passes on the
final build. Exact-final-width card centers remain stable in both popup types;
near-final-width encoded frames vary 0px/single and 2px/multiple within the test's
2px tolerance. Settled native/pixel row edges also match exactly. The final card
measurement differs from the previous native window by 1px of rounding. See
startup evidence.

```sh
# Requires websocket-client, Pillow and PyAV (av); no APK install/staging.
python3 script/electromux/test_android_select_startup.py \
  --serial 192.0.2.10:5555 --output /path/to/startup-evidence
```

The runner defaults to the dedicated dropdown page, whose controls are in the
viewport. Host-page controls can be off-screen after a cold start; those probes
must not be counted as popup acceptance. No automatic scrolling is injected.
Subsequent bounded qualification passes all 28 phone/simulated-tablet geometry
cases, including no shadow, margin-only, both asymmetric directions, large
spacing and supported maximum values. The final APK also passes the settled
pixel and both startup-video regressions. A physical tap at a marked point inside
the bottom shadow dismisses without changing selection or emitting events.
Physical scrolling reaches the last of 80 added options while OK/Cancel retain
identical native bounds; Cancel preserves Alpha/Gamma without events. Temporary
DOM additions were removed, and app/backups/display/theme were restored. This is
bounded Pixel acceptance, not real-tablet or exhaustive accessibility/lifecycle
qualification. See constraints evidence.

### Frosted select panels

On a managed window using a sampleable Chromium SurfaceView and Android 12 or later, `browser-select-panel` accepts `backdrop-filter: blur(12px)` with a translucent `background-color`. The phone dialog samples behind its content and action footer. The tablet dropdown samples behind its list. Option text and native check indicators draw above the filter. The Frost demo uses the menu-panel tint in both system themes. The multi-select footer adds 4dp on each horizontal side of OK and Cancel. Their height is 48dp, expanding when the label and its vertical padding require more room.
