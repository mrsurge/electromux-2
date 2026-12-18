// Copyright (c) 2026 Electromux contributors. MIT license.
#ifndef ELECTRON_SHELL_ANDROID_NATIVE_STYLE_RUNTIME_H_
#define ELECTRON_SHELL_ANDROID_NATIVE_STYLE_RUNTIME_H_
#include "base/files/file_path.h"
#include "base/values.h"
#include "shell/android/native_style.h"
namespace electromux {
base::DictValue ResolveMessageParts(const std::map<std::string, style::Hints>& parts);
base::DictValue ResolveMenuStyle(const std::string& type, const style::Hints& hints = {},
                                 bool checked = false, const std::vector<std::string>& classes = {});
base::DictValue ResolvePickerStyles(const style::Hints& hints,
    const std::map<std::string, style::Hints>& parts, bool saving,
    bool directories, bool multiple, bool browser = false);
base::DictValue ResolveOverwriteStyles();
base::DictValue ResolveSelectStyles(bool multiple);
const std::string& WindowChromeStyles();
std::string DemoBackdropDescriptor(const std::string& css);
void LoadNativeStyles(const base::FilePath& app_path);
base::DictValue ResolveButtonStyle(const style::Hints& hints, bool is_default, bool is_cancel);
base::DictValue ResolveMessageStyle(const style::Hints& hints);
}
#endif
