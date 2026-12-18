# TE2 file picker demo component

`shell/android/assets/te2_file_picker.js` is adapted from Code TE2 release
0.2.356, `app/static/js/file_picker.js`, supplied from the user's TE2 source
checkout. This component is distributed under PolyForm Noncommercial 1.0.0; the complete
license is [TE2-GPL-3.0.txt](licenses/TE2-PolyForm-Noncommercial-1.0.0.md). It is not relicensed under
Electron's MIT license. The upstream file has no individual copyright header.

Modifications by Electromux contributors: classic-script packaging for local
file loading; a plain document icon fallback instead of the optional Seti icon
service; an optional isolated Electron IPC browsing adapter; disabling optional
git/bookmark services in that demo. The original HTTP backend remains available
when the adapter is absent. The demo opens file-selection mode only; it does not
provide the optional TE2 save/mkdir/bookmark services or require TE2 to run.

The picker UI remains TE2's actual implementation, including navigation,
filtering, hidden-file preferences, selection and cancellation. Android window
geometry is applied in the separate demo host page. This is a demo component,
not part of Electron's window/IPC implementation.
