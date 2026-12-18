// Copyright (c) 2019 GitHub, Inc.
// Use of this source code is governed by the MIT license that can be
// found in the LICENSE file.

#include "shell/common/gin_converters/file_dialog_converter.h"

#include "gin/dictionary.h"
#if BUILDFLAG(IS_ANDROID)
#include "shell/common/gin_converters/value_converter.h"
#endif
#include "shell/browser/api/electron_api_browser_window.h"
#include "shell/common/gin_converters/file_path_converter.h"
#include "shell/common/gin_converters/native_window_converter.h"

namespace gin {

bool Converter<file_dialog::Filter>::FromV8(v8::Isolate* isolate,
                                            v8::Local<v8::Value> val,
                                            file_dialog::Filter* out) {
  gin::Dictionary dict(nullptr);
  if (!ConvertFromV8(isolate, val, &dict))
    return false;
  if (!dict.Get("name", &(out->first)))
    return false;
  if (!dict.Get("extensions", &(out->second)))
    return false;
  return true;
}

v8::Local<v8::Value> Converter<file_dialog::Filter>::ToV8(
    v8::Isolate* isolate,
    const file_dialog::Filter& in) {
  auto dict = gin::Dictionary::CreateEmpty(isolate);

  dict.Set("name", in.first);
  dict.Set("extensions", in.second);

  return gin::ConvertToV8(isolate, dict);
}

bool Converter<file_dialog::DialogSettings>::FromV8(
    v8::Isolate* isolate,
    v8::Local<v8::Value> val,
    file_dialog::DialogSettings* out) {
  gin::Dictionary dict(nullptr);
  if (!ConvertFromV8(isolate, val, &dict))
    return false;
  dict.Get("window", &(out->parent_window));
  dict.Get("title", &(out->title));
  dict.Get("message", &(out->message));
  dict.Get("buttonLabel", &(out->button_label));
  dict.Get("nameFieldLabel", &(out->name_field_label));
  dict.Get("defaultPath", &(out->default_path));
  dict.Get("filters", &(out->filters));
  dict.Get("properties", &(out->properties));
  dict.Get("showsTagField", &(out->shows_tag_field));
  dict.Get("securityScopedBookmarks", &(out->security_scoped_bookmarks));
#if BUILDFLAG(IS_ANDROID)
  base::DictValue hints;
  if (dict.Get("presentationHints", &hints)) {
    const auto* picker = hints.FindStringByDottedPath("android.picker");
    out->use_document_picker = picker && *picker == "document";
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
    if (const auto* styles = hints.FindDict("style"))
      for (const auto [key, value] : *styles)
        if (value.is_string()) out->presentation_hints.style.emplace(key, value.GetString());
  }
#endif
  return true;
}

v8::Local<v8::Value> Converter<file_dialog::DialogSettings>::ToV8(
    v8::Isolate* isolate,
    const file_dialog::DialogSettings& in) {
  auto dict = gin::Dictionary::CreateEmpty(isolate);

  dict.Set("window",
           electron::api::BrowserWindow::From(isolate, in.parent_window));
  dict.Set("title", in.title);
  dict.Set("message", in.message);
  dict.Set("buttonLabel", in.button_label);
  dict.Set("nameFieldLabel", in.name_field_label);
  dict.Set("defaultPath", in.default_path);
  dict.Set("filters", in.filters);
  dict.Set("showsTagField", in.shows_tag_field);
  dict.Set("securityScopedBookmarks", in.security_scoped_bookmarks);

  return gin::ConvertToV8(isolate, dict);
}

}  // namespace gin
