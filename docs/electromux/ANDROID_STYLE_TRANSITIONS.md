# Native CSS control transitions

The first state-transition slice targets text, background and border colors on
actual native message-box buttons, picker buttons/rows/fields/checkboxes and menu
items. It reuses their native drawable states and existing Electron callbacks.
Static panels, template labels, native selects, geometry, shadows and window
entrance/exit animations are separate capabilities.

```css
button, menu-item, file-picker-row {
  transition: background-color 180ms ease-out, color 180ms linear;
}
button:active { background-color: #0f766e; color: white; }
```

The supported authoring form is the standard `transition` shorthand: a
comma-separated list of `color`, `background-color`, `border-color`, `border-radius`, `box-shadow` or `all`,
with optional duration, timing function and delay. `none` resets the entire
list. Omitted duration is zero; omitted timing is `ease`. Time values use `ms`
or `s`; duration/delay are nonnegative and bounded to 10 seconds each. Supported
easing names are `linear`, `ease`, `ease-in`, `ease-out`, `ease-in-out`, using the
CSS cubic-Bezier coordinates. Longhands, custom curves, steps, negative delays
and other properties are diagnosed unsupported. `all` includes the three color channels, uniform corner radius and single outer shadow. Hints and the existing selector cascade resolve
the shorthand as one property; entering-state timing controls a transition.

Initial presentation snaps to the resolved state. Subsequent state changes
retarget from the currently displayed colors, interpolating premultiplied sRGB
channels. Text always has its native resolved color as a fallback; backgrounds
can use the existing GradientDrawable's color. Border-color interpolation
requires explicit colors at both endpoints. Missing/unrepresentable endpoints
snap. Native ripple, geometry, enabled state, focus, accessibility and callback
ownership remain unchanged. Native effects may coexist with a CSS transition.

ValueAnimator applies Android's animation-duration scale once, including delays.
Disabled animations snap; hidden/detached views and drawable jump-to-current-state
finish at the target and cancel callbacks. A generation guard rejects retired
updates. Shapes are recolored in place; no per-frame shadow bitmap rebuild,
layout animation or repeated drawable construction is introduced.

Static containers do not currently animate theme changes. An Activity replacement
creates fresh presenters at their current theme state. No theme-change animation,
full browser transition semantics or cross-menu-model-refresh animation is claimed.

## Verification

Host parser/resolver tests cover shorthand lists/units/easing/delay, state
resolution, `all`, `none`, inline precedence and invalid-declaration diagnostics,
including ASan/UBSan. Android Java/ErrorProne/native/package checks are recorded in
build evidence. The three existing styling fixtures opt into transitions for
subsequent keyboard/API-driven review. These declarations are in the regression
fixtures, not automatically injected into the permanent demo or user apps.
The initial build selected install then stand by; subsequent user-authorized
real-View controller qualification is recorded below.

Reference: [Android ValueAnimator](https://developer.android.com/reference/android/animation/ValueAnimator).

Final Termux-signed ARM64 installation succeeded; build evidence records the artifact and checks. No postinstall device launch/tests were run.

## Empty ripple regression

Initial device review found styled pickers rejecting through Electron IPC with
`java.lang.IndexOutOfBoundsException`. The transition helper assumed a ripple
always contained layer zero. A standalone Android drawable regression reproduced
`LayerDrawable.getDrawable` -> `NativeTransition.colors` on a zero-layer ripple.
The shared extraction helper now bounds layer access and excludes `android.R.id.mask`;
empty/mask-only and non-shape backgrounds retain their native behavior. Dialog
construction failures also log their Java stack before returning the existing IPC
error, so future failures are diagnosable without changing API results.

`script/electromux/test_android_transition_drawables.py --serial <device>` compiles
the actual controller with a small Java regression, runs it via Android app_process,
and removes its unique temporary DEX jar. It does not start or interact with the
application. On the Pixel the old source fails and the corrected source passes
empty/mask-only/content-plus-mask/direct-shape/null cases. This test does not
qualify View-driven animation timing or picker interaction.

The user selected install and stand by for the correction; postinstall picker
interaction remains awaiting manual review or explicit test authorization.

## Menu shadow default-radius correction

The first styled menu regression exposed an existing shadow-adapter omission:
`NativeMenuStyle.background` used the no-default JSON lookup for an absent radius,
producing NaN. `NativeShadow.surface` then rejected that value while deriving its
caster descriptor. Backgrounds now default to a square zero radius, and native
radius extraction checks finite radius/density before serializing. The standalone
Android drawable test also covers NaN/default/rounded shadow shapes. The failure
log and passing rerun are kept separately; subsequent device-lock/blank-target
attempts were not counted as menu acceptance.

## Final regression acceptance

On the final menu-radius-corrected APK, 15 groups pass: six menu groups
(light/dark keyboard navigation, defaults, icons, lifetime and roles), five
message/dialog groups (light/dark styling, native-dialog results, synchronous
message boxes and browser dialogs), plus four picker groups (light/dark
open/directory/multiple/save owner-destruction cases and keyboard-driven
filter/overwrite/browser-input cancellation). Standalone Android drawable/shadow
checks pass, as do host parser ASan/UBSan and Android build/ErrorProne checks.
The original Calculator files are restored byte-identically and night mode is
restored to `yes`. Only keyboard/API interaction was injected.

Runtime evidence distinguishes
passing runs from the earlier crash and device-lock attempts. This qualifies
API/style regression behavior; quantitative transition timing, retargeting and
system-scale/disabled-animation acceptance were not part of that regression run.
Subsequent controller-level qualification covers these separately below. Picker physical
layout refinement stays deferred as requested.

## Real-View controller timing qualification

User approved a disposable test APK to avoid product debug hooks or a Chromium
rebuild. `script/electromux/test_android_transition_timing.py` uses the pinned
Android SDK's javac/D8/aapt2 tooling to compile unchanged production
`NativeTransition.java` with `NativeTransitionTestActivity.java`. This separate
debug APK is 49,547 bytes in the recorded run and uses a temporary test key.
It does not share the host UID, replace the host APK or modify application files.
Real attached/shown Android Views and framework ValueAnimator frame callbacks
supply the measurements. API 33+ is required for the public framework-scale getter
in this harness; Electromux's minimum SDK is unchanged.

```sh
python3 script/electromux/test_android_transition_timing.py \
  --serial 192.0.2.10:5555 --output /path/to/evidence
```

All 14 cases pass at each of system scales 1x, 2x and 0x (42 total): five named
easings, delayed transitions, independently timed text/background/border channels,
interrupted and rapid retargets, finish/hide/detach cleanup, premultiplied alpha
and zero duration. Each color channel is checked for intermediate values, easing
midpoint, delay and completion. Retargets start from displayed values; retired
callbacks stop. Hidden/detached moves snap, and later attachment remains usable.

A 600 ms linear background transition completed in 614 ms at 1x and 1208 ms at
2x; disabled animations applied immediately (2 ms in this sample). Independent
background/text/border targets of 600/200/400 ms completed in 601/202/401 ms at 1x
and 1199/417/800 ms at 2x. Measurements allow -70/+230 ms scheduling/quantization
variation and 30 color-byte easing-midpoint tolerance. These are frame-callback
measurements, not exact physical display timing. Raw samples remain in evidence.

The test package was removed, animator scale restored exactly to `1.0`, and the
three-level nested-menu review restored. Staged menu files and the original
Calculator backup were verified unchanged. The tested controller hash matches
the installed host build. No runtime changes or host APK rebuild were needed.

Timing evidence records
scope and limits. This qualifies the controller on real Views on the Pixel;
full Electron adapter-to-screen timing, other OS/devices and process-death behavior
remain separate work.

## Control corner radius

A stateful control can transition between two declared uniform radii. Set a radius on its normal rule and a second radius on its focus or active rule. For example:

```css
menu-item.popup { border-radius: 6px; transition: border-radius 180ms ease-out; }
menu-item.popup:focus { border-radius: 12px; }
```

The painter interpolates logical lengths, including fractions, and converts to physical pixels at paint time. Retargeting starts at the displayed radius. The drawable keeps its measured bounds. The shadow painter receives the displayed corner radius on each frame.

## Control shadow transitions

On controls with a shadow decoration host, `transition: box-shadow 180ms ease-out` interpolates horizontal and vertical offsets, blur, spread and premultiplied shadow color. Missing shadows and explicit `none` supply transparent zero-length endpoints. The state resolver selects the entering timing and the presenter retains its premeasured decoration bounds during the transition. Native panel shadows remain static.

The software shadow mask is rasterized again for changed shadow frames. Frame cost on long lists or large decorated controls needs measurement.
