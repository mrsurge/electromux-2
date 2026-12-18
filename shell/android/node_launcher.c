// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.

#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// No Node/V8 linkage: load the installed APK's library in this process.
int main(int argc, char** argv) {
  const char* mode = getenv("ELECTRON_RUN_AS_NODE");
  // argc guarantees argv[1]; move includes argv[argc]'s null terminator.
#pragma clang unsafe_buffer_usage begin
  if (argc > 1 && strcmp(argv[1], "--run-as-node") == 0) {
    memmove(argv + 1, argv + 2, (size_t)(argc - 1) * sizeof(*argv));
    --argc;
    mode = "1";
  }
#pragma clang unsafe_buffer_usage end
  if (!mode || !*mode) {
    fprintf(stderr, "Usage: ELECTRON_RUN_AS_NODE=1 electromux [node options]\n"
                    "   or: electromux --run-as-node [node options]\n");
    return 2;
  }
  // fork() re-executes this ELF, with the same Node mode and real stdio/IPC.
  if (setenv("ELECTRON_RUN_AS_NODE", "1", 1) != 0)
    return 1;

  char executable[PATH_MAX];
  ssize_t size = readlink("/proc/self/exe", executable, sizeof(executable) - 1);
  if (size < 0 || size == sizeof(executable) - 1)
    return 1;
  // readlink was bounded to capacity minus one and its return checked above.
#pragma clang unsafe_buffer_usage begin
  executable[size] = '\0';
#pragma clang unsafe_buffer_usage end
  char* slash = strrchr(executable, '/');
  if (!slash)
    return 1;
  *slash = '\0';
  char config_path[PATH_MAX];
  if (snprintf(config_path, sizeof(config_path), "%s/runtime.conf", executable) >=
      (int)sizeof(config_path))
    return 1;
  FILE* config = fopen(config_path, "r");
  char library[PATH_MAX];
  if (!config || !fgets(library, sizeof(library), config)) {
    fprintf(stderr, "Electromux: run install_node_cli.py in Termux first\n");
    if (config)
      fclose(config);
    return 1;
  }
  fclose(config);
  // Successful fgets always terminates this bounded buffer.
#pragma clang unsafe_buffer_usage begin
  library[strcspn(library, "\r\n")] = '\0';
#pragma clang unsafe_buffer_usage end
  void* handle = dlopen(library, RTLD_NOW | RTLD_GLOBAL);
  if (!handle) {
    fprintf(stderr, "Electromux: %s\nRe-run install_node_cli.py after APK updates.\n",
            dlerror());
    return 1;
  }
  typedef int (*NodeMain)(int, char**, const char*);
  NodeMain run = (NodeMain)dlsym(handle, "ElectromuxRunAsNodeV1");
  if (!run) {
    fprintf(stderr, "Electromux: APK has no compatible Node CLI entrypoint\n");
    return 1;
  }
  // Keep the DSO loaded through process teardown.
  return run(argc, argv, executable);
}
