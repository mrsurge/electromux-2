# Android page scaling investigation

Investigate Chrome Android's accessibility page-zoom path before choosing an
Electron zoom backend. Pinned Chromium PageZoomManager delegates to Java
HostZoomMap, which adjusts user zoom using system fontScale and transparent
platform adjustment; native HostZoomMapImpl stores requested zoom separately
from the adjusted temporary rendering level. This is distinct from CSS transforms,
pinch visual-viewport scaling and Android system magnification.

A private probePageZoom(window, level) binding exercises that exact Java entry
point on a managed Electron surface. Bounds are intentionally limited to finite
levels -8 through 8. It is an experiment, not the public Electron zoom API.
The pagezoom-probe-app fixture records layout, pixel ratio, button geometry,
font size and visual viewport scale at levels 0/2/0/-2/0. Default system font
configuration is respected. Native input alignment and pinch behavior require
separate physical qualification; no synthetic touch gestures are authorized.

No public zoom API/menu role is enabled. Sharing, persistence, configuration
changes, renderer replacement and adjustment-policy semantics require evaluation.
The current private probe samples fontScale on explicit calls; it does not yet
refresh existing pages automatically when Android configuration changes.

## Initial device result

Exact probe APK 9e9fddccfb726516f127f3e7f4070c1e56816af05cc544c46c50d1db889627bd
installed successfully via streamed fallback after incremental installation failed.
User authorized launch and measurements. Result
records CSS viewport widths 500/347/500/720/500 for levels 0/2/0/-2/0;
DPR 1.9125/2.754/1.9125/1.328125/1.9125; visual viewport scale stayed 1.
Button geometry remained approximately 160x50 CSS pixels; computed font was 17px
throughout. Reset restored measured baseline. Thus this Android AW host accepts
Chrome's Android page zoom pathway and changes CSS viewport/DPR independently of
visual viewport scale. This does not qualify touch alignment or pinch coexistence.
System fontScale variants were not changed/tested. No full Electron zoom API
conformance or persistence/sharing/configuration guarantee is established.
The guarded fixture was removed and normal demo restored after measurement.

## Extended qualification

Same-host HTTP windows share zoom; a localhost window remains at baseline when
127.0.0.1 is scaled. Same-host navigation retains scale (width347/DPR2.754).
User physically accepted 144%/69% target taps, text entry, pinch and baseline reset.
The first fixture overflowed due to unwrapped metrics text; constraining its
content restored consistent innerWidth/clientWidth measurements. No APK fix.

Font-scale experiment saved 0.85, set 1.3, reapplied page level0, then restored
0.85. Page width/DPR stayed500/1.9125 throughout; process/document remained the
same. This does not establish automatic accessibility adjustment. Java
HostZoomMapImpl.adjustZoomLevel gates system font compensation on
shouldAdjustForOSLevel(); the host policy/configuration propagation needs further
investigation. No independent Activity identity evidence was collected, so this
is not full Activity recreation qualification.

Extended result. Guarded staged
app restored afterward.

User decision: defer automatic Android accessibility font-scale integration as a
low-priority edge case. It does not block manual page scaling or the next public
Electron zoom API work. No fix is being attempted; revisit separately if needed.

## Permanent demo controls

The actual bundled file:///android_asset/index.html now includes Page size
buttons for level-2 (69%), level0 (100% reset), and level2 (144%). The owner preload
invokes a trusted-owner-only Electron IPC handler, restricted to those three
values, which uses the existing Android scaling probe. The keyboard field and tap
counter stay on the same page for physical testing. Percentages describe the
requested level; pinch remains an independent visual-viewport operation.
No public Electron zoom API is added by these demo controls.
