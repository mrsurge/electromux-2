// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "electron/shell/android/draw_fn/fake_hwui_gl_context.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "base/check.h"
#include "base/compiler_specific.h"
#include "base/files/file_path.h"
#include "base/logging.h"
#include "base/native_library.h"
#include "base/threading/thread_restrictions.h"

namespace android_webview {
namespace {
// HWUI uses one native GL context on its render thread across window surfaces.
// AW caches SharedContextState for that context. Separate unshared contexts per
// view leave the cached GL objects invalid when a second window draws.
constinit thread_local EGLContext g_render_context = EGL_NO_CONTEXT;
constinit thread_local EGLDisplay g_render_display = EGL_NO_DISPLAY;
constinit thread_local int g_render_context_users = 0;
}  // namespace


FakeHWUIGLContext::FakeHWUIGLContext() {
  InitializeGLBindings();
}

FakeHWUIGLContext::~FakeHWUIGLContext() {
  if (gl_context_) {
    DestroyContext();
  }
}

void FakeHWUIGLContext::CreateOffscreenContext(int width, int height) {
  std::vector<EGLint> egl_surface_attributes = {EGL_WIDTH, width, EGL_HEIGHT,
                                                height, EGL_NONE};
  gl_surface_ = eglCreatePbufferSurfaceFn(GetDisplay(), GetConfig(),
                                          &egl_surface_attributes[0]);
  CHECK(gl_surface_);

  CreateContextImpl();
}

void FakeHWUIGLContext::CreateWindowContext(ANativeWindow* a_native_window) {
  std::vector<EGLint> egl_window_attributes;
  egl_window_attributes.push_back(EGL_NONE);
  gl_surface_ = eglCreateWindowSurfaceFn(
      GetDisplay(), GetConfig(), a_native_window, &egl_window_attributes[0]);
  CHECK(gl_surface_);

  CreateContextImpl();
}

void FakeHWUIGLContext::ResizeWindowSurface(ANativeWindow* a_native_window) {
  // A resized ANativeWindow can leave EGL's current backbuffer at the old size
  // until the next swap. Acquire a new drawable before AW draws with new bounds.
  // Keep the shared GL context, its users and all AW/host GL objects intact.
  CHECK(gl_context_);
  CHECK(gl_surface_);
  EGLDisplay display = GetDisplay();
  CHECK(eglMakeCurrentFn(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT));
  CHECK(eglDestroySurfaceFn(display, gl_surface_));
  const EGLint attributes[] = {EGL_NONE};
  gl_surface_ = eglCreateWindowSurfaceFn(display, GetConfig(), a_native_window, attributes);
  CHECK(gl_surface_);
  MakeCurrent();
}

void FakeHWUIGLContext::CreateContextImpl() {
  CHECK(!gl_context_);
  EGLDisplay display = GetDisplay();
  if (!g_render_context) {
    std::vector<EGLint> context_attributes = {EGL_CONTEXT_CLIENT_VERSION, 3,
                                             EGL_NONE};
    CHECK(eglBindAPIFn(EGL_OPENGL_ES_API));
    g_render_context = eglCreateContextFn(display, GetConfig(), EGL_NO_CONTEXT,
                                          context_attributes.data());
    CHECK(g_render_context);
    g_render_display = display;
  }
  CHECK_EQ(g_render_display, display);
  gl_context_ = g_render_context;
  ++g_render_context_users;
}

void FakeHWUIGLContext::DestroyContext() {
  if (corner_program_) {
    MakeCurrent();
    glDeleteProgramFn(corner_program_);
    corner_program_ = 0;
  }
  DCHECK(gl_context_);
  CHECK_EQ(gl_context_, g_render_context);
  CHECK_GT(g_render_context_users, 0);
  if (--g_render_context_users == 0) {
    CHECK(eglDestroyContextFn(GetDisplay(), g_render_context));
    g_render_context = EGL_NO_CONTEXT;
    g_render_display = EGL_NO_DISPLAY;
  }
  gl_context_ = nullptr;

  DCHECK(gl_surface_);
  CHECK(eglDestroySurfaceFn(GetDisplay(), gl_surface_));
  gl_surface_ = nullptr;
}

bool FakeHWUIGLContext::HaveContext() {
  return !!gl_context_;
}

void FakeHWUIGLContext::MakeCurrent() {
  DCHECK(gl_surface_);
  DCHECK(gl_context_);
  CHECK(eglMakeCurrentFn(GetDisplay(), gl_surface_, gl_surface_, gl_context_));
}

int FakeHWUIGLContext::ReadPixel(int x, int y) {
  GLubyte bytes[4] = {};
  glReadPixelsFn(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, bytes);
  return ((bytes[3]) & 0xff) << 24 | (bytes[0] & 0xff) << 16 |
         ((bytes[1]) & 0xff) << 8 | ((bytes[2]) & 0xff);
}


void FakeHWUIGLContext::ApplyCornerRadius(int width, int height, float radius, const gfx::Rect& window) {
  if (!std::isfinite(radius) || radius <= 0 || width <= 0 || height <= 0) return;
  const auto frame = window.IsEmpty() ? gfx::Rect(width, height) : window;
  const gfx::Rect buffer(width, height);
  radius = std::min(radius, std::min(frame.width(), frame.height()) * .5f);
  const int edge = static_cast<int>(std::ceil(radius + 1));
  // Scissor in bottom-left GL coordinates. Interior panes need no mask pass.
  std::array<gfx::Rect, 4> scissors;
  size_t count = 0;
  if (!frame.Contains(buffer)) {
    scissors[count++] = buffer;
  } else {
    for (int x : {frame.x(), frame.right() - edge}) {
      for (int y : {height - frame.bottom(), height - frame.y() - edge}) {
        auto clipped = gfx::IntersectRects(buffer, gfx::Rect(x, y, edge, edge));
        if (!clipped.IsEmpty()) scissors[count++] = clipped;
      }
    }
  }
  if (!count) return;
  if (!corner_program_) {
    const char* vertex = R"(#version 300 es
      void main() {
        vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
        gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
      })";
    const char* fragment = R"(#version 300 es
      precision highp float;
      uniform vec2 extent;
      uniform vec2 origin;
      uniform float radius;
      out vec4 mask;
      void main() {
        vec2 q = abs(gl_FragCoord.xy - origin - extent * .5) - (extent * .5 - radius);
        float distance = length(max(q, vec2(0))) - radius;
        mask = vec4(clamp(.5 - distance, 0.0, 1.0));
      })";
    auto compile = [&](GLenum type, const char* source) {
      GLuint shader = glCreateShaderFn(type);
      glShaderSourceFn(shader, 1, &source, nullptr);
      glCompileShaderFn(shader);
      GLint ok = 0;
      glGetShaderivFn(shader, GL_COMPILE_STATUS, &ok);
      if (!ok) { glDeleteShaderFn(shader); return GLuint{0}; }
      return shader;
    };
    GLuint vs = compile(GL_VERTEX_SHADER, vertex);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fragment);
    if (vs && fs) {
      corner_program_ = glCreateProgramFn();
      glAttachShaderFn(corner_program_, vs);
      glAttachShaderFn(corner_program_, fs);
      glLinkProgramFn(corner_program_);
      GLint ok = 0;
      glGetProgramivFn(corner_program_, GL_LINK_STATUS, &ok);
      if (!ok) { glDeleteProgramFn(corner_program_); corner_program_ = 0; }
    }
    if (vs) glDeleteShaderFn(vs);
    if (fs) glDeleteShaderFn(fs);
    if (!corner_program_) { LOG(ERROR) << "Cannot create host corner mask"; return; }
  }
  // AW caches GL state. Restore every state changed by this host-only final pass.
  GLint program, framebuffer, vao, viewport[4], scissor[4];
  GLint src_rgb, dst_rgb, src_alpha, dst_alpha, equation_rgb, equation_alpha;
  GLboolean colors[4];
  glGetIntegervFn(GL_CURRENT_PROGRAM, &program);
  glGetIntegervFn(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
  glGetIntegervFn(GL_VERTEX_ARRAY_BINDING, &vao);
  glGetIntegervFn(GL_VIEWPORT, viewport);
  glGetIntegervFn(GL_SCISSOR_BOX, scissor);
  glGetIntegervFn(GL_BLEND_SRC_RGB, &src_rgb); glGetIntegervFn(GL_BLEND_DST_RGB, &dst_rgb);
  glGetIntegervFn(GL_BLEND_SRC_ALPHA, &src_alpha); glGetIntegervFn(GL_BLEND_DST_ALPHA, &dst_alpha);
  glGetIntegervFn(GL_BLEND_EQUATION_RGB, &equation_rgb); glGetIntegervFn(GL_BLEND_EQUATION_ALPHA, &equation_alpha);
  glGetBooleanvFn(GL_COLOR_WRITEMASK, colors);
  constexpr std::array states = {GL_BLEND, GL_SCISSOR_TEST, GL_DEPTH_TEST, GL_STENCIL_TEST,
      GL_CULL_FACE, GL_RASTERIZER_DISCARD, GL_SAMPLE_ALPHA_TO_COVERAGE, GL_SAMPLE_COVERAGE};
  std::array<GLboolean, states.size()> enabled;
  for (size_t i = 0; i < std::size(states); ++i) {
    enabled[i] = glIsEnabledFn(states[i]); glDisableFn(states[i]);
  }
  glBindFramebufferFn(GL_DRAW_FRAMEBUFFER, 0);
  glBindVertexArrayFn(0);
  glViewportFn(0, 0, width, height);
  glColorMaskFn(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glEnableFn(GL_BLEND); glEnableFn(GL_SCISSOR_TEST);
  glBlendEquationSeparateFn(GL_FUNC_ADD, GL_FUNC_ADD);
  // Multiply the existing premultiplied color and alpha by rounded coverage.
  glBlendFuncSeparateFn(GL_ZERO, GL_SRC_ALPHA, GL_ZERO, GL_SRC_ALPHA);
  glUseProgramFn(corner_program_);
  glUniform2fFn(glGetUniformLocationFn(corner_program_, "extent"), frame.width(), frame.height());
  glUniform2fFn(glGetUniformLocationFn(corner_program_, "origin"), frame.x(), height - frame.bottom());
  glUniform1fFn(glGetUniformLocationFn(corner_program_, "radius"), radius);
  for (size_t i = 0; i < count; ++i) {
    const auto& clip = scissors[i];
    glScissorFn(clip.x(), clip.y(), clip.width(), clip.height());
    glDrawArraysFn(GL_TRIANGLES, 0, 3);
  }
  glUseProgramFn(program); glBindVertexArrayFn(vao);
  glBindFramebufferFn(GL_DRAW_FRAMEBUFFER, framebuffer);
  glViewportFn(viewport[0], viewport[1], viewport[2], viewport[3]);
  glScissorFn(scissor[0], scissor[1], scissor[2], scissor[3]);
  glColorMaskFn(colors[0], colors[1], colors[2], colors[3]);
  glBlendFuncSeparateFn(src_rgb, dst_rgb, src_alpha, dst_alpha);
  glBlendEquationSeparateFn(equation_rgb, equation_alpha);
  for (size_t i = 0; i < std::size(states); ++i)
    if (enabled[i]) glEnableFn(states[i]); else glDisableFn(states[i]);
}

void FakeHWUIGLContext::SwapBuffers() {
  CHECK(eglSwapBuffersFn(GetDisplay(), gl_surface_));
}

void FakeHWUIGLContext::InitializeGLBindings() {
  if (eglGetProcAddressFn) {
    return;
  }

  base::ScopedAllowBlockingForTesting allow_blocking;
  base::NativeLibraryLoadError error;
  base::FilePath filename("libEGL.so");
  base::NativeLibrary egl_library = base::LoadNativeLibrary(filename, &error);
  CHECK(egl_library) << "Failed to load " << filename.MaybeAsASCII() << ": "
                     << error.ToString();

  eglGetProcAddressFn = reinterpret_cast<PFNEGLGETPROCADDRESSPROC>(
      base::GetFunctionPointerFromNativeLibrary(egl_library,
                                                "eglGetProcAddress"));
  CHECK(eglGetProcAddressFn) << "Failed to get eglGetProcAddress.";

  AssignProc(eglBindAPIFn, "eglBindAPI");
  AssignProc(eglInitialize, "eglInitialize");
  AssignProc(eglGetDisplayFn, "eglGetDisplay");
  AssignProc(eglMakeCurrentFn, "eglMakeCurrent");
  AssignProc(eglSwapBuffersFn, "eglSwapBuffers");
  AssignProc(eglChooseConfigFn, "eglChooseConfig");
  AssignProc(eglCreateContextFn, "eglCreateContext");
  AssignProc(eglDestroyContextFn, "eglDestroyContext");
  AssignProc(eglCreateWindowSurfaceFn, "eglCreateWindowSurface");
  AssignProc(eglCreatePbufferSurfaceFn, "eglCreatePbufferSurface");
  AssignProc(eglDestroySurfaceFn, "eglDestroySurface");
  AssignProc(glReadPixelsFn, "glReadPixels");
  AssignProc(glGetIntegervFn, "glGetIntegerv");
  AssignProc(glGetBooleanvFn, "glGetBooleanv");
  AssignProc(glIsEnabledFn, "glIsEnabled");
  AssignProc(glEnableFn, "glEnable");
  AssignProc(glDisableFn, "glDisable");
  AssignProc(glCreateShaderFn, "glCreateShader");
  AssignProc(glShaderSourceFn, "glShaderSource");
  AssignProc(glCompileShaderFn, "glCompileShader");
  AssignProc(glGetShaderivFn, "glGetShaderiv");
  AssignProc(glDeleteShaderFn, "glDeleteShader");
  AssignProc(glCreateProgramFn, "glCreateProgram");
  AssignProc(glAttachShaderFn, "glAttachShader");
  AssignProc(glLinkProgramFn, "glLinkProgram");
  AssignProc(glGetProgramivFn, "glGetProgramiv");
  AssignProc(glDeleteProgramFn, "glDeleteProgram");
  AssignProc(glUseProgramFn, "glUseProgram");
  AssignProc(glGetUniformLocationFn, "glGetUniformLocation");
  AssignProc(glUniform2fFn, "glUniform2f");
  AssignProc(glUniform1fFn, "glUniform1f");
  AssignProc(glBindFramebufferFn, "glBindFramebuffer");
  AssignProc(glBindVertexArrayFn, "glBindVertexArray");
  AssignProc(glViewportFn, "glViewport");
  AssignProc(glColorMaskFn, "glColorMask");
  AssignProc(glBlendFuncSeparateFn, "glBlendFuncSeparate");
  AssignProc(glBlendEquationSeparateFn, "glBlendEquationSeparate");
  AssignProc(glScissorFn, "glScissor");
  AssignProc(glDrawArraysFn, "glDrawArrays");
}

EGLDisplay FakeHWUIGLContext::GetDisplay() {
  static EGLDisplay display = nullptr;
  if (!display) {
    display = eglGetDisplayFn(EGL_DEFAULT_DISPLAY);
    CHECK_NE(display, EGL_NO_DISPLAY);
    CHECK(eglInitialize(display, nullptr, nullptr));
  }
  return display;
}

EGLConfig FakeHWUIGLContext::GetConfig() {
  static EGLConfig config = nullptr;
  if (config) {
    return config;
  }

  EGLint config_attribs[] = {EGL_BUFFER_SIZE,
                             32,
                             EGL_ALPHA_SIZE,
                             8,
                             EGL_BLUE_SIZE,
                             8,
                             EGL_GREEN_SIZE,
                             8,
                             EGL_RED_SIZE,
                             8,
                             EGL_SAMPLES,
                             -1,
                             EGL_DEPTH_SIZE,
                             -1,
                             EGL_STENCIL_SIZE,
                             -1,
                             EGL_RENDERABLE_TYPE,
                             EGL_OPENGL_ES3_BIT,
                             EGL_SURFACE_TYPE,
                             EGL_WINDOW_BIT | EGL_PBUFFER_BIT,
                             EGL_NONE};
  EGLint num_configs = 0;
  CHECK(eglChooseConfigFn(GetDisplay(), config_attribs, nullptr, 0,
                          &num_configs));
  CHECK_GT(num_configs, 0);

  CHECK(eglChooseConfigFn(GetDisplay(), config_attribs, &config, 1,
                          &num_configs));

  CHECK(config);
  return config;
}

}  // namespace android_webview
