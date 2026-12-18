# IME-triggered main-window flash investigation

## Baseline and evidence boundaries

Unchanged native-menu APK SHA0a19bb7671c8c195c815328b3e2cc6aa32dc7e46ef8c09fda04f024ebe7172f0,
source checkpoint ce50ce0a3c. User drives all keyboard input; scrcpy is off.
A30-second screen recording and matched Perfetto gfx/view/wm/am/input/scheduler/
frame-timeline capture are outside Git under workspace/evidence/m2/keyboard-flash*.
Capture helper is official Perfetto record_android_trace; analysis follows the
android-profiler skill. Its required read-only triage agent produced external
keyboard-flash-triage.md and keyboard-flash-candidate.md.

Observed video: three white areas with page content shifted vertically while
native title/menu stay visible. At60Hz resampling the bright intervals are
8.600–8.633,11.500–11.517 and21.650–21.683 seconds of video. These are sampled
video durations, not exact physical display timing. Extracted full-resolution
frames/contact sheet and numeric video statistics preserve the observations.

Observed trace: six IME animations of206–215ms, each followed by native relayout
resize=true and generic HWUI setSurface. Same app PID28556, renderer PID28611,
configChanged=false and stable SurfaceView identities. No captured event-loss
errors or LMK; binder/thermal/heap coverage is incomplete. Three bounded host
frame misses peak25.22ms and do not establish the cause of white pixels.
A second/backing surface queues once per transition; its exact actor mapping is
not established by the trace. No app buffer dimensions/layer snapshots/transactions
were captured, so exact viewport-versus-drawable dimensions cannot be inferred.

## Source path and proposed correction

HardwareView.surfaceChanged updates dimensions and calls ContextManager.setSurface
on the shared render thread. Java already detects an identical Surface reference
and calls resizeSurface rather than native setSurface. Therefore native SetSurface's
DestroyContext/CreateContext does NOT prove contexts are rebuilt on each resize.

The GL ResizeSurface implementation was empty. Draw still supplied the new width/
height to AW and swapped the existing EGL drawable afterward. A stale-sized
backbuffer on the first resized draw is consistent with the observed shifted
content/white region, but the baseline trace alone does not prove that mechanism.

User approved one focused correction and repeat capture: cache drawable dimensions,
ignore unchanged/nonpositive sizes, unbind and recreate the EGL window surface
before AW draws at changed dimensions, and rebind the existing shared GL context.
Shared context identity/refcount, AW context resources, current functor and host
corner program remain intact. No on_context_destroyed callback is issued for
this size-only operation. Real surface destruction retains the existing cleanup.
Vulkan is unchanged and is not qualified by this GL investigation.

Resize-only acceptance is recorded below. No broad compatibility/performance
claim is made from this source correction alone.


## Resize-only candidate and remaining exposed-region artifact

Candidate APK7e888c5c346dead69539e128a83023345b1981d31198aa451b6d11fb8c08ead0
was installed with the existing Termux certificate. User reports the large flash
gone. A second30-second recording has1790 samples at60Hz: no bright main-content
ROI events, versus three baseline. Trace records12 IME transitions/six openings,
continuous app/renderer processes, no recorded loss, and the same per-transition
backing-surface queue pattern. That pattern alone did not cause the large flash.

Remaining video artifact: newly exposed lower viewport/keyboard region is white
for roughly67–100ms in six sampled intervals. At after-video3.5s the page remains
correct above the old viewport bottom while the expanded region below is white.
The first pull raced MP4 finalization; the final recording was re-pulled after
screenrecord exited and decoded successfully.

The user approved a focused second candidate: snapshot public WebContents
background color on UI draw, carry it through existing native sync to the render
thread, clear the default GL drawable to that premultiplied ARGB color before
AW draws, and restore framebuffer/clear-color/color-mask/scissor state. This
initializes regions not yet covered by a newly sized renderer frame. It does
not force black, change CSS, or change the page's requested background. Vulkan
rendering is unchanged. Before/after acceptance of this second candidate is pending.


## Remaining artifact: owner window shrinks ahead of IME

Background-clear APK5da4b441e2a6e917e4af75a8934a84535b747d8c928cdb28140ae75f26f1e277
installed successfully, but the user reports the same artifact. The finalized
60-second keyboard-background-retry.mp4 captures it before the keyboard rises.
At0.766s the white starts at device screen y1441. A WindowManager snapshot
records the managed owner frame=[0,149][1008,1441], while the backing Activity
frame=[0,0][1008,2244]. Thus the white region is below the shortened owner window,
not uncovered pixels inside its GL drawable. HostActivity deliberately loads
about:blank in its backing ChromiumView when the managed Electron demo owns the UI.
The user independently describes instant viewport shrink before the keyboard arrives.

WindowSurfaceManager's global-layout listener immediately clamps each managed
window to getWindowVisibleDisplayFrame. Android supplies the final IME layout
before animating the keyboard. The approved next candidate removes the ineffective
background clear and coordinates geometry through native WindowInsetsAnimation
callbacks on API30+: preserve starting insets in onPrepare, use progressing IME
insets during onProgress, and restore normal bounds calculation onEnd. Managed
windows use adjustNothing to avoid a second automatic pan/clamp. Existing position,
size, mobile-padding and drag constraints still calculate the window bounds; this
changes their available rectangle during the animation. Older Android keeps its
existing immediate-resize path. No new CSS, forced background or user-app changes.

Candidate build/device acceptance remains pending. This does not yet establish
smoothness across cancellation, Activity replacement, floating keyboards or other
IME providers. The EGL drawable resize correction remains in place.


## User comparison and backing-color candidate

After reinstalling the preceding background-clear APK, the user preferred its
keyboard motion as closer to Chrome. The animation-geometry candidate remains
saved externally, but was not accepted. Its source changes have been removed;
existing immediate window positioning and Android keyboard animation are restored.
The ineffective GL clear remains removed; the accepted EGL drawable resize fix stays.

Pinned Chrome CompositorView.onMeasure retains the largest measured height when
width/top/system insets remain stable and multi-window mode is off. This explicitly
avoids keyboard surface resizes. That Chrome policy is not automatically an AW host
contract and has not been copied into Electromux.

The approved next candidate uses public WebContentsObserver.onBackgroundColorChanged
and WebContents.getBackgroundColor. The topmost visible managed parentless window
provides the backing color; child dialogs do not recolor it. Source selection is
refreshed on show/hide/destroy/resume and background changes. Observers are detached
on destruction/rebound on renderer replacement, with contents identity checks;
Activity retention preserves the same contents observer and refreshes the new host.

HostActivity applies the color to its otherwise blank backing AwContents and root
View only in managed-demo mode. A separately navigated reference page is not
recolored. This targets the actual exposed region below the shortened owner,
rather than the managed GL drawable. The page's CSS/theme/app source is unchanged.
No assumption that the color is black, a theme-color meta tag, or a sampled pixel.
Runtime visual acceptance, color-change behavior and recovery remain pending.


## Final acceptance

User physically tested the installed backing-color candidate and reports that it
looks completely correct, with the preferred previous keyboard behavior. This is
manual visual acceptance of the final APK, not a new final-build Perfetto/video
capture or exhaustive lifecycle regression. Final Java/ErrorProne/package/signature
checks passed and adb installation returned Success. The EGL drawable resize fix
and backing-color changes are retained; the animation-sizing and per-draw GL-clear
experiments are absent from the final source. Prior signed APKs remain outside Git.

Final APK SHA256:
`adfa295a66ce524c22be19c84c5ae5bc4c8e0037338349ea17b879585147e4bd`.
Build fingerprints.
