// Copyright (c) 2015 GitHub, Inc.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/common/gin_converters/content_converter.h"
#include "shell/common/gin_converters/blink_converter.h"
#include "base/containers/fixed_flat_map.h"
#include "content/public/browser/context_menu_params.h"
#include "electron/buildflags/buildflags.h"
#include "shell/common/gin_converters/frame_converter.h"
#include "shell/common/gin_converters/gfx_converter.h"
#include "shell/common/gin_converters/gurl_converter.h"
#include "shell/common/gin_converters/std_converter.h"
#include "shell/common/gin_helper/dictionary.h"
#include "third_party/blink/public/common/context_menu_data/edit_flags.h"
#include "third_party/blink/public/common/context_menu_data/untrustworthy_context_menu_params.h"
#include "third_party/blink/public/mojom/loader/referrer.mojom.h"
namespace gin {
static constexpr auto ReferrerPolicies =
    base::MakeFixedFlatMap<std::string_view, network::mojom::ReferrerPolicy>({
        {"default", network::mojom::ReferrerPolicy::kDefault},
        {"no-referrer", network::mojom::ReferrerPolicy::kNever},
        {"no-referrer-when-downgrade", network::mojom::ReferrerPolicy::kNoReferrerWhenDowngrade},
        {"origin", network::mojom::ReferrerPolicy::kOrigin},
        {"same-origin", network::mojom::ReferrerPolicy::kSameOrigin},
        {"strict-origin", network::mojom::ReferrerPolicy::kStrictOrigin},
        {"strict-origin-when-cross-origin", network::mojom::ReferrerPolicy::kStrictOriginWhenCrossOrigin},
        {"unsafe-url", network::mojom::ReferrerPolicy::kAlways},
    });

v8::Local<v8::Value> Converter<blink::mojom::ContextMenuDataMediaType>::ToV8(
    v8::Isolate* isolate,
    const blink::mojom::ContextMenuDataMediaType& in) {
  switch (in) {
    case blink::mojom::ContextMenuDataMediaType::kImage:
      return StringToV8(isolate, "image");
    case blink::mojom::ContextMenuDataMediaType::kVideo:
      return StringToV8(isolate, "video");
    case blink::mojom::ContextMenuDataMediaType::kAudio:
      return StringToV8(isolate, "audio");
    case blink::mojom::ContextMenuDataMediaType::kCanvas:
      return StringToV8(isolate, "canvas");
    case blink::mojom::ContextMenuDataMediaType::kFile:
      return StringToV8(isolate, "file");
    case blink::mojom::ContextMenuDataMediaType::kPlugin:
      return StringToV8(isolate, "plugin");
    default:
      return StringToV8(isolate, "none");
  }
}

// static
v8::Local<v8::Value>
Converter<std::optional<blink::mojom::FormControlType>>::ToV8(
    v8::Isolate* isolate,
    const std::optional<blink::mojom::FormControlType>& in) {
  std::string_view str{"none"};
  if (in.has_value()) {
    switch (*in) {
      case blink::mojom::FormControlType::kButtonButton:
        str = "button-button";
        break;
      case blink::mojom::FormControlType::kButtonPopover:
        str = "popover-button";
        break;
      case blink::mojom::FormControlType::kButtonReset:
        str = "reset-button";
        break;
      case blink::mojom::FormControlType::kButtonSubmit:
        str = "submit-button";
        break;
      case blink::mojom::FormControlType::kFieldset:
        str = "field-set";
        break;
      case blink::mojom::FormControlType::kInputButton:
        str = "input-button";
        break;
      case blink::mojom::FormControlType::kInputCheckbox:
        str = "input-checkbox";
        break;
      case blink::mojom::FormControlType::kInputColor:
        str = "input-color";
        break;
      case blink::mojom::FormControlType::kInputDate:
        str = "input-date";
        break;
      case blink::mojom::FormControlType::kInputDatetimeLocal:
        str = "input-datetime-local";
        break;
      case blink::mojom::FormControlType::kInputEmail:
        str = "input-email";
        break;
      case blink::mojom::FormControlType::kInputFile:
        str = "input-file";
        break;
      case blink::mojom::FormControlType::kInputHidden:
        str = "input-hidden";
        break;
      case blink::mojom::FormControlType::kInputImage:
        str = "input-image";
        break;
      case blink::mojom::FormControlType::kInputMonth:
        str = "input-month";
        break;
      case blink::mojom::FormControlType::kInputNumber:
        str = "input-number";
        break;
      case blink::mojom::FormControlType::kInputPassword:
        str = "input-password";
        break;
      case blink::mojom::FormControlType::kInputRadio:
        str = "input-radio";
        break;
      case blink::mojom::FormControlType::kInputRange:
        str = "input-range";
        break;
      case blink::mojom::FormControlType::kInputReset:
        str = "input-reset";
        break;
      case blink::mojom::FormControlType::kInputSearch:
        str = "input-search";
        break;
      case blink::mojom::FormControlType::kInputSubmit:
        str = "input-submit";
        break;
      case blink::mojom::FormControlType::kInputTelephone:
        str = "input-telephone";
        break;
      case blink::mojom::FormControlType::kInputText:
        str = "input-text";
        break;
      case blink::mojom::FormControlType::kInputTime:
        str = "input-time";
        break;
      case blink::mojom::FormControlType::kInputUrl:
        str = "input-url";
        break;
      case blink::mojom::FormControlType::kInputWeek:
        str = "input-week";
        break;
      case blink::mojom::FormControlType::kOutput:
        str = "output";
        break;
      case blink::mojom::FormControlType::kSelectMultiple:
        str = "select-multiple";
        break;
      case blink::mojom::FormControlType::kSelectOne:
        str = "select-one";
        break;
      case blink::mojom::FormControlType::kTextArea:
        str = "text-area";
        break;
    }
  }
  return StringToV8(isolate, str);
}

v8::Local<v8::Value> EditFlagsToV8(v8::Isolate* isolate,
                                   int editFlags,
                                   bool is_paste_enabled) {
  auto dict = gin_helper::Dictionary::CreateEmpty(isolate);
  dict.Set("canUndo",
           !!(editFlags & blink::ContextMenuDataEditFlags::kCanUndo));
  dict.Set("canRedo",
           !!(editFlags & blink::ContextMenuDataEditFlags::kCanRedo));
  dict.Set("canCut", !!(editFlags & blink::ContextMenuDataEditFlags::kCanCut));
  dict.Set("canCopy",
           !!(editFlags & blink::ContextMenuDataEditFlags::kCanCopy));
  bool pasteFlag = false;
  if (editFlags & blink::ContextMenuDataEditFlags::kCanPaste) {
    pasteFlag = is_paste_enabled;
  }
  dict.Set("canPaste", pasteFlag);
  dict.Set("canDelete",
           !!(editFlags & blink::ContextMenuDataEditFlags::kCanDelete));
  dict.Set("canSelectAll",
           !!(editFlags & blink::ContextMenuDataEditFlags::kCanSelectAll));
  dict.Set("canEditRichly",
           !!(editFlags & blink::ContextMenuDataEditFlags::kCanEditRichly));

  return ConvertToV8(isolate, dict);
}

v8::Local<v8::Value> MediaFlagsToV8(v8::Isolate* isolate, int mediaFlags) {
  auto dict = gin_helper::Dictionary::CreateEmpty(isolate);
  dict.Set("inError", !!(mediaFlags & blink::ContextMenuData::kMediaInError));
  dict.Set("isPaused", !!(mediaFlags & blink::ContextMenuData::kMediaPaused));
  dict.Set("isMuted", !!(mediaFlags & blink::ContextMenuData::kMediaMuted));
  dict.Set("canSave", !!(mediaFlags & blink::ContextMenuData::kMediaCanSave));
  dict.Set("hasAudio", !!(mediaFlags & blink::ContextMenuData::kMediaHasAudio));
  dict.Set("isLooping", !!(mediaFlags & blink::ContextMenuData::kMediaLoop));
  dict.Set("isControlsVisible",
           !!(mediaFlags & blink::ContextMenuData::kMediaControls));
  dict.Set("canToggleControls",
           !!(mediaFlags & blink::ContextMenuData::kMediaCanToggleControls));
  dict.Set("canPrint", !!(mediaFlags & blink::ContextMenuData::kMediaCanPrint));
  dict.Set("canRotate",
           !!(mediaFlags & blink::ContextMenuData::kMediaCanRotate));
  dict.Set("canShowPictureInPicture",
           !!(mediaFlags & blink::ContextMenuData::kMediaCanPictureInPicture));
  dict.Set("isShowingPictureInPicture",
           !!(mediaFlags & blink::ContextMenuData::kMediaPictureInPicture));
  dict.Set("canLoop", !!(mediaFlags & blink::ContextMenuData::kMediaCanLoop));
  return ConvertToV8(isolate, dict);
}

v8::Local<v8::Value> Converter<network::mojom::ReferrerPolicy>::ToV8(
    v8::Isolate* isolate,
    const network::mojom::ReferrerPolicy& in) {
  for (const auto& [name, val] : ReferrerPolicies)
    if (val == in)
      return StringToV8(isolate, name);

  return StringToV8(isolate, "no-referrer");
}

// static
bool Converter<network::mojom::ReferrerPolicy>::FromV8(
    v8::Isolate* isolate,
    v8::Local<v8::Value> val,
    network::mojom::ReferrerPolicy* out) {
  return FromV8WithLowerLookup(isolate, val, ReferrerPolicies, out);
}

// static
v8::Local<v8::Value> Converter<ContextMenuParamsWithRenderFrameHost>::ToV8(
    v8::Isolate* isolate,
    const ContextMenuParamsWithRenderFrameHost& val) {
  const auto& params = val.params;
  content::RenderFrameHost* render_frame_host = val.render_frame_host;
  auto dict = gin_helper::Dictionary::CreateEmpty(isolate);
  dict.SetGetter("frame", render_frame_host, v8::DontEnum);
  dict.Set("x", params.x);
  dict.Set("y", params.y);
  dict.Set("linkURL", params.link_url);
  dict.Set("linkText", params.link_text);
  dict.Set("pageURL", params.page_url);
  dict.Set("frameURL", params.frame_url);
  dict.Set("srcURL", params.src_url);
  dict.Set("mediaType", params.media_type);
  dict.Set("mediaFlags", MediaFlagsToV8(isolate, params.media_flags));
  bool has_image_contents =
      (params.media_type == blink::mojom::ContextMenuDataMediaType::kImage) &&
      params.has_image_contents;
  dict.Set("hasImageContents", has_image_contents);
  dict.Set("isEditable", params.is_editable);
  dict.Set("editFlags",
           EditFlagsToV8(isolate, params.edit_flags, val.is_paste_enabled));
  dict.Set("selectionText", params.selection_text);
  dict.Set("titleText", params.title_text);
  dict.Set("altText", params.alt_text);
  dict.Set("suggestedFilename", params.suggested_filename);
  dict.Set("misspelledWord", params.misspelled_word);
  dict.Set("selectionRect", params.selection_rect);
#if BUILDFLAG(ENABLE_BUILTIN_SPELLCHECKER)
  dict.Set("dictionarySuggestions", params.dictionary_suggestions);
  dict.Set("spellcheckEnabled", params.spellcheck_enabled);
#else
  dict.Set("spellcheckEnabled", false);
#endif
  dict.Set("frameCharset", params.frame_charset);
  dict.Set("referrerPolicy", params.referrer_policy);
  dict.Set("formControlType", params.form_control_type);
  dict.Set("menuSourceType", params.source_type);

  return gin::ConvertToV8(isolate, dict);
}

// static

}  // namespace gin
