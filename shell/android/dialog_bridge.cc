// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/dialog_bridge.h"
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/logging.h"
#include "base/no_destructor.h"
#include "base/run_loop.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/single_thread_task_runner.h"
#include "base/time/time.h"
#include "shell/android/window_surface_jni.h"
#include "shell/android/nested_message_pump.h"
#include "shell/android/node_ui_runtime.h"
#include "shell/android/native_style_runtime.h"
#include "shell/browser/javascript_environment.h"
#include "shell/browser/browser.h"
#include "shell/browser/native_window.h"
#include "shell/browser/ui/file_dialog.h"
#include "shell/browser/ui/message_box.h"
#include "shell/common/gin_converters/file_path_converter.h"
#include "shell/common/gin_helper/dictionary.h"
#include "shell/common/gin_helper/node_entry_scope.h"
#include "shell/common/gin_helper/promise.h"

namespace {
using Result = base::OnceCallback<void(base::DictValue)>;
struct Pending {
  Result callback;
  v8::Global<v8::Context> context;
  base::WeakPtr<electron::NativeWindow> owner;
  bool owned = false;
  bool completion_pending = false;
  bool presented = false;
  bool synchronous = false;
  std::string settings;
  std::optional<int> message_id;
};
auto& Requests() {
  static base::NoDestructor<std::map<int, std::unique_ptr<Pending>>> requests;
  return *requests;
}
int next_token = 0;
void Unsupported(const char* message) {
  auto* isolate = electron::JavascriptEnvironment::GetIsolate();
  isolate->ThrowException(v8::Exception::Error(gin::StringToV8(isolate, message)));
}
void TryOpen(int token, int attempt) {
  auto it = Requests().find(token);
  if (it == Requests().end() || it->second->completion_pending) return;
  auto& request = *it->second;
  if (request.owned && (!request.owner || request.owner->IsClosed())) {
    electromux::CompleteAndroidDialog(token, R"({"canceled":true})");
    return;
  }
  const int surface = request.owned ? request.owner->surface_id() : 0;
  if (!electromux::WindowActivityReady() ||
      (request.owned && !electromux::IsWindowSurfacePresented(surface))) {
    if (attempt < 100) {
      base::SingleThreadTaskRunner::GetCurrentDefault()->PostDelayedTask(FROM_HERE,
          base::BindOnce(&TryOpen, token, attempt + 1), base::Milliseconds(50));
      return;
    }
    electromux::CompleteAndroidDialog(token, R"({"error":"Android dialog owner is not presented"})");
    return;
  }
  request.presented = electromux::OpenStandardDialog(surface, token, request.settings);
  if (!request.presented)
    electromux::CompleteAndroidDialog(token, R"({"error":"Android dialog unavailable or busy"})");
}
void Start(electron::NativeWindow* owner, base::DictValue settings,
           Result result, std::optional<int> message_id = {},
           bool synchronous = false) {
  auto* isolate = electron::JavascriptEnvironment::GetIsolate();
  auto pending = std::make_unique<Pending>();
  pending->callback = std::move(result);
  pending->context.Reset(isolate, isolate->GetCurrentContext());
  pending->owned = owner != nullptr;
  if (owner) pending->owner = owner->GetWeakPtr();
  pending->message_id = message_id;
  pending->synchronous = synchronous;
  if (next_token == std::numeric_limits<int>::max()) {
    base::DictValue error;
    error.Set("error", "Android dialog token space exhausted");
    std::move(pending->callback).Run(std::move(error));
    return;
  }
  const int token = ++next_token;
  std::string json;
  base::JSONWriter::Write(settings, &json);
  pending->settings = std::move(json);
  Requests().emplace(token, std::move(pending));
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(FROM_HERE,
      base::BindOnce(&TryOpen, token, 0));
}
// All synchronous presenters share the same native result transport and modal
// scope. The callback completes before this stack-owned result leaves scope.
std::optional<base::DictValue> RunSync(electron::NativeWindow* owner,
                                     base::DictValue settings,
                                     std::optional<int> message_id = {},
                                     bool throw_on_error = true) {
  if (!electromux::CanRunNestedUiLoop()) {
    if (throw_on_error) Unsupported("Synchronous Android UI dispatch is unavailable on this device");
    return std::nullopt;
  }
  electromux::ScopedPauseUiNode pause;
  base::RunLoop loop(base::RunLoop::Type::kNestableTasksAllowed);
  base::DictValue result;
  Start(owner, std::move(settings), base::BindOnce(
      [](base::DictValue* output, base::RepeatingClosure quit,
         base::DictValue result) {
        *output = std::move(result);
        quit.Run();
      }, &result, loop.QuitClosure()), message_id, true);
  loop.Run();
  if (const auto* error = result.FindString("error")) {
    if (throw_on_error) Unsupported(error->c_str());
    return std::nullopt;
  }
  return result;
}
}  // namespace
namespace electromux {
void CompleteAndroidDialog(int token, const std::string& json) {
  auto found = Requests().find(token);
  if (found == Requests().end() || found->second->completion_pending) return;
  found->second->completion_pending = true;
  // Java may complete synchronously on dismissal. Never enter app JS on that stack.
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(FROM_HERE,
      base::BindOnce([](int token, std::string json) {
        auto it = Requests().find(token);
        if (it == Requests().end()) return;
        auto pending = std::move(it->second);
        Requests().erase(it);
        auto* isolate = electron::JavascriptEnvironment::GetIsolate();
        v8::HandleScope handles(isolate);
        auto context = pending->context.Get(isolate);
        v8::Context::Scope scope(context);
        auto data = base::JSONReader::ReadDict(json, base::JSON_PARSE_RFC);
        base::DictValue result = data ? std::move(*data) : base::DictValue();
        if (pending->owned && (!pending->owner || pending->owner->IsClosed())) {
          result.clear();
          result.Set("canceled", true);
        }
        if (pending->synchronous) {
          // Only write the native result and quit this run loop. The suspended
          // JS call owns its callback scope/microtasks and resumes normally.
          std::move(pending->callback).Run(std::move(result));
        } else {
          gin_helper::NodeEntryScope callbacks(context, context->Global());
          std::move(pending->callback).Run(std::move(result));
        }
      }, token, json));
}
}  // namespace electromux
namespace electron {
MessageBoxSettings::MessageBoxSettings() = default;
MessageBoxSettings::MessageBoxSettings(const MessageBoxSettings&) = default;
MessageBoxSettings::~MessageBoxSettings() = default;
namespace {
base::DictValue MessageSettings(const MessageBoxSettings& settings) {
  base::DictValue json;
  json.Set("kind", "message");
  json.Set("nativeStyle", electromux::ResolveMessageStyle(settings.presentation_hints));
  json.Set("partStyles", electromux::ResolveMessageParts(settings.part_hints));
  json.Set("type", static_cast<int>(settings.type));
  json.Set("title", settings.title);
  json.Set("message", settings.message);
  json.Set("detail", settings.detail);
  json.Set("cancelId", settings.cancel_id);
  json.Set("defaultId", settings.default_id);
  json.Set("checkboxLabel", settings.checkbox_label);
  json.Set("checkboxChecked", settings.checkbox_checked);
  base::ListValue buttons;
  for (const auto& button : settings.buttons) buttons.Append(button);
  json.Set("buttons", std::move(buttons));
  base::ListValue styles;
  for (size_t i = 0; i < std::max(size_t{1}, settings.buttons.size()); ++i) {
    const auto hints = i < settings.button_hints.size() ? settings.button_hints[i] : electromux::style::Hints{};
    styles.Append(electromux::ResolveButtonStyle(hints, static_cast<int>(i) == settings.default_id,
                                               static_cast<int>(i) == settings.cancel_id));
  }
  json.Set("buttonStyles", std::move(styles));
  return json;
}
}  // namespace
int ShowMessageBoxSync(const MessageBoxSettings& settings) {
  if (!settings.icon.isNull()) {
    Unsupported("Custom message-box icons are not implemented on Android");
    return settings.cancel_id;
  }
  auto result = RunSync(settings.parent_window, MessageSettings(settings), settings.id);
  return result ? result->FindInt("response").value_or(settings.cancel_id)
                : settings.cancel_id;
}
void ShowMessageBox(const MessageBoxSettings& settings, MessageBoxCallback callback) {
  if (!settings.icon.isNull()) {
    Unsupported("Custom message-box icons are not implemented on Android");
    return;
  }
  Start(settings.parent_window, MessageSettings(settings), base::BindOnce(
      [](int cancel, bool checked, MessageBoxCallback callback, base::DictValue result) {
        std::move(callback).Run(result.FindInt("response").value_or(cancel),
                              result.FindBool("checkboxChecked").value_or(checked));
      }, settings.cancel_id, settings.checkbox_checked, std::move(callback)), settings.id);
}
void CloseMessageBox(int id) {
  for (const auto& [token, request] : Requests())
    if (request->message_id == id) {
      if (!request->presented) electromux::CompleteAndroidDialog(token, R"({"canceled":true})");
      else electromux::CloseStandardDialog(token);
    }
}
void ShowErrorBox(const std::u16string& title, const std::u16string& content) {
  const auto title_utf8 = base::UTF16ToUTF8(title);
  const auto content_utf8 = base::UTF16ToUTF8(content);
  // Startup may still be inside Activity creation. Do not wait for that same
  // Activity to resume, or lose an error in an ignored asynchronous callback.
  if (Browser::Get()->is_ready() && electromux::WindowActivityReady()) {
    MessageBoxSettings settings;
    settings.type = MessageBoxType::kError;
    settings.title = title_utf8;
    settings.message = content_utf8;
    settings.cancel_id = 0;
    settings.default_id = 0;
    if (RunSync(nullptr, MessageSettings(settings), {}, false)) return;
  }
  // Like Linux's early-startup path, reporting an error must remain possible
  // without native UI. Also use Android logging where stderr may be unobserved.
  std::cerr << title_utf8 << '\n' << content_utf8 << std::endl;
  LOG(ERROR) << "showErrorBox: " << title_utf8 << "\n" << content_utf8;
}
}  // namespace electron
namespace file_dialog {
DialogSettings::DialogSettings() = default;
DialogSettings::DialogSettings(const DialogSettings&) = default;
DialogSettings::~DialogSettings() = default;
namespace {
constexpr char kOpenPropertiesError[] =
    "Android showOpenDialog currently supports file/directory selection, multiSelections and showHiddenFiles only";
constexpr char kSavePropertiesError[] =
    "Android save dialog supports showHiddenFiles and showOverwriteConfirmation only";
bool OpenPropertiesSupported(const DialogSettings& settings) {
  return !(settings.properties & ~(OPEN_DIALOG_OPEN_FILE | OPEN_DIALOG_OPEN_DIRECTORY |
      OPEN_DIALOG_MULTI_SELECTIONS | OPEN_DIALOG_SHOW_HIDDEN_FILES));
}
bool SavePropertiesSupported(const DialogSettings& settings) {
  if (settings.use_document_picker) return settings.properties == 0 && settings.filters.empty();
  return !(settings.properties & ~(SAVE_DIALOG_SHOW_HIDDEN_FILES |
      SAVE_DIALOG_SHOW_OVERWRITE_CONFIRMATION));
}
base::DictValue FileSettings(const DialogSettings& settings, bool save) {
  base::DictValue json;
  if (settings.use_document_picker) {
    json.Set("kind", "document");
    json.Set("save", save);
    if (save) json.Set("name", settings.default_path.BaseName().value());
    json.Set("multiple", !save && !!(settings.properties & OPEN_DIALOG_MULTI_SELECTIONS));
    return json;
  }
  json.Set("kind", save ? "save" : "open");
  json.Set("pickerStyles", electromux::ResolvePickerStyles(settings.presentation_hints,
      settings.part_hints, save, !save && (settings.properties & OPEN_DIALOG_OPEN_DIRECTORY),
      !save && (settings.properties & OPEN_DIALOG_MULTI_SELECTIONS)));
  json.Set("title", settings.title);
  json.Set("message", settings.message);
  json.Set("buttonLabel", settings.button_label);
  json.Set("defaultPath", settings.default_path.value());
  if (save) {
    json.Set("overwriteStyles", electromux::ResolveOverwriteStyles());
    json.Set("hidden", !!(settings.properties & SAVE_DIALOG_SHOW_HIDDEN_FILES));
    json.Set("confirmOverwrite", !!(settings.properties & SAVE_DIALOG_SHOW_OVERWRITE_CONFIRMATION));
  } else {
    json.Set("directories", !!(settings.properties & OPEN_DIALOG_OPEN_DIRECTORY));
    json.Set("files", !!(settings.properties & OPEN_DIALOG_OPEN_FILE));
    json.Set("multiple", !!(settings.properties & OPEN_DIALOG_MULTI_SELECTIONS));
    json.Set("hidden", !!(settings.properties & OPEN_DIALOG_SHOW_HIDDEN_FILES));
  }
  base::ListValue filters;
  for (const auto& [name, extensions] : settings.filters) {
    base::DictValue filter;
    filter.Set("name", name);
    base::ListValue ext;
    for (const auto& extension : extensions) ext.Append(extension);
    filter.Set("extensions", std::move(ext));
    filters.Append(std::move(filter));
  }
  json.Set("filters", std::move(filters));
  return json;
}
bool ReadOpenResult(const base::DictValue& result, std::vector<base::FilePath>* paths) {
  paths->clear();
  const auto* path = result.FindString("path");
  const auto* selected_paths = result.FindList("paths");
  if (result.FindBool("canceled").value_or(!path && !selected_paths)) return false;
  if (path) paths->emplace_back(*path);
  if (selected_paths)
    for (const auto& selected : *selected_paths)
      if (selected.is_string()) paths->emplace_back(selected.GetString());
  return true;
}
}  // namespace
bool ShowOpenDialogSync(const DialogSettings& settings, std::vector<base::FilePath>* paths) {
  paths->clear();
  if (settings.use_document_picker) {
    Unsupported("The Android document picker requires asynchronous file open");
    return false;
  }
  if (!OpenPropertiesSupported(settings)) {
    Unsupported(kOpenPropertiesError);
    return false;
  }
  auto result = RunSync(settings.parent_window, FileSettings(settings, false));
  return result && ReadOpenResult(*result, paths);
}
void ShowOpenDialog(const DialogSettings& settings,
                    gin_helper::Promise<gin_helper::Dictionary> promise) {
  if (settings.use_document_picker &&
      ((settings.properties & ~(OPEN_DIALOG_OPEN_FILE | OPEN_DIALOG_MULTI_SELECTIONS)) || !settings.filters.empty())) {
    promise.RejectWithErrorMessage("The Android document picker supports unfiltered files only");
    return;
  }
  if (!OpenPropertiesSupported(settings)) {
    promise.RejectWithErrorMessage(kOpenPropertiesError);
    return;
  }
  Start(settings.parent_window, FileSettings(settings, false), base::BindOnce(
      [](gin_helper::Promise<gin_helper::Dictionary> promise, base::DictValue result) {
        if (const auto* error = result.FindString("error")) {
          promise.RejectWithErrorMessage(*error);
          return;
        }
        auto dict = gin_helper::Dictionary::CreateEmpty(promise.isolate());
        std::vector<base::FilePath> paths;
        const bool selected = ReadOpenResult(result, &paths);
        dict.Set("canceled", !selected);
        dict.Set("filePaths", paths);
        promise.Resolve(dict);
      }, std::move(promise)));
}
std::optional<base::FilePath> ShowSaveDialogSync(const DialogSettings& settings) {
  if (settings.use_document_picker) {
    Unsupported("Android provider save requires an asynchronous dialog");
    return std::nullopt;
  }
  if (!SavePropertiesSupported(settings)) {
    Unsupported(kSavePropertiesError);
    return std::nullopt;
  }
  auto result = RunSync(settings.parent_window, FileSettings(settings, true));
  if (!result) return std::nullopt;
  const auto* path = result->FindString("path");
  if (!path || result->FindBool("canceled").value_or(false)) return std::nullopt;
  return base::FilePath(*path);
}
void ShowSaveDialog(const DialogSettings& settings,
                    gin_helper::Promise<gin_helper::Dictionary> promise) {
  if (!SavePropertiesSupported(settings)) {
    promise.RejectWithErrorMessage(settings.use_document_picker ?
        "Android provider save supports no filters or save properties" : kSavePropertiesError);
    return;
  }
  Start(settings.parent_window, FileSettings(settings, true), base::BindOnce(
      [](gin_helper::Promise<gin_helper::Dictionary> promise, base::DictValue result) {
        if (const auto* error = result.FindString("error")) { promise.RejectWithErrorMessage(*error); return; }
        auto dict = gin_helper::Dictionary::CreateEmpty(promise.isolate());
        const auto* path = result.FindString("path");
        dict.Set("canceled", result.FindBool("canceled").value_or(!path));
        if (path) dict.Set("filePath", *path);
        else dict.Set("filePath", v8::Undefined(promise.isolate()).As<v8::Value>());
        promise.Resolve(dict);
      }, std::move(promise)));
}
}  // namespace file_dialog
