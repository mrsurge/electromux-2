# Android Node directory-scan allocation

The genuine TE2 picker exposed a native crash in Node's `fs.promises.readdir`
path. Two same-APK browser exits were confirmed as SIGSEGV with scrcpy off;
Android exit records are retained externally. The picker also had an independent
HTML startup error (initializing before `<body>`), corrected in its host page.

A temporary native signal recorder isolated the failing instruction without
LLDB/ART signal-stop interference. PC offset `0x77db8c8` symbolized to
`partition_alloc::PartitionRoot::FreeInUnknownRoot<6>`; the authenticated LR,
stripped to the device's user-address range, gave `0xc945f78`,
`uv_fs_scandir_next`. The temporary recorder was removed before the fixed build.

Pinned libuv's Unix implementation calls libc `scandir`, then uses `free` on the
returned entries. Bionic allocates those buffers internally; Electron's Android
DSO interposes `free` through Chromium's PartitionAlloc. That release cannot
accept the libc-owned entry. This is runtime compatibility, not a picker
transport/IPC or scrcpy fault.

The Electron-maintained Node patch
`fix_android_scandir_allocator_ownership.patch` makes the Android-only scan use
`opendir`/`readdir` with copies allocated by `uv__malloc`/`uv__realloc` and released
by `uv__free`, including early request cleanup and failures. Bionic retains its
own DIR/readdir buffer. Ordering, dot-entry filtering, entry type/name and
libuv's request/index contracts remain intact. Other platforms keep their
original scan implementation. Node's upstream DEPS revision is unchanged;
reproduction uses Electron's normal Node patch series, never a separate fork.

Regression runner: `script/electromux/test_fs_scandir.cjs` exercises sync,
promise and callback names; buffer/Unicode names; Dirent types/symlinks; empty,
missing/non-directory, recursive and repeated growing directory scans. The
bundled picker separately exercises async browsing in the actual browser Node
runtime and returns a selected real path through Electron IPC.

The fixed APK passes the real browser picker selection/cancel checks. The same
Node directory regression runner passes all nine groups on stock Electron45.2.3
Linux and the Pixel packaged Node CLI (Node24.22.2), including32 repeated
257-entry scans in both synchronous and asynchronous modes. The full existing
CLI/N-API/fork/fuses suite also passes. Patch application replay matches the
applied two-file Node tree. No allocator-failure
injection or complete Node filesystem API qualification is claimed.
