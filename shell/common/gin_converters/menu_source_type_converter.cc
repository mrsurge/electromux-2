// Copyright (c) 2015 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/common/gin_converters/content_converter.h"
#include "base/containers/fixed_flat_map.h"
#include "shell/common/gin_converters/std_converter.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
namespace gin {


static constexpr auto MenuSourceTypes =
    base::MakeFixedFlatMap<std::string_view, ui::mojom::MenuSourceType>({
        {"adjustSelection", ui::mojom::MenuSourceType::kAdjustSelection},
        {"adjustSelectionReset",
         ui::mojom::MenuSourceType::kAdjustSelectionReset},
        {"keyboard", ui::mojom::MenuSourceType::kKeyboard},
        {"longPress", ui::mojom::MenuSourceType::kLongPress},
        {"longTap", ui::mojom::MenuSourceType::kLongTap},
        {"mouse", ui::mojom::MenuSourceType::kMouse},
        {"none", ui::mojom::MenuSourceType::kNone},
        {"stylus", ui::mojom::MenuSourceType::kStylus},
        {"touch", ui::mojom::MenuSourceType::kTouch},
        {"touchHandle", ui::mojom::MenuSourceType::kTouchHandle},
        {"touchMenu", ui::mojom::MenuSourceType::kTouchEditMenu},
    });

// let us know when upstream changes & we need to update MenuSourceTypes
static_assert(std::size(MenuSourceTypes) ==
              static_cast<int32_t>(ui::mojom::MenuSourceType::kMaxValue) + 1);

// static
v8::Local<v8::Value> Converter<ui::mojom::MenuSourceType>::ToV8(
    v8::Isolate* isolate,
    const ui::mojom::MenuSourceType& in) {
  for (auto const& [key, val] : MenuSourceTypes)
    if (in == val)
      return StringToV8(isolate, key);
  return {};
}

// static
bool Converter<ui::mojom::MenuSourceType>::FromV8(
    v8::Isolate* isolate,
    v8::Local<v8::Value> val,
    ui::mojom::MenuSourceType* out) {
  return FromV8WithLookup(isolate, val, MenuSourceTypes, out);
}

}  // namespace gin
