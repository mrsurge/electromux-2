// Copyright (c) 2026 Electromux contributors. MIT license.
#include "shell/android/native_style.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace electromux::style;
// These are the same generated styles the Android loader reads at startup.
void CheckTheme(const char* filename) {
  std::ifstream input(filename);
  assert(input);
  std::string source{std::istreambuf_iterator<char>(input), {}};
  auto sheet = Sheet::Parse(source);
  for (const auto& diagnostic : sheet.diagnostics()) std::cerr << diagnostic << '\n';
  assert(sheet.diagnostics().empty());
  for (bool dark : {false, true}) {
    auto part = [&](const char* type) { return sheet.Resolve({type, {}, {}}, dark); };
    const auto panel = part("message-box");
    assert(panel.radius.value_or(0) > 0 && panel.background.value() >> 24 == 255);
    for (const char* type : {"menu-panel", "file-picker", "file-picker-filter-panel",
                             "browser-select-panel", "floating-window"}) {
      assert(part(type).radius == panel.radius && !part(type).border_solid.value_or(false));
    }
    for (const char* type : {"message-box-content", "message-box-actions", "file-picker-list",
                             "file-picker-navigation", "file-picker-actions", "file-picker-row"}) {
      assert(part(type).background == 0 && !part(type).border_solid.value_or(false));
    }
    for (const char* type : {"title-bar", "title-bar-control", "taskbar", "taskbar-button",
                             "menu-bar", "menu-item", "message-box-title", "message-box-message",
                             "message-box-detail", "message-box-checkbox", "file-picker-title",
                             "file-picker-path", "file-picker-filename", "file-picker-status",
                             "file-picker-hidden", "file-picker-home", "file-picker-shared",
                             "file-picker-up", "file-picker-path-toggle", "file-picker-navigate",
                             "file-picker-cancel", "file-picker-filter", "file-picker-filter-row",
                             "browser-select-row", "browser-select-group", "browser-select-cancel"}) {
      assert(part(type).color.has_value());
    }
    assert(part("browser-select-panel").backdrop_blur == part("menu-panel").backdrop_blur);
    if (part("menu-panel").backdrop_blur.value_or(0) > 0)
      assert(part("browser-select-panel").background == part("menu-panel").background);
    assert(part("menu-separator").background.has_value());
    assert(part("modal-backdrop").backdrop_blur.has_value());
    assert(part("message-box-checkbox").accent_color.has_value());
    assert(part("file-picker-hidden").accent_color == part("browser-select-row").accent_color);
    assert(part("button").radius == part("file-picker-accept").radius);
    assert(part("button").radius == part("browser-select-accept").radius);
  }
}

int main(int argc, char* argv[]) {
  for (int i = 1; i < argc; ++i) CheckTheme(argv[i]);
  auto sheet = Sheet::Parse(R"CSS(
    * { color: black; padding: 4px; }
    message-box { color: white; border-radius: 12px; }
    .compact { padding: 1px 2px 3px 4px; color: blue; }
    #settings { color: red; }
    .compact { color: green; }
    #dialog\.settings { color: #1234; }
    @media (prefers-color-scheme: dark) { message-box { background-color: #202124; } }
    @media (prefers-color-scheme: light) { message-box { background-color: #ffffff; } }
  )CSS");
  for (const auto& d : sheet.diagnostics()) std::cerr << d << '\n';
  assert(sheet.diagnostics().empty());
  auto values = sheet.Resolve({"message-box", "settings", {"compact"}}, true);
  assert(values.color == 0xffff0000);
  assert(values.radius == 12);
  assert(values.background == 0xff202124);
  assert((values.padding == std::array<double, 4>{1,2,3,4}));
  assert(sheet.Resolve({"message-box", "", {"compact"}}, false).color == 0xff008000);
  assert(sheet.Resolve({"message-box", "dialog.settings", {}}, false).color == 0x44112233);
  assert(sheet.Resolve({"message-box", "dialog", {"settings"}}, false).color == 0xffffffff);
  assert(sheet.Resolve({"message-box", "", {}}, false).background == 0xffffffff);
  Values override; override.radius = 0; override.color = 0;
  values = sheet.Resolve({"message-box", "settings", {}}, true, override);
  assert(values.color == 0 && values.radius == 0);
  auto invalid = Sheet::Parse(R"CSS(
    * { color: red; color: invalid; padding: -1px; }
    message-box { color: white !important; border-radius: calc(1px + 2px); }
    message-box button { color: blue; }
    @supports (color: red) { * { color: yellow; } }
    menu-item { broken; color: green; }
  )CSS");
  assert(!invalid.diagnostics().empty());
  assert(invalid.Resolve({"message-box", {}, {}}, false).color == 0xffff0000);
  assert(invalid.Resolve({"menu-item", {}, {}}, false).color == 0xff008000);
  assert(!invalid.Resolve({}, false).padding);
  auto compound = Sheet::Parse("message-box.compact#settings, menu-item { color: #abcdef; }");
  assert(compound.Resolve({"message-box", "settings", {"compact"}}, false).color == 0xffabcdef);
  assert(!compound.Resolve({"message-box", "settings", {}}, false).color);
  assert(compound.Resolve({"menu-item", {}, {}}, false).color == 0xffabcdef);
  std::vector<std::string> diagnostics;
  auto hints = ParseInline({{"padding", "0"}, {"border-radius", "24px"}, {"color", "#abc"}}, &diagnostics);
  assert(diagnostics.empty() && hints.radius == 24 && hints.color == 0xffaabbcc);
  assert((hints.padding == std::array<double,4>{0,0,0,0}));
  auto injected = ParseInline({{"color", "red; padding: 1px"}}, &diagnostics);
  assert(!injected.color && !diagnostics.empty());
  auto large = Sheet::Parse(std::string(1024*1024+1, ' '));
  assert(!large.diagnostics().empty() && large.rules().empty());
  // Nested incompatible theme branches must never leak declarations.
  auto nested = Sheet::Parse("@media(prefers-color-scheme:dark){@media(prefers-color-scheme:light){*{color:red}}}");
  assert(!nested.Resolve({}, true).color && !nested.Resolve({}, false).color);
  for (auto css : {"", "/* unterminated", "* { color: red", "@unknown { a { x: 1; } }", "#x, { color: red; }"})
    Sheet::Parse(css);
  auto buttons = Sheet::Parse(R"CSS(
    button { color: black; border-width: 2px; border-style: solid; border-color: #abc; }
    button.default { color: blue; }
    button:active { color: red; }
    button:focus { padding: 12px; }
    button:disabled { color: gray; border-style: none; }
    button:active:focus { color: green; }
  )CSS");
  assert(buttons.diagnostics().empty());
  auto normal = buttons.Resolve({"button", {}, {}}, false);
  assert(normal.border_width == 2 && normal.border_color == 0xffaabbcc && normal.border_solid == true);
  assert(buttons.Resolve({"button", {}, {}, 1}, false).color == 0xffff0000);
  assert(buttons.Resolve({"button", {}, {}, 3}, false).color == 0xff008000);
  assert(buttons.Resolve({"button", {}, {}, 4}, false).border_solid == false);
  assert(buttons.Resolve({"button", {}, {"default"}}, false).color == 0xff0000ff);
  assert(!Sheet::Parse("button:hover {color:red}").diagnostics().empty());
  auto shadows = Sheet::Parse("button { box-shadow: 0 4px 12px -2px #0006; } button:active {box-shadow:none}");
  assert(shadows.diagnostics().empty());
  auto sh = shadows.Resolve({"button", {}, {}}, false).shadow;
  assert(sh && sh->x == 0 && sh->y == 4 && sh->blur == 12 && sh->spread == -2 && sh->color == 0x66000000);
  assert(shadows.Resolve({"button", {}, {}, 1}, false).shadow->none);
  for (auto value : {"inset 0 1px black", "0 1px red, 0 2px blue", "0 0 -1px black", "0 0 65px black", "0 0 red blue"}) {
    auto bad = Sheet::Parse(std::string("*{box-shadow:") + value + ";}");
    assert(!bad.diagnostics().empty() && !bad.Resolve({}, false).shadow);
  }
  auto current = Sheet::Parse("*{box-shadow: red 0 0; } #x {box-shadow:0 0 currentColor;}");
  assert(current.Resolve({"", "x", {}}, false).shadow && !current.Resolve({"", "x", {}}, false).shadow->color);
  auto typography = Sheet::Parse(R"CSS(
    message-box-title {font-size:24px;font-weight:bold;margin:4px 8px 12px 16px;}
    .quiet {font-weight:300;}
    #title {font-size:20px;}
  )CSS");
  assert(typography.diagnostics().empty());
  auto title = typography.Resolve({"message-box-title", "title", {"quiet"}}, false);
  assert(title.font_size == 20 && title.font_weight == 300);
  assert((title.margin == std::array<double,4>{4,8,12,16}));
  auto textHints = ParseInline({{"font-size", "18px"}, {"font-weight", "normal"}, {"margin", "0"}}, &diagnostics);
  assert(textHints.font_size == 18 && textHints.font_weight == 400);
  assert((textHints.margin == std::array<double,4>{0,0,0,0}));
  for (auto rule : {"font-size:0", "font-size:129px", "font-weight:bolder", "font-weight:901", "font-weight:500.5", "margin:-1px"}) {
    auto invalidText = Sheet::Parse(std::string("*{") + rule + ";}");
    assert(!invalidText.diagnostics().empty());
  }
  auto menu = Sheet::Parse(R"CSS(
    menu-item {color:black;padding:8px;font-size:14px;}
    menu-item:checked {color:green;}
    menu-item:disabled:checked {color:gray;}
    menu-item.popup.accent {font-weight:bold;}
    #first {color:blue;}
  )CSS");
  assert(menu.diagnostics().empty());
  assert(menu.Resolve({"menu-item", {}, {}, 8}, false).color == 0xff008000);
  assert(menu.Resolve({"menu-item", {}, {}, 12}, false).color == 0xff808080);
  assert(menu.Resolve({"menu-item", "first", {"popup", "accent"}, 8}, false).color == 0xff0000ff);
  assert(menu.Resolve({"menu-item", "first", {"popup", "accent"}, 8}, false).font_weight == 700);
  auto mediaMenu = Sheet::Parse(R"CSS(
    menu-bar {background-color:#e2e8f0;}
    menu-item {color:#202124;}
    @media (prefers-color-scheme:dark) {
      menu-bar {background-color:#20242c;}
      menu-item {color:#e5e7eb;}
      menu-item:focus {color:white;}
      menu-item:checked {color:#6ee7b7;}
    }
  )CSS");
  assert(mediaMenu.diagnostics().empty());
  assert(mediaMenu.Resolve({"menu-bar", {}, {}}, true).background == 0xff20242c);
  assert(mediaMenu.Resolve({"menu-bar", {}, {}}, false).background == 0xffe2e8f0);
  assert(mediaMenu.Resolve({"menu-item", {}, {}}, true).color == 0xffe5e7eb);
  assert(mediaMenu.Resolve({"menu-item", {}, {}, 2}, true).color == 0xffffffff);
  assert(mediaMenu.Resolve({"menu-item", {}, {}, 8}, true).color == 0xff6ee7b7);
  auto nestedStates = Sheet::Parse(R"CSS(
    @media(prefers-color-scheme:dark) {
      @media(prefers-color-scheme:dark) { menu-item:focus {color:red} }
      @media(prefers-color-scheme:light) { menu-item:focus {color:blue} }
    }
    menu-item:checked {color:green}
  )CSS");
  assert(nestedStates.diagnostics().empty());
  assert(nestedStates.Resolve({"menu-item", {}, {}, 2}, true).color == 0xffff0000);
  assert(!nestedStates.Resolve({"menu-item", {}, {}, 2}, false).color);
  assert(nestedStates.Resolve({"menu-item", {}, {}, 8}, false).color == 0xff008000);
  std::string deepMedia;
  for (int i = 0; i < 20; ++i) deepMedia += "@media(prefers-color-scheme:dark){";
  deepMedia += "menu-item:focus{color:red}";
  deepMedia += std::string(20, '}');
  assert(!Sheet::Parse(deepMedia).diagnostics().empty());
  auto picker = Sheet::Parse(R"CSS(
    file-picker {background-color:#f8fafc;}
    file-picker-row {padding:12px 8px;color:#202124;}
    file-picker-row.folder {font-weight:700;}
    file-picker-row:checked {background-color:#dbeafe;}
    file-picker-path:focus {border-color:#2458a6;}
    #save-name {border-radius:6px;}
    @media(prefers-color-scheme:dark) {
      file-picker {background-color:#20242c;}
      file-picker-row:checked {background-color:#1e40af;color:white;}
    }
  )CSS");
  assert(picker.diagnostics().empty());
  assert(picker.Resolve({"file-picker", {}, {"save"}}, true).background == 0xff20242c);
  assert(picker.Resolve({"file-picker-row", {}, {"folder"}, 8}, true).color == 0xffffffff);
  assert(picker.Resolve({"file-picker-row", {}, {"folder"}, 8}, true).font_weight == 700);
  assert(picker.Resolve({"file-picker-row", {}, {"file"}, 8}, false).background == 0xffdbeafe);
  assert(picker.Resolve({"file-picker-path", {}, {}, 2}, true).border_color == 0xff2458a6);
  auto followup = Sheet::Parse(R"CSS(
    file-picker.browser {border-radius:18px;}
    file-picker-filter-row:checked {color:blue;}
    file-picker-filter-panel {padding:4px;border-radius:8px;}
    message-box.overwrite {border-radius:20px;}
    message-box-title.overwrite {font-size:22px;}
    button.overwrite.default {color:white;background-color:#2458a6;}
  )CSS");
  assert(followup.diagnostics().empty());
  assert(followup.Resolve({"file-picker", {}, {"browser", "open"}}, true).radius == 18);
  assert(followup.Resolve({"file-picker-filter-row", {}, {}, 8}, true).color == 0xff0000ff);
  assert(followup.Resolve({"file-picker-filter-panel", {}, {}}, true).radius == 8);
  assert(followup.Resolve({"message-box", {}, {"overwrite"}}, true).radius == 20);
  assert(followup.Resolve({"message-box-title", {}, {"overwrite"}}, false).font_size == 22);
  assert(followup.Resolve({"button", {}, {"overwrite", "default"}}, false).background == 0xff2458a6);
  auto motion = Sheet::Parse(R"CSS(
    button {transition: background-color 180ms ease-out, color .2s linear 20ms;}
    button:active {background-color:blue;}
    #instant {transition:none;}
    .all {transition:150ms ease-in-out;}
    .bad {transition:width 1s;transition:color -1ms;}
    .bad {transition:color 1s,;transition:color 11s;transition:color 1s bogus;}
  )CSS");
  auto panel_motion = Sheet::Parse(
      "menu-panel.context {-electromux-menu-zoom:.145s} "
      "floating-window {-electromux-window-motion-scale:1.15}");
  assert(panel_motion.diagnostics().empty());
  assert(panel_motion.Resolve({"menu-panel", {}, {"context"}}, false).menu_zoom_ms == 145);
  assert(!panel_motion.Resolve({"menu-panel", {}, {}}, false).menu_zoom_ms);
  assert(panel_motion.Resolve({"floating-window", {}, {}}, true).window_motion_scale == 1.15);
  assert(!Sheet::Parse("menu-panel {-electromux-menu-zoom:-1ms}").diagnostics().empty());
  auto moving = motion.Resolve({"button", {}, {}}, false);
  assert(moving.transitions && moving.transitions->size() == 2);
  assert(moving.transitions->at("background-color").duration == 180);
  assert(moving.transitions->at("background-color").easing == "ease-out");
  assert(moving.transitions->at("color").duration == 200);
  assert(moving.transitions->at("color").delay == 20);
  assert(motion.Resolve({"button", {}, {}, 1}, false).transitions == moving.transitions);
  assert(motion.Resolve({"button", "instant", {}}, false).transitions->empty());
  assert(motion.Resolve({"button", {}, {"all"}}, true).transitions->contains("border-radius"));
  assert(motion.diagnostics().size() == 5);
  std::vector<std::string> motionDiagnostics;
  auto backdrop = Sheet::Parse("* { background-color: white } modal-backdrop { backdrop-filter: blur(8px); }");
  auto effect = backdrop.Resolve({"modal-backdrop", {}, {}}, false, {}, true);
  assert(effect.backdrop_blur == 8 && !effect.background);
  assert(!Sheet::Parse("modal-backdrop { backdrop-filter: blur(-1px); }").diagnostics().empty());
  auto noMotion = ParseInline({{"transition", "none"}}, &motionDiagnostics);
  assert(motion.Resolve({"button", {}, {}}, false, noMotion).transitions->empty());
  std::cout << "native style parser/resolver: PASS\n";
}
