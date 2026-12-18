// Copyright 2020 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef ANDROID_WEBVIEW_TEST_SHELL_SRC_DRAW_FN_CONTEXT_MANAGER_H_
#define ANDROID_WEBVIEW_TEST_SHELL_SRC_DRAW_FN_CONTEXT_MANAGER_H_

#include <jni.h>

#include "electron/shell/android/draw_fn/overlays_manager.h"
#include "base/android/scoped_java_ref.h"
#include "ui/gl/android/scoped_a_native_window.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gl/android/scoped_java_surface.h"

namespace draw_fn {

class ContextManager {
 public:
  ContextManager();
  virtual ~ContextManager();

  void SetSurface(JNIEnv* env,
                  const base::android::JavaRef<jobject>& surface,
                  int width,
                  int height);
  virtual void ResizeSurface(JNIEnv* env, int width, int height) = 0;
  void SetOverlaysSurface(JNIEnv* env,
                          const base::android::JavaRef<jobject>& surface);
  void Sync(JNIEnv* env, int functor, bool apply_force_dark);
  void SetPaneRadius(JNIEnv*, float radius) { pane_radius_ = radius; }
  void SetCornerRadius(JNIEnv*, float radius, int x, int y, int width, int height) {
    corner_radius_ = radius;
    corner_window_ = gfx::Rect(x, y, width, height);
  }
  virtual base::android::ScopedJavaLocalRef<jintArray> Draw(
      JNIEnv* env,
      int width,
      int height,
      int scroll_x,
      int scroll_y,
      bool readback_quadrants) = 0;

 protected:
  void CreateContext(JNIEnv* env,
                     const base::android::JavaRef<jobject>& surface,
                     int width,
                     int height);
  virtual void DoCreateContext(JNIEnv* env, int width, int height) = 0;
  virtual void DestroyContext() = 0;
  virtual void CurrentFunctorChanged() = 0;

  gl::ScopedJavaSurface java_surface_;
  gl::ScopedANativeWindow native_window_;

  int current_functor_ = 0;
  float pane_radius_ = 0;
  float corner_radius_ = 0;
  gfx::Rect corner_window_;  // Empty uses the entire buffer (standalone dialog).

  OverlaysManager overlays_manager_;
};

}  // namespace draw_fn

#endif  // ANDROID_WEBVIEW_TEST_SHELL_SRC_DRAW_FN_CONTEXT_MANAGER_H_
