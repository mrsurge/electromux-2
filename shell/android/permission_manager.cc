// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/android/permission_manager.h"
#include <utility>
#include "android_webview/browser/aw_browser_context.h"
#include "base/check.h"
#include "base/task/sequenced_task_runner.h"
#include "content/public/browser/document_user_data.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/weak_document_ptr.h"
#include "base/functional/bind.h"
#include "base/memory/raw_ptr.h"
#include "base/supports_user_data.h"
#include "content/browser/permissions/permission_util.h"  // nogncheck
#include "content/public/browser/browser_thread.h"
#include "content/public/browser/permission_request_description.h"
#include "content/public/browser/render_frame_host.h"
#include "url/origin.h"

namespace electromux {
namespace {
int kManagerKey;
struct ManagerLink : base::SupportsUserData::Data {
  explicit ManagerLink(AndroidPermissionManager* value) : manager(value) {}
  raw_ptr<AndroidPermissionManager> manager;
};
content::PermissionResult Denied() {
  return content::PermissionResult(blink::mojom::PermissionStatus::DENIED);
}
bool IsClipboard(blink::PermissionType type) {
  return type == blink::PermissionType::CLIPBOARD_READ_WRITE ||
         type == blink::PermissionType::CLIPBOARD_SANITIZED_WRITE;
}

class DocumentRequests final : public content::DocumentUserData<DocumentRequests> {
 public:
  explicit DocumentRequests(content::RenderFrameHost* frame) : DocumentUserData(frame) {}
  ~DocumentRequests() override { retired.Notify(); }
  base::OnceClosureList retired;
  DOCUMENT_USER_DATA_KEY_DECL();
};
DOCUMENT_USER_DATA_KEY_IMPL(DocumentRequests);
}  // namespace

struct AndroidPermissionManager::Pending {
  Pending(content::RenderFrameHost* frame, const content::PermissionRequestDescription& request,
          Completion complete)
      : document(frame->GetWeakDocumentPtr()), description(request),
        approved(request.permissions.size()), remaining(approved.size()), callback(std::move(complete)) {}
  content::WeakDocumentPtr document;
  content::PermissionRequestDescription description;
  std::vector<bool> approved;
  size_t remaining;
  Completion callback;
  base::CallbackListSubscription retirement;
};

AndroidPermissionManager::AndroidPermissionManager(
    android_webview::AwBrowserContext& context)
    : AwPermissionManager(context), context_(context) {
  CHECK(!context.GetUserData(&kManagerKey));
  context.SetUserData(&kManagerKey, std::make_unique<ManagerLink>(this));
}

AndroidPermissionManager::~AndroidPermissionManager() {
  context_->RemoveUserData(&kManagerKey);
}

AndroidPermissionManager* AndroidPermissionManager::FromBrowserContext(
    content::BrowserContext* context) {
  auto* link = static_cast<ManagerLink*>(context->GetUserData(&kManagerKey));
  return link ? link->manager.get() : nullptr;
}

void AndroidPermissionManager::SetPermissionCheckHandler(
    electron::PermissionCheckHandler handler) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  check_handler_ = std::move(handler);
}

bool AndroidPermissionManager::AppAllows(
    const blink::mojom::PermissionDescriptorPtr& descriptor,
    content::RenderFrameHost* frame, const GURL& requesting_origin,
    const GURL& embedding_origin) {
  CHECK(content::BrowserThread::CurrentlyOn(content::BrowserThread::UI));
  auto handler = check_handler_;
  if (handler.is_null())
    return true;
  base::DictValue details;
  details.Set("embeddingOrigin", embedding_origin.spec());
  return electron::RunPermissionCheckHandler(
      handler, blink::PermissionDescriptorToPermissionType(descriptor), frame,
      requesting_origin, std::move(details));
}

blink::mojom::PermissionStatus AndroidPermissionManager::GetPermissionStatus(
    const blink::mojom::PermissionDescriptorPtr& descriptor,
    const GURL& requesting_origin, const GURL& embedding_origin) {
  auto status = AwPermissionManager::GetPermissionStatus(
      descriptor, requesting_origin, embedding_origin);
  return AppAllows(descriptor, nullptr, requesting_origin, embedding_origin)
             ? status : blink::mojom::PermissionStatus::DENIED;
}

content::PermissionResult AndroidPermissionManager::GetPermissionResultForCurrentDocument(
    const blink::mojom::PermissionDescriptorPtr& descriptor,
    content::RenderFrameHost* frame, bool include_device_status) {
  auto result = AwPermissionManager::GetPermissionResultForCurrentDocument(
      descriptor, frame, include_device_status);
  if (Handles(frame) && IsClipboard(blink::PermissionDescriptorToPermissionType(descriptor)))
    result = content::PermissionResult(blink::mojom::PermissionStatus::ASK);
  return AppAllows(descriptor, frame,
                   permissions::PermissionUtil::GetLastCommittedOriginAsURL(frame),
                   permissions::PermissionUtil::GetLastCommittedOriginAsURL(frame->GetMainFrame()))
             ? result : Denied();
}

content::PermissionResult AndroidPermissionManager::GetPermissionResultForEmbeddedRequester(
    const blink::mojom::PermissionDescriptorPtr& descriptor,
    content::RenderFrameHost* frame, const url::Origin& requesting_origin) {
  auto result = AwPermissionManager::GetPermissionResultForEmbeddedRequester(
      descriptor, frame, requesting_origin);
  return AppAllows(descriptor, frame, requesting_origin.GetURL(),
                   permissions::PermissionUtil::GetLastCommittedOriginAsURL(frame->GetMainFrame()))
             ? result : Denied();
}

void AndroidPermissionManager::RequestPermissionsFromCurrentDocument(
    content::RenderFrameHost* frame,
    const content::PermissionRequestDescription& description,
    base::OnceCallback<void(const std::vector<content::PermissionResult>&)> callback) {
  if (!Handles(frame) || description.permissions.empty()) {
    ApplyDecisions(frame, description, {}, std::move(callback));
    return;
  }
  const auto id = ++next_id_;
  auto weak = weak_factory_.GetWeakPtr();
  auto document = frame->GetWeakDocumentPtr();
  auto pending = std::make_unique<Pending>(frame, description, std::move(callback));
  pending->retirement = DocumentRequests::GetOrCreateForCurrentDocument(frame)->retired.Add(
      base::BindOnce(&AndroidPermissionManager::Cancel, weak, id));
  pending_.emplace(id, std::move(pending));
  auto handler = request_handler_;
  base::DictValue details;
  details.Set("requestingUrl", frame->GetLastCommittedURL().spec());
  details.Set("isMainFrame", !frame->GetParent());
  const base::Value values(std::move(details));
  for (size_t i = 0; i < description.permissions.size(); ++i) {
    frame = document.AsRenderFrameHostIfValid();
    if (!weak || !pending_.contains(id)) return;
    if (!Handles(frame)) { Cancel(id); return; }
    handler.Run(content::WebContents::FromRenderFrameHost(frame),
                blink::PermissionDescriptorToPermissionType(description.permissions[i]),
                base::BindOnce(&AndroidPermissionManager::Answer, weak, id, i), values);
  }
}

bool AndroidPermissionManager::Handles(content::RenderFrameHost* frame) const {
  return request_handler_ && frame && frame->IsActive() &&
         !frame->IsNestedWithinFencedFrame() &&
         managed_.Run(content::WebContents::FromRenderFrameHost(frame));
}

void AndroidPermissionManager::SetRequestHandler(RequestHandler handler, ManagedContents managed) {
  request_handler_ = std::move(handler);
  managed_ = std::move(managed);
  while (!pending_.empty()) Cancel(pending_.begin()->first);
}

void AndroidPermissionManager::Cancel(uint64_t id) {
  auto entry = pending_.extract(id);
  if (!entry) return;
  auto& request = *entry.mapped();
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(std::move(request.callback),
          std::vector<content::PermissionResult>(request.approved.size(), Denied())));
}

void AndroidPermissionManager::Answer(uint64_t id, size_t index, content::PermissionResult result) {
  auto it = pending_.find(id);
  if (it == pending_.end()) return;
  auto& request = *it->second;
  auto* frame = request.document.AsRenderFrameHostIfValid();
  if (!Handles(frame)) { Cancel(id); return; }
  request.approved[index] = result.status == blink::mojom::PermissionStatus::GRANTED;
  if (--request.remaining) return;
  auto complete = std::move(it->second);
  pending_.erase(it);
  ApplyDecisions(frame, complete->description, complete->approved, std::move(complete->callback));
}

void AndroidPermissionManager::ApplyDecisions(content::RenderFrameHost* frame,
    const content::PermissionRequestDescription& description,
    const std::vector<bool>& approvals, Completion callback) {
  if (approvals.empty() && check_handler_.is_null()) {
    AwPermissionManager::RequestPermissionsFromCurrentDocument(
        frame, description, std::move(callback));
    return;
  }
  auto weak = weak_factory_.GetWeakPtr();
  if (frame->IsNestedWithinFencedFrame()) {
    std::move(callback).Run(std::vector<content::PermissionResult>(
        description.permissions.size(), Denied()));
    return;
  }
  const auto document = frame->GetWeakDocumentPtr();
  const auto embedding_origin =
      permissions::PermissionUtil::GetLastCommittedOriginAsURL(frame->GetMainFrame());
  auto forwarded = description;
  forwarded.permissions.clear();
  std::vector<size_t> indices;
  std::vector<content::PermissionResult> results(description.permissions.size(), Denied());
  for (size_t index = 0; index < description.permissions.size(); ++index) {
    if (!approvals.empty() && !approvals[index]) continue;
    const bool allowed = AppAllows(description.permissions[index], frame,
                                   description.requesting_origin, embedding_origin);
    // A future JS callback may close the window or replace the native context.
    if (!weak || !(frame = document.AsRenderFrameHostIfValid()) || !frame->IsActive()) {
      std::move(callback).Run(std::vector<content::PermissionResult>(
          description.permissions.size(), Denied()));
      return;
    }
    if (allowed && !approvals.empty() &&
        IsClipboard(blink::PermissionDescriptorToPermissionType(description.permissions[index]))) {
      results[index] = content::PermissionResult(blink::mojom::PermissionStatus::GRANTED);
    } else if (allowed) {
      indices.push_back(index);
      forwarded.permissions.push_back(description.permissions[index].Clone());
    }
  }
  if (indices.empty()) {
    std::move(callback).Run(results);
    return;
  }
  AwPermissionManager::RequestPermissionsFromCurrentDocument(
      frame, forwarded, base::BindOnce(
          [](content::WeakDocumentPtr document, std::vector<size_t> indices,
             std::vector<content::PermissionResult> results,
             base::OnceCallback<void(const std::vector<content::PermissionResult>&)> callback,
             const std::vector<content::PermissionResult>& platform_results) {
            auto* current = document.AsRenderFrameHostIfValid();
            if (!current || !current->IsActive()) {
              std::move(callback).Run(std::vector<content::PermissionResult>(results.size(), Denied()));
              return;
            }
            CHECK_EQ(indices.size(), platform_results.size());
            for (size_t index = 0; index < indices.size(); ++index)
              results[indices[index]] = platform_results[index];
            std::move(callback).Run(results);
          }, document, std::move(indices), std::move(results), std::move(callback)));
}
}  // namespace electromux
