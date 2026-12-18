# Android animation timing and six reference dialogs

Android's opt-in `presentationHints.animationTiming` selects the timing of known
window effects. It changes native presentation, not page CSS, Electron identity,
preload or IPC. Stock desktop Electron ignores these presentation hints.

```js
presentationHints: {
  role: 'dialog',
  placement: 'center-owner',
  animation: { enter: 'fade', exit: 'fade' },
  animationTiming: '2x',
  android: { cornerRadius: 24 }
}
```

## Value contract

| Value | Meaning |
| --- | --- |
| Omitted or `'1x'` | Normal effect durations, independent of nonzero Android scale settings. |
| `'2x'` | Twice as fast: halve each effect's normal duration. |
| `'0.5x'` | Half speed: double each effect's normal duration. |
| `150`, `'150'`, `'150ms'` | Each animated phase takes150ms; this is not a combined cycle budget. |
| `'system'` | Native entrance follows Android's window scale; native Animator exit follows Android's Animator scale. |
| `0`, `'0ms'` | Instant presentation/dismissal, without waiting for an animation. |

The normal durations are pop entrance240ms/exit160ms and fade entrance180ms/exit120ms.
An effect selected as none remains unanimated regardless of timing. System-disabled
animations always win, including explicit multipliers/durations. Disabling either
the window-animation scale or Animator scale disables these custom transitions.

Multiplier strings accept finite0.01x..100x. Durations accept finite0..60000ms,
rounded to whole milliseconds when configuring the native Animator. Outer ASCII
whitespace is trimmed. Strings without x or ms are also milliseconds. Unknown
units, negative values, nonfinite values and wrong types reject before native
window allocation. This is a small CSS-like unit convention, not a CSS parser.
An explicit custom timing requires explicit fade/pop/none effects; selecting the
system effect delegates its unknown platform timing too, so only the system
timing override is accepted with it. No timing hint preserves existing platform
behavior for the system effect.

## Native implementation

System timing retains the existing native Window entrance resource. Normal1x
also retains it when Android's window scale is1, preserving the first reference
popup. Other explicit timings disable that entrance resource and animate the
live Chromium surface using native alpha and View translation. SurfaceControl
alpha handles the independent GPU layers; View translation keeps the ordinary
native layout coordinate handling. There is no entrance screenshot freeze, JS
animation, substitute renderer or deferred Electron show event.

A first-presented-buffer callback starts a custom entrance after the existing
host render thread has submitted the frame. Generation/view/owner checks reject
stale callbacks. A missing-frame watchdog restores ordinary presentation; pause,
hide, renderer replacement, configuration transfer and destruction cancel entry
work. Interrupted close carries current entry alpha/translation into the inert
exit image. Normal close cancellation remains on the existing Electron path.

Explicit durations compensate for ValueAnimator's effective scale rather than
mutating device settings. API33+ reads its actual cached duration scale; older
Android uses the settings value. At system timing, platform scale is retained.
The disposable closing image uses the same policy, and its cleanup watchdog
accounts for the resolved scale/duration. The real web contents is not retained
for a dismissal animation. See [dismissal/radius contract](ANDROID_PRESENTATION_POSITIONS.md).

## Bundled demo matrix

Exactly six Electron dialog buttons live on `file:///android_asset/index.html`.
The separate legacy native AlertDialog probe is outside this Electron section.
The first button label and example definition are unchanged from the preceding
installed APK, including placement, effects, geometry and12px radius.

| Case | Effects | Timing | Radius |
| --- | --- | --- | --- |
| Bottom · pop up/down (protected first) | Pop up/down, bottom-center | Default1x | 12px |
| Bottom + offset | Pop up/down, bottom-center, y:-24px | 0.5x | 24px |
| Center | Fade in/out | 2x | 24px |
| Center · fixed entrance | Fade in, no exit animation | 150ms | 12px |
| Center · no animation | None | Default1x | 12px |
| Center · system timing | Fade in/out | System | 24px |

The shared card, close X, OK/Cancel and actual Electron IPC remain the same.
Desktop retains its500px requested width and3px CSS radius. The second radius and
mobile edge padding are Android presentation overrides.

## Acceptance

The six-case Pixel and stock Electron45.2.3 desktop harness checks count, hints,
renderer isolation and each result. Pixel additionally checks both native sizes,
matching CSS tokens and Activity recreation with the raised window's live state.
A separate policy check changes both device scales to2 and0, exercises default1x,
2x, fixed150ms and system, and restores the original values. Native logs measure
actual entry/exit events; remote CDP round-trip times are not animation durations.
The options fixture checks rejection before allocation, accepted number/string
forms, fixed numeric timing on both visible phases and close cancellation.

Acceptance evidence includes the six
Pixel/desktop results, native frame/screenshot inventory, protected-first source
comparison, timing-policy cases, option validation, event logs, videos, CLI
regression and source/APK fingerprints. Normal native event durations: slow popup
entry481ms, fast fade entry96ms, fixed entry148ms. At device scale2, default1x
popup entry246ms (nominal120 scaled by2), fast fade95ms (nominal45), fixed150ms
entry152ms (nominal75), system fade exit274ms including scheduling. At scale0
no custom entrance or closing image is started. The fixed numeric150 test on a
visible paired-fade window measures150ms entrance and163ms dismissal including
startup. Both settings are restored to1x after inspection.

Eight invalid radii and16 invalid timing cases reject before allocation;
13 accepted timing forms, radius bounds and close cancellation pass. Temporary
fixture staging is removed and the original package/main restored. No screenshot
is used for custom entrance; the live page continues running. Full interruption,
older-Android runtime, nonrectangular input and separate/protected media-overlay
qualification remain outside this gate. Activity recreation retains the timing
policy and document, while cancelling the old custom entrance; platform Activity
reattachment transitions are distinct from an explicit BrowserWindow show.

The reference host's native URL/back/forward toolbar has been removed. These six
controls remain ordinary bundled-page content; no HTML address bar replaces the
native one. Safe-area insets, cold-start intent URL, navigation controller/Back
input and root renderer recovery retain their existing paths. A Java-only APK
rebuild passes the six-case and controlled-root-recovery checks with identical
native library and dialog bounds. Toolbarless host evidence.
