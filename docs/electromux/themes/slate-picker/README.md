# Slate picker reference

Frozen at the user's request before the default-accent, icon and file-metadata
changes. Keep this reference for a future project that exercises Electromux's
windowing and presentation APIs; no new application is created here.

`presentation-hints.json` contains the exact light/dark permanent-demo hints,
including the deliberately varied button shadows and the tight original checkbox
spacing. `native.css` is the richer corresponding regression theme, with state
selectors. They are separate authoring examples, not interchangeable pixel output.
`snapshot.json` records their hashes and source checkpoint. Keep these snapshots
unchanged as the live demo evolves.

Use the selected JSON theme as `presentationHints` for the ordinary Electron
picker calls, or start a native master stylesheet from the CSS example. Native
layout, default colors and fonts also affect the result. This snapshot preserves
the declared styling, not an entire historical Android renderer implementation.

The matching retained APK is `ElectromuxTermux-picker-row-decoration.apk`, SHA256
`26cc272e11f71a5a5481aac94c5985a81d13c7367444b32a7939841ea708f1ce`, in the
external workspace evidence directory. Review captures are under
`evidence/native-styling/picker-row-manual/` there.
