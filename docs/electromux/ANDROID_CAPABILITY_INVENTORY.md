# Android host capability inventory

Both host manifests declare INTERNET, ACCESS_NETWORK_STATE and VIBRATE. The Termux variant also requests shared UID com.termux. An aapt permissions dump of the current ElectromuxTermux.apk confirmed those three declarations. The standalone manifest was checked in source. Effective grants on a particular shared UID require a separate device check.

| Capability | Current host | Declaration and runtime check | User action |
|---|---|---|---|
| Notifications | The main-process Electron Notification presenter posts to electromux.default. Both hosts declare POST_NOTIFICATIONS. Opening Android Settings and requesting a runtime grant are separate actions. | For ordinary notifications on Android 13+, declare POST_NOTIFICATIONS and check its runtime grant. Also check whether app notifications are enabled and the chosen channel on Android 8+ permits delivery. | Request permission from a foreground Activity when needed. If app or channel delivery is disabled, expose the relevant system settings. |
| Selected document | NativeFilePicker launches ACTION_OPEN_DOCUMENT for one readable item and imports its stream into app storage. | The system picker grants access to a selected URI without a broad storage permission. Record granted modes from the result. Attempt the actual provider open and handle failure. Persist access only when needed and offered. | Choose a document or cancel in DocumentsUI. |
| Shared filesystem paths | NativeApiDialogs tries the accessible Termux home or private home. Its Shared storage button navigates to external storage and validates accessible entries. | Check access to the requested path and handle errors at the actual operation. Shared UID, scoped storage and target SDK affect reach. A document grant applies to its URI. | Opening the Shared storage bookmark grants nothing. Offer the document picker when the app can work with a selected document. |
| CPU wake lock | Both APKs declare WAKE_LOCK. Java owns one timed partial CPU lock for each explicitly started ongoing job. | Partial CPU wake locks require the normal WAKE_LOCK manifest permission. Track ownership, held state, timeout and release. Notification delivery and service eligibility have separate rules. | The normal permission has no runtime prompt. Each job posts an ongoing notification with a Stop action. |

Electron session permission checks in [permission_manager.cc](../../shell/android/permission_manager.cc) apply to web content. Android package permissions, notification settings and per-document grants each need their own check. A single “storage permission granted” boolean cannot describe these cases.

## Permission awareness

From the Electron main process, call `await app.checkAndroidPermissions(names)`.
The method is an Electromux Android extension. It takes an array of nonempty
permission names (including custom permissions) and returns first-occurrence
order, with duplicates removed. An empty array yields two empty arrays.

```js
const { missing, permissions } = await app.checkAndroidPermissions([
  'android.permission.POST_NOTIFICATIONS',
  'android.permission.WAKE_LOCK'
]);
```

Each entry in `permissions` contains `name`, `declared` (reported in this
package's requested permissions), and `status`. Android's current UID grant
produces `granted`, even when another package sharing the UID requested it.
For an ungranted permission, a visible permission definition produces
`denied`; a name the package manager cannot resolve produces `unknown`.
Both are included in `missing`. A package lookup failure rejects the query.
Each call checks current state on a background thread and requires no Activity.
No runtime permission request or settings launch is part of the query.

Operational capability checks supplement the permission-name query. Each needs its own check:

- Notifications: evaluate the applicable runtime grant, app notification settings and, when supplied, the target channel.
- Power: report the WAKE_LOCK grant and battery optimization exemption independently. Use PowerManager.isIgnoringBatteryOptimizations for the exemption. Let the porter choose which state their work requires.
- Shared storage: identify the requested operation and target, such as reading a selected URI, writing a specific filesystem path, or using all-files access. Report narrow URI grants independently of broad storage access.

Make the missing list usable for a settings screen. For example, a granted WAKE_LOCK permission and a required but absent battery optimization exemption should produce exactly one missing requirement. Test a mixed set, an empty set, unknown names, shared-UID effective grants, SDK-dependent requirements, and a fresh check after returning from Android settings. Operational capability descriptors remain to be designed.

### Battery optimization exemption

In the Android Electron main process, `await app.isAndroidBatteryOptimizationExempt()`
returns a boolean from `PowerManager.isIgnoringBatteryOptimizations()` for the
running host package. Each call reads current system state on a worker thread.
A failed platform lookup rejects the promise. Use
`app.checkAndroidPermissions(['android.permission.WAKE_LOCK'])` separately
when work also requires a CPU wake lock. The exemption check does not acquire a
lock, change power policy or open Settings.

The Pixel fixture observed false → true → false after adding and removing the host package with ADB. The main-process PID stayed the same, WAKE_LOCK remained granted through the shared UID, and the final idle allowlist matched the original. [Qualification fixture](../../spec/fixtures/electromux/battery-exemption-app/README.md).

### Notification delivery settings

From the Electromux main process, call `await app.checkAndroidNotificationDelivery(channelId)`.
The optional argument is an existing Android notification channel ID. Omit the
argument for an app-level check. Each call uses the host application context
and reads fresh platform settings on a worker thread.

| Result | Meaning |
|---|---|
| `permission` | Effective `POST_NOTIFICATIONS` grant on Android 13+ (`granted` or `denied`); `not-required` on earlier supported versions. |
| `appEnabled` | The result of Android’s package-level `areNotificationsEnabled()` check. |
| `channel` | `unchecked` for an app-only query; otherwise `missing`, `blocked` (importance NONE or a blocked group), or `enabled`. |
| `canPost` | Whether the checked permission, package and optional channel gates allow a normal notification. With no channel argument this covers package-level eligibility only. |

The API reads settings without creating a channel or posting a notification.
Sound, heads-up display, Do Not Disturb and actual delivery depend on additional
system and device policy.

Pixel acceptance (Android 17): a temporary user-blockable channel changed from enabled to blocked and back to enabled in the same host process. Package notifications and the shared UID grant stayed enabled throughout. A missing channel reported missing on all three queries. The first test channel had a disabled Settings switch; explicitly setting the qualification channel blockable allowed the physical toggle. The channels and helper were removed. Pre-Android 13 permission handling and blocked groups were not exercised on this device.

## Open Android settings from JavaScript

Use the main-process `shell.openExternal()` method with one of these Android destinations.

| URI | Settings screen |
| --- | --- |
| `electromux-settings://app-details` | This host APK’s app details |
| `electromux-settings://notifications` | This host APK’s notification settings |
| `electromux-settings://battery-optimization` | Android’s battery optimization list |

The host supplies its own package identity. Extra path components, query strings, fragments and unknown destinations reject the promise. Opening requires a resumed Activity and an available Settings handler. A resolved promise means Android accepted the launch. Query the relevant capability again after returning to observe the user’s decision.

## First storage prototype

Use the async Electron open dialog with the provider opt-in, one selected document and read access. Preserve the standard result shape. Give the selected document an opaque process-local path and resolve that exact path when opening it through Node. Keep provider I/O off the Chromium UI thread. Each successful open owns a descriptor with one close responsibility. Cancellation registers no path. The existing copy-import demo remains available as a separate example.

The pinned Node implementation has distinct entry points. Callback fs.readFile uses binding.open, promise reads use openFileHandle, and synchronous UTF-8 reads use readFileUtf8. An adapter at only the first entry point establishes callback coverage only. First verify an unchanged Electron app reads the actual provider bytes with callback fs.readFile, closes, and opens the selection again. Then qualify promise and sync routes, revoked access and a streaming provider before claiming broader fs compatibility. Multiple selection and save follow.

Sources: [Android document access](https://developer.android.com/training/data-storage/shared/documents-files), [notification permission](https://developer.android.com/develop/ui/views/notifications/notification-permission), [wake lock declaration and ownership](https://developer.android.com/develop/background-work/background-tasks/awake/wakelock/set).

### Pixel acceptance — single document

The bundled demo action **Open Android document and read twice** uses async
`dialog.showOpenDialog(owner, { properties: ['openFile'], presentationHints: { android: { picker: 'document' } } })`.
Each callback-based Node fs.readFile opens a fresh read-only descriptor on the libuv worker.
The opaque `/.electromux-documents/<uuid>` path is usable in the selecting host process.
Mappings retain URIs until process exit (4096 selections maximum); the implementation holds no descriptor between reads.

On the Pixel, APK `d7d181f868d38e75716f565b6750523be745b51744736e722d9c70e45c9e8394` returned one path from DocumentsUI. Both reads returned the staged 296 bytes with SHA-256 `86b980b7f210b402c693a524249b211bc57c89332cbf12a597fb7a735af25366`. Back on a second invocation returned `{canceled:true,filePaths:[]}`. The default filesystem picker and the separate import-copy action keep their existing paths. Synchronous reads, persistent grants and wider provider coverage remain pending.

### Opening several provider documents

Pass the standard Electron `multiSelections` property alongside `openFile` with the same per-call document hint:

```js
const selection = await dialog.showOpenDialog(owner, {
  properties: ['openFile', 'multiSelections'],
  presentationHints: { android: { picker: 'document' } }
});
```

DocumentsUI returns one URI or a ClipData list. The host validates the entire selection before registering paths, preserves provider order, and registers repeated URIs once. Each entry in `selection.filePaths` can be opened and reopened independently via callback-based Node fs.readFile. Cancel returns an empty array. The permanent demo action **Open multiple Android documents** reports the byte length and SHA-256 for each of two reads per selection.

Pixel acceptance on APK `158e6b9bcfcbb35c739829d2ee83c8555b50df9c8c90fa5a0bfb78ca3f151365` returned two distinct paths. Both reads of each file matched its staged SHA-256 (178 and 179 bytes). A second invocation canceled with an empty filePaths array.

### Saving a provider document

```js
const result = await dialog.showSaveDialog(owner, {
  defaultPath: 'notes.txt',
  presentationHints: { android: { picker: 'document' } }
});
if (!result.canceled) {
  fs.writeFile(result.filePath, data, handleWriteResult);
}
```

DocumentsUI owns destination selection and receives the basename of `defaultPath` as a suggested filename. A provider may create a document at confirmation. Electromux registers its process-local path only after the provider returns a writable URI grant. Selection itself does not open a write descriptor. An asynchronous Node open with the default `fs.writeFile` flags opens the selected URI in Android's write-and-truncate mode on the libuv worker. A path obtained through the open picker remains read-only, including when the provider offers a write grant.

This prototype supports one asynchronous save with no filters or save properties. Append, exclusive creation, atomic replace and persistence across host restarts are outside the qualified path. The filesystem picker remains the default.

Pixel acceptance on APK `755af79886348e13b6adfdabddb5dc92960ff5ff6918113310ad3fe2e702de87`: callback fs.writeFile saved the 44-byte Unicode sample. The Downloads file and two Node reads through a fresh provider selection matched SHA-256 `8b1a68e7ab52b8066ff0bf425689ea84add6b75a16eae799b23298e94477547e`. Back canceled the second save without a path. The sample was verified and removed.

### Storage target access

The Android main-process method `await app.checkAndroidStorageAccess(path)` accepts an absolute filesystem path or the opaque path returned by the document picker. It returns `kind`, `readable`, `writable`, and `canCreate`. Directory access includes traversal. For a missing leaf, `canCreate` checks the immediate parent and rejects occupied symlink names. The query runs on a worker and leaves the target untouched.

A live document selection reports the current URI grants subject to the selection mode. An open selection allows reads and a save selection can allow writes. An expired or unrecognized mapping reports `unknown-document`. Providers may go offline and grants or filesystem state may change between the query and I/O. Handle errors from the actual read or write.

## Notification-backed ongoing work

Call `app.startAndroidOngoingWork({title, body, timeoutMs}, interrupted)` from Electron main. A successful call returns an opaque process-local job ID. The positive integer timeout is in milliseconds. A failed notification or wake-lock acquisition throws. Each job owns its own notification on `electromux.default` and its own Java `PowerManager.PARTIAL_WAKE_LOCK`; the display may sleep. Ordinary Electron notifications acquire no lock.

```js
const controller = new AbortController();
const id = app.startAndroidOngoingWork(
  {title: 'Export in progress', timeoutMs: 120000},
  reason => controller.abort(reason)
);
try {
  await exportDocument({signal: controller.signal});
} finally {
  app.finishAndroidOngoingWork(id);
}
```

Stop, notification dismissal, and timeout release native resources before notifying JavaScript. The app must honor cancellation to stop its own I/O. Explicit completion releases the job without invoking the interruption callback and returns false for a retired ID. Orderly process exit releases all jobs. Android releases process-held locks on process death; the posted notification carries an expiry. This API starts no foreground service and confers no process-survival or background execution guarantee.
