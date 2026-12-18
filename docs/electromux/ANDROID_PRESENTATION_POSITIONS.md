# Native dialog placement, offsets and presentation demo

Android BrowserWindow and BaseWindow now accept an opt-in presentationHints
extension. Role dialog uses the existing native Dialog surface; placement and
animation are independent. The dialog's HTML remains ordinary renderer content
and communicates through actual Electron preload/contextBridge/IPC.
The earlier placement-only acceptance is retained in
historical evidence. The corrected
bundled-page, paired-animation and mobile-sizing acceptance is recorded in
current evidence.

```js
new BrowserWindow({
  parent: owner,
  modal: true,
  width: 500,
  height: 320,
  presentationHints: {
    role: 'dialog',
    placement: 'bottom-center',
    animation: { enter: 'pop-up-from-bottom', exit: 'pop-down-to-bottom' },
    offset: { x: '0px', y: '-24px' },
    android: { cornerRadius: 12, mobile: { width: 'available', edgePadding: 10 } }
  }
});
```

## Coordinate contract

| Setting | Meaning |
| --- | --- |
| center-owner | Center over a visible owner's content rectangle; otherwise use the available Activity area. |
| center-screen or center | Center in the available Activity area. |
| top-left, top-center, top-right | Align the window to the corresponding top anchor. |
| center-left, center-right | Align to the corresponding side at vertical center. |
| bottom-left, bottom-center, bottom-right | Align the window to the corresponding bottom anchor. |
| bottom | Existing alias for bottom-center. |
| offset.x | Move right for positive values, left for negative values. |
| offset.y | Move down for positive values, up for negative values. |

All anchors except center-owner use the Activity's visible area. "Screen" here
means that available Activity area, including in multiwindow, not the entire
physical display. Status/navigation bars are excluded. The final rectangle is
clamped to that area, and oversized requested dimensions are reduced to fit.
Position is recalculated on the Activity decor's global layout changes and when
the surface is shown or reattached. This is initial geometry/inset support, not
full IME/multiwindow qualification.

Offsets may be finite numbers (logical pixels), strings ending in px (the same
logical Android dp/Electron DIP units), or strings ending in %. Percentages use
the anchor area's width for X and height for Y, not the dialog's dimensions. For
center-owner the anchor area is the owner's rectangle. Examples: x:12, y:'-24px',
x:'5%', y:'10%'. The default is zero on both axes. Values are limited to magnitude
32768 logical pixels or 1000%, then final bounds are clamped. There is no CSS
parser, calc/em/vh unit support, top/right/bottom/left inset syntax or CSS transform.

Role currently accepts only dialog; other roles reject. Unknown fields and
invalid values throw before allocating a native surface. Stock desktop Electron
ignores presentationHints, preserving its requested width/height and normal
window presentation. Host-manifest override and public TypeScript declarations
remain pending.

## Android-only compact geometry

`android.mobile.width: 'available'` fills the available Activity width on screens
whose visible width is at most560 logical pixels. `edgePadding: 10` insets the
available rectangle by10 logical pixels on all sides. This controls the native
surface rather than adding space inside its HTML. Larger Android windows retain
the normal requested width, and stock desktop Electron ignores the whole hint.
Offsets still apply after selecting the anchor; the final rectangle is clamped
inside the padded area. Padding accepts finite values0–64. The defaults are no
mobile width override and zero padding.

## Native corner radius

`presentationHints.android.cornerRadius` accepts a finite number from 0 to 256 in
logical pixels. Frameless child windows default to 12 DIP when Electron’s
`roundedCorners` is true or omitted. An explicit false requests a square window.
The numeric hint takes precedence, including zero. Floating application windows
also support the [native stylesheet](NATIVE_STYLING_BASELINE.md). Android
clips the live main compositor buffer and any inert closing image to the rounded
outline. The host applies an antialiased corner-coverage mask after Chromium
draws and before presenting the GPU buffer; the page CSS is not changed. Ordinary
Android View outlines alone did not clip this separate SurfaceView. The value survives Activity reattachment
and renderer replacement. It is not inferred from arbitrary DOM elements.

The demo uses one12px value for the native hint and the shared HTML card's CSS
custom property. The HTML page background is transparent and the card owns its
background. The desktop fixture ignores the Android hint and retains its3px CSS
default. A reusable app component can share its own design token the same way;
there is no React/JSX-to-native-widget translation or generic renderer API for
changing native window shape.

## Native animation and lifetime

Animation accepts shorthand system, none, fade, pop-up-from-bottom, or an object:

```js
animation: { enter: 'fade', exit: 'fade' }
animation: { enter: 'fade', exit: 'none' }
animation: { enter: 'pop-up-from-bottom', exit: 'pop-down-to-bottom' }
```

Object axes default to none. Entry accepts fade/pop-up-from-bottom/none; exit
accepts fade/pop-down-to-bottom/none. System is accepted only for both axes
together. The fade shorthand selects fade entry and exit; the pop-up shorthand
selects pop-up entry and pop-down exit. Native resources provide180ms/140ms fade
and240ms/180ms translated entry/exit. Android owns these transitions; no renderer
CSS simulates them. The earlier resource-only gate did not prove visible exits:
the user reported they were missing, and immediate AW teardown removed the live
surface. Explicit fade/pop exits now use the inert-image path below. System scaling applies and disabled ValueAnimator selects no
animation. Resting placement is independent of the transition.

Window identity, parent/modal policy, IPC, close cancellation and destruction
stay on the existing Electron path. Offsets are plain presentation data stored
with the native surface and reused when configuration recreation rebuilds its
Dialog. The same raised child survives two configuration recreations and then
returns its Cancel result through its existing preload. No animation completion
event is used to defer IPC or synthesize Electron lifecycle events.

Full interruption/repeated-transition, accessibility/IME and owner-movement
qualification, broader roles, persistent host-manifest policy and independent
library extraction remain later work. This constructor extension does not expose
new renderer privileges or grant the raw reference page Electron IPC access.

## TE2 positioning reference

The inspected source is the user's local TE2 0.2.356 release, read-only:

- desktop_client/electron/src/main/dialog-host.ts, fitWindow (lines408–437): center
  native bounds over the main parent, constrain size to parent/work area and clamp
  the result to the display work area. The adjustment returns early on Wayland.
- app/static/js/te_dialog.mjs, INLINE_STYLE (lines228–241): inline browser fallback
  uses a fixed flex layer centered on both axes; at widths up to560px it aligns
  cards to the bottom with10px padding.
- desktop_client/electron/src/dialog/dialog.css supplies the desktop card theme.

These paths are beneath
/path/to/te2-release-0.2.356/linux-0.2.356/work/source. The demo borrows the basic
visual conventions (dark card, header, border, body and actions), not TE2 runtime
code. TE2 is not required by Electromux or the example app.

## Bundled interactive demo

The permanent controls are on the original APK page
`file:///android_asset/index.html`. The stale "will follow" placeholder is removed.
They open bottom pop-up/down, raised bottom, centered fade in/out, centered
fade-entry/instant-exit and centered no-animation examples. Each uses the same
TE2-style HTML card with a close X, Escape, Cancel and OK. This is a small shared
HTML component following TE2 visual conventions, not TE2's JSX implementation.

The raw reference page uses a trusted, fixed-name host-demo connector to request
an example. It does not receive Electron IPC, Node access or arbitrary window
construction capability. The process-owned controller creates a real BrowserWindow
with an isolated sandboxed preload; its X/OK/Cancel use actual ipcRenderer.send
and ipcMain with exact sender/current-frame checks. A dedicated host callback
reports the result to the raw reference page. No separate Electron owner app is
selected and no installed user package/main is modified.

The three APK demo assets are copied to the runtime-owned `host-demo` directory
on startup. The original browser Node environment loads the fixed controller with
Node's module loader after browser_init. This demo is available in the opt-in
browser-app host build; builds without real browser Node reject the request.

`spec/fixtures/electromux/presentation-app` is a separate desktop regression
fixture sharing the dialog HTML and equivalent hints. It is not the APK demo
entry point and must not be left selected as a substitute for the bundled page.
The older staged-demo evidence establishes the earlier placement/offset subset,
not acceptance of these newer controls, animation pairs or mobile geometry.

## Corrected demo acceptance

All five permanent controls pass on the Pixel and equivalent shared-card desktop
fixture under stock Electron45.2.3. X, OK and Cancel return the expected result;
renderer require is undefined. Android native frames are970 physical pixels wide
inside a1008-pixel display, leaving19 physical pixels per side at306dpi:10 logical
pixels after rounding. The raised example moves46 physical pixels upward for its
24 logical-pixel offset. Window attributes select the expected pop-up, fade,
fade-entry-only or zero animation resource. Centered and bottom screenshots show
the card with the close X and normal content rendering. No frame-by-frame timing
or new manual animation acceptance is claimed.

The raised dialog retains its live page nonce and DevTools target across two
night-mode Activity recreations and still returns Cancel. The raw root target is
replaced during recreation as expected; the host result callback reaches its new
view. Desktop content remains500 pixels wide, ignoring the mobile override.
CLI/NAPI/fork/fuse regression passes after refreshing the launcher. Original app
manifest/main hashes remain unchanged; no staged owner app or temporary entry is
left installed. The APK is ARM64 only, built with normal Ninja -j7; Android browser
and host header-dependency checks pass.

## Dismissal implementation and limits

Once Electron accepts close, the native surface registry retires the live entry.
For a shown/resumed, healthy explicit fade/pop exit, PixelCopy reads the most
recent main compositor SurfaceView buffer with an80ms bounded wait and4Mpixel
allocation limit. The callback runs on the host render handler; an abandoned
copy is recycled by its late callback and never acts on a replacement view.
Missing/oversized/failed captures fall back to immediate destruction. Hidden,
paused, failed-renderer, none and disabled-animation paths also close immediately.
This is a one-shot close cost; there is no continuous screenshot polling.

The same Android Dialog replaces live content with a non-focusable,
non-touchable ImageView and disables Window exit resources to avoid a second
transition. AW/WebContents is destroyed immediately in the normal path; no web
surface, Electron identity or IPC receiver is kept alive to wait for animation.
An Android ValueAnimator fades the inert ImageView or fades/moves it downward,
then dismisses it. Closing images live in a separate identity-checked registry;
pause, configuration change and terminal Activity detach discard them. A1s
watchdog covers a view that never receives its next animation frame. Bitmaps used
by RenderThread are released through normal references rather than recycled
under a pending display list.

The snapshot covers the main compositor buffer, not separate protected/video
media overlays. Capture fallback does not promise an animation. Frame timing and
allocation-failure/large-window qualification remain limited to recorded device
evidence. No Electron close event or IPC reply is synthesized by the animator.

## Exit pacing and native-only masking follow-up

Exit now animates the native ImageView, avoiding WindowManager relayout on every
frame and the window manager's downward-position clamp. Normal explicit exit
settings are160ms for pop-down and120ms for fade, compared with240ms and180ms
entry. The prior inspection temporarily set animator_duration_scale to5 while
window_animation_scale stayed1, making exit look much slower than entry; that
setting was restored. Final timing acceptance must use normal scales.

For the GL host, a small corner-only shader multiplies existing premultiplied
color/alpha by rounded coverage. It uses the same platform EGL/GLES dispatch as
the host context, saves/restores the GL state it changes, and owns a program that
is released with that EGL attachment. Radius0 skips the pass. No Chromium patch,
new renderer or Node/V8 hot-path change is required. The Vulkan host has an
analogous Skia difference/clear mask; compilation does not establish Vulkan
runtime acceptance. Separate media/protected overlays are not rounded by the
main-buffer mask and remain outside current qualification.

The first APK's normal demo looked rounded because CSS matched the hint. An
independent forced-square-CSS test exposed missing native clipping; a same-APK
scrcpy-off retry reproduced it before any host-mask change. That failed test is
retained as evidence and must not be counted as native-radius acceptance.

The SurfaceViews used for main output and media backing must both use a
translucent pixel format: otherwise removing the main buffer's corner pixels
exposes an opaque black backing layer. The first host-mask test reproduced that
black-corner fault on the same APK with scrcpy off before changing either format.
The visual mask does not redefine Android's rectangular input region.

Animation inspection must restore the WindowManager's effective duration scale,
not just delete the settings key. In this test the absent key still left a cached
5x duration; explicitly setting1.0 reduced fade close from630ms to146ms including
startup. Keep final acceptance at effective1x. The initial slow-motion video is
inspection evidence, not normal-speed acceptance.

## Native-only radius and dismissal acceptance

Current evidence supersedes the earlier
resource-only exit claims. On the final ARM64 APK, forced-square CSS still has
rounded outer corners: the masked corner shows the underlying white root page,
while the top edge inside the radius retains the card color. Normal CSS is
restored after the check. The same five demo choices and raised-window state
across two configuration recreations pass; desktop keeps500px width and3px CSS
radius. Eight invalid radii reject before allocation;0/12/256 are accepted, and
normal close cancellation followed by exactly-once close passes.

Normal-speed entry/exit videos and native logs record actual dismissal. Fade
completed in146ms including startup after resetting the effective system scale;
final popup exit measured196ms including startup, with configured160ms versus
240ms entry. Remote CDP result timings include network latency and are not used
as animation durations. CLI/NAPI/fork/fuse regression passes. Temporary option
fixture staging is removed and the original app manifest/main restored.

That checkpoint preceded the timing override API. The current animationTiming
contract supports multiplier and millisecond forms, default1x and explicitsystem,
with system-disabled animation respected. See ANDROID_ANIMATION_TIMING.md.

Current timing syntax, scale policy and the six mixed examples are specified in
[Android animation timing](ANDROID_ANIMATION_TIMING.md). The earlier five-case
matrices above describe their historical acceptance checkpoints.
