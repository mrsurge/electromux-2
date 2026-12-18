// Copyright (c) 2019 GitHub, Inc.
// Use of this source code is governed by the MIT license that can be
// found in the LICENSE file.

#include "shell/common/gin_converters/message_box_converter.h"

#include "shell/common/gin_converters/image_converter.h"
#include "shell/common/gin_converters/native_window_converter.h"
#include "shell/common/gin_helper/dictionary.h"
#if BUILDFLAG(IS_ANDROID)
#include "shell/common/gin_converters/value_converter.h"
#endif

namespace gin {

bool Converter<electron::MessageBoxSettings>::FromV8(
    v8::Isolate* isolate,
    v8::Local<v8::Value> val,
    electron::MessageBoxSettings* out) {
  gin_helper::Dictionary dict;
  int type = 0;
  if (!ConvertFromV8(isolate, val, &dict))
    return false;
  dict.Get("window", &out->parent_window);
  dict.Get("messageBoxType", &type);
  out->type = static_cast<electron::MessageBoxType>(type);
  dict.Get("buttons", &out->buttons);
  dict.GetOptional("id", &out->id);
  dict.Get("defaultId", &out->default_id);
  dict.Get("cancelId", &out->cancel_id);
  dict.Get("title", &out->title);
  dict.Get("message", &out->message);
  dict.Get("detail", &out->detail);
  dict.Get("checkboxLabel", &out->checkbox_label);
  dict.Get("noLink", &out->no_link);
  dict.Get("checkboxChecked", &out->checkbox_checked);
  dict.Get("icon", &out->icon);
  dict.Get("textWidth", &out->text_width);
#if BUILDFLAG(IS_ANDROID)
  base::DictValue hints;
  if (dict.Get("presentationHints", &hints)) {
    if (const auto* id = hints.FindString("id")) out->presentation_hints.id = *id;
    if (const auto* classes = hints.FindList("classes")) {
      for (const auto& value : *classes)
        if (value.is_string()) out->presentation_hints.classes.push_back(value.GetString());
    }
    if (const auto* parts = hints.FindDict("parts")) {
      for (const auto [name, value] : *parts) {
        if (!value.is_dict()) continue;
        electromux::style::Hints part;
        const auto& entry = value.GetDict();
        if (const auto* id = entry.FindString("id")) part.id = *id;
        if (const auto* classes = entry.FindList("classes"))
          for (const auto& item : *classes) if (item.is_string()) part.classes.push_back(item.GetString());
        if (const auto* styles = entry.FindDict("style"))
          for (const auto [key, item] : *styles) if (item.is_string()) part.style.emplace(key, item.GetString());
        out->part_hints.emplace(name, std::move(part));
      }
    }
    if (const auto* buttons = hints.FindList("buttons")) {
      for (const auto& value : *buttons) {
        electromux::style::Hints button;
        if (value.is_dict()) {
          const auto& entry = value.GetDict();
          if (const auto* id = entry.FindString("id")) button.id = *id;
          if (const auto* classes = entry.FindList("classes"))
            for (const auto& item : *classes) if (item.is_string()) button.classes.push_back(item.GetString());
          if (const auto* styles = entry.FindDict("style"))
            for (const auto [key, item] : *styles) if (item.is_string()) button.style.emplace(key, item.GetString());
        }
        out->button_hints.push_back(std::move(button));
      }
    }
    if (const auto* style = hints.FindDict("style")) {
      for (const auto [key, value] : *style)
        if (value.is_string()) out->presentation_hints.style.emplace(key, value.GetString());
    }
  }
#endif
  return true;
}

}  // namespace gin
