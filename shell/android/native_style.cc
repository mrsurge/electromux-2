// Copyright (c) 2026 Electromux contributors. MIT license.
#include "shell/android/native_style.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <tuple>
#include <utility>
// Keep upstream pointer-based inline helpers outside Chromium buffer diagnostics.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#pragma clang diagnostic ignored "-Wmacro-redefined"
#endif
#include "lexbor/css/css.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace electromux::style {
namespace {
using Kind = lxb_css_syntax_token_type_t;
constexpr Kind kIdent = LXB_CSS_SYNTAX_TOKEN_IDENT;
constexpr Kind kHash = LXB_CSS_SYNTAX_TOKEN_HASH;
constexpr Kind kDelim = LXB_CSS_SYNTAX_TOKEN_DELIM;
constexpr Kind kSpace = LXB_CSS_SYNTAX_TOKEN_WHITESPACE;
struct Token {
  Kind kind;
  std::string text;
  double number = 0;
  unsigned character = 0;
};
Token CopyToken(const lxb_css_syntax_token_t* token) {
  Token result{token->type, {}};
  if (token->type <= kSpace && token->type != LXB_CSS_SYNTAX_TOKEN_UNDEF) {
    const auto* str = lxb_css_syntax_token_string(token);
    result.text.assign(reinterpret_cast<const char*>(str->data), str->length);
  } else if (token->type == LXB_CSS_SYNTAX_TOKEN_DIMENSION) {
    const auto* dim = lxb_css_syntax_token_dimension(token);
    result.text.assign(reinterpret_cast<const char*>(dim->str.data), dim->str.length);
    result.number = dim->num.num;
  } else if (token->type == LXB_CSS_SYNTAX_TOKEN_NUMBER) {
    result.number = lxb_css_syntax_token_number(token)->num;
  } else if (token->type == kDelim) {
    result.character = lxb_css_syntax_token_delim_char(token);
  }
  return result;
}
std::string Lower(std::string text) {
  for (char& c : text) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  return text;
}
struct Declaration {
  std::string name;
  std::vector<Token> value;
  bool invalid = false;
};
struct Node {
  std::string at;
  std::vector<Token> prelude;
  std::vector<Declaration> declarations;
  std::vector<std::unique_ptr<Node>> children;
  bool invalid = false;
  size_t body_begin = 0;
  size_t body_end = 0;
};
struct ParseBudget {
  size_t tokens = 0;
  size_t nodes = 0;
};
struct ParseState {
  Node root;
  std::vector<Node*> stack{&root};
  std::shared_ptr<ParseBudget> budget;
  size_t depth;
};
const lxb_css_syntax_cb_at_rule_t& AtCallbacks();
const lxb_css_syntax_cb_qualified_rule_t& QualifiedCallbacks();
const lxb_css_syntax_cb_block_t& BlockCallbacks();
const lxb_css_syntax_cb_declarations_t& DeclarationCallbacks();
ParseState& State(void* ctx) { return *static_cast<ParseState*>(ctx); }
bool Consume(lxb_css_parser_t* parser, const lxb_css_syntax_token_t* token,
             ParseState& state, std::vector<Token>& output) {
  while (token && token->type != LXB_CSS_SYNTAX_TOKEN__END) {
    if (++state.budget->tokens > 131072)
      return lxb_css_parser_fail(parser, LXB_STATUS_ERROR);
    if (token->type != LXB_CSS_SYNTAX_TOKEN_COMMENT) output.push_back(CopyToken(token));
    lxb_css_syntax_parser_consume(parser);
    token = lxb_css_syntax_parser_token(parser);
  }
  return lxb_css_parser_success(parser);
}
bool Prelude(lxb_css_parser_t* p, const lxb_css_syntax_token_t* t, void* ctx) {
  auto& s = State(ctx);
  return Consume(p, t, s, s.stack.back()->prelude);
}
bool Value(lxb_css_parser_t* p, const lxb_css_syntax_token_t* t, void* ctx) {
  auto& s = State(ctx);
  return Consume(p, t, s, s.stack.back()->declarations.back().value);
}
bool Next(lxb_css_parser_t* p, const lxb_css_syntax_token_t*, void*) {
  return lxb_css_parser_success(p);
}
bool Failed(lxb_css_parser_t* p, const lxb_css_syntax_token_t*, void* ctx) {
  State(ctx).stack.back()->invalid = true;
  return lxb_css_parser_success(p);
}
lxb_status_t End(lxb_css_parser_t*, const lxb_css_syntax_token_t*, void* ctx, bool failed) {
  State(ctx).stack.back()->invalid |= failed;
  return LXB_STATUS_OK;
}
lxb_status_t RuleEnd(lxb_css_parser_t*, const lxb_css_syntax_token_t*, void* ctx, bool failed) {
  auto& s = State(ctx);
  s.stack.back()->invalid |= failed;
  s.stack.pop_back();
  return LXB_STATUS_OK;
}
bool Begin(lxb_css_parser_t* p, void* ctx, std::string at) {
  auto& s = State(ctx);
  if (++s.budget->nodes > 16384 || s.depth + s.stack.size() > 16) {
    lxb_css_parser_fail(p, LXB_STATUS_ERROR);
    return false;
  }
  auto node = std::make_unique<Node>();
  node->at = std::move(at);
  auto* ptr = node.get();
  s.stack.back()->children.push_back(std::move(node));
  s.stack.push_back(ptr);
  return true;
}
const lxb_css_syntax_cb_at_rule_t* At(lxb_css_parser_t* p,
    const lxb_css_syntax_token_t* t, void* ctx, void** out) {
  *out = ctx;
  return Begin(p, ctx, Lower(CopyToken(t).text)) ? &AtCallbacks() : nullptr;
}
const lxb_css_syntax_cb_qualified_rule_t* Qualified(lxb_css_parser_t* p,
    const lxb_css_syntax_token_t*, void* ctx, void** out) {
  *out = ctx;
  return Begin(p, ctx, {}) ? &QualifiedCallbacks() : nullptr;
}
const lxb_css_syntax_cb_block_t* Block(lxb_css_parser_t*,
    const lxb_css_syntax_token_t* token, void* ctx, void** out) {
  *out = ctx;
  State(ctx).stack.back()->body_begin = token->offset + 1;
  return &BlockCallbacks();
}
lxb_status_t BlockEnd(lxb_css_parser_t* parser,
    const lxb_css_syntax_token_t* token, void* ctx, bool failed) {
  State(ctx).stack.back()->body_end = token->offset;
  return End(parser, token, ctx, failed);
}
const lxb_css_syntax_cb_declarations_t* Declarations(lxb_css_parser_t*,
    const lxb_css_syntax_token_t*, void* ctx, void** out) { *out = ctx; return &DeclarationCallbacks(); }
lxb_css_parser_state_f Name(lxb_css_parser_t*, const lxb_css_syntax_token_t* t,
                            void* ctx, void** out) {
  *out = ctx;
  State(ctx).stack.back()->declarations.push_back({Lower(CopyToken(t).text), {}, false});
  return Value;
}
lxb_status_t DeclarationEnd(lxb_css_parser_t*, void*, void* ctx,
    const lxb_css_syntax_token_t*, lxb_css_syntax_declaration_offset_t*,
    bool important, bool failed) {
  auto& d = State(ctx).stack.back()->declarations;
  if (!d.empty()) d.back().invalid = important || failed;
  return LXB_STATUS_OK;
}
const lxb_css_syntax_cb_at_rule_t& AtCallbacks() {
  static const lxb_css_syntax_cb_at_rule_t cb{{Failed, RuleEnd}, Prelude, End, Block};
  return cb;
}
const lxb_css_syntax_cb_qualified_rule_t& QualifiedCallbacks() {
  static const lxb_css_syntax_cb_qualified_rule_t cb{{Failed, RuleEnd}, Prelude, End, Block};
  return cb;
}
const lxb_css_syntax_cb_block_t& BlockCallbacks() {
  static const lxb_css_syntax_cb_block_t cb{{Failed, BlockEnd}, Next, At, Declarations, Qualified};
  return cb;
}
const lxb_css_syntax_cb_declarations_t& DeclarationCallbacks() {
  static const lxb_css_syntax_cb_declarations_t cb{{Next, End}, Name, DeclarationEnd};
  return cb;
}
// Lexbor's mixed block grammar interprets a type:pseudo selector as a
// declaration. A media body is a list of rules instead. Use Lexbor's recorded
// block boundaries to parse that body with its list-of-rules entry point.
// Both passes share resource limits; no custom CSS tokenization is needed.
bool ParseTree(std::string_view css, Node& root, const std::shared_ptr<ParseBudget>& budget,
               size_t depth = 0) {
  auto* parser = lxb_css_parser_create();
  if (!parser || lxb_css_parser_init(parser, nullptr) != LXB_STATUS_OK) {
    if (parser) lxb_css_parser_destroy(parser, true);
    return false;
  }
  ParseState state{{}, {}, budget, depth};
  state.stack.push_back(&state.root);
  static const lxb_css_syntax_cb_list_rules_t cb{{Failed, End}, Next, At, Qualified};
  lxb_css_parser_buffer_set(parser, reinterpret_cast<const lxb_char_t*>(css.data()), css.size());
  auto* rule = lxb_css_syntax_parser_list_rules_push(parser, &cb, nullptr, &state, LXB_CSS_SYNTAX_TOKEN_UNDEF);
  auto status = rule ? lxb_css_syntax_parser_run(parser) : LXB_STATUS_ERROR;
  lxb_css_parser_destroy(parser, true);
  if (status != LXB_STATUS_OK) return false;
  for (auto& node : state.root.children) {
    if (node->at != "media" || node->body_begin == 0) continue;
    if (node->body_end < node->body_begin || node->body_end > css.size()) return false;
    Node body;
    if (!ParseTree(css.substr(node->body_begin, node->body_end - node->body_begin),
                   body, budget, depth + 1)) return false;
    node->children = std::move(body.children);
    node->declarations.clear();
  }
  root = std::move(state.root);
  return true;
}
std::vector<Token> Compact(const std::vector<Token>& input) {
  std::vector<Token> result;
  for (const auto& token : input) if (token.kind != kSpace) result.push_back(token);
  return result;
}
std::optional<std::vector<Selector>> Selectors(const std::vector<Token>& input) {
  std::vector<Selector> result;
  size_t i = 0;
  auto space = [&] { while (i < input.size() && input[i].kind == kSpace) ++i; };
  while (i < input.size()) {
    space();
    Selector selector;
    bool any = false;
    if (i < input.size() && input[i].kind == kIdent) {
      selector.type = input[i++].text; any = true;
    } else if (i < input.size() && input[i].kind == kDelim && input[i].character == '*') {
      ++i; any = true;
    }
    while (i < input.size()) {
      const auto& t = input[i];
      if (t.kind == kHash && selector.id.empty()) {
        selector.id = t.text; ++i; any = true;
      } else if (t.kind == kDelim && t.character == '.' && i + 1 < input.size()
                 && input[i + 1].kind == kIdent) {
        selector.classes.push_back(input[i + 1].text); i += 2; any = true;
      } else if (t.kind == LXB_CSS_SYNTAX_TOKEN_COLON && i + 1 < input.size()
                 && input[i + 1].kind == kIdent) {
        const auto& name = input[i + 1].text;
        unsigned state = name == "active" ? 1 : name == "focus" ? 2 : name == "disabled" ? 4 : name == "checked" ? 8 : 0;
        if (!state) return std::nullopt;
        selector.states |= state; i += 2; any = true;
      } else break;
    }
    if (!any) return std::nullopt;
    space();
    result.push_back(std::move(selector));
    if (i == input.size()) return result;
    if (input[i++].kind != LXB_CSS_SYNTAX_TOKEN_COMMA) return std::nullopt;
    space();
    if (i == input.size()) return std::nullopt;
  }
  return std::nullopt;
}
std::optional<uint32_t> Color(const Token& token) {
  std::string hex;
  if (token.kind == kHash) hex = Lower(token.text);
  else if (token.kind == kIdent) {
    static constexpr std::pair<std::string_view, std::string_view> names[]{
      {"black", "000000"}, {"silver", "c0c0c0"}, {"gray", "808080"},
      {"white", "ffffff"}, {"maroon", "800000"}, {"red", "ff0000"},
      {"purple", "800080"}, {"fuchsia", "ff00ff"}, {"green", "008000"},
      {"lime", "00ff00"}, {"olive", "808000"}, {"yellow", "ffff00"},
      {"navy", "000080"}, {"blue", "0000ff"}, {"teal", "008080"},
      {"aqua", "00ffff"}, {"transparent", "00000000"}};
    auto name = Lower(token.text);
    for (const auto& entry : names) if (entry.first == name) hex = entry.second;
  }
  if (hex.size() != 3 && hex.size() != 4 && hex.size() != 6 && hex.size() != 8)
    return std::nullopt;
  if (hex.size() <= 4) {
    std::string expanded;
    for (char c : hex) { expanded += c; expanded += c; }
    hex = std::move(expanded);
  }
  if (hex.size() == 6) hex += "ff";
  uint32_t rgba = 0;
  for (char c : hex) {
    int value = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
    if (value < 0) return std::nullopt;
    rgba = (rgba << 4) | value;
  }
  return (rgba >> 8) | (rgba << 24);
}
std::optional<double> Length(const Token& token) {
  if ((token.kind == LXB_CSS_SYNTAX_TOKEN_DIMENSION && Lower(token.text) == "px") ||
      (token.kind == LXB_CSS_SYNTAX_TOKEN_NUMBER && token.number == 0)) {
    if (std::isfinite(token.number) && token.number >= 0 && token.number <= 256)
      return token.number;
  }
  return std::nullopt;
}
std::optional<Shadow> ParseShadow(const std::vector<Token>& tokens) {
  if (tokens.size() == 1 && tokens[0].kind == kIdent && Lower(tokens[0].text) == "none") {
    Shadow shadow; shadow.none = true; return shadow;
  }
  Shadow shadow;
  std::vector<double> lengths;
  bool color_seen = false;
  for (const auto& token : tokens) {
    bool length = token.kind == LXB_CSS_SYNTAX_TOKEN_DIMENSION && Lower(token.text) == "px";
    length |= token.kind == LXB_CSS_SYNTAX_TOKEN_NUMBER && token.number == 0;
    if (length) {
      if (!std::isfinite(token.number) || std::abs(token.number) > 64) return std::nullopt;
      lengths.push_back(token.number);
    } else {
      if (color_seen) return std::nullopt;
      color_seen = true;
      if (token.kind == kIdent && Lower(token.text) == "currentcolor") continue;
      auto color = Color(token);
      if (!color) return std::nullopt;
      shadow.color = color;
    }
  }
  if (lengths.size() < 2 || lengths.size() > 4) return std::nullopt;
  shadow.x = lengths[0]; shadow.y = lengths[1];
  if (lengths.size() > 2) shadow.blur = lengths[2];
  if (lengths.size() > 3) shadow.spread = lengths[3];
  if (shadow.blur < 0) return std::nullopt;
  return shadow;
}
std::optional<std::map<std::string, Transition>> ParseTransitions(const std::vector<Token>& tokens) {
  std::map<std::string, Transition> result;
  if (tokens.size() == 1 && tokens[0].kind == kIdent && Lower(tokens[0].text) == "none") return result;
  size_t begin = 0;
  while (begin < tokens.size()) {
    size_t end = begin;
    while (end < tokens.size() && tokens[end].kind != LXB_CSS_SYNTAX_TOKEN_COMMA) ++end;
    Transition item;
    std::string property = "all";
    bool named = false, eased = false;
    int times = 0;
    for (size_t i = begin; i < end; ++i) {
      const auto& token = tokens[i];
      const auto text = Lower(token.text);
      if (token.kind == LXB_CSS_SYNTAX_TOKEN_DIMENSION && (text == "ms" || text == "s")) {
        double time = token.number * (text == "s" ? 1000 : 1);
        if (!std::isfinite(time) || time < 0 || time > 10000 || times >= 2) return std::nullopt;
        (times++ == 0 ? item.duration : item.delay) = time;
      } else if (token.kind == kIdent && (text == "linear" || text == "ease" || text == "ease-in" || text == "ease-out" || text == "ease-in-out")) {
        if (eased) return std::nullopt;
        eased = true; item.easing = text;
      } else if (token.kind == kIdent && (text == "all" || text == "color" || text == "background-color" || text == "border-color" || text == "border-radius" || text == "box-shadow")) {
        if (named) return std::nullopt;
        named = true; property = text;
      } else return std::nullopt;
    }
    if (begin == end) return std::nullopt;
    if (property == "all") for (const auto* name : {"color", "background-color", "border-color", "border-radius", "box-shadow"}) result[name] = item;
    else result[property] = item;
    if (end == tokens.size()) break;
    begin = end + 1;
    if (begin == tokens.size()) return std::nullopt;
  }
  return result;
}
Values Properties(const Node& node, std::vector<std::string>& diagnostics) {
  Values values;
  for (const auto& d : node.declarations) {
    const auto tokens = Compact(d.value);
    bool valid = !d.invalid && !tokens.empty();
    if (d.name == "transition") {
      auto value = ParseTransitions(tokens);
      valid &= value.has_value();
      if (valid) values.transitions = std::move(value);
    } else if (d.name == "-electromux-menu-zoom") {
      valid &= tokens.size() == 1;
      if (valid) {
        const auto& token = tokens.front();
        if (token.kind == kIdent && Lower(token.text) == "none") values.menu_zoom_ms = 0;
        else {
          const auto unit = Lower(token.text);
          double ms = token.number * (unit == "s" ? 1000 : 1);
          valid = token.kind == LXB_CSS_SYNTAX_TOKEN_DIMENSION && (unit == "ms" || unit == "s") &&
                  std::isfinite(ms) && ms >= 0 && ms <= 10000;
          if (valid) values.menu_zoom_ms = ms;
        }
      }
    } else if (d.name == "-electromux-window-motion-scale") {
      valid &= tokens.size() == 1 && tokens.front().kind == LXB_CSS_SYNTAX_TOKEN_NUMBER &&
               std::isfinite(tokens.front().number) && tokens.front().number >= 0 &&
               tokens.front().number <= 4;
      if (valid) values.window_motion_scale = tokens.front().number;
    } else if (d.name == "backdrop-filter") {
      std::optional<double> blur;
      if (tokens.size() == 1 && tokens[0].kind == kIdent && Lower(tokens[0].text) == "none")
        blur = 0;
      else if (tokens.size() == 3 && tokens[0].kind == LXB_CSS_SYNTAX_TOKEN_FUNCTION &&
               Lower(tokens[0].text) == "blur" && tokens[2].kind == LXB_CSS_SYNTAX_TOKEN_R_PARENTHESIS)
        blur = Length(tokens[1]);
      valid &= blur.has_value();
      if (valid) values.backdrop_blur = blur;
    } else if (d.name == "font-size") {
      auto value = tokens.size() == 1 ? Length(tokens.front()) : std::nullopt;
      valid &= value.has_value() && value.value_or(0) > 0 && value.value_or(0) <= 128;
      if (valid) values.font_size = value;
    } else if (d.name == "font-weight") {
      std::optional<int> weight;
      if (tokens.size() == 1) {
        const auto& token = tokens.front();
        if (token.kind == kIdent && Lower(token.text) == "normal") weight = 400;
        else if (token.kind == kIdent && Lower(token.text) == "bold") weight = 700;
        else if (token.kind == LXB_CSS_SYNTAX_TOKEN_NUMBER && token.number >= 100 &&
                 token.number <= 900 && std::floor(token.number) == token.number) weight = static_cast<int>(token.number);
      }
      valid &= weight.has_value();
      if (valid) values.font_weight = weight;
    } else if (d.name == "box-shadow") {
      auto value = ParseShadow(tokens);
      valid &= value.has_value();
      if (valid) values.shadow = value;
    } else if (d.name == "background-color" || d.name == "color") {
      auto value = tokens.size() == 1 ? Color(tokens.front()) : std::nullopt;
      valid &= value.has_value();
      if (valid) (d.name == "color" ? values.color : values.background) = value;
    } else if (d.name == "border-color" || d.name == "accent-color") {
      auto value = tokens.size() == 1 ? Color(tokens.front()) : std::nullopt;
      valid &= value.has_value();
      if (valid) (d.name == "accent-color" ? values.accent_color : values.border_color) = value;
    } else if (d.name == "border-style") {
      valid &= tokens.size() == 1 && tokens.front().kind == kIdent &&
               (tokens.front().text == "solid" || tokens.front().text == "none");
      if (valid) values.border_solid = tokens.front().text == "solid";
    } else if (d.name == "border-width") {
      auto value = tokens.size() == 1 ? Length(tokens.front()) : std::nullopt;
      valid &= value.has_value();
      if (valid) values.border_width = value;
    } else if (d.name == "border-radius") {
      auto value = tokens.size() == 1 ? Length(tokens.front()) : std::nullopt;
      valid &= value.has_value();
      if (valid) values.radius = value;
    } else if (d.name == "padding" || d.name == "margin") {
      valid &= tokens.size() <= 4;
      std::array<double, 4> lengths{};
      for (size_t i = 0; i < std::min(tokens.size(), lengths.size()); ++i) {
        auto value = Length(tokens[i]); valid &= value.has_value();
        lengths[i] = value.value_or(0);
      }
      if (valid) {
        if (tokens.size() == 1) lengths.fill(lengths[0]);
        else if (tokens.size() == 2) { lengths[2] = lengths[0]; lengths[3] = lengths[1]; }
        else if (tokens.size() == 3) lengths[3] = lengths[1];
        (d.name == "padding" ? values.padding : values.margin) = lengths;
      }
    } else valid = false;
    if (!valid && diagnostics.size() < 64)
      diagnostics.push_back("Ignored unsupported/invalid declaration: " + d.name);
  }
  return values;
}
void Rules(const Node& parent, std::optional<bool> dark, std::vector<Rule>& rules,
           std::vector<std::string>& diagnostics) {
  for (const auto& ptr : parent.children) {
    const auto& node = *ptr;
    if (node.invalid) {
      diagnostics.push_back("Ignored malformed rule"); continue;
    }
    if (!node.at.empty()) {
      auto t = Compact(node.prelude);
      if (node.at == "media" && t.size() == 5 &&
          t[0].kind == LXB_CSS_SYNTAX_TOKEN_L_PARENTHESIS &&
          t[1].kind == kIdent && Lower(t[1].text) == "prefers-color-scheme" &&
          t[2].kind == LXB_CSS_SYNTAX_TOKEN_COLON && t[3].kind == kIdent &&
          (Lower(t[3].text) == "light" || Lower(t[3].text) == "dark") &&
          t[4].kind == LXB_CSS_SYNTAX_TOKEN_R_PARENTHESIS && node.declarations.empty()) {
        bool condition = Lower(t[3].text) == "dark";
        if (!dark || *dark == condition) Rules(node, condition, rules, diagnostics);
      } else diagnostics.push_back("Ignored unsupported at-rule: @" + node.at);
      continue;
    }
    auto selectors = Selectors(node.prelude);
    if (!selectors) { diagnostics.push_back("Ignored unsupported selector"); continue; }
    rules.push_back({std::move(*selectors), dark, Properties(node, diagnostics)});
    if (!node.children.empty()) diagnostics.push_back("Ignored nested style rules or malformed declarations");
  }
}
}  // namespace
void Values::Overlay(const Values& other) {
  if (other.transitions) transitions = other.transitions;
  if (other.font_size) font_size = other.font_size;
  if (other.font_weight) font_weight = other.font_weight;
  if (other.margin) margin = other.margin;
  if (other.shadow) shadow = other.shadow;
  if (other.background) background = other.background;
  if (other.color) color = other.color;
  if (other.accent_color) accent_color = other.accent_color;
  if (other.backdrop_blur) backdrop_blur = other.backdrop_blur;
  if (other.menu_zoom_ms) menu_zoom_ms = other.menu_zoom_ms;
  if (other.window_motion_scale) window_motion_scale = other.window_motion_scale;
  if (other.radius) radius = other.radius;
  if (other.border_width) border_width = other.border_width;
  if (other.border_color) border_color = other.border_color;
  if (other.border_solid) border_solid = other.border_solid;
  if (other.padding) padding = other.padding;
}
bool Selector::Matches(const Identity& identity) const {
  if ((identity.states & states) != states) return false;
  if ((!type.empty() && type != identity.type) || (!id.empty() && id != identity.id)) return false;
  return std::all_of(classes.begin(), classes.end(), [&](const auto& c) {
    return std::find(identity.classes.begin(), identity.classes.end(), c) != identity.classes.end();
  });
}
std::array<int, 3> Selector::Specificity() const {
  return {id.empty() ? 0 : 1, static_cast<int>(classes.size()) + static_cast<int>((states & 1) != 0) +
          static_cast<int>((states & 2) != 0) + static_cast<int>((states & 4) != 0) + static_cast<int>((states & 8) != 0), type.empty() ? 0 : 1};
}
Sheet::Sheet() = default;
Sheet::~Sheet() = default;
Sheet::Sheet(Sheet&&) = default;
Sheet& Sheet::operator=(Sheet&&) = default;
Sheet Sheet::Parse(std::string_view css) {
  Sheet sheet;
  if (css.size() > 1024 * 1024) { sheet.diagnostics_.push_back("Stylesheet exceeds 1 MiB limit"); return sheet; }
  Node root;
  auto budget = std::make_shared<ParseBudget>();
  if (!ParseTree(css, root, budget))
    sheet.diagnostics_.push_back("CSS parsing failed or resource limit exceeded");
  else Rules(root, {}, sheet.rules_, sheet.diagnostics_);
  if (sheet.diagnostics_.size() > 64) sheet.diagnostics_.resize(64);
  return sheet;
}
Values Sheet::Resolve(const Identity& identity, bool dark, const Values& inline_style, bool require_type) const {
  std::vector<std::pair<std::array<int, 3>, const Values*>> matches;
  for (const auto& rule : rules_) {
    if (rule.dark && *rule.dark != dark) continue;
    std::optional<std::array<int, 3>> best;
    for (const auto& selector : rule.selectors) {
      if (require_type && selector.type != identity.type) continue;
      if (selector.Matches(identity) && (!best || selector.Specificity() > *best)) best = selector.Specificity();
    }
    if (best) matches.emplace_back(*best, &rule.values);
  }
  std::stable_sort(matches.begin(), matches.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  Values result;
  for (const auto& match : matches) result.Overlay(*match.second);
  result.Overlay(inline_style);
  return result;
}
Values ParseInline(const std::map<std::string, std::string>& declarations,
                   std::vector<std::string>* diagnostics) {
  Values result;
  for (const auto& [name, value] : declarations) {
    // Parse each property in isolation. Exactly one rule/declaration is required,
    // so a value cannot inject additional stylesheet rules or declarations.
    std::string css = "* { " + name + ": " + value + "; }";
    auto sheet = Sheet::Parse(css);
    // Delimiters are not part of any supported value in this first subset.
    bool injection = name.find_first_of("{}:;\\") != std::string::npos ||
                     value.find_first_of("{};") != std::string::npos;
    if (!injection && sheet.rules().size() == 1 && sheet.diagnostics().empty())
      result.Overlay(sheet.Resolve({}, false));
    else diagnostics->push_back("Ignored invalid in-code style: " + name);
  }
  return result;
}
}  // namespace electromux::style
