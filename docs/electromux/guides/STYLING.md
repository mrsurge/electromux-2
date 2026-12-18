# Styling your Android app

Start with the surface you can see. If your dialog is a React component inside a BrowserWindow, its header, buttons and text belong to the page. Style them with your usual web CSS. If you called `dialog.showMessageBox()`, Android drew those controls. Give them a native stylesheet. A floating HTML dialog can use both: page CSS for its contents and Android presentation hints for its outer shape, position and motion.

## Give the host a stylesheet

Add this field to the Electron app’s existing `package.json` and ship the file alongside it, including when packing an ASAR.

```json
{ "electromux": { "stylesheet": "native.css" } }
```

Start with a change you can recognize in either theme:

```css
message-box-title { font-weight: 700; }
button.primary { background-color: #405373; color: white; }

@media (prefers-color-scheme: dark) {
  message-box { background-color: #181a1e; color: #eef0f4; }
  button.primary:active { background-color: #506588; }
}
```

In main, call the usual Electron API. Here the second button gets the class and clicking it still returns response index 1.

```js
const { dialog } = require('electron');

async function confirmSave(owner) {
  const { response } = await dialog.showMessageBox(owner, {
    message: 'Save your changes?',
    buttons: ['Cancel', 'Save'],
    defaultId: 1,
    cancelId: 0,
    presentationHints: {
      id: 'save-changes',
      buttons: [{}, { classes: ['primary'] }]
    }
  });
  return response === 1;
}
```

The host reads the sheet once, before application main. Restart the app process after editing it. The relative path must stay inside the package; the loader accepts up to 1 MiB. Light and dark rules remain available when Android’s theme changes. Inside your own HTML, use the browser’s `prefers-color-scheme` media query as usual.

## Make a default, then override one control

Use `*` for a global default, a semantic type such as `file-picker-row` for one kind of control, a class for a reusable variation, and an ID for a particular presentation. Types, classes and IDs can form compounds and comma-separated lists. Match a literal dotted ID with an escape, for example `#dialog\.settings`. For a native dialog title, select `message-box-title` directly. DOM ancestry and web element IDs do not supply native selector identities.

Resolution happens per property. Start with Android’s theme defaults. Among matching rules, ID counts take priority over class and state counts, then type counts; later rules break ties. An explicit main-process `presentationHints.style` value wins for that instance. For example, `parts: { title: { style: { 'font-size': '20px' } } }` inside message-box hints changes just its title. A menu item uses its existing Electron `id` and can take `presentationHints.classes` or `style` at construction. Window constructor hints have their own vocabulary below.

Native CSS uses a small GTK 4–informed vocabulary. Logical `px` maps to Android dp and font size maps to sp. Start with hex colors, solid backgrounds, uniform corner radii and explicit border properties. Supported parts also accept typography, one-to-four-sided padding and margins, and a single outer `box-shadow`. Interactive presenters expose states such as `:active`, `:focus`, `:disabled` and `:checked` where applicable. For example, `transition: background-color 180ms ease-out` on a menu item animates the color change while its hit area stays stable. Support varies by part; the matrix covers colors, shapes, shadows and transitions separately. [Coverage by surface](../NATIVE_STYLING_BASELINE.md#current-coverage) · [Transition syntax](../ANDROID_STYLE_TRANSITIONS.md) · [Resolver and diagnostics](../NATIVE_STYLING_FOUNDATION.md)

## Find the right surface

| What the user sees | Where to style it |
| --- | --- |
| Electron message box or Chromium alert/confirm | `message-box`, its title, message, detail, checkbox, content and actions parts, and `button`. Use indexed button hints for per-action styling. [Message-box parts](../NATIVE_STYLING_FOUNDATION.md#message-box-template-parts-and-typography) |
| Electron filesystem picker or managed HTML file input | `file-picker` and `file-picker-<part>`, including fields, navigation buttons, rows, filter popup and footer actions. Folder/file and open/save classes distinguish uses. The Android system document picker owns its own appearance when you opt into the document provider. [Picker parts](../ANDROID_PICKER_STYLING.md) · [Icons and file metadata](../ANDROID_PICKER_DETAILS.md) · [Document provider](../ANDROID_CAPABILITY_INVENTORY.md) |
| Menu bar or Electron context menu | Style the bar, popup panel, menu items and separators. Panel and item selectors are distinct. A bar shadow can paint over the page; use margin when you want actual space. [Menu selectors and states](../ANDROID_MENU_STYLING.md) |
| HTML select popup | Use `browser-select-panel`, `browser-select-row`, `browser-select-group`, `browser-select-accept` and `browser-select-cancel`. These apply to the Android presentation. Page CSS still styles the closed HTML control. [Phone and tablet select](../ANDROID_SELECT_STYLING.md) |
| Taskbar, title controls or floating frame | Use `taskbar`, `taskbar-button`, `title-bar`, `title-bar-control` and `floating-window`. The host supplies `.active` for the active window’s chrome. [Window chrome](../NATIVE_STYLING_BASELINE.md#window-chrome-palette) |
| Area behind a modal | Target `modal-backdrop` explicitly with a tint and optional `backdrop-filter: blur(9px)`. Use a parented, modal dialog window. System compositor blur depends on Android version and device settings. [Backdrop contract](../NATIVE_STYLING_BASELINE.md#owner-backed-modal-backdrop) |

## Give a context menu a quick entrance

```css
menu-panel.context { -electromux-menu-zoom: 145ms; }
floating-window { -electromux-window-motion-scale: 1.15; }
```

The context menu grows from 78% to full size around the press location, clamped to the final panel bounds. A selection menu uses the selected text as its anchor. The effect runs once when the root menu opens; repositioning after a scroll stays immediate. Use a duration in ms or s, or `none`. The floating-window multiplier stretches the existing birth and close durations; 1.15 takes 15% longer. Android’s disabled-animation setting takes precedence.

## Put a dialog where it belongs

In main, create a regular BrowserWindow. This example keeps ownership and modality on every platform and adds the bottom-sheet presentation only on Android. Supply your own `settings.html`.

```js
const { BrowserWindow } = require('electron');
const path = require('node:path');

async function openSettings(owner) {
  const win = new BrowserWindow({
    parent: owner, modal: true, frame: false, width: 460, height: 320, show: false,
    ...(process.platform === 'android' && {
      presentationHints: {
        role: 'dialog', placement: 'bottom-center',
        animation: { enter: 'pop-up-from-bottom', exit: 'pop-down-to-bottom' },
        animationTiming: '1x',
        android: { cornerRadius: 16, mobile: { width: 'available', edgePadding: 10 } }
      }
    })
  });
  await win.loadFile(path.join(__dirname, 'settings.html'));
  win.show();
  return win;
}
```

| If you want to… | Use |
| --- | --- |
| Open a document window | An ordinary independent window fills the workspace by default. For an explicit mode use `role: 'document'` with `presentation: 'fill'` or `'floating'`. `android.allowFloating: false` locks out floating mode. [Window shell](../ANDROID_WINDOW_SHELL.md) |
| Position a dialog | Use `center-owner`, `center-screen`, or an anchor such as `top-right` or `bottom-center`. Fine-tune with `offset: { x: '0px', y: '-12px' }`. Numbers, px and percentage offsets are supported. The host clamps geometry to available space. [Anchors and offsets](../ANDROID_PRESENTATION_POSITIONS.md) |
| Set opening and closing motion | Use `system`, `none`, `fade`, `rise-fade`, or the bottom entry/exit pair above. `rise-fade` moves 16 dp while fading, with a 210 ms entrance and a 150 ms exit at the default speed. Timing defaults to `1x`; `2x` doubles speed, `180ms` or a bare number sets the duration per phase, and `system` follows Android timing. [Timing and system animation settings](../ANDROID_ANIMATION_TIMING.md) |
| Change the outer shape or mobile width | `android.cornerRadius` accepts 0–256 logical pixels, including an explicit square corner. `android.mobile.width: 'available'` uses compact-screen width with `edgePadding` from 0–64. For frameless floating documents, the instance radius takes precedence over the host stylesheet and Electron’s `roundedCorners` request. [Geometry](../ANDROID_PRESENTATION_POSITIONS.md) |
| Drag a dialog or suppress native edge feedback | Set `android.draggable: true` and mark the HTML handle with `app-region: drag`; use `no-drag` on its buttons. `android.overscroll: 'none'` suppresses host edge feedback. [Dragging](../ANDROID_WINDOW_DRAGGING.md) · [Overscroll and input](../ANDROID_DIALOG_INTERACTION.md#text-entry-and-per-window-overscroll) |

## Check the result

Open the real API surface in light and dark mode. If a rule appears to do nothing, check the packaged stylesheet path, restart the process, and check the selector against the presenter’s part list. A button’s explicit instance hint can explain why changing a global rule has no visible effect. Unsupported declarations emit diagnostics; malformed hint objects can throw when the API is called.

For a complete theme you can run or borrow from, see the [Frost and Slate demo](../../../spec/fixtures/electromux/theme-demo-app/README.md). For a porter’s reference, use the [surface inventory](../UI_SURFACE_INVENTORY.md), [optional TypeScript styling declarations](../../../typings/electromux-native-style.d.ts), and [window hint validator](../../../shell/browser/api/electron_api_base_window_android.cc).
