# Scrolling and select-popup investigation

Baseline: published 7d23752fce, installed status-bar-contrast APK. The user reports
scrolling stutter and standard HTML select popups closing immediately. Input is
user-driven; no synthetic touches or scroll gestures are used.

## Current renderer policy

Android 16/API 36 and later use SurfaceView for persistent application windows
by default. Earlier versions retain TextureView because explicit SurfaceView
composition ordering is not implemented there. The private diagnostic switch
`--electromux-workspace-texture-view` selects TextureView on newer devices too.
The former `--electromux-workspace-surface-view` experiment is no longer needed
and cannot force the unsupported older-device ordering path.

The API 36 cutoff is a temporary implementation dependency on
`setCompositionOrder`, not a claim that SurfaceView was unstable or unavailable
before Android 16. Android N/API 24 synchronized SurfaceView position updates
with View rendering, improving translation/scaling. Older coarse Z-order APIs
predate that. API 29 also offers native SurfaceControl sibling ordering, making
an owned-layer backend worth investigating. Directly changing the framework-owned
control returned by `getSurfaceControl()` is outside its documented contract;
older support needs an owned composition design and device qualification.
Sources: [SurfaceView](https://developer.android.com/reference/android/view/SurfaceView),
[native surface transactions](https://developer.android.com/ndk/reference/group/native-activity).

This selection also controls raw-host backdrop ordering. Focus and window
identity remain owned by the persistent workspace. The experiment descriptions
below record historical builds rather than the current default.

## Select-popup focus correction

The baseline Perfetto trace shows five popup input channels surviving only
46–68ms, with paired window-focus changes. Popup creation also incurs 22–44ms
first-frame work. The source path explains the cancellation: reportWorkspaceFocus
used Android window focus as the workspace activation bit, and ChromiumView
forwarded transient window blur as WebContents.setFocus(false). Blink's
MenuListSelectType::DidBlur hides an open native select popup.

The Java correction keeps logical workspace activation distinct from temporary
Android window focus. Renderer input focus follows real view focus and logical
activation; AW retains its normal Activity/top-resumed tracking. Inactive Electron
windows still lose renderer focus. The user confirmed that select popups now work.
The native runtime DSO is unchanged. Automated focus regression qualification of
this slice remains pending; no broader focus/lifecycle claim is made yet.

## Scrolling evidence and limits

The baseline main layer has 761 entries, 97 Buffer Stuffing classifications and
one App Deadline Missed. One UI drawing interval includes a 9.343ms wait woken by
ElectromuxRender, consistent with the synchronous custom-render handoff. EGL swaps
peak at 4.273ms, and dequeue at 0.124ms; these measurements do not establish GPU
saturation. Android frame-rate votes vary between 60/80/120Hz, which may be valid
adaptive behavior rather than the cause.

A second capture adds Chromium track_event data but loses substantial incremental
state: 662,676 skipped packets and seven invalid sequences. It cannot establish
the internal AW commit/draw/submit dependency chain. Its system slices again show
an occasional long pre-swap interval, while swaps are usually short. Different
instrumentation and user actions prevent a quantitative before/after performance
claim. Baseline triage.

Passive Android trace sections now identify UI.SyncWait, RenderQueue, RT.Sync and
RT.Draw. They preserve the existing synchronization and drawing order; there is
no frame-pacing change. The next capture uses the smaller baseline Android config
to measure queued work versus native synchronization versus drawing directly.
Scrolling remains unresolved until a measured correction and device acceptance.

Raw traces and detailed SQL reports remain under the external workspace
`evidence/rendering` directory, rather than being checked into the Electron fork.

## Regression boundary and follow-up candidates

The user's known-good behavior predates d611cd2131, which added the persistent
activity workspace and TextureView child; scrolling was smooth in the prior
Dialog/SurfaceView presentation. Published 7d23752fce is a regressed measurement
baseline, not a known-good performance baseline.

The targeted handoff trace has median custom draw-completion spacing 8.242ms but
median texture-acquisition spacing 15.514ms (15.780ms under active-velocity
filtering). All 880 matched acquisitions precede the current requested buffer's
queueBuffer begin. There are no unique Chromium content-frame IDs, so this does
not establish an exact count of repeated/dropped content frames. RT.Sync is cheap
(median 0.038ms); RT.Draw is materially larger (median 5.913ms, p95 9.066ms).
Some tails wait for runnable Viz work. The capture's ring trimmed its beginning,
but complete retained markers have no invalid incremental-state sequences.
Analysis.

A bounded extra TextureView draw wait was built and installed as a reversible
candidate. The user reported no visible improvement. It was removed; no waiting
policy or its experimental startup switch remains in the current source.

Android 15+ AwContents.onDraw sets requested frame rate and content velocity on
its container. The new workspace TextureView child did not receive those hints.
The next Java-only candidate forwards the existing upstream values to the actual
texture child, retaining Android's rate policy and the original rendering order.
It does not force a fixed 120Hz rate. The user reported a notable improvement,
but scrolling remained sluggish; the later SurfaceView comparison follows below.

Effective build audit confirms is_debug=false, dcheck_always_on=false,
enable_expensive_dchecks=false and enable_java_asserts=false. The enabled native
renderer acceptance probe observes document/frame lifecycle and an explicit test
URL fragment, not every scrolling frame. No evidence currently identifies it as
the steady-frame bottleneck.

A separate source gap remains for later scheduling qualification: the reference
host's ReportRenderingThreads callback is empty, so it does not forward WebView's
critical-thread information to Android performance hints. This is not established
as the primary regression cause and has not been changed in these candidates.

## SurfaceView workspace comparison

The user observed smooth web content in TE2 dialog surfaces while application
workspace content remained sluggish. Separate captures identify SurfaceView dialog
latching at a median 8.340 ms versus workspace TextureView acquisition at 15.425 ms;
producer completion intervals were 8.305 and 8.341 ms respectively. Different DOM
and manual workloads prevent a matched speedup claim. External evidence is in
`workspace/evidence/rendering/texture-surface-comparison.md` and its JSON companion.

The private `--electromux-workspace-surface-view` experiment retains persistent
workspace containers, Electron identities and focus routing while selecting the
original SurfaceView renderer. The user confirmed smooth, visible content on the
first comparison APK, but window order was incorrect. SurfaceView layers require
explicit ordering independent of `View.bringToFront()`.

An API 36+ composition-order experiment assigns negative browser/media layer pairs
from workspace child order. Its first APK exposed a raw-host occlusion: the raw
host remained at layer -1 above managed windows. Full-size windows appeared blank;
switching Calculator to floating hid the raw host via the shell backdrop and both
pages rendered correctly. The follow-up reserves the bottom two layers above
SurfaceView's background layer for the raw host, including its recovery path.

This remains an opt-in experiment. Full-size/floating overlap, native chrome,
clipping, animations and lifecycle qualification are pending; older Android
versions do not yet have an implemented explicit ordering strategy here.

## Published checkpoint acceptance

The final SurfaceView backdrop build passed Java compilation/Error Prone,
Termux signing and ARM64 packaging checks, was installed and cold-launched, and
its exact APK was registered with the Termux CLI. The user confirmed both
full-size windows render and switch correctly with smooth scrolling, then
confirmed the Calculator works well. The native select-popup focus correction
was also manually confirmed earlier in this slice. No full automated lifecycle
regression was rerun for this checkpoint. SurfaceView remains opt-in through
`--electromux-workspace-surface-view`; TextureView remains the default.

Final build and acceptance.

## Post-checkpoint automated qualification

On the unchanged accepted APK, five API groups passed: window modes, shell
state, native menus, browser dialogs and menu icons. Activity recreation through
light/dark changes preserved window/document state and geometry, including a
minimized window that remained hidden until restored. Calculator files were
verified byte-identical after temporary fixture staging and restoration.

The user also reported extensive manual window testing without finding edge cases.
The dedicated focus fixture was not run because its surface-creation counter
assertions currently measure TextureView callbacks only. No automated gestures,
new performance capture or older-Android qualification were performed.
Qualification evidence.

## Renderer-independent focus qualification

The browser SurfaceView now increments the same diagnostic create/destroy
counters from its SurfaceHolder callbacks; the separate media surface is excluded.
TextureView counting is unchanged. The original focus assertions were retained,
and baseline/final native snapshots were added to the fixture report.

The identical focus fixture passed on both SurfaceView and TextureView using
the new instrumentation APK. Each tested window remained at one creation and
zero destructions throughout switching. Window/WebContents/frame/document
identity, selection retention, Unicode IPC, repeated-focus no-op behavior, hidden
window handling and modal focus protection all passed. Calculator files were
restored byte-identical and the SurfaceView experiment flag restored afterward.
Earlier API/lifecycle results remain scoped to the preceding APK; this APK changes
only diagnostic counters, not rendering behavior.

Both-renderer focus evidence.

## Default-policy acceptance

The default-policy APK passed Java/ErrorProne/signing/install checks and the
unchanged focus fixture both without any renderer switch (SurfaceView) and with
`--electromux-workspace-texture-view`. Both runs retained one creation and zero
destructions per window. A compositor dump verified distinct managed SurfaceView
layers under the default policy. Calculator files were restored byte-identical;
the Pixel is left without a renderer override. Older-Android fallback is guarded
in source but was not newly device-tested in this slice.

Default/override qualification.

## Older Android composition alternatives

User permits retaining TextureView if an alternative adds excessive complexity.
Owned child SurfaceControls under one host are the strongest API29+ candidate:
[Builder.setParent](https://developer.android.com/reference/android/view/SurfaceControl.Builder#setParent(android.view.SurfaceControl))
provides shared-parent clipping/transforms and sibling ordering. Pinned Chromium's
`ui/gfx/android/android_surface_control_compat.cc` already wraps child creation,
Z-order, buffers and fences; `ui/gl/gl_surface_egl_surface_control.cc` uses those
operations. This confirms reusable mechanisms, not an exact historical claim
about all Chrome app-window implementations on Android 10–15.

Our per-view EGL/ANativeWindow draw_fn path still needs a buffer-delivery design,
shared-parent coordinates/crops, native-chrome occlusion, input correspondence,
and parent-loss recovery. A common parent alone does not solve interleaving native
controls with arbitrary overlapping browser content.

The three legacy bands do not provide arbitrary window ordering, and on-top
surfaces cover Activity chrome. A blanket claim that runtime Z changes always
require recreation is outdated: SurfaceView documents dynamic setZOrderOnTop
for applications targeting R+. Remove/re-add or hide/recreate remains unsuitable
for our focus-retention contract. Separate Dialog/subwindows also do not supply
the generic public raise operation our old implementation needed; dismiss/show
was the observed gap. Offscreen composition would require explicit frame pacing
and buffer ownership and is a larger alternative, not a quick fallback.

Current recommendation: retain the tested API36+ path and older TextureView
fallback while treating owned-child composition as a bounded future feasibility
experiment. No runtime behavior changed during this research.
