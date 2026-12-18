// Copyright (c) 2026 Electromux contributors. MIT license.
#include "shell/android/notification_presenter.h"

#include <algorithm>
#include <map>
#include "base/no_destructor.h"
#include "base/uuid.h"
#include "shell/android/window_surface_jni.h"
#include "shell/browser/notifications/notification_delegate.h"
#include "shell/browser/notifications/notification_presenter.h"
#include "shell/common/gin_helper/node_entry_scope.h"
#include "skia/ext/image_operations.h"
#include "ui/gfx/codec/png_codec.h"

namespace electromux {
namespace {
class PlatformNotification;
using Active = std::map<std::string, PlatformNotification*>;
Active& Notifications() {
  static base::NoDestructor<Active> active;
  return *active;
}

class PlatformNotification final : public electron::Notification {
 public:
  PlatformNotification(electron::NotificationDelegate* delegate,
                       electron::NotificationPresenter* presenter)
      : Notification(delegate, presenter),
        token_(base::Uuid::GenerateRandomV4().AsLowercaseString()),
        isolate_(v8::Isolate::GetCurrent()),
        context_(isolate_, isolate_->GetCurrentContext()) {}
  ~PlatformNotification() override { Notifications().erase(token_); }

  void Show(const electron::NotificationOptions& options) override {
    std::vector<uint8_t> png;
    if (!options.icon.drawsNothing()) {
      const double scale = std::min(1.0, 192.0 / std::max(options.icon.width(), options.icon.height()));
      auto bitmap = skia::ImageOperations::Resize(options.icon, skia::ImageOperations::RESIZE_BEST,
          std::max(1, static_cast<int>(options.icon.width() * scale)),
          std::max(1, static_cast<int>(options.icon.height() * scale)));
      auto encoded = gfx::PNGCodec::EncodeBGRASkBitmap(bitmap, false);
      if (!encoded) { NotificationFailed("Unable to encode notification icon"); return; }
      png = std::move(*encoded);
    }
    std::string error = PostNotification(token_, options.title, options.msg, options.silent, png);
    if (!error.empty()) { NotificationFailed(error); return; }
    Notifications()[token_] = this;
    if (delegate()) delegate()->NotificationDisplayed();
  }
  void Dismiss() override {
    CancelNotification(token_);
    NotificationDismissed();
  }
  void Interact(bool clicked) {
    v8::HandleScope handles(isolate_);
    auto context = context_.Get(isolate_);
    v8::Context::Scope scope(context);
    gin_helper::NodeEntryScope callbacks(context, context->Global());
    // A listener can close or re-show synchronously.
    auto weak = GetWeakPtr();
    set_is_dismissed(true);
    if (delegate()) {
      if (clicked) delegate()->NotificationClick();
      else delegate()->NotificationClosed("");
    }
    if (weak) weak->Destroy();
  }

 private:
  std::string token_;
  raw_ptr<v8::Isolate> isolate_;
  v8::Global<v8::Context> context_;
};
class Presenter final : public electron::NotificationPresenter {
  electron::Notification* CreateNotificationObject(electron::NotificationDelegate* delegate) override {
    return new PlatformNotification(delegate, this);
  }
};
}
electron::NotificationPresenter* GetNotificationPresenter() {
  static base::NoDestructor<Presenter> presenter;
  return presenter.get();
}
void OnNotificationInteraction(const std::string& token, bool clicked) {
  auto it = Notifications().find(token);
  if (it != Notifications().end()) it->second->Interact(clicked);
}
}
