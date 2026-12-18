// Copyright (c) 2026 Electromux contributors.
// Use of this source code is governed by the MIT license in Electron's root LICENSE file.
#include "shell/browser/api/electron_api_menu.h"
#include "shell/android/menu_bridge.h"
#include "v8/include/cppgc/allocation.h"
namespace electron::api {
namespace {
class MenuAndroid final : public Menu {
 public:
  explicit MenuAndroid(gin::Arguments* args) : Menu(args) {}
 protected:
  void PopupAt(BaseWindow* window, std::optional<WebFrameMain*>, int x, int y, int,
               ui::mojom::MenuSourceType, base::OnceClosure callback) override {
    electromux::PopupAndroidMenu(window, this, x, y, BindSelfToClosure(std::move(callback)));
  }
  void ClosePopupAt(int32_t window_id) override { electromux::CloseAndroidContextMenu(this, window_id); }
};
}
Menu* Menu::Create(v8::Isolate* isolate, gin::Arguments* args) {
  return cppgc::MakeGarbageCollected<MenuAndroid>(isolate->GetCppHeap()->GetAllocationHandle(), args);
}
}  // namespace electron::api
