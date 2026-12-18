# Child WebContentsView composition

Run the fixture as an ordinary application with Electron 45.2.3. It opens two hidden owners, places an app pane and extension pane in one content root, and moves the extension to the other owner and back. Assertions cover order, explicit bounds, visibility, document state, frame identity and isolated-preload IPC sender identity. The fixture exits after checking that the detached document survives its former owner's destruction and can be closed explicitly.

The Android implementation currently targets direct children of a window content root, the default profile and sandboxed child renderers. It accepts an absolute preload path. Named session partitions required by TE2 are a subsequent compatibility item. Pixel qualification on the installed 5ce6e6c9 APK passed the fixture assertions including IPC before and after both moves. A temporary visible variant rendered adjacent red and blue panes, respectively 459 × 612 and 230 × 612 physical pixels. Two targeted Android input taps produced one trusted app-pane click and focused the extension input, which received Pane42 via Android input with trusted input events. This checks focused text routing. Soft-keyboard composition, selection handles, overlapping pane hit order and Activity recreation remain separate checks. The original theme demo was restored and relaunched.

Run the workspace layer-order unit test on the build host from the Electron repository root:

```sh
classes=$(mktemp -d)
javac -d "$classes" shell/android/java/org/electromux/host/PaneComposition.java \
  spec/electromux/java/org/electromux/host/PaneCompositionTest.java
java -cp "$classes" org.electromux.host.PaneCompositionTest
```
