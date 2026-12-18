// Copyright (c) 2026 Electromux contributors. MIT license.
#ifndef ELECTRON_SHELL_ANDROID_NOTIFICATION_PRESENTER_H_
#define ELECTRON_SHELL_ANDROID_NOTIFICATION_PRESENTER_H_
#include <string>
namespace electron { class NotificationPresenter; }
namespace electromux {
electron::NotificationPresenter* GetNotificationPresenter();
void OnNotificationInteraction(const std::string& token, bool clicked);
}
#endif
