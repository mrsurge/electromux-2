// Copyright (c) 2026 Electromux contributors. MIT license.
#include "shell/android/native_style_runtime.h"

#include <algorithm>

#include "base/files/file_util.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/logging.h"
#include "base/no_destructor.h"
#include "base/strings/string_util.h"
#include "shell/common/asar/archive.h"
#include "shell/common/asar/asar_util.h"
#include "shell/common/thread_restrictions.h"

namespace electromux {
namespace {
style::Sheet& AppSheet() {
  static base::NoDestructor<style::Sheet> sheet;
  return *sheet;
}
base::DictValue& PickerIcons() {
  static base::NoDestructor<base::DictValue> icons;
  return *icons;
}
bool KnownPickerIcon(const std::string& name) {
  return name == "none" || name == "file" || name == "folder" || name == "file-code" ||
      name == "json" || name == "file-media" || name == "file-zip" || name == "file-text" || name == "file-pdf";
}
void LoadPickerIcons(const base::DictValue& config) {
  const auto* raw = config.Find("pickerIcons");
  if (!raw) return;
  if (!raw->is_dict()) {
    LOG(WARNING) << "Electromux picker icons: pickerIcons must be an object; using defaults";
    return;
  }
  const auto* icons = &raw->GetDict();
  bool invalid = false;
  for (const char* name : {"file", "directory"}) {
    const auto* value = icons->Find(name);
    if (!value) continue;
    if (value->is_string() && KnownPickerIcon(value->GetString())) PickerIcons().Set(name, value->GetString());
    else invalid = true;
  }
  for (const char* name : {"extensions", "names", "directories"}) {
    const auto* value = icons->Find(name);
    if (!value) continue;
    if (!value->is_dict() || value->GetDict().size() > 128) { invalid = true; continue; }
    base::DictValue table;
    for (const auto [original, icon] : value->GetDict()) {
      std::string key = original;
      if (std::string_view(name) == "extensions") {
        if (key.starts_with('.')) key.erase(0, 1);
        key = base::ToLowerASCII(key);
        if (!std::all_of(key.begin(), key.end(), [](unsigned char c) {
              return base::IsAsciiAlpha(c) || base::IsAsciiDigit(c) || c == '.' || c == '+' || c == '-' || c == '_';
            })) { invalid = true; continue; }
      }
      if (key.empty() || key.size() > 255 || key.find('/') != std::string::npos || key.find('\0') != std::string::npos ||
          !icon.is_string() || !KnownPickerIcon(icon.GetString())) { invalid = true; continue; }
      table.Set(key, icon.GetString());
    }
    PickerIcons().Set(name, std::move(table));
  }
  if (invalid) LOG(WARNING) << "Electromux picker icons: invalid or oversized mapping entries ignored";
}
bool ReadBounded(const base::FilePath& path, std::string* output) {
  constexpr size_t limit = 1024 * 1024;
  base::FilePath archive_path, relative;
  if (!asar::GetAsarArchivePath(path, &archive_path, &relative))
    return base::ReadFileToStringWithMaxSize(path, output, limit);
  auto archive = asar::GetOrCreateAsarArchive(archive_path);
  asar::Archive::FileInfo info;
  if (!archive || !archive->GetFileInfo(relative, &info) || info.size > limit)
    return false;
  if (info.unpacked) {
    base::FilePath extracted;
    return archive->CopyFileOut(relative, &extracted) &&
           base::ReadFileToStringWithMaxSize(extracted, output, limit);
  }
  return asar::ReadFileToString(path, output);
}
void Diagnostics(const std::vector<std::string>& messages) {
  for (const auto& message : messages)
    LOG(WARNING) << "Electromux native CSS: " << message;
}
base::DictValue Serialize(const style::Values& values) {
  base::DictValue result;
  if (values.transitions) {
    base::DictValue transitions;
    for (const auto& [property, item] : *values.transitions) {
      base::DictValue value;
      value.Set("duration", item.duration);
      value.Set("delay", item.delay);
      value.Set("easing", item.easing);
      transitions.Set(property, std::move(value));
    }
    result.Set("transitions", std::move(transitions));
  }
  if (values.font_size) result.Set("fontSize", *values.font_size);
  if (values.font_weight) result.Set("fontWeight", *values.font_weight);
  if (values.margin) {
    base::ListValue margin;
    for (double value : *values.margin) margin.Append(value);
    result.Set("margin", std::move(margin));
  }
  if (values.shadow) {
    base::DictValue shadow;
    shadow.Set("none", values.shadow->none);
    shadow.Set("x", values.shadow->x);
    shadow.Set("y", values.shadow->y);
    shadow.Set("blur", values.shadow->blur);
    shadow.Set("spread", values.shadow->spread);
    if (values.shadow->color) shadow.Set("color", static_cast<double>(*values.shadow->color));
    result.Set("shadow", std::move(shadow));
  }
  if (values.background) result.Set("background", static_cast<double>(*values.background));
  if (values.accent_color) result.Set("accentColor", static_cast<double>(*values.accent_color));
  if (values.color) result.Set("color", static_cast<double>(*values.color));
  if (values.border_width) result.Set("borderWidth", *values.border_width);
  if (values.border_color) result.Set("borderColor", static_cast<double>(*values.border_color));
  if (values.border_solid) result.Set("borderSolid", *values.border_solid);
  if (values.radius) result.Set("radius", *values.radius);
  if (values.padding) {
    base::ListValue padding;
    for (double value : *values.padding) padding.Append(value);
    result.Set("padding", std::move(padding));
  }
  return result;
}
std::string& ChromeStyles() {
  static base::NoDestructor<std::string> json("{}");
  return *json;
}

base::DictValue ResolveBackdropEffect(const style::Sheet& sheet, bool dark) {
  auto backdrop = sheet.Resolve({"modal-backdrop", {}, {}}, dark, {}, true);
  base::DictValue effect;
  if (backdrop.background) effect.Set("tint", static_cast<double>(*backdrop.background));
  if (backdrop.backdrop_blur) effect.Set("blur", *backdrop.backdrop_blur);
  return effect;
}

void BuildChromeStyles() {
  base::DictValue themes;
  for (bool dark : {false, true}) {
    base::DictValue parts;
    for (const char* name : {"taskbar", "taskbar-button", "title-bar", "title-bar-control", "floating-window"}) {
      for (bool active : {false, true}) {
        style::Identity identity{name, {}, {}};
        if (active) identity.classes.push_back("active");
        auto resolved = AppSheet().Resolve(identity, dark);
        style::Values paint;
        if (std::string_view(name) == "floating-window") {
          paint.radius = resolved.radius;
          paint.border_width = resolved.border_width;
          paint.border_color = resolved.border_color;
          paint.border_solid = resolved.border_solid;
        } else {
          if (std::string_view(name) != "title-bar") paint.radius = resolved.radius;
          paint.background = resolved.background;
          paint.color = resolved.color;
        }
        auto descriptor = Serialize(paint);
        if (std::string_view(name) == "floating-window" && resolved.window_motion_scale)
          descriptor.Set("motionScale", *resolved.window_motion_scale);
        if (std::string_view(name) == "title-bar" && resolved.backdrop_blur)
          descriptor.Set("blur", *resolved.backdrop_blur);
        if (!descriptor.empty())
          parts.Set(std::string(name) + (active ? ".active" : ""), std::move(descriptor));
      }
    }
    auto effect = ResolveBackdropEffect(AppSheet(), dark);
    if (!effect.empty()) parts.Set("modal-backdrop", std::move(effect));
    themes.Set(dark ? "dark" : "light", std::move(parts));
  }
  base::JSONWriter::Write(themes, &ChromeStyles());
}
}  // namespace
std::string DemoBackdropDescriptor(const std::string& css) {
  auto sheet = style::Sheet::Parse(css);
  base::DictValue variants;
  for (bool dark : {false, true}) variants.Set(dark ? "dark" : "light", ResolveBackdropEffect(sheet, dark));
  return base::WriteJson(variants).value_or("{}");
}
const std::string& WindowChromeStyles() { return ChromeStyles(); }
void LoadNativeStyles(const base::FilePath& app_path) {
  // Browser bootstrap calls this once. The process-owned sheet survives Activity
  // replacement; creating a dialog never rereads the file.
  electron::ScopedAllowBlockingForElectron allow_blocking;
  ChromeStyles() = "{}";
  AppSheet() = {};
  PickerIcons() = {};
  std::string json;
  if (!ReadBounded(app_path.Append("package.json"), &json)) return;
  if (json.starts_with("\xEF\xBB\xBF")) json.erase(0, 3);
  auto package = base::JSONReader::ReadDict(json, base::JSON_REPLACE_INVALID_CHARACTERS);
  if (!package) return;
  const auto* config = package->FindDict("electromux");
  if (!config) return;
  LoadPickerIcons(*config);
  if (!config->contains("stylesheet")) return;
  const auto* name = config->FindString("stylesheet");
  if (!name || name->empty() || name->find('\0') != std::string::npos ||
      base::FilePath(*name).IsAbsolute() || base::FilePath(*name).ReferencesParent()) {
    LOG(WARNING) << "Electromux native CSS: stylesheet must be an app-relative path";
    return;
  }
  std::string css;
  if (!ReadBounded(app_path.Append(*name), &css)) {
    LOG(WARNING) << "Electromux native CSS: cannot read stylesheet (maximum 1 MiB)";
    return;
  }
  AppSheet() = style::Sheet::Parse(css);
  Diagnostics(AppSheet().diagnostics());
  BuildChromeStyles();
}
base::DictValue ResolveMessageStyle(const style::Hints& hints) {
  std::vector<std::string> diagnostics;
  const auto overrides = style::ParseInline(hints.style, &diagnostics);
  Diagnostics(diagnostics);
  style::Identity identity{"message-box", hints.id, hints.classes};
  base::DictValue result;
  // Both are typed resolved descriptors. Java selects the current Context's
  // system theme at actual presentation time, including a deferred open.
  result.Set("light", Serialize(AppSheet().Resolve(identity, false, overrides)));
  result.Set("dark", Serialize(AppSheet().Resolve(identity, true, overrides)));
  return result;
}
}  // namespace electromux

namespace electromux {
base::DictValue ResolveButtonStyle(const style::Hints& hints, bool is_default, bool is_cancel) {
  style::Identity identity{"button", hints.id, hints.classes};
  if (is_default) identity.classes.push_back("default");
  if (is_cancel) identity.classes.push_back("cancel");
  std::vector<std::string> diagnostics;
  const auto overrides = style::ParseInline(hints.style, &diagnostics);
  Diagnostics(diagnostics);
  base::DictValue result;
  bool state_margin = false;
  for (bool dark : {false, true}) {
    identity.states = 0;
    const auto normal = AppSheet().Resolve(identity, dark, overrides);
    base::ListValue states;
    for (unsigned mask = 0; mask < 8; ++mask) {
      identity.states = mask;
      auto values = AppSheet().Resolve(identity, dark, overrides);
      state_margin |= values.margin != normal.margin;
      values.margin = normal.margin;
      states.Append(Serialize(values));
    }
    result.Set(dark ? "dark" : "light", std::move(states));
  }
  if (state_margin) LOG(WARNING) << "Electromux native CSS: state-dependent button margins ignored";
  return result;
}
}

namespace electromux {
base::DictValue ResolveMessageParts(const std::map<std::string, style::Hints>& parts) {
  base::DictValue result;
  for (const auto* name : {"title", "message", "detail", "checkbox", "content", "actions"}) {
    const auto found = parts.find(name);
    const auto hints = found == parts.end() ? style::Hints{} : found->second;
    std::vector<std::string> diagnostics;
    auto overrides = style::ParseInline(hints.style, &diagnostics);
    Diagnostics(diagnostics);
    style::Identity identity{std::string("message-box-") + name, hints.id, hints.classes};
    for (bool dark : {false, true}) {
      auto values = AppSheet().Resolve(identity, dark, overrides);
      result.Set(std::string(name) + (dark ? "Dark" : "Light"), Serialize(values));
    }
  }
  return result;
}
}

namespace electromux {
base::DictValue ResolveMenuStyle(const std::string& type, const style::Hints& hints,
                                 bool checked, const std::vector<std::string>& classes) {
  if (AppSheet().rules().empty() && hints.style.empty()) return {};
  style::Identity identity{type, hints.id, hints.classes};
  identity.classes.insert(identity.classes.end(), classes.begin(), classes.end());
  std::vector<std::string> diagnostics;
  auto overrides = style::ParseInline(hints.style, &diagnostics);
  Diagnostics(diagnostics);
  bool any = false;
  bool state_layout = false;
  base::DictValue result;
  for (bool dark : {false, true}) {
    identity.states = 0;
    const auto layout = AppSheet().Resolve(identity, dark, overrides);
    base::ListValue states;
    for (unsigned mask = 0; mask < 8; ++mask) {
      identity.states = mask | (checked ? 8 : 0);
      auto values = AppSheet().Resolve(identity, dark, overrides);
      state_layout |= values.font_size != layout.font_size || values.font_weight != layout.font_weight ||
                      values.padding != layout.padding;
      // Interaction styling never changes menu measurement or overflow policy.
      values.font_size = layout.font_size;
      values.font_weight = layout.font_weight;
      values.padding = layout.padding;
      state_layout |= values.margin != layout.margin;
      values.margin = layout.margin;
      auto descriptor = Serialize(values);
      if (type == "menu-panel" && layout.menu_zoom_ms)
        descriptor.Set("entryZoomMs", *layout.menu_zoom_ms);
      if (type == "menu-panel" && layout.backdrop_blur)
        descriptor.Set("blur", *layout.backdrop_blur);
      any |= !descriptor.empty();
      states.Append(std::move(descriptor));
    }
    result.Set(dark ? "dark" : "light", std::move(states));
  }
  if (state_layout) LOG(WARNING) << "Electromux native CSS: state-dependent menu fonts/padding/margins ignored";
  return any ? std::move(result) : base::DictValue();
}
}

namespace electromux {
base::DictValue ResolvePickerStyles(const style::Hints& hints,
    const std::map<std::string, style::Hints>& parts, bool saving,
    bool directories, bool multiple, bool browser) {
  base::DictValue result;
  if (!PickerIcons().empty()) result.Set("icons", PickerIcons().Clone());
  if (AppSheet().rules().empty() && hints.style.empty() && parts.empty()) return result;
  std::vector<std::string> mode{saving ? "save" : "open"};
  if (directories) mode.push_back("directory");
  if (multiple) mode.push_back("multiple");
  if (browser) mode.push_back("browser");
  bool state_layout = false;
  auto resolve = [&](const std::string& type, const style::Hints& item,
                     std::vector<std::string> classes) {
    const bool button = type == "file-picker-home" || type == "file-picker-shared" ||
        type == "file-picker-up" || type == "file-picker-path-toggle" ||
        type == "file-picker-navigate" || type == "file-picker-cancel" || type == "file-picker-accept";
    const bool dynamic_shadow = button || type == "file-picker-row" ||
        type == "file-picker-hidden" || type == "file-picker-filter-row";
    style::Identity identity{type, item.id, item.classes};
    identity.classes.insert(identity.classes.end(), mode.begin(), mode.end());
    identity.classes.insert(identity.classes.end(), classes.begin(), classes.end());
    std::vector<std::string> diagnostics;
    auto overrides = style::ParseInline(item.style, &diagnostics);
    Diagnostics(diagnostics);
    base::DictValue variants;
    for (bool dark : {false, true}) {
      identity.states = 0;
      const auto normal = AppSheet().Resolve(identity, dark, overrides);
      base::ListValue states;
      for (unsigned mask = 0; mask < 16; ++mask) {
        identity.states = mask;
        auto values = AppSheet().Resolve(identity, dark, overrides);
        state_layout |= values.font_size != normal.font_size || values.font_weight != normal.font_weight || values.padding != normal.padding;
        state_layout |= values.margin != normal.margin || (!dynamic_shadow && values.shadow != normal.shadow);
        values.font_size = normal.font_size;
        values.font_weight = normal.font_weight;
        values.padding = normal.padding;
        if (!dynamic_shadow) values.shadow = normal.shadow;
        values.margin = normal.margin;
        states.Append(Serialize(values));
      }
      variants.Set(dark ? "dark" : "light", std::move(states));
    }
    return variants;
  };
  result.Set("root", resolve("file-picker", hints, {}));
  for (const auto* name : {"title", "navigation", "path", "filename", "status", "list", "row", "hidden", "actions", "home", "shared", "up", "path-toggle", "navigate", "cancel", "accept", "filter", "filter-panel", "filter-row"}) {
    const auto found = parts.find(name);
    const auto item = found == parts.end() ? style::Hints{} : found->second;
    result.Set(name, resolve(std::string("file-picker-") + name, item,
        std::string(name) == "accept" ? std::vector<std::string>{"default"} :
        std::string(name) == "cancel" ? std::vector<std::string>{"cancel"} : std::vector<std::string>{}));
    if (std::string(name) == "row") {
      result.Set("fileRow", resolve("file-picker-row", item, {"file"}));
      result.Set("directoryRow", resolve("file-picker-row", item, {"folder"}));
    }
  }
  if (state_layout) LOG(WARNING) << "Electromux native CSS: state-dependent picker fonts/padding/margins and static-surface shadows ignored";
  return result;
}
}

namespace electromux {
base::DictValue ResolveOverwriteStyles() {
  style::Hints hints;
  hints.classes = {"overwrite"};
  std::map<std::string, style::Hints> parts;
  for (const auto* name : {"title", "message", "content", "actions"}) parts.emplace(name, hints);
  base::DictValue result;
  result.Set("nativeStyle", ResolveMessageStyle(hints));
  result.Set("partStyles", ResolveMessageParts(parts));
  base::ListValue buttons;
  buttons.Append(ResolveButtonStyle(hints, true, false));
  buttons.Append(ResolveButtonStyle(hints, false, true));
  result.Set("buttonStyles", std::move(buttons));
  return result;
}
}

namespace electromux {
base::DictValue ResolveSelectStyles(bool multiple) {
  if (AppSheet().rules().empty()) return {};
  base::DictValue result;
  bool any = false;
  bool ignored = false;
  for (const auto* part : {"panel", "row", "group", "accept", "cancel"}) {
    const bool panel = std::string(part) == "panel";
    style::Identity identity{std::string("browser-select-") + part, {},
        {"browser", multiple ? "multiple" : "single"}};
    base::DictValue variants;
    for (bool dark : {false, true}) {
      identity.states = 0;
      const auto normal = AppSheet().Resolve(identity, dark);
      base::ListValue states;
      for (unsigned mask = 0; mask < 16; ++mask) {
        identity.states = mask;
        auto values = AppSheet().Resolve(identity, dark);
        // Interaction must not change popup measurement or scroll policy.
        ignored |= values.font_size != normal.font_size || values.font_weight != normal.font_weight ||
            values.padding != normal.padding ||
            (panel ? values.margin != normal.margin || values.shadow != normal.shadow
                   : values.margin.has_value() || values.shadow.has_value());
        values.font_size = normal.font_size;
        values.font_weight = normal.font_weight;
        values.padding = normal.padding;
        values.margin = panel ? normal.margin : std::nullopt;
        values.shadow = panel ? normal.shadow : std::nullopt;
        auto descriptor = Serialize(values);
        if (panel && normal.backdrop_blur)
          descriptor.Set("blur", *normal.backdrop_blur);
        any |= !descriptor.empty();
        states.Append(std::move(descriptor));
      }
      variants.Set(dark ? "dark" : "light", std::move(states));
    }
    result.Set(part, std::move(variants));
  }
  if (ignored) LOG(WARNING) << "Electromux native CSS: select row/button margins/shadows and state-dependent panel geometry are not supported";
  return any ? std::move(result) : base::DictValue();
}
}
