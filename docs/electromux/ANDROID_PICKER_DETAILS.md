# Picker defaults, icons and metadata

The Termux-signed ARM64 APK has user manual acceptance and passes 41 native
View checks, six integration/API groups and both light/dark keyboard-resize
groups. The combined app and theme were restored after qualification. Earlier
ADB-offline and lockscreen interruptions are recorded separately from app results.
See runtime evidence. The saved style
and sample files remain available; the user has released the UI review hold.

## Preserved style

The [slate picker reference](themes/slate-picker/README.md) freezes the exact
permanent-demo light/dark hints and corresponding regression CSS before this
slice. Keep it for the user's later purpose-built framework/windowing project.
The JSON and CSS are different authoring examples; neither snapshot is updated
when defaults change. No application project has been created yet.

## Undeclared host accent defaults

The host theme uses `electromux_default_accent`: `#2563EB` in light mode and
`#8AB4F8` in dark mode. Related named resources supply control/ripple and text/
activated-selection highlights. Android radio/checkbox tint, native text handles
and selection, and the existing taskbar selected-item tint obtain these defaults
through the host theme. Chromium Android WebView's popup text handles read themed
native handle drawables; their visible device result still needs qualification.
Page-authored HTML/CSS retains Chromium's rendering semantics and explicit native
presentation styles retain their property authority.

The taskbar derives black/white selected text by comparing contrast against its
accent fill, including the lighter dark-mode blue. This changes its fallback
palette, not its ordering, focus, visibility or pending full CSS styling API.

These named palette resources are build-time override points. A per-app runtime
accent declaration in the native stylesheet is not implemented in this slice;
do not present an unsupported CSS property as working configuration.

## Native picker icons

Eight pinned [Microsoft Codicons](https://github.com/microsoft/vscode-codicons/tree/8d1826a9bce0a52283ecaeb63499c149e97a4f14/src/icons)
assets supply `file`, `folder`, `file-code`, `json`, `file-media`, `file-zip`,
`file-text` and `file-pdf`. The icon assets are CC-BY-4.0; upstream attribution,
licenses, source SVGs, revision and hashes are retained in `third_party/codicons`.
`CODICONS_NOTICE` and `CODICONS_LICENSE` are bundled in the APK. Offline conversion
preserves paths as Android VectorDrawable resources; no font or runtime SVG engine
is bundled. Verify with `generate_picker_codicons.py --check`.

Icons occupy a 20dp native compound-drawable slot with an 8dp text gap. Their tint
follows the label's current native text color, including light/dark and existing
color-state transitions. Recycling retains the drawable when its identity stays
the same and replaces/clears it when a mapping changes.

Optional startup configuration lives alongside the existing stylesheet setting:

```json
{
  "electromux": {
    "stylesheet": "native.css",
    "pickerIcons": {
      "file": "file",
      "directory": "folder",
      "names": {"Makefile": "file-code"},
      "directories": {"node_modules": "folder"},
      "extensions": {"tar.gz": "file-zip", "note": "file-text"}
    }
  }
}
```

Exact filename/directory-name mappings are case-sensitive. Extension keys accept
an optional leading dot and ASCII case-insensitive suffixes; the longest matching
configured suffix wins. For files, priority is exact name, configured suffix,
built-in common extension, then configured generic-file fallback. Directories use
their independent name map, then configured directory fallback. `none` explicitly
removes an icon. Names without a dot are not treated as extensions.

Each table is bounded to 128 entries and keys to 255 bytes. Values are known
built-in IDs only, never filesystem paths or executable strings. Invalid mappings
are diagnosed/ignored and native defaults remain available. Configuration loads
once from the real app package, including ASAR, even when no stylesheet is set.
This configuration neither infers CSS IDs from filenames nor grants permissions.

## Checkbox spacing

The demo checkbox's shadow follows the real CheckBox/label bounds. Its old style
had margin and shadow but no explicit internal padding. The live demo and fixture
now use `padding: 4px 8px` through the existing adapter; the saved slate reference
retains the original values. No new checkbox mapping or footer-layout policy is
introduced.

## File sizes and directory counts

Rows retain their original native labels, selection indices and decoration hosts.
The primary text is the filename; a native secondary span supplies metadata at
80% of the row's text size, normal weight and reduced opacity. Existing row font/
color and accessibility scaling remain authoritative; this is not a separate
public metadata-part styling API yet. Accessibility text includes the metadata.

Regular files show their actual byte size using Android's localized short-size
format. A failed stat is `Size unavailable`, not fabricated zero. Size reads occur
on the existing file worker during listing, with generation cancellation checks.

Directory metadata starts as `Counting…`. Counts are requested for bound/visible
rows on the file worker, deduplicated, and capped at 64 pending requests. Each scan
counts immediate children, including hidden entries and all file types, without
recursion. It stops at 1,000 children or a 25ms cooperative budget and shows a `+`
lower bound when incomplete. Blocking filesystem operations themselves cannot
be forcibly timed out by that cooperative budget. An unreadable count is explicit.

Atomic listing generations and the finished flag retire stale scans on navigation,
filter/hidden changes and close. Cached results are scoped to that listing. UI
publication updates the existing label/backing text without replacing the adapter
or clearing selection. No stat or directory enumeration occurs during row drawing
or UI binding. Counts are a listing snapshot, not a live filesystem watcher.

## Qualification gate

Compile checks cover icon lookup/fallback/tint/rebinding, palette contrast,
UI-thread IO rejection, actual sizes, unavailable metadata, shallow counts,
cancellation and bounded large-directory counts. These extend the disposable
real-View harness; compilation is not device execution.

Before acceptance, inspect both themes, handles/radios/checks/default selected
states/taskbar contrast, actual mapped icon families, filenames/metadata layout,
checkbox spacing, asynchronous counts, multi-selection/recycling, keyboard
resizing, navigation/close cancellation and the ordinary Electron result paths.
Preserve the current review picker/sample data until the user authorizes replacing
that scene. No automatic commit/push is authorized by this slice.
