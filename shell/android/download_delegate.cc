// Copyright (c) 2026 Electromux contributors. MIT license.
#include "base/functional/bind.h"
#include "base/supports_user_data.h"
#include "base/time/time.h"
#include "chrome/common/pref_names.h"
#include "components/download/public/common/download_path_reservation_tracker.h"
#include "components/download/public/common/download_target_info.h"
#include "components/download/public/common/download_utils.h"
#include "components/prefs/pref_service.h"
#include "components/user_prefs/user_prefs.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/download_item_utils.h"
#include "content/public/browser/download_manager_delegate.h"
#include "content/public/browser/web_contents.h"
#include "net/base/filename_util.h"
#include "shell/android/window_surface_jni.h"
#include "shell/browser/api/electron_api_download_item.h"
#include "shell/browser/api/electron_api_web_contents.h"

namespace electromux {
namespace {
using Item = download::DownloadItem;
using Tracker = download::DownloadPathReservationTracker;
int delegate_key;
int progress_key;

// Use the original request. Retrying in Android DownloadManager would discard
// the initiating storage partition, POST body and blob URL loader.
class Progress final : public base::SupportsUserData::Data,
                       public Item::Observer {
 public:
  explicit Progress(Item* item) {
    item->AddObserver(this);
    OnDownloadUpdated(item);
  }
  void OnDownloadUpdated(Item* item) override {
    int state = item->IsPaused() ? 4 : 0;
    if (item->GetState() == Item::COMPLETE)
      state = 1;
    if (item->GetState() == Item::INTERRUPTED)
      state = 2;
    if (item->GetState() == Item::CANCELLED)
      state = 3;
    auto now = base::TimeTicks::Now();
    if (state == last_state_ &&
        (state != 0 || now - last_ < base::Milliseconds(500)))
      return;
    last_ = now;
    last_state_ = state;
    NotifyDownload(item->GetGuid(),
                   item->GetFileNameToReportUser().LossyDisplayName(),
                   item->GetReceivedBytes(), item->PercentComplete(), state);
  }
  void OnDownloadDestroyed(Item* item) override {
    if (last_state_ == 0 || last_state_ == 4)
      NotifyDownload(item->GetGuid(), {}, 0, 0, 3);
    item->RemoveObserver(this);
  }

 private:
  base::TimeTicks last_;
  int last_state_ = -1;
};

void FinishTarget(download::DownloadTargetCallback callback,
                  const base::FilePath& path,
                  const base::FilePath& name) {
  download::DownloadTargetInfo info;
  if (path.empty() || (!path.IsContentUri() &&
                       (!path.IsAbsolute() || path.ReferencesParent()))) {
    info.interrupt_reason = download::DOWNLOAD_INTERRUPT_REASON_FILE_FAILED;
  } else {
    info.target_path = path;
    info.intermediate_path =
        path.IsContentUri() ? path : path.AddExtension("crdownload");
    info.display_name = name;
  }
  std::move(callback).Run(std::move(info));
}

class Delegate final : public content::DownloadManagerDelegate,
                       public base::SupportsUserData::Data {
 public:
  void GetNextId(content::DownloadIdCallback callback) override {
    std::move(callback).Run(Item::kInvalidId + 1);
  }

  bool InterceptDownloadIfApplicable(const GURL& url,
                                     const std::string&,
                                     const std::string&,
                                     const std::string&,
                                     const std::string&,
                                     int64_t,
                                     bool transient,
                                     bool,
                                     content::WebContents* contents) override {
    auto* wc = contents ? electron::api::WebContents::From(contents) : nullptr;
    return transient || !wc ||
           !wc->CanUseAndroidFrameApi(contents->GetPrimaryMainFrame());
  }

  void GetSaveDir(content::BrowserContext* context,
                  base::FilePath* website,
                  base::FilePath* downloads) override {
    *downloads = context->GetPath();
  }

  bool DetermineDownloadTarget(
      Item* item,
      download::DownloadTargetCallback* callback) override {
    auto* handle = electron::api::DownloadItem::FromDownloadItem(item);
    if (!handle || item->IsDone()) {
      FinishTarget(std::move(*callback), {}, {});
      return true;
    }
    auto path = handle->GetSavePath();
    if (path.empty())
      path = item->GetForcedFilePath();
    if (!path.empty()) {
      FinishTarget(std::move(*callback), path, {});
      return true;
    }
    auto name =
        net::GenerateFileName(item->GetURL(), item->GetContentDisposition(), {},
                              item->GetSuggestedFilename(), item->GetMimeType(),
                              "download")
            .BaseName();
    auto* context = content::DownloadItemUtils::GetBrowserContext(item);
    auto directory = user_prefs::UserPrefs::Get(context)->GetFilePath(
        prefs::kDownloadDefaultDirectory);
    if (!directory.empty()) {
      Tracker::GetReservedPath(
          item, directory.Append(name), directory, {}, true, Tracker::UNIQUIFY,
          base::BindOnce(
              [](download::DownloadTargetCallback cb,
                 download::PathValidationResult result,
                 const base::FilePath& target) {
                FinishTarget(std::move(cb),
                             download::IsPathValidationSuccessful(result)
                                 ? target
                                 : base::FilePath(),
                             {});
              },
              std::move(*callback)));
      return true;
    }
    if (!item->GetUserData(&progress_key))
      item->SetUserData(&progress_key, std::make_unique<Progress>(item));
    download::DetermineLocalPath(
        item, name, base::BindOnce(&FinishTarget, std::move(*callback)));
    return true;
  }
};
}  // namespace

content::DownloadManagerDelegate* HostDownloadDelegate(
    content::BrowserContext* context) {
  if (!context->GetUserData(&delegate_key))
    context->SetUserData(&delegate_key, std::make_unique<Delegate>());
  return static_cast<Delegate*>(context->GetUserData(&delegate_key));
}
}  // namespace electromux
