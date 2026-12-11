// What the mod draws over the finished game frame: the video feed of the FPV
// view (lens, analog noise, OSD) and libfpv's overlay. macOS: OpenGL 3, from
// the glfwSwapBuffers hook (mac/render.cpp). Windows: Direct3D 9, before the
// frame's RwCameraEndUpdate (win/render.cpp).
#pragma once

#if defined(_WIN32)
#include <d3d9.h>
#endif

namespace render {

#if defined(_WIN32)
// Once per frame, before RwCameraEndUpdate. in_game: Idle's frame (false:
// the menus, FrontendIdle).
void frame(IDirect3DDevice9 *dev, bool in_game);

// Once per game tick, before the frame is rendered: when RenderWare is about
// to reset a lost device (alt-tab, a new resolution), our D3DPOOL_DEFAULT
// textures must be gone or the Reset fails.
void check_device(IDirect3DDevice9 *dev);

// The back buffer's size in pixels, as of the last frame (0 before it): the
// overlay's display, which its mouse moves over.
void backbuffer_size(float *w, float *h);
#else
// Once per presented frame, before the swap. fb_*: framebuffer pixels,
// win_*: window points (the overlay and the mouse use those).
void frame(int fb_w, int fb_h, int win_w, int win_h);
#endif

// Width / height of the game's framebuffer.
float aspect();

// Frees the GPU objects (the game window is going away, the device is lost
// or the core unloads).
void release();

}  // namespace render
