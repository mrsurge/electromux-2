# Slate and Frost theme demo

On Android this fixture decorates the existing managed host page at
`file:///android_asset/index.html`, its secondary window page, and the bundled
dialog and TE2 picker documents. They retain their original preloads and IPC.
Electron's native stylesheet loads from the fixture package at process startup.
The switch button atomically selects the other stylesheet and requests a restart.
Use a writable staged copy. On desktop the fixture opens a small preview.

The default page menu floats at the bottom right. Navigate through Controls,
Pickers and a picker action to jump to that control. Back restores focus to the
parent item. The demo's menu-bar visibility checkbox exposes the original
Electron menu. Frost applies a translucent surface and backdrop blur to the
HTML menu. Its native title row and popup panels request a 12px backdrop blur. On the
SurfaceView workspace, a filled window extends its page behind its title. A
floating window keeps its page below its title and samples the visible browser
surfaces of windows stacked beneath the title. Each popup samples its own
window. PixelCopy reads the intersecting rectangles and RenderEffect filters
the samples before the host draws the tint and native controls. Texture-backed windows
retain the regular title layout and tint. Protected/separate media layers and
native chrome are outside the sampled browser content.

Frost owner-backed modal BrowserWindows use a 35% black scrim and 9px
background blur. This applies to the draggable, instant and backdrop dialogs
and the TE2 picker. The native title/menu blur remains 12px. Run
`script/electromux/test_android_modal_first_show.py` against an unlocked
portrait Pixel with the Frost owner open to check first presentation, a nonmodal
control, and restoration after close. It captures before sending any child input.

For the Android development APK, stage this directory as the active app. Copy
`android-demo-launcher.sh` to the device and start it under adb shell. Replacing
the staged directory or removing its .theme-launcher-ready marker ends the
watcher. The launcher restarts only the Electromux development Activity.


## Pixel check

Dark Frost, Android 17, ARM64, APK SHA-256
`d6413a04e9ac27ed02e6b64a04ceb41c6d375c46cf52d385547ee8a1a813a012`.
A temporary page pattern combined 3 CSS-pixel stripes with alternating 48 CSS-pixel
bands. Median absolute luminance difference at a six-device-pixel horizontal
offset was 74 on the exposed main page, 3 on its native title, 2 on the floating
title, and 80 → 2 at the same coordinates before and after opening the floating
Window menu. Wider bands remained visible in all three filtered regions.
These still-image checks cover appearance. Scroll frame pacing and sustained
sampling costs remain unmeasured.


On the subsequent floating-title source check (APK
`526c055be2166977c7a0d933a369669d1a197b0bb826ebd07b1f2b573ff75056`),
the main page had red and blue regions and the floating page stayed green.
Dragging the floating title down 516 device pixels changed its sampled median
RGB from (137, 49, 58) to (37, 64, 158). The floating page measured
(25, 234, 56). The temporary colors were removed after capture.

## Shared appearance

The active theme supplies the Chromium page, child documents and native stylesheet.
Edit the two palettes in [themes.cjs](themes.cjs). Run `node build-styles.cjs`
to regenerate both startup stylesheets. Run `python3 script/electromux/test_native_style.py`
from the repository root to verify their resolved geometry, opacity and flat interiors.

| Surface family | How the demo uses the theme |
| --- | --- |
| Window chrome | Floating frames, filled/floating title bars, title controls, taskbar and active entry. Frost uses glass, Slate uses solid slate tones. |
| Menus | Menu bar, popup and context panels, labels, separators, check/radio states and the in-page hamburger. Rounded outer panels surround flat lists. |
| Messages | Electron message boxes, alert/confirm, and overwrite confirmation share the opaque panel, title, body, detail, optional checkbox and action treatment. |
| Pickers | File, folder, multiple, save and HTML file-input paths use the themed filesystem picker. Its navigation, path, filename, filter popup, hidden toggle, list, rows and actions share one surface. |
| Browser selects | Single/multiple panels, group labels, option rows, selection and confirmation actions use the active theme. |
| Web content | Main and secondary pages, TE2-style window dialogs and the TE2 file picker use the same color and corner roles as the native surfaces. |

Android Documents opens a separate system Activity. The OS owns that Activity's
appearance, the keyboard and the system permission UI.

On the Pixel, the unified ARM64 build (`d98cc608acbd664e608138fbef22764d31767fd1fcb3512f63e115b41a556216`)
was checked in both system modes with each loader. Captures cover the web and
native context menus, message box, browser alert, Save picker and multiple
select. The selected native indicator contained the expected theme accent in
all four combinations. Dark-mode checks also opened each theme's floating
window menu, TE2 dialog and TE2 picker. The latter two reported the same
computed outer radius (Frost 10px, Slate 12px). These are visual and targeted
interaction checks; they do not establish full API or accessibility coverage.
