# UI surface inventory and presentation policy

Planning registry; current fallback coverage is reconciled in the
[compatibility audit](FALLBACK_COMPATIBILITY_AUDIT.md). This document owns
the inventory of surfaces to consider when designing UI hints. PLAN owns ordering;
the linked implementation documents own API contracts and evidence. Nothing here
adds a runtime API, manifest parser, provider, or styling behavior.

The first native styling slice now implements message-box CSS loading, resolution
and presentation. Other adapters retain their existing presentation boundaries
until explicitly connected to the same resolver. See the
[native styling contract](NATIVE_STYLING_FOUNDATION.md).

## IDs and ownership

The IDs below are stable **catalog IDs assigned by this document**, not existing
configuration keys. Keep them stable when labels or implementations change. Add
new surfaces here before designing their hint/provider mapping; retain an alias
or migration note if an ID must change. Sharing a presenter does not erase a
distinct public entry point or its result contract.

Catalog IDs identify surface kinds. `BrowserWindow.id`, native surface IDs,
dialog request tokens, menu item IDs, revisions and popup sessions identify live
objects or requests. They are separate namespaces. A catalog ID is neither an
instance identity nor an authorization capability. Titles and user-controlled
page content are not security keys. App-declared stable presentation IDs/classes
are a separate namespace, implemented first for message boxes and described below; they do not replace catalog
or live instance IDs.

Status describes current implementation, not universal compatibility. A working
demo is not proof that every equivalent Electron API is implemented.

## Windows, web presentations and host chrome

| Catalog ID | Surface / entry point | Current status | Presentation ownership / reference |
| --- | --- | --- | --- |
| `window.main` | Main Electron BrowserWindow | Implemented; genuine preload/IPC, configuration retention and bounded recovery verified | Android container; app owns HTML/CSS. [Ownership](ANDROID_PRESENTATION.md) |
| `window.secondary` | Additional ordinary BrowserWindow | Implemented within current window/renderer limits | Same genuine Electron identity/IPC; a presentation role does not create a different window API. [Ownership](ANDROID_PRESENTATION.md) |
| `window.dialog` | BrowserWindow/BaseWindow presented with dialog hints | Implemented; modal/nonmodal, placement/offsets, corners, enter/exit timing and bounded dragging | Native container and transitions around the app's web content. [Positions](ANDROID_PRESENTATION_POSITIONS.md), [timing](ANDROID_ANIMATION_TIMING.md), [dragging](ANDROID_WINDOW_DRAGGING.md) |
| `window.tool` | Tool-role window | Planned role mapping | Do not claim tool-specific behavior from the dialog implementation. [Hints](ANDROID_PRESENTATION.md) |
| `window.document` | Document-role presentation | Planned explicit role mapping; ordinary windows exist | Distinct future presentation policy, not a second renderer. [Hints](ANDROID_PRESENTATION.md) |
| `window.file-picker` | App-defined BrowserWindow with file-picker role | Planned explicit role mapping | No implicit filesystem grants or automatic system picker. [Hints](ANDROID_PRESENTATION.md) |
| `chrome.title-bar` | Minimal native title/menu anchor | Implemented: title and hide/show; no default window controls | **Excluded from UI hints by current user direction.** Hide/replace remains independently configurable. [Fallback](ANDROID_FALLBACK_UI.md) |
| `chrome.title-control` | Existing close/minimize/mode button | Stylesheet type `title-bar-control` | Native button tint and text color. |
| `shell.taskbar` | Horizontal window strip | Stylesheet type `taskbar` | Background and fallback button text color. |
| `shell.taskbar-button` | Switch or restore a real Electron window | Stylesheet type `taskbar-button` | Android selected state follows active shell owner. |
| `window.floating-frame` | Outer frame of a floating Electron document window | Stylesheet type `floating-window` | Native foreground stroke around the entire window. |
| `dialog.modal-backdrop` | Backdrop behind an owner-backed Electron modal | Explicit stylesheet type `modal-backdrop` | Owner tint and Android cross-window blur. |
| `chrome.backing` | Host Activity/blank backing behind managed main window | Implemented; follows main-page background in managed-demo mode | Internal composition surface, not an app window or independent style override. [IME rendering](ANDROID_IME_RENDERING.md) |

Modality, placement, animation and dragging are properties/variants, not additional
catalog IDs. Proposed `window.*` role mappings remain distinct from the currently
implemented `role: 'dialog'` subset.

## Native dialogs and pickers

| Catalog ID | Surface / entry point | Current status | Presentation ownership / reference |
| --- | --- | --- | --- |
| `dialog.message-box` | Electron `dialog.showMessageBox` | Implemented async native message box, custom labels/detail, checkbox and AbortSignal; bounded acceptance | Host native fallback; CSS type `message-box`, optional ID/classes/style. [Styling](NATIVE_STYLING_FOUNDATION.md), [standard dialogs](ANDROID_STANDARD_DIALOGS.md) |
| `dialog.error-box` | Electron `dialog.showErrorBox` | Android implementation reuses message-box path; no separate error-box device acceptance claimed | Same host presenter; retain separate API entry. [Source](../../shell/android/dialog_bridge.cc) |
| `dialog.open-file` | `dialog.showOpenDialog`, file mode | Implemented; real filesystem paths | Host native filesystem picker. [Standard dialogs](ANDROID_STANDARD_DIALOGS.md) |
| `dialog.open-directory` | `showOpenDialog`, `openDirectory` | Implemented current-directory selection; combined file/directory qualification remains bounded | Same picker, different selection contract. [Standard dialogs](ANDROID_STANDARD_DIALOGS.md) |
| `dialog.open-multiple` | `showOpenDialog`, `multiSelections` | Implemented long-press/toggle/count/Back; actual multi-path IPC and Node reads verified | Same picker, selection mode. [Tracker](TRACKER.md#native-picker-multiple-selection) |
| `dialog.save-file` | `dialog.showSaveDialog` | Implemented async; path result, destination validation, no picker-side write | Host native filesystem picker. [Save contract](ANDROID_STANDARD_DIALOGS.md) |
| `dialog.overwrite-confirm` | Save picker replacement confirmation when requested | Implemented nested confirmation | Host native; inherits save request ownership/cancellation. [Save contract](ANDROID_STANDARD_DIALOGS.md) |
| `picker.filter-dropdown` | Filesystem picker's extension-filter Spinner | Implemented picker subcontrol; filter/filter-panel/filter-row CSS parts | Host native subcontrol. Include when designing shared dropdown styling. [Source](../../shell/android/java/org/electromux/host/NativeApiDialogs.java) |
| `picker.android-document` | Android `ACTION_OPEN_DOCUMENT` demo | Implemented import-to-real-copy plus original URI metadata; standard-API provider mode planned | Android DocumentsUI owns external picker appearance. Global host hints cannot restyle it. [Interaction](ANDROID_DIALOG_INTERACTION.md) |
| `picker.te2-web` | TE2-derived HTML picker, Node fs and Electron IPC | Implemented separately licensed demo | Genuine BrowserWindow plus app HTML/CSS, not a native widget tree. [Interaction](ANDROID_DIALOG_INTERACTION.md), [notice](TE2_PICKER_NOTICE.md) |
| `dialog.native-demo` | Earlier private native presentation demonstration | Implemented demo route; current main confirmation uses standard message box | Demonstration, not another public Electron API. [Source](../../shell/android/java/org/electromux/host/WindowSurfaceManager.java) |

Message-box styling subparts now have stable catalog/type mappings. They are
owned widget parts, not separate Electron APIs or live object identities:

| Catalog ID | CSS type | Hint part key |
| --- | --- | --- |
| `dialog.message-box.title` | `message-box-title` | `title` |
| `dialog.message-box.message` | `message-box-message` | `message` |
| `dialog.message-box.detail` | `message-box-detail` | `detail` |
| `dialog.message-box.checkbox` | `message-box-checkbox` | `checkbox` |
| `dialog.message-box.content` | `message-box-content` | `content` |
| `dialog.message-box.actions` | `message-box-actions` | `actions` |
| `dialog.message-box.button` | `button` | indexed `buttons` entries |

Supported typography/spacing, native ownership, metadata and acceptance limits
are recorded in [the styling contract](NATIVE_STYLING_FOUNDATION.md).

Sync message boxes use the same presenter with the [nested UI adapter](ANDROID_SYNC_DIALOGS.md).
Sync open/save use the same filesystem presenters with bounded automated and physical acceptance. Provider-backed open/save remains
opt-in future work; do not infer URI grants, virtual filesystems, or writeback from
the existing imported-copy demonstration.

## Browser controls and menus

| Catalog ID | Surface / entry point | Current status | Presentation ownership / reference |
| --- | --- | --- | --- |
| `browser.select-single` | Ordinary HTML `<select>` popup | Chromium implementation retained; user accepts native demo including Unicode | Chromium native popup; shared native CSS appearance adapter with bounded Pixel phone/tablet-branch review. [Select styling](ANDROID_SELECT_STYLING.md). [Audit](ANDROID_DIALOG_PORTABILITY.md) |
| `browser.select-multiple` | HTML `<select multiple size="1">` popup | Chromium implementation retained; multiple results acknowledged by real IPC | Native multi-choice popup; shared CSS adapter with Pixel multi-choice/IPC review. Ordinary multiple listboxes remain page content. [Audit](ANDROID_DIALOG_PORTABILITY.md) |
| `browser.alert` | Renderer `alert()` | Implemented; user accepts Android demo and policy fixture passes; physical matrix remains bounded | Shared original Electron policy via optional AW hook and existing message-box presenter. [Contract](ANDROID_BROWSER_DIALOGS.md) |
| `browser.confirm` | Renderer `confirm()` | Implemented; user accepts Android demo and policy fixture passes; physical matrix remains bounded | Same policy/presenter, distinct boolean result/cancellation contract. [Contract](ANDROID_BROWSER_DIALOGS.md) |
| `browser.prompt` | Renderer `prompt()` | Original rejection verified on Android and stock: first script/preload, reload/new window | Shared upstream callback; [contract](ANDROID_PROMPT_COMPATIBILITY.md). |
| `browser.before-unload` | Before-unload decision | Current AW default confirms; lifecycle parity pending | Lifecycle policy, not merely a styleable confirmation box. [Audit](ANDROID_DIALOG_PORTABILITY.md) |
| `browser.file-input` | HTML `<input type="file">` | Managed single/multiple implemented; user review and bounded byte/lifetime regressions pass | Original Chromium chooser completion with reused native picker. [Contract](ANDROID_FILE_INPUT.md) |
| `menu.application-bar` | Electron application/per-window Menu bar | Implemented native horizontal bar, state and actual MenuItem commands | Host native, independent of title visibility. [Menus](ANDROID_NATIVE_MENUS.md) |
| `menu.submenu` | Application-menu popup and nested cascading menus | Implemented available-space cascades; user accepts nested action/results | Host native popup hierarchy; shares real menu model. [Tracker](TRACKER.md#native-menu-cascade-placement) |
| `menu.context` | Electron `Menu.popup()` | Implemented; user review and bounded regression qualification pass | Real menu model and shared native popup presenter, separate sessions. Native WebContents events and selection-aware placement pass user review and bounded regressions. [Context menus](ANDROID_CONTEXT_MENUS.md), [event contract](ANDROID_CONTEXT_MENU_EVENTS.md) |
| `menu.hamburger` | Native toolbar/hamburger presentation | Planned; design pending | Alternative presentation of real menu model. [Plan](PLAN.md#android-menu-and-window-presentation) |
| `menu.floating-hamburger` | Floating menu anchor | Planned; design pending | Anchor/container policy, not a replacement command model. [Plan](PLAN.md#android-menu-and-window-presentation) |
| `menu.web` | App-defined web menu/dropdown presentation | Planned adapter/design; ordinary app HTML already possible | App HTML/CSS plus actual Electron command/IPC integration. [Plan](PLAN.md#five-presentation-avenues-and-the-fallback-contract) |

Native menu CSS now maps these controlled presenters; full contract and
qualification are in [ANDROID_MENU_STYLING.md](ANDROID_MENU_STYLING.md).

| Catalog ID | CSS type | Identity/state |
| --- | --- | --- |
| `menu.application-bar` | `menu-bar` | Automatic normal-state surface |
| `menu.submenu` / `menu.context` | `menu-panel` | Automatic native popup surface |
| `menu.item` | `menu-item` | Existing MenuItem.id, optional constructor classes/style; bar/popup and role classes; native/model state |
| `menu.separator` | `menu-separator` | Existing separator item metadata; native divider height |

No new command IDs or providers are created by styling. The overflow Back control
retains its built-in appearance in this slice.

## Boundaries and items to audit later

The Android keyboard, status/navigation bars, permission sheets and external
provider activities are system surfaces, not host-native dialog IDs. System-bar
contrast and IME layout integration exist; host hints must not imply control of
the keyboard/provider's styling or Android accessibility magnification.

Web text fields, inline selects, app-drawn progress/toasts and HTML/JSX components
remain page content. Selection handles/action menus, tooltips, native progress,
notifications and permission prompts are **not qualified by this inventory**;
register/audit their actual APIs and ownership before promising adapters. The
independent Termux presentation-window library and Maven artifacts are deployment
boundaries, not extra UI surface kinds.

## Global defaults and individual overrides — agreed direction

The porter-owned master stylesheet will use **CSS**, read once when the
application starts. This supersedes the earlier JSONC format decision. Use an
existing standards-based CSS syntax parser, then a deliberately small Electromux
style resolver. Parsing CSS syntax does not promise browser layout, arbitrary DOM
matching, CSSOM or the full CSS cascade. The first implementation uses
`electromux.stylesheet` in package.json and the pinned native Lexbor syntax parser.
Only native message boxes are connected in this slice.

Use **a subset of GTK 4's CSS subset** as the vocabulary/semantics reference,
selecting only useful properties and values that the owned presentation adapters
can support. GTK 3 is not a compatibility target. The initial subset and GTK 4
version baseline are recorded for the first four properties in the foundation
contract (GTK 4.24.1 reference); this does not adopt GTK's API, parser,
extensions or full cascade. Reference: [GTK 4 CSS overview](https://docs.gtk.org/gtk4/css-overview.html)
and [property reference](https://docs.gtk.org/gtk4/css-properties.html).

The rendering boundary is explicit:

- Chromium-rendered app content retains its own HTML/CSS and layout. The master
  stylesheet does not restyle the page or translate its DOM into native widgets.
- Host-owned widgets and outer web-window containers use the Electromux
  presentation adapters. This is the styling responsibility a future GTK 4
  backend could fulfill on Linux; it does not imply those surfaces use GTK today.
- Externally owned system/provider UI remains outside our styling authority.

Unspecified styling preserves the system theme/default appearance, including
light/dark changes. Native toolkit layout and Electron behavior/lifecycle remain
with their existing owners. Reuse the policy through backend adapters if Linux
support is added; no GTK dependency or desktop port is introduced by this plan.
Examples from the exploratory GTK conversation are not adopted API contracts.

The user selected native Lexbor as the parser direction and an optional
`package.json` field as the stylesheet entry point. The runtime contract and
source pin are in [the foundation document](NATIVE_STYLING_FOUNDATION.md); the
49-source core/CSS/POSIX subset builds on host and Android. No production APK
size optimization or broad GTK/CSS compatibility claim follows from this.

The approved selector model is automatic semantic native types plus `*`,
`.class`, and `#id`, matching presentation metadata rather than traversing app
DOM. A normal Electron API call receives its native surface type without app
changes. Classes and app presentation IDs are optional refinements, not a
requirement for styling. The first implementation resolves ID/class/type
specificity, source-order ties and light/dark media conditions as documented in
the foundation contract.
Unsupported selectors, at-rules and property/value forms need diagnostics.
`!important`, layers, combinators, `var()` and `calc()` are not implied by syntax
parsing; their support or rejection must be explicit. No stylesheet feature may
outrank explicit in-code presentation hints.

The resolver produces a typed native presentation descriptor; only applicable
resolved values cross JNI. Java presenters need not parse CSS selectors, colors
or expressions. Keep parsed theme conditions so light/dark changes can resolve
styles again without rereading the file. App CSS continues to own web content.

Catalog IDs and app presentation IDs remain distinct. If a literal dotted ID is
exposed as a selector, CSS escaping is required: `#dialog\.message-box` targets
the ID `dialog.message-box`; `#dialog.message-box` means ID `dialog` plus class
`message-box`. Do not silently reinterpret CSS syntax to match catalog names.

The master stylesheet is the primary home for static presentation settings,
including the native containers around bespoke TE2-style web dialogs. It supplies
global values, **named style classes** such as `compact-dialog`, and overrides for
app-declared stable presentation IDs. These are not Java class names or runtime
window IDs. The web layer can define those IDs/classes and explicitly associate
them with a requested surface through the Electron main-process boundary.
Message-box classes are arrays of names; matching compound selectors and ties
follow the foundation contract. IDs for individual Java child widgets remain undecided;
they are not required to identify a bespoke window surface.
Surface-kind rules belong below named-class rules and above universal defaults;
they do not acquire authority above in-code hints. The catalog-to-type spelling
must be explicit; catalog IDs do not automatically become CSS IDs.

The user-confirmed priority, highest first, is:

1. Explicit in-code UI/presentation hints for the instance.
2. Matching CSS presentation-ID overrides.
3. Matching CSS named-class defaults.
4. Matching native surface-type defaults.
5. CSS application-wide universal defaults.
6. Built-in host defaults.

**In-code hints trump globals**, including stylesheet-derived defaults. This is
per-property inheritance: an explicit instance value wins; unspecified values
can still inherit. Host capability/ownership/permission/lifecycle constraints
remain authoritative; styling priority does not override those constraints.
Existing constructor hints currently style web-window containers/transitions;
message boxes now consume the common native CSS resolver. Further native/web
adapters will be connected incrementally to this same resolver. In-code hints remain optional
for prototypes or dynamic instance values; static presentation should not require
scattering inline hints throughout an app.

Read-once means retain the parsed application policy across Activity recreation;
it does not mean freeze system light/dark appearance at startup. Existing system
theme compliance must remain. No file watching, live reload or hot styling is
implied. The first message-box property, unit, theme and validation contract is
recorded in the foundation document; additional controls remain incremental.

Selector specificity and source-order ties are implemented for the bounded
subset; catalog IDs are not themselves CSS selectors. Presentation-ID rules
in the stylesheet must not outrank explicit in-code hints.

For example, a global supported corner-radius preference could apply to eligible
host-owned surfaces, a message-box override could supersede it for
`dialog.message-box`, and an individual trusted request could override that value.
Native message-box corner styling is now implemented in the first bounded slice.
The title-bar exclusion and external DocumentsUI ownership remain in force.

Missing properties inherit. An explicit supported value such as animation
`none` must override an inherited animation rather than be treated as missing.
The bounded message-box subset diagnoses reset keywords and unsupported values;
future animation/reset semantics need their own implementation. Global settings must not
silently overwrite app CSS, turn a nonmodal window modal, change result types,
grant permissions or introduce Electron-incompatible behavior. Desktop Electron
must be able to ignore Android-only presentation policy.

The same semantic entry point may choose native fallback, app framework,
hint/native or hint/web presentation. Record that choice separately from its
catalog ID; changing providers must preserve its API/result/lifetime contract.

## Web-defined identity and the TE2-style dialog path

Identity is framework-independent. Main-process code can provide presentation
metadata directly; React or another component framework can pass explicit
metadata through its ordinary Electron IPC route. No DOM node is required, and
React component names/keys, Java class names, labels and titles are not inferred
as selectors. Native menus and their items receive semantic types even when the
app supplies no IDs. Existing `MenuItem.id` is a potential optional identity
source; its transport and scoping still need implementation. Styling identity
must remain separate from command routing IDs, cancellation tokens, window IDs
and object lifetime.

The existing work is a real Electron BrowserWindow containing app HTML/JSX, with
its own preload/IPC and an Android-native container. The page controls the inner
HTML/CSS. The native container supplies placement, bounds, rounding, transitions
and other supported window presentation behavior. Styling does not move the
dialog into the owner's DOM or replace Electron lifecycle/IPC.

Planned identity flow:

1. The app's web/component layer declares a stable presentation ID and optional
   classes for a bespoke surface, potentially associated with its DOM definition.
2. Its existing isolated preload/Electron IPC path requests that logical surface.
3. Main-process code validates/maps the request and resolves the master CSS
   globals/classes/ID settings plus any explicit instance hints.
4. The Android adapter applies the resolved supported presentation to the real
   window. It need not inspect or scrape the DOM to invent an identity.

The current demo already maps DOM button IDs and `data-presentation` example keys
to main-process dialog definitions and explicit constructor hints. This is an
explicit mapping, not automatic propagation of arbitrary DOM `id`/`class`
attributes, and the clicked button's ID is not automatically the dialog's ID.
Message-box metadata transport and CSS resolution are implemented; the generic
web-window/container path described here still needs integration.
Only the bounded presentation-metadata selector resolver is planned; no general
DOM selector engine or Java widget-ID system is implied by this design.

A stable presentation ID may be reused when the same dialog is opened again;
simultaneously live windows still have distinct Electron/native instance IDs.
Presentation metadata conveys styling intent only. It cannot grant raw pages
Electron capabilities or bypass the existing trusted sender/frame/owner checks.
An unchanged app may instead receive host-owned mappings where available; adding
new web annotations is an opt-in path, not a drop-in compatibility requirement.

## Permanent dialog-demo IDs

The six existing window examples are instances of `window.dialog`, not six new
surface kinds. Keep these existing names when linking tests or future rules:

| Example key | DOM button ID | Current distinguishing policy |
| --- | --- | --- |
| `bottom` | `presentation-bottom` | Protected first bottom popup, pop up/down; no background dismissal |
| `raised` | `presentation-raised` | Bottom offset, background dismiss, 0.5x, 24px radius |
| `centered` | `presentation-centered` | Modal center, fade 2x, 24px radius, bounded title dragging |
| `fade-entry` | `presentation-fade-entry` | Center, 150ms entry/instant exit, background dismiss, 12px radius |
| `instant` | `presentation-instant` | Modal center, no animation, 12px radius |
| `system` | `presentation-system` | Center, explicit system timing, background dismiss, 24px radius |

Runtime request/window IDs are allocated dynamically. Their current values do not
belong in this registry. Implementation details remain in the linked contracts;
update this inventory whenever a new surface kind, API route or provider is added.

## Native filesystem-picker CSS catalog

Standard open-file/open-directory/open-multiple/save-file surfaces share the
`file-picker` root and `file-picker-<part>` types. Parts: title, navigation,
home/shared/up/path-toggle/navigate, path/filename, status, list/row, hidden,
actions/cancel/accept and filter. Optional root/part IDs/classes flow from
`presentationHints`, without deriving identities from filesystem paths.
Mode classes open/save/directory/multiple and row kind classes folder/file keep
presentation identity separate from actual selection authority.
See [picker styling](ANDROID_PICKER_STYLING.md) for the property/state boundary
and explicitly deferred filter-popup/overwrite/browser-chooser mapping.

### Picker styling follow-up mappings

`picker.filter-dropdown` now maps popup background to `file-picker-filter-panel`
and entries to `file-picker-filter-row`. `dialog.overwrite-confirm` reuses
message-box parts/buttons with automatic `overwrite` class. Managed
`browser.file-input` uses file-picker types plus `browser`/`open` and optional
`multiple` classes, with no DOM-derived identity. Source adapters are implemented;
bounded light/dark filter/overwrite/browser-cancellation tests now pass; successful
browser file delivery remains separate. See [picker styling](ANDROID_PICKER_STYLING.md).

## Common styling baseline gate

Property coverage, pending adapters and the shadow-first/transition-next order are
tracked in [NATIVE_STYLING_BASELINE.md](NATIVE_STYLING_BASELINE.md). The current
picker-button and menu bar/popup shadow expansion is source/build complete with
new device review pending; earlier qualified screenshots do not cover it.

For the title row, target `title-bar` in the startup stylesheet. The title row, title controls, floating frame and taskbar buttons expose the semantic class `.active` for the active Electron window. The CSS pressed-state selector `:active` has a different meaning. See the [window chrome palette](NATIVE_STYLING_BASELINE.md#window-chrome-palette).
