# Android application shell schemes

The ARM64 host can predeclare a desktop-shell scheme before WebView initializes. The browser’s private `files/electromux-command-line` accepts the switch `--electromux-desktop-scheme=te2-desktop`. Preserve any other deployment switches when adding it. Cold-start the host after changing the file. This first profile covers one lowercase application name ending in `-desktop`, using ASCII letters, digits and hyphens with a leading letter. The host reserves the chrome- and android- namespaces.

The declaration assigns the standard host-based origin, secure-context, Fetch API and CORS scheme flags. Electron main calls its usual `protocol.registerSchemesAsPrivileged()` with those four privileges before readiness. Android validates the entire request against the early declaration before marking it web-safe. Omitting the declaration, naming a different scheme or requesting additional privileges rejects the call. Omitting the switch preserves the host’s normal startup.

After readiness, `protocol.handle()` installs the handler on the session. The Android browser client uses the existing Electron protocol registry for managed-window navigations and subresources of documents on that scheme. The renderer receives the same early scheme declaration and Electron’s fetch switch. AW continues to install its own factories for built-in URLs.

## Qualification

Prepare the desktop reference in a new directory using `script/electromux/prepare_te2_shell_scheme.py <built-TE2-desktop_client/electron> <destination>`. Launch that directory with Electron 45.2.3. The script extracts TE2’s registration call, MIME table and local response handler and copies its shell HTML, CSS and JavaScript. The fixture checks the document title, secure origin, stylesheet application, module request, fetch bytes, missing path and wrong-host handling. It exercises the default session. TE2’s full main process, preload services and named partitions are separate milestones.

Stock Electron and the Pixel passed with identical page observations and handler requests. The Android fixture also checked rejection of mismatched declarations and late registration. The original app and startup configuration were restored. Device results
