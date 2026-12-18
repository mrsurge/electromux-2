# Common native styling baseline

The approved baseline is solid backgrounds, typography, spacing, borders/corners,
one outer box shadow and CSS state transitions across the host-owned presenters.
Images, gradients and CSS keyframes remain later work. Use the small GTK 4-referenced
vocabulary and existing hints > ID > class > type > universal > system precedence.
Native widget layout, input and Electron API behavior remain authoritative.

## Running routine regression checks

Run `python3 script/electromux/test_host_java.py` from the Electron checkout for
dialog placement and margin budgeting. It compiles the production geometry class
on the workstation with the workspace JDK, JUnit and Hamcrest. Run
`python3 script/electromux/test_native_style.py` for CSS parsing and resolution.
Both work offline in the synced workspace and leave the installed app alone.

For changes that reuse a qualified presenter, prefer the host test that exercises
the changed decision. Compile the affected Android adapter if its wiring changes.
Use live device checks for new platform behavior or a specific discrepancy that
host tests cannot observe, such as a physical pinch bypassing a stored setting.

## Current coverage

This table separates implemented paths from qualified behavior. It supersedes the
older build/standby descriptions previously collected in this document.

| Controlled surface | Appearance/spacing | Outer shadow | CSS state transitions |
| --- | --- | --- | --- |
| Message-box outer panel | Appearance, padding and bounded outer margins implemented | Qualified | Static/theme transitions pending |
| Message title/message/detail/checkbox/content/actions | Implemented, including bounded margins | Implemented; bounded native/message regression checks pass | Pending where applicable |
| Message-box buttons | Appearance/padding/normal margins implemented; bounded message/picker checks pass | Qualified | Shared controller supports colors, uniform radius and single outer shadow |
| Picker navigation/action buttons | Appearance/padding/normal margins implemented; bounded geometry/input checks pass | Implemented; picker/regression evidence recorded | Shared controller supports colors, uniform radius and single outer shadow |
| Picker card/navigation/actions/list/fields/filter control | Appearance/normal margins implemented; bounded device checks pass | Implemented; visual review and bounded picker/IME checks pass | Field color adapter implemented; containers static |
| Picker rows/hidden toggle | Appearance/padding/normal margins implemented; bounded native and physical checks pass | Implemented; fixed state envelopes/recycling/input checks pass | Native state selects the target color, radius and shadow within a fixed envelope |
| Picker filter-popup panel/rows | Appearance/padding/normal margins implemented; bounded light/dark interaction checks pass | Implemented; native popup/elevation checks pass, stress/physical shadow-area checks separate | Rows use the picker state adapter for colors, radius and shadow. Panel is static |
| Menu bar/popup panels | Appearance and normal margins qualified | Qualified, including bar overflow over content | Static panels; no geometry/shadow interpolation |
| Menu labels/items/separators | Appearance/padding/normal margins implemented | Implemented for labels, rows and separators | Item colors, radius and shadow interpolate. Separators use normal state |
| Browser alert/confirm and managed file input | Share actual Electron message/picker paths | Same capabilities as their presenter | Same capabilities as their presenter |
| Chromium native select | Phone/tablet appearance and panel margins qualified | Panel shadow qualified, including supported maxima | Row and action adapters share color and radius painting. Panel shadow is static. Row/button shadows are filtered by the resolver |

The shared controller covers text, background and border colors, uniform radius,
and single outer shadows on decorated controls. Pixel timing checks cover Android
animation scales 0×, 1× and 2×. Presenter integration and painted-frame checks
are recorded separately. This does not qualify every widget/state or animate static
containers. See [transition contract](ANDROID_STYLE_TRANSITIONS.md).

Select geometry now passes 28 phone/simulated-tablet cases, settled pixels,
opening video, physical shadow dismissal and physical long-list/Cancel checks.
See [select contract](ANDROID_SELECT_STYLING.md) and
constraints evidence.
Menu evidence is in [the menu contract](ANDROID_MENU_STYLING.md); picker
appearance, physical results and IME checks are in
[the picker contract](ANDROID_PICKER_STYLING.md). Selection-menu handle touch,
supplemental File Tab traversal, other platforms and exhaustive lifecycle cases
remain distinct qualification scopes.

## Current staged picker completion

The user selected staged implementation and review on 2026-11-17:

1. Container and text-field shadows plus normal-state margins: card, navigation,
   actions, flexible list, path/name entry and the filter control. Build/install,
   then wait for visual review before device qualification.
2. Row/hidden-toggle/filter-popup shadow and margin handling, preserving Android
   recycling, checked state, popup bounds and input semantics. Separate build/review.
3. Reconcile remaining applicable message/menu spacing and shadow gaps, then
   shape/shadow transition coverage and the full matrix before broader expansion.

The first stage uses optional decoration hosts around the real native Views.
Original outer layout parameters/weights remain on the hosts. Padding remains
inside each widget's border box; margin and shadow space stay outside. Geometry
is frozen from normal state and constrained to retain native fixed content and a
minimum list/field region. Safe-system/IME insets and the picker's existing outer
clearance remain independent. The list retains its weight and scrolling behavior.
No listener, filesystem result, selection index or Electron identity moves to a
replacement control. Controls with no decoration keep their original hierarchy.

Picker physical-layout polish remains deferred. Native decoration has visual
acceptance, six main groups on the initial APK and both light/dark IME groups on
the final alignment correction. Long lists, extreme spacing and narrow bounds
remain broader qualification; see evidence.
Row/toggle/popup and button-margin source adapters are now implemented for the
second stage. The user selected keeping Android's native filter-popup
placement; margins reserve background clearance rather than a facing anchor gap.
All 15 real-View checks, six main integration groups, both light/dark IME groups
and bounded physical row/checkbox/scrolling/IPC checks now pass; user review is complete. The user released the scene hold; guarded sample files
remain available. See runtime evidence.

## Presentation boundaries and later work

Web content, including the TE2 HTML picker, retains ordinary Chromium CSS.
External Android DocumentsUI is system-owned. Native window/title/control/shell
styling is the separate planned window track. Unsupported declarations must be
diagnosed rather than reported as implemented baseline features.

Picker button shadows keep shared bounds across sibling controls and both themes/
states; real Buttons retain focus, input and accessibility. Menu bars paint shadow
overflow over content without adding layout/hit space; only deliberate margins
and padding separate the bar. Popup native-window allowances remain separate.
These semantics must survive subsequent adapter work.

After the baseline coverage/evidence reconciliation, use the four light/dark demo themes in [the plan](PLAN.md) to exercise the framework before expanding its property vocabulary.
Android app settings/permissions and native-window styling remain planned tracks.

Message-part follow-up now passes 46 native View checks, six picker integration
groups and five message styling/API/sync/browser groups on the installed
Termux-signed ARM64 candidate. The permanent styled-message demo exercises the
new part shadows and button margins. Original app/theme were restored. Outer-window
margin geometry remains separate. See runtime evidence.

For a native message box, four-sided margin reserves clearance inside the owner’s visible frame. The presenter measures the finished dialog before showing it and centers its preferred width within the remaining area. On a narrow frame it reduces oversized horizontal margins proportionally to preserve up to 240dp of content width plus decor padding. It then measures at the chosen width and caps vertical margins against the space left by the measured content. The overwrite prompt uses the same calculation. Omitted or all-zero margins use platform placement.

## Window chrome palette

The startup stylesheet can set background and text colors for `taskbar`,
`taskbar-button`, `title-bar` and `title-bar-control`. The active window's
button, title and controls acquire the `.active` class. Active task buttons
default to contrasting text against their resolved fill. A floating Electron
window uses `floating-window` and `floating-window.active` for its foreground
border. Set `border-width`, `border-style` (solid or none), and `border-color`
individually. Width uses logical CSS pixels. The outline paints inside the
existing outer bounds. Theme overrides use the existing color-scheme media query.
The shell's window ordering, hide/show policy and draggable bounds still determine
which native Views appear and receive input.

See the [two-window example](../../spec/fixtures/electromux/window-chrome-app/native.css).

Floating Electron windows use a 12-DIP uniform radius by default. On a frameless window, Electron's `roundedCorners: false` requests square corners. With rounding enabled (the default), `floating-window { border-radius: 20px; }` supplies the floating radius. The per-window `presentationHints.android.cornerRadius` overrides either request, including an explicit zero. Filling the workspace removes the floating clip; restoring the window reapplies its resolved radius. Android clips the chrome and Chromium masks exposed content corners. Earlier pixel-level mask qualification.

The `taskbar`, `taskbar-button`, and `title-bar-control` types each accept a uniform `border-radius`. An explicit zero squares the specified surface. An omitted radius uses the Android theme. The strip clips its background and children to its outer outline. Buttons round their native background layers, keeping the theme’s content insets and ripple. A button’s `.active` class follows its Electron window.

## Owner-backed modal backdrop

An Electron child BrowserWindow presented as an Android dialog with a live parent
and `modal: true` can style the area behind it through the startup stylesheet:

```css
modal-backdrop {
  background-color: #30486060;
  backdrop-filter: blur(12px);
}
```

Only selectors naming the semantic type `modal-backdrop` opt into these
properties. Theme media queries apply. A declared tint replaces the built-in
modal dim and accepts transparent colors. Without a tint declaration the
existing dim applies. Blur accepts one nonnegative px length up to 256px,
unitless zero, or `none`. Android 12+ implements blur behind the dialog window
through the system compositor, subject to device support and system blur settings.
Black tint uses the system dim layer. Colored tint is drawn in the owner decor overlay and removed on hide or dismissal.
The dialog keeps its normal Electron owner, input and close behavior.

The Pixel qualification compares the native title and striped Chromium owner
content with the patterned dialog foreground, including hide, reshow and close.
Native message boxes, protected/video layers and stacked modal chains are separate
qualification scopes. [Fixture](../../spec/fixtures/electromux/modal-backdrop-app/native.css).

On the bundled demo page, **Open blur modal** opens a centered Electron dialog with a 24px backdrop blur and a 13% black tint. Its main process supplies the declaration for that dialog, so the example works with any installed app stylesheet. Close it with OK, Cancel or ×.
