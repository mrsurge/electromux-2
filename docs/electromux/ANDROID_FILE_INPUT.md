# Browser file-input fallback

Built, Termux-signed and installed; user review and bounded qualification pass.
Runtime evidence records the scope.

Managed Electron windows route the existing AwContentsClient.showFileChooser
callback to the same native filesystem picker used by Electron open dialogs.
The picker returns file:// URIs to the original Chromium callback, which owns
FileSelectListener completion, renderer file grants and delivery of File objects.
This is not a fabricated DOM FileList or Electron IPC path-string substitute.
Raw reference views retain cancellation.

Single and multiple open modes are supported. Browser accept values filter files
by case-insensitive extension, exact MIME or MIME wildcard, using Android's MIME
extension map. Directories remain navigable. MIME lookup is a filename hint, not
content sniffing or a security boundary. Unknown nonempty filters may show no
matching files. Existing Electron extension-filter behavior is unchanged.

Browser requests use a separate negative token range and a typed Java callback;
standard Electron dialog requests retain their original native result callback.
Both share owner exclusivity and once-only completion. Owner release, destruction,
Activity detachment, primary navigation and renderer loss cancel pending browser
pickers. Completion occurs on the UI thread; file enumeration remains on the
existing worker. No new JNI/dependency patch or Node operation is needed.

The permanent demo has single, multiple and text/JSON inputs. It displays real
File name/type/size and the first 32 bytes read with File.arrayBuffer. This allows
physical selection and byte comparison, including Unicode names and cancellation.

Folder upload/relative paths, File System Access writable/save modes, capture
(camera/microphone) providers and Android document-provider URIs are outside this
slice. AW maps legacy folder upload to multiple selection, so folder-upload parity
is not claimed. Capture hints currently use ordinary file selection. These limits
must remain explicit until the underlying chooser mode contract is extended.

Acceptance: review single/multiple/filter/cancel behavior on the installed APK,
verify actual selected bytes and Unicode names, then run owner/navigation/config
cancellation and existing picker/dialog regressions after user authorization.
No synthetic Android taps or scrolling are part of this gate.

## Qualified on the installed APK

User confirms single/multiple selection and cancellation. Four retained File
objects (single, multiple and filtered inputs) were SHA-256/size compared with
their actual filesystem originals through Termux: all match. Two theme changes
with a picker open cancel once, preserving owner/WebContents/DOM identity. Reload
with an open picker preserves the owner and permits a new picker, which cancels
once on configuration change. All six dialog examples, TE2 picker and existing
native-menu/browser-dialog/native-dialog API fixtures pass. Original app files
and dark mode restored; no runtime source changes during qualification.

The first test mistakenly read a property from an unawaited inspect Promise;
correcting the harness resolves that failure on the same APK. No app crash or
window loss was established. New physical Unicode selection, forced renderer
loss/process death and exhaustive callback races remain outside this evidence.

## Open zoom observation after qualification

User observed tiny web content; capture confirms visualViewport.scale=0.25, CSS
zoom=1, normal native chrome and disabled accessibility magnification. Authorized
page-only CDP scale reset restored 1x. Same-APK theme-only, picker/theme and
picker/reload/theme retries remained 1x; reload restored layout width527 from2108.
No cause or production fix established. Preserve this as an unresolved issue,
not a fully clean visual qualification. Original dark mode restored.

## Embedded panes

A mounted, visible WebContentsView uses its containing managed window for
presentation, styling and dialog exclusivity. The requesting pane keeps its
own Chromium callback. Navigating, hiding, unmounting or losing that pane
cancels its request. Navigating an unrelated sibling leaves it alone.

Use `spec/fixtures/electromux/child-file-input-app` to compare the same ZIP
and multiple-file inputs in a window and its embedded pane. Open each picker,
cancel, then reopen and choose test files. Only the requesting output should
increment once per action. The fixture displays names and sizes locally.

On the Pixel, the TE2 launcher ZIP input immediately emitted `cancel` before
the fix. With the same TE2 app archive, the native picker opened and the
maintainer confirmed the fix. This check covered the picker only.
