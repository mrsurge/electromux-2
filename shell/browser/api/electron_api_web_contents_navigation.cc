// Copyright (c) 2014 GitHub, Inc.
// Use of this source code is governed by the MIT license that can be
// found in the LICENSE file.

#include "shell/browser/api/electron_api_web_contents.h"
#include "base/functional/bind.h"
#include "base/strings/string_number_conversions.h"
#include "build/build_config.h"
#include "content/public/browser/browser_thread.h"
#include "content/public/browser/navigation_entry.h"
#include "content/public/browser/web_contents.h"
#include "shell/common/gin_converters/navigation_entry_converter.h"
#include "shell/common/gin_helper/error_thrower.h"
#include "third_party/blink/public/common/user_agent/user_agent_metadata.h"
namespace electron::api {
// TODO(MarshallOfSound): Figure out what we need to do with post data here, I
// believe the default behavior when we pass "true" is to phone out to the
// delegate and then the controller expects this method to be called again with
// "false" if the user approves the reload.  For now this would result in
// ".reload()" calls on POST data domains failing silently.  Passing false would
// result in them succeeding, but reposting which although more correct could be
// considering a breaking change.
void WebContents::Reload() {
#if BUILDFLAG(IS_ANDROID)
  if (!CanUseAndroidFrameApi(web_contents()->GetPrimaryMainFrame())) {
    gin_helper::ErrorThrower(v8::Isolate::GetCurrent()).ThrowError(
        "Android reload requires a managed BrowserWindow");
    return;
  }
#endif

  if (PostNavigationInRendererTeardown(
          base::BindOnce(&WebContents::Reload, GetWeakPtr())))
    return;
  web_contents()->GetController().Reload(content::ReloadType::NORMAL,
                                         /* check_for_repost */ true);
}

void WebContents::ReloadIgnoringCache() {
#if BUILDFLAG(IS_ANDROID)
  if (!CanUseAndroidFrameApi(web_contents()->GetPrimaryMainFrame())) {
    gin_helper::ErrorThrower(v8::Isolate::GetCurrent()).ThrowError(
        "Android reload requires a managed BrowserWindow");
    return;
  }
#endif

  if (PostNavigationInRendererTeardown(
          base::BindOnce(&WebContents::ReloadIgnoringCache, GetWeakPtr())))
    return;
  web_contents()->GetController().Reload(content::ReloadType::BYPASSING_CACHE,
                                         /* check_for_repost */ true);
}


bool WebContents::CanGoBack() const {
  return web_contents()->GetController().CanGoBack();
}

void WebContents::GoBack() {
  if (PostNavigationInRendererTeardown(
          base::BindOnce(&WebContents::GoBack, GetWeakPtr())))
    return;
  if (CanGoBack())
    web_contents()->GetController().GoBack();
}

bool WebContents::CanGoForward() const {
  return web_contents()->GetController().CanGoForward();
}

void WebContents::GoForward() {
  if (PostNavigationInRendererTeardown(
          base::BindOnce(&WebContents::GoForward, GetWeakPtr())))
    return;
  if (CanGoForward())
    web_contents()->GetController().GoForward();
}

bool WebContents::CanGoToOffset(int offset) const {
  return web_contents()->GetController().CanGoToOffset(offset);
}

void WebContents::GoToOffset(int offset) {
  if (PostNavigationInRendererTeardown(
          base::BindOnce(&WebContents::GoToOffset, GetWeakPtr(), offset)))
    return;
  if (CanGoToOffset(offset))
    web_contents()->GetController().GoToOffset(offset);
}

bool WebContents::CanGoToIndex(int index) const {
  return index >= 0 && index < GetHistoryLength();
}

void WebContents::GoToIndex(int index) {
  if (PostNavigationInRendererTeardown(
          base::BindOnce(&WebContents::GoToIndex, GetWeakPtr(), index)))
    return;
  if (CanGoToIndex(index))
    web_contents()->GetController().GoToIndex(index);
}

int WebContents::GetActiveIndex() const {
  return web_contents()->GetController().GetCurrentEntryIndex();
}

content::NavigationEntry* WebContents::GetNavigationEntryAtIndex(
    int index) const {
  return web_contents()->GetController().GetEntryAtIndex(index);
}

bool WebContents::RemoveNavigationEntryAtIndex(int index) {
  if (!CanGoToIndex(index))
    return false;

  return web_contents()->GetController().RemoveEntryAtIndex(index);
}

std::vector<content::NavigationEntry*> WebContents::GetHistory() const {
  const int history_length = GetHistoryLength();
  auto& controller = web_contents()->GetController();

  // If the history is empty, it contains only one entry and that is
  // "InitialEntry"
  if (history_length == 1 && controller.GetEntryAtIndex(0)->IsInitialEntry())
    return {};

  std::vector<content::NavigationEntry*> history;
  history.reserve(history_length);

  for (int i = 0; i < history_length; i++)
    history.push_back(controller.GetEntryAtIndex(i));

  return history;
}

v8::Local<v8::Promise> WebContents::RestoreHistory(
    v8::Isolate* isolate,
    gin_helper::ErrorThrower thrower,
    int index,
    const std::vector<v8::Local<v8::Value>>& entries) {
  // What loadURL() would return for the entry being restored.
  std::string url;
  if (index >= 0 && static_cast<size_t>(index) < entries.size() &&
      entries[index]->IsObject()) {
    gin::Dictionary(isolate, entries[index].As<v8::Object>()).Get("url", &url);
  }
  v8::Local<v8::Promise> promise = load_url_promises_.Add(isolate, url);
  if (!web_contents()
           ->GetController()
           .GetLastCommittedEntry()
           ->IsInitialEntry()) {
    thrower.ThrowError(
        "Cannot restore history on webContents that have previously loaded "
        "a page.");
    return promise;
  }

  auto navigation_entries =
      std::vector<std::unique_ptr<content::NavigationEntry>>{};
  navigation_entries.reserve(entries.size());

#if BUILDFLAG(IS_ANDROID)
  // AW owns the UA string and client-hints metadata together. Dropping its
  // metadata makes AwSettings restore it during RenderViewHostChanged, which
  // reloads the pending entry reentrantly inside LoadIfNecessary().
  const auto ua_override = web_contents()->GetUserAgentOverride();
#else
  blink::UserAgentOverride ua_override;
  ua_override.ua_string_override = GetUserAgent();
#endif

  for (const auto& entry : entries) {
    content::NavigationEntry* nav_entry = nullptr;
    if (!gin::Converter<content::NavigationEntry*>::FromV8(isolate, entry,
                                                           &nav_entry) ||
        !nav_entry) {
      // Invalid entry, bail out early
      thrower.ThrowError(
          "Failed to restore navigation history: Invalid navigation entry at "
          "index " +
          base::NumberToString(index) + ".");
      return promise;
    }

    nav_entry->SetIsOverridingUserAgent(
        !ua_override.ua_string_override.empty());
    navigation_entries.emplace_back(nav_entry);
  }

  if (!navigation_entries.empty()) {
    web_contents()->SetUserAgentOverride(ua_override, false);
    web_contents()->GetController().Restore(
        index, content::RestoreType::kRestored, &navigation_entries);
    web_contents()->GetController().LoadIfNecessary();
  }
  return promise;
}

void WebContents::ClearHistory() {
  // In some rare cases (normally while there is no real history) we are in a
  // state where we can't prune navigation entries
  if (web_contents()->GetController().CanPruneAllButLastCommitted()) {
    web_contents()->GetController().PruneAllButLastCommitted();
  }
}

int WebContents::GetHistoryLength() const {
  return web_contents()->GetController().GetEntryCount();
}

bool WebContents::PostNavigationInRendererTeardown(base::OnceClosure navigate) {
#if BUILDFLAG(IS_ANDROID)
  if (android_recovering_) {
    android_recovery_navigations_.push_back(std::move(navigate));
    return true;
  }
#endif
  if (!in_renderer_teardown_)
    return false;
  content::GetUIThreadTaskRunner({})->PostTask(FROM_HERE, std::move(navigate));
  return true;
}

std::string WebContents::GetUserAgent() {
  return web_contents()->GetUserAgentOverride().ua_string_override;
}


}  // namespace electron::api
