// Copyright (c) 2026 Electromux contributors. MIT license.
#ifndef ELECTRON_SHELL_ANDROID_NATIVE_STYLE_H_
#define ELECTRON_SHELL_ANDROID_NATIVE_STYLE_H_

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace electromux::style {
struct Identity {
  std::string type;
  std::string id;
  std::vector<std::string> classes;
  unsigned states = 0;
};
struct Hints {
  std::string id;
  std::vector<std::string> classes;
  std::map<std::string, std::string> style;
};
struct Shadow {
  double x = 0;
  double y = 0;
  double blur = 0;
  double spread = 0;
  std::optional<uint32_t> color;  // Missing means currentColor.
  bool none = false;
  bool operator==(const Shadow&) const = default;
};
struct Transition {
  double duration = 0;  // milliseconds
  double delay = 0;
  std::string easing = "ease";
  bool operator==(const Transition&) const = default;
};
struct Values {
  // Android ARGB; dimensions are logical CSS px (Android dp).
  std::optional<std::map<std::string, Transition>> transitions;
  std::optional<double> font_size;
  std::optional<int> font_weight;
  std::optional<std::array<double, 4>> margin;
  std::optional<Shadow> shadow;
  std::optional<uint32_t> accent_color;
  std::optional<uint32_t> background;
  std::optional<uint32_t> color;
  std::optional<double> radius;
  std::optional<double> backdrop_blur;
  std::optional<double> menu_zoom_ms;
  std::optional<double> window_motion_scale;
  std::optional<double> border_width;
  std::optional<uint32_t> border_color;
  std::optional<bool> border_solid;
  std::optional<std::array<double, 4>> padding;  // top/right/bottom/left
  void Overlay(const Values& other);
  bool operator==(const Values&) const = default;
};
struct Selector {
  std::string type;
  std::string id;
  std::vector<std::string> classes;
  unsigned states = 0;
  bool Matches(const Identity& identity) const;
  std::array<int, 3> Specificity() const;
};
struct Rule {
  std::vector<Selector> selectors;
  std::optional<bool> dark;
  Values values;
};
class Sheet {
 public:
  Sheet();
  ~Sheet();
  Sheet(Sheet&&);
  Sheet& operator=(Sheet&&);
  Sheet(const Sheet&) = delete;
  Sheet& operator=(const Sheet&) = delete;
  static Sheet Parse(std::string_view css);
  Values Resolve(const Identity& identity, bool dark,
                 const Values& inline_style = {}, bool require_type = false) const;
  const std::vector<std::string>& diagnostics() const { return diagnostics_; }
  const std::vector<Rule>& rules() const { return rules_; }

 private:
  std::vector<Rule> rules_;
  std::vector<std::string> diagnostics_;
};
// The same declaration validator serves CSS rules and in-code style hints.
Values ParseInline(const std::map<std::string, std::string>& declarations,
                   std::vector<std::string>* diagnostics);
}  // namespace electromux::style
#endif
