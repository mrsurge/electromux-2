# Standard Electron zoom APIs on Android

The Android WebContents binding exposes set/getZoomLevel, set/getZoomFactor,
zoomLevel and zoomFactor properties. Factor/level conversion uses original Blink
helpers and the original nonpositive-factor error. Android presentation routes
through Java HostZoomMap, the Chrome accessibility page-scaling pathway already
qualified in the private probe. Zoom In/Out change level by +/-0.5 and Actual Size
sets level0, using original MenuItem dispatch. No CSS transforms or pinch-scale
replacement are involved.

Automatic integration of Android system font-scale changes is user-deferred.
This implementation does not claim to resolve that edge case. Zoom modes, visual
zoom limits and renderer webFrame zoom APIs remain separate scope.

The shared zoom-api-app fixture tests methods/properties, nonpositive errors,
all three roles, and same-host navigation. Stock45.2.3 passes all five groups;
Android passes the same five groups. Native-menu/browser-dialog/menu-icons
regressions pass. Permanent demo button handlers and IPC readouts pass; night-mode
Activity recreation retains document nonce, process and scale. Dark mode/page
level0 restored afterward. See evidence.
Renderer/process recovery,
nonfinite/extreme input, mode policies and exhaustive lifecycle remain unqualified.
