#ifndef PROCESSING_SOKOL_BACKEND_H
#define PROCESSING_SOKOL_BACKEND_H

// Sokol runtime backend for processing.h (default main backend).
// Provides the Raylib/rlgl/raymath-compatible primitive surface used by
// processing.h so sketches transpile identically without -lraylib.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif

#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define SOKOL_IMPL
#ifdef __EMSCRIPTEN__
#define SOKOL_GLES3
#else
#define SOKOL_GLCORE
#endif
#define SOKOL_NO_ENTRY
#include "sokol_gfx.h"
#define Font _sb_x11_Font
#include "sokol_app.h"
#undef Font
#include "sokol_glue.h"
#include "sokol_log.h"
#include "sokol_time.h"
#ifndef PROCESSING_NO_AUDIO
#if !defined(__EMSCRIPTEN__) && !defined(__APPLE__) && !defined(_WIN32) && !defined(__ANDROID__)
#ifndef SAUDIO_USE_ALSA
#define SAUDIO_USE_ALSA 1
#endif
#endif
#include "sokol_audio.h"
#endif

#define SOKOL_GL_IMPL
#include "util/sokol_gl.h"

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#else
#include <GL/gl.h>
#endif

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_FAILURE_STRINGS
#include "stb/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb/stb_image_write.h"

#ifndef PI
#define PI 3.14159265358979323846f
#endif
#ifndef DEG2RAD
#define DEG2RAD (PI / 180.0f)
#endif

// ---- Basic Raylib-compatible POD types -----------------------------------

typedef struct Color {
    unsigned char r, g, b, a;
} Color;

typedef struct Vector2 {
    float x, y;
} Vector2;

typedef struct Vector3 {
    float x, y, z;
} Vector3;

typedef struct Rectangle {
    float x, y, width, height;
} Rectangle;

// Matches Raylib's row-major field order in struct memory
typedef struct Matrix {
    float m0, m4, m8,  m12;
    float m1, m5, m9,  m13;
    float m2, m6, m10, m14;
    float m3, m7, m11, m15;
} Matrix;

typedef struct Image {
    void *data;
    int width;
    int height;
    int mipmaps;
    int format;
} Image;

typedef struct Texture2D {
    unsigned int id;
    int width;
    int height;
    int mipmaps;
    int format;
    sg_image sg_img;
    sg_view sg_tex_view;
    sg_sampler sg_smp;
    bool is_rt;
} Texture2D;

typedef struct RenderTexture2D {
    unsigned int id;
    Texture2D texture;
    Texture2D depth;
    sg_view color_att_view;
    sgl_context sgl_ctx;
    sgl_pipeline alpha_pip;
    sgl_pipeline opaque_pip;
} RenderTexture2D;

typedef struct GlyphInfo {
    int value;
    int offsetX;
    int offsetY;
    int advanceX;
    Image image;
} GlyphInfo;

typedef struct Font {
    int baseSize;
    int glyphCount;
    int glyphPadding;
    Texture2D texture;
    Rectangle *recs;
    GlyphInfo *glyphs;
} Font;

typedef struct RaylibCamera {
    Vector3 position;
    Vector3 target;
    Vector3 up;
    float fovy;
    int projection;
} RaylibCamera;

// Minimal audio PODs (Phase 3 wires sokol_audio.h into minim.h)
typedef struct Sound { unsigned int frameCount; } Sound;
typedef struct Music { unsigned int frameCount; bool looping; void *ctxData; } Music;

static const Color WHITE = { 255, 255, 255, 255 };
static const Color GRAY  = { 130, 130, 130, 255 };
static const Color BLANK = {   0,   0,   0,   0 };

enum {
    PIXELFORMAT_UNCOMPRESSED_GRAYSCALE = 1,
    PIXELFORMAT_UNCOMPRESSED_R8G8B8A8  = 7
};

enum {
    TEXTURE_FILTER_POINT = 0
};

enum {
    CAMERA_CHOOSER = 0
};

enum {
    MOUSE_BUTTON_LEFT   = 0,
    MOUSE_BUTTON_RIGHT  = 1,
    MOUSE_BUTTON_MIDDLE = 2
};

enum {
    MOUSE_CURSOR_DEFAULT       = SAPP_MOUSECURSOR_DEFAULT,
    MOUSE_CURSOR_ARROW         = SAPP_MOUSECURSOR_ARROW,
    MOUSE_CURSOR_IBEAM         = SAPP_MOUSECURSOR_IBEAM,
    MOUSE_CURSOR_CROSSHAIR     = SAPP_MOUSECURSOR_CROSSHAIR,
    MOUSE_CURSOR_POINTING_HAND = SAPP_MOUSECURSOR_POINTING_HAND,
    MOUSE_CURSOR_RESIZE_ALL    = SAPP_MOUSECURSOR_RESIZE_ALL
};

// Key codes mapped directly to sokol_app keycodes
enum {
    KEY_TAB       = SAPP_KEYCODE_TAB,
    KEY_ENTER     = SAPP_KEYCODE_ENTER,
    KEY_KP_ENTER  = SAPP_KEYCODE_KP_ENTER,
    KEY_ESCAPE    = SAPP_KEYCODE_ESCAPE,
    KEY_BACKSPACE = SAPP_KEYCODE_BACKSPACE,
    KEY_DELETE    = SAPP_KEYCODE_DELETE,
    KEY_RIGHT     = SAPP_KEYCODE_RIGHT,
    KEY_LEFT      = SAPP_KEYCODE_LEFT,
    KEY_DOWN      = SAPP_KEYCODE_DOWN,
    KEY_UP        = SAPP_KEYCODE_UP
};

// ---- Internal Sokol Backend State ----------------------------------------

#define _SB_MV_STACK_MAX 64
#define _SB_CHAR_Q_MAX   32
#define _SB_KEY_MAX      512

static struct {
    bool gfx_ready;
    bool in_drawing;
    bool in_rt;
    RenderTexture2D active_rt;
    sgl_pipeline default_alpha_pip;
    sgl_pipeline default_opaque_pip;

    int hint_w;
    int hint_h;
    int win_w;
    int win_h;
    char title[256];
    int target_fps;
    uint64_t last_draw_tick;

    float mouse_x;
    float mouse_y;
    bool mouse_down[3];
    bool mouse_pressed[3];
    bool mouse_released[3];
    float mouse_wheel;

    bool key_down[_SB_KEY_MAX];
    bool key_pressed[_SB_KEY_MAX];
    bool key_released[_SB_KEY_MAX];
    int char_q[_SB_CHAR_Q_MAX];
    int char_head;
    int char_tail;

    Matrix mv_stack[_SB_MV_STACK_MAX];
    int mv_sp;

    Font default_font;
    void (*setup_fn)(void);
    void (*draw_fn)(void);
} _sb = {
    .hint_w = 640,
    .hint_h = 480,
    .win_w = 640,
    .win_h = 480,
    .title = "Processing Sokol",
    .target_fps = 60
};

static inline void _pde_hint_size(int w, int h) {
    if (w > 0 && h > 0) {
        _sb.hint_w = w;
        _sb.hint_h = h;
    }
}

// ---- Math / Matrix Helpers (Raymath equivalents) -------------------------

static inline Matrix MatrixIdentity(void) {
    return (Matrix){
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
}

static inline Matrix _sb_mat_mul(Matrix a, Matrix b) {
    Matrix r;
    const float *pa = &a.m0;
    const float *pb = &b.m0;
    float *pr = &r.m0;
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) {
            pr[row * 4 + col] =
                pa[row * 4 + 0] * pb[0 * 4 + col] +
                pa[row * 4 + 1] * pb[1 * 4 + col] +
                pa[row * 4 + 2] * pb[2 * 4 + col] +
                pa[row * 4 + 3] * pb[3 * 4 + col];
        }
    }
    return r;
}

static inline Matrix MatrixOrtho(double l, double r, double b, double t, double n, double f) {
    float rl = (float)(r - l);
    float tb = (float)(t - b);
    float fn = (float)(f - n);
    Matrix m = { 0 };
    m.m0  =  2.0f / rl;
    m.m5  =  2.0f / tb;
    m.m10 = -2.0f / fn;
    m.m12 = -(float)(l + r) / rl;
    m.m13 = -(float)(t + b) / tb;
    m.m14 = -(float)(f + n) / fn;
    m.m15 =  1.0f;
    return m;
}

static inline Matrix MatrixPerspective(double fovy, double aspect, double near_p, double far_p) {
    double top = near_p * tan(fovy * 0.5);
    double right = top * aspect;
    float n = (float)near_p;
    float f = (float)far_p;
    float r = (float)right;
    float t = (float)top;
    Matrix m = { 0 };
    m.m0  = n / r;
    m.m5  = n / t;
    m.m10 = -(f + n) / (f - n);
    m.m11 = -1.0f;
    m.m14 = -(2.0f * f * n) / (f - n);
    return m;
}

static inline Matrix MatrixLookAt(Vector3 eye, Vector3 target, Vector3 up) {
    float zx = eye.x - target.x, zy = eye.y - target.y, zz = eye.z - target.z;
    float zl = sqrtf(zx * zx + zy * zy + zz * zz);
    if (zl > 1e-6f) { zx /= zl; zy /= zl; zz /= zl; }
    float xx = up.y * zz - up.z * zy;
    float xy = up.z * zx - up.x * zz;
    float xz = up.x * zy - up.y * zx;
    float xl = sqrtf(xx * xx + xy * xy + xz * xz);
    if (xl > 1e-6f) { xx /= xl; xy /= xl; xz /= xl; }
    float yx = zy * xz - zz * xy;
    float yy = zz * xx - zx * xz;
    float yz = zx * xy - zy * xx;
    return (Matrix){
        xx, xy, xz, -(xx * eye.x + xy * eye.y + xz * eye.z),
        yx, yy, yz, -(yx * eye.x + yy * eye.y + yz * eye.z),
        zx, zy, zz, -(zx * eye.x + zy * eye.y + zz * eye.z),
        0.0f, 0.0f, 0.0f, 1.0f
    };
}

// ---- Allocators, Time & File Helpers -------------------------------------

static inline void *MemAlloc(unsigned int size) { return calloc(1, size > 0 ? size : 1); }
static inline void MemFree(void *ptr) { free(ptr); }

static inline bool FileExists(const char *fileName) {
    if (!fileName) return false;
    struct stat st;
    return stat(fileName, &st) == 0;
}

static inline const char *TextFormat(const char *text, ...) {
    static char bufs[4][1024];
    static int idx = 0;
    char *b = bufs[idx];
    idx = (idx + 1) & 3;
    va_list args;
    va_start(args, text);
    vsnprintf(b, 1024, text, args);
    va_end(args);
    return b;
}

static inline double GetTime(void) {
    return _sb.gfx_ready ? stm_sec(stm_now()) : 0.0;
}

// ---- Window, Loop & Cursor -----------------------------------------------

static inline void InitWindow(int w, int h, const char *title) {
    _sb.win_w = w;
    _sb.win_h = h;
    if (title) {
        snprintf(_sb.title, sizeof(_sb.title), "%s", title);
        if (_sb.gfx_ready) sapp_set_window_title(title);
    }
    if (_sb.gfx_ready && (sapp_width() != w || sapp_height() != h)) {
        // Record size; X11 sapp window stays at hinted or current dimensions
    }
    _sb.mv_sp = 0;
    _sb.mv_stack[0] = MatrixIdentity();
}

static inline void CloseWindow(void) {}
static inline bool WindowShouldClose(void) { return false; }

static inline void SetTargetFPS(int fps) {
    _sb.target_fps = (fps > 0) ? fps : 60;
}

static inline int GetScreenWidth(void) {
    if (_sb.in_rt && _sb.active_rt.texture.width > 0) return _sb.active_rt.texture.width;
    return _sb.gfx_ready ? sapp_width() : _sb.win_w;
}

static inline int GetScreenHeight(void) {
    if (_sb.in_rt && _sb.active_rt.texture.height > 0) return _sb.active_rt.texture.height;
    return _sb.gfx_ready ? sapp_height() : _sb.win_h;
}

static inline void HideCursor(void) { if (_sb.gfx_ready) sapp_show_mouse(false); }
static inline void ShowCursor(void) { if (_sb.gfx_ready) sapp_show_mouse(true); }
static inline void SetMouseCursor(int cursor) { if (_sb.gfx_ready) sapp_set_mouse_cursor((sapp_mouse_cursor)cursor); }

// ---- Matrix Stack (rlgl compatibility + shadow Matrix) ------------------

static inline void rlDisableBackfaceCulling(void) {}

static inline void rlPushMatrix(void) {
    if (_sb.mv_sp < _SB_MV_STACK_MAX - 1) {
        _sb.mv_stack[_sb.mv_sp + 1] = _sb.mv_stack[_sb.mv_sp];
        _sb.mv_sp++;
    }
    if (_sb.gfx_ready) sgl_push_matrix();
}

static inline void rlPopMatrix(void) {
    if (_sb.mv_sp > 0) _sb.mv_sp--;
    if (_sb.gfx_ready) sgl_pop_matrix();
}

static inline void rlLoadIdentity(void) {
    _sb.mv_stack[_sb.mv_sp] = MatrixIdentity();
    if (_sb.gfx_ready) sgl_load_identity();
}

static inline void rlTranslatef(float x, float y, float z) {
    Matrix t = MatrixIdentity();
    t.m12 = x; t.m13 = y; t.m14 = z;
    _sb.mv_stack[_sb.mv_sp] = _sb_mat_mul(_sb.mv_stack[_sb.mv_sp], t);
    if (_sb.gfx_ready) sgl_translate(x, y, z);
}

static inline void rlRotatef(float angle_deg, float x, float y, float z) {
    float rad = angle_deg * DEG2RAD;
    float len = sqrtf(x * x + y * y + z * z);
    if (len > 1e-6f) { x /= len; y /= len; z /= len; }
    float c = cosf(rad), s = sinf(rad), t = 1.0f - c;
    Matrix r = {
        x*x*t + c,   x*y*t - z*s, x*z*t + y*s, 0.0f,
        y*x*t + z*s, y*y*t + c,   y*z*t - x*s, 0.0f,
        z*x*t - y*s, z*y*t + x*s, z*z*t + c,   0.0f,
        0.0f,        0.0f,        0.0f,        1.0f
    };
    _sb.mv_stack[_sb.mv_sp] = _sb_mat_mul(_sb.mv_stack[_sb.mv_sp], r);
    if (_sb.gfx_ready) sgl_rotate(rad, x, y, z);
}

static inline void rlScalef(float x, float y, float z) {
    Matrix sc = MatrixIdentity();
    sc.m0 = x; sc.m5 = y; sc.m10 = z;
    _sb.mv_stack[_sb.mv_sp] = _sb_mat_mul(_sb.mv_stack[_sb.mv_sp], sc);
    if (_sb.gfx_ready) sgl_scale(x, y, z);
}

static inline void rlMultMatrixf(const float *m16) {
    Matrix m;
    memcpy(&m.m0, m16, sizeof(Matrix));
    _sb.mv_stack[_sb.mv_sp] = _sb_mat_mul(_sb.mv_stack[_sb.mv_sp], m);
    if (_sb.gfx_ready) sgl_mult_transpose_matrix(m16);
}

static inline Matrix rlGetMatrixModelview(void) {
    return _sb.mv_stack[_sb.mv_sp];
}

static inline void rlOrtho(double l, double r, double b, double t, double n, double f) {
    if (_sb.gfx_ready) {
        sgl_matrix_mode_projection();
        sgl_ortho((float)l, (float)r, (float)b, (float)t, (float)n, (float)f);
        sgl_matrix_mode_modelview();
    }
}

static inline void rlSetMatrixProjection(Matrix proj) {
    if (_sb.gfx_ready) {
        float m16[16];
        memcpy(m16, &proj, sizeof(m16));
        sgl_matrix_mode_projection();
        sgl_load_transpose_matrix(m16);
        sgl_matrix_mode_modelview();
    }
}

// ---- Render Targets & Draw Pass Management -------------------------------

static inline Texture2D LoadTextureFromImage(Image image);

static inline void _sb_flush_active_rt(void) {
    if (!_sb.gfx_ready || !_sb.in_rt || _sb.active_rt.id == 0) return;
    sg_pass_action pa = {
        .colors[0] = { .load_action = SG_LOADACTION_LOAD }
    };
    sg_begin_pass(&(sg_pass){
        .action = pa,
        .attachments = { .colors[0] = _sb.active_rt.color_att_view }
    });
    sgl_context_draw(_sb.active_rt.sgl_ctx);
    sg_end_pass();
    // Re-prepare context for any further draws in the same frame
    sgl_defaults();
    sgl_load_pipeline(_sb.active_rt.alpha_pip);
    sgl_matrix_mode_projection();
    sgl_ortho(0.0f, (float)_sb.active_rt.texture.width, (float)_sb.active_rt.texture.height, 0.0f, -1.0f, 1.0f);
    sgl_matrix_mode_modelview();
    float m16[16];
    memcpy(m16, &_sb.mv_stack[_sb.mv_sp], sizeof(m16));
    sgl_load_transpose_matrix(m16);
}

static inline void rlDrawRenderBatchActive(void) {
    if (_sb.in_rt) {
        _sb_flush_active_rt();
    }
}

static inline RenderTexture2D LoadRenderTexture(int w, int h) {
    RenderTexture2D rt = { 0 };
    if (!_sb.gfx_ready || w <= 0 || h <= 0) return rt;

    sg_image img = sg_make_image(&(sg_image_desc){
        .usage.color_attachment = true,
        .width = w,
        .height = h,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .sample_count = 1
    });
    sg_view att_view = sg_make_view(&(sg_view_desc){
        .color_attachment.image = img
    });
    sg_view tex_view = sg_make_view(&(sg_view_desc){
        .texture.image = img
    });
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_LINEAR,
        .mag_filter = SG_FILTER_LINEAR,
        .wrap_u = SG_WRAP_CLAMP_TO_EDGE,
        .wrap_v = SG_WRAP_CLAMP_TO_EDGE
    });

    sgl_context ctx = sgl_make_context(&(sgl_context_desc_t){
        .max_vertices = 262144,
        .max_commands = 16384,
        .color_format = SG_PIXELFORMAT_RGBA8,
        .depth_format = SG_PIXELFORMAT_NONE,
        .sample_count = 1
    });

    sgl_context prev = sgl_get_context();
    sgl_set_context(ctx);
    sgl_pipeline pip = sgl_make_pipeline(&(sg_pipeline_desc){
        .colors[0] = {
            .write_mask = SG_COLORMASK_RGBA,
            .blend = {
                .enabled = true,
                .src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA,
                .dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                .src_factor_alpha = SG_BLENDFACTOR_ONE,
                .dst_factor_alpha = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA
            }
        }
    });
    sgl_pipeline opip = sgl_make_pipeline(&(sg_pipeline_desc){
        .colors[0] = {
            .write_mask = SG_COLORMASK_RGBA,
            .blend = { .enabled = false }
        }
    });
    sgl_set_context(prev);

    rt.id = img.id;
    rt.color_att_view = att_view;
    rt.sgl_ctx = ctx;
    rt.alpha_pip = pip;
    rt.opaque_pip = opip;
    rt.texture = (Texture2D){
        .id = img.id,
        .width = w,
        .height = h,
        .mipmaps = 1,
        .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8,
        .sg_img = img,
        .sg_tex_view = tex_view,
        .sg_smp = smp,
        .is_rt = true
    };
    return rt;
}

static inline void UnloadRenderTexture(RenderTexture2D rt) {
    if (!_sb.gfx_ready || rt.id == 0) return;
    sgl_destroy_pipeline(rt.opaque_pip);
    sgl_destroy_pipeline(rt.alpha_pip);
    sgl_destroy_context(rt.sgl_ctx);
    sg_destroy_view(rt.color_att_view);
    sg_destroy_view(rt.texture.sg_tex_view);
    sg_destroy_sampler(rt.texture.sg_smp);
    sg_destroy_image(rt.texture.sg_img);
}

static inline void BeginTextureMode(RenderTexture2D rt) {
    if (!_sb.gfx_ready || rt.id == 0) return;
    _sb.in_rt = true;
    _sb.active_rt = rt;
    _sb.mv_sp = 0;
    _sb.mv_stack[0] = MatrixIdentity();
    sgl_set_context(rt.sgl_ctx);
    sgl_defaults();
    sgl_load_pipeline(rt.alpha_pip);
    sgl_matrix_mode_projection();
    sgl_ortho(0.0f, (float)rt.texture.width, (float)rt.texture.height, 0.0f, -1.0f, 1.0f);
    sgl_matrix_mode_modelview();
    sgl_load_identity();
}

static inline void EndTextureMode(void) {
    if (!_sb.gfx_ready || !_sb.in_rt) return;
    sg_pass_action pa = {
        .colors[0] = { .load_action = SG_LOADACTION_LOAD }
    };
    sg_begin_pass(&(sg_pass){
        .action = pa,
        .attachments = { .colors[0] = _sb.active_rt.color_att_view }
    });
    sgl_context_draw(_sb.active_rt.sgl_ctx);
    sg_end_pass();
    _sb.in_rt = false;
    sgl_set_context(SGL_DEFAULT_CONTEXT);
}

static inline void BeginDrawing(void) {
    if (!_sb.gfx_ready) return;
    _sb.in_drawing = true;
    sgl_set_context(SGL_DEFAULT_CONTEXT);
    sgl_defaults();
    sgl_load_pipeline(_sb.default_alpha_pip);
    sgl_matrix_mode_projection();
    sgl_ortho(0.0f, (float)sapp_width(), (float)sapp_height(), 0.0f, -1.0f, 1.0f);
    sgl_matrix_mode_modelview();
    sgl_load_identity();
}

static inline void EndDrawing(void) {
    if (!_sb.gfx_ready || !_sb.in_drawing) return;
    sg_pass_action pa = {
        .colors[0] = {
            .load_action = SG_LOADACTION_CLEAR,
            .clear_value = { 0.0f, 0.0f, 0.0f, 1.0f }
        }
    };
    sg_begin_pass(&(sg_pass){ .action = pa, .swapchain = sglue_swapchain() });
    sgl_draw();
    sg_end_pass();
    sg_commit();
    _sb.in_drawing = false;
}

static inline void ClearBackground(Color c) {
    if (!_sb.gfx_ready || (!_sb.in_rt && !_sb.in_drawing)) return;
    float cw = (float)GetScreenWidth();
    float ch = (float)GetScreenHeight();
    sgl_push_matrix();
    sgl_load_identity();
    sgl_push_pipeline();
    sgl_load_pipeline(_sb.in_rt ? _sb.active_rt.opaque_pip : _sb.default_opaque_pip);
    sgl_begin_quads();
    sgl_c4b(c.r, c.g, c.b, c.a);
    sgl_v2f(0.0f, 0.0f);
    sgl_v2f(cw,   0.0f);
    sgl_v2f(cw,   ch);
    sgl_v2f(0.0f, ch);
    sgl_end();
    sgl_pop_pipeline();
    sgl_pop_matrix();
}

// ---- 2D Drawing Primitives -----------------------------------------------

static inline void DrawPixelV(Vector2 p, Color c) {
    if (!_sb.gfx_ready) return;
    sgl_begin_quads();
    sgl_c4b(c.r, c.g, c.b, c.a);
    sgl_v2f(p.x,        p.y);
    sgl_v2f(p.x + 1.0f, p.y);
    sgl_v2f(p.x + 1.0f, p.y + 1.0f);
    sgl_v2f(p.x,        p.y + 1.0f);
    sgl_end();
}

static inline void DrawLineEx(Vector2 start, Vector2 end, float thick, Color c) {
    if (!_sb.gfx_ready) return;
    float dx = end.x - start.x;
    float dy = end.y - start.y;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 1e-4f) {
        DrawPixelV(start, c);
        return;
    }
    float half = (thick < 0.75f ? 0.75f : thick) * 0.5f;
    float nx = (-dy / len) * half;
    float ny = ( dx / len) * half;
    sgl_begin_quads();
    sgl_c4b(c.r, c.g, c.b, c.a);
    sgl_v2f(start.x + nx, start.y + ny);
    sgl_v2f(end.x   + nx, end.y   + ny);
    sgl_v2f(end.x   - nx, end.y   - ny);
    sgl_v2f(start.x - nx, start.y - ny);
    sgl_end();
}

static inline void DrawRectangleRec(Rectangle rec, Color c) {
    if (!_sb.gfx_ready) return;
    sgl_begin_quads();
    sgl_c4b(c.r, c.g, c.b, c.a);
    sgl_v2f(rec.x,              rec.y);
    sgl_v2f(rec.x + rec.width,  rec.y);
    sgl_v2f(rec.x + rec.width,  rec.y + rec.height);
    sgl_v2f(rec.x,              rec.y + rec.height);
    sgl_end();
}

static inline void DrawRectangleLines(int x, int y, int w, int h, Color c) {
    if (!_sb.gfx_ready) return;
    float fx = (float)x, fy = (float)y, fw = (float)w, fh = (float)h;
    sgl_begin_line_strip();
    sgl_c4b(c.r, c.g, c.b, c.a);
    sgl_v2f(fx,      fy);
    sgl_v2f(fx + fw, fy);
    sgl_v2f(fx + fw, fy + fh);
    sgl_v2f(fx,      fy + fh);
    sgl_v2f(fx,      fy);
    sgl_end();
}

static inline void DrawTriangle(Vector2 v1, Vector2 v2, Vector2 v3, Color c) {
    if (!_sb.gfx_ready) return;
    sgl_begin_triangles();
    sgl_c4b(c.r, c.g, c.b, c.a);
    sgl_v2f(v1.x, v1.y);
    sgl_v2f(v2.x, v2.y);
    sgl_v2f(v3.x, v3.y);
    sgl_end();
}

static inline void DrawEllipse(int cx, int cy, float rx, float ry, Color c) {
    if (!_sb.gfx_ready || rx <= 0.0f || ry <= 0.0f) return;
    const int segs = 36;
    float fcx = (float)cx, fcy = (float)cy;
    sgl_begin_triangles();
    sgl_c4b(c.r, c.g, c.b, c.a);
    for (int i = 0; i < segs; i++) {
        float a0 = (float)i * (2.0f * PI / (float)segs);
        float a1 = (float)(i + 1) * (2.0f * PI / (float)segs);
        sgl_v2f(fcx, fcy);
        sgl_v2f(fcx + cosf(a0) * rx, fcy + sinf(a0) * ry);
        sgl_v2f(fcx + cosf(a1) * rx, fcy + sinf(a1) * ry);
    }
    sgl_end();
}

static inline void DrawEllipseLines(int cx, int cy, float rx, float ry, Color c) {
    if (!_sb.gfx_ready || rx <= 0.0f || ry <= 0.0f) return;
    const int segs = 36;
    float fcx = (float)cx, fcy = (float)cy;
    sgl_begin_line_strip();
    sgl_c4b(c.r, c.g, c.b, c.a);
    for (int i = 0; i <= segs; i++) {
        float a = (float)i * (2.0f * PI / (float)segs);
        sgl_v2f(fcx + cosf(a) * rx, fcy + sinf(a) * ry);
    }
    sgl_end();
}

static inline void DrawCircleV(Vector2 center, float radius, Color c) {
    DrawEllipse((int)center.x, (int)center.y, radius, radius, c);
}

static inline void DrawCircleSector(Vector2 center, float radius, float startAngle, float endAngle, int segs, Color c) {
    if (!_sb.gfx_ready || radius <= 0.0f || segs <= 0) return;
    sgl_begin_triangles();
    sgl_c4b(c.r, c.g, c.b, c.a);
    for (int i = 0; i < segs; i++) {
        float a0 = (startAngle + (endAngle - startAngle) * ((float)i / (float)segs)) * DEG2RAD;
        float a1 = (startAngle + (endAngle - startAngle) * ((float)(i + 1) / (float)segs)) * DEG2RAD;
        sgl_v2f(center.x, center.y);
        sgl_v2f(center.x + cosf(a0) * radius, center.y + sinf(a0) * radius);
        sgl_v2f(center.x + cosf(a1) * radius, center.y + sinf(a1) * radius);
    }
    sgl_end();
}

static inline void DrawRing(Vector2 center, float rIn, float rOut, float startAngle, float endAngle, int segs, Color c) {
    if (!_sb.gfx_ready || segs <= 0) return;
    if (rIn < 0.0f) rIn = 0.0f;
    sgl_begin_quads();
    sgl_c4b(c.r, c.g, c.b, c.a);
    for (int i = 0; i < segs; i++) {
        float a0 = (startAngle + (endAngle - startAngle) * ((float)i / (float)segs)) * DEG2RAD;
        float a1 = (startAngle + (endAngle - startAngle) * ((float)(i + 1) / (float)segs)) * DEG2RAD;
        sgl_v2f(center.x + cosf(a0) * rIn,  center.y + sinf(a0) * rIn);
        sgl_v2f(center.x + cosf(a0) * rOut, center.y + sinf(a0) * rOut);
        sgl_v2f(center.x + cosf(a1) * rOut, center.y + sinf(a1) * rOut);
        sgl_v2f(center.x + cosf(a1) * rIn,  center.y + sinf(a1) * rIn);
    }
    sgl_end();
}

// ---- 3D Drawing Primitives -----------------------------------------------

static inline void DrawLine3D(Vector3 a, Vector3 b, Color c) {
    if (!_sb.gfx_ready) return;
    sgl_begin_lines();
    sgl_c4b(c.r, c.g, c.b, c.a);
    sgl_v3f(a.x, a.y, a.z);
    sgl_v3f(b.x, b.y, b.z);
    sgl_end();
}

static inline void DrawCube(Vector3 pos, float w, float h, float d, Color c) {
    if (!_sb.gfx_ready) return;
    float hx = w * 0.5f, hy = h * 0.5f, hz = d * 0.5f;
    float x0 = pos.x - hx, x1 = pos.x + hx;
    float y0 = pos.y - hy, y1 = pos.y + hy;
    float z0 = pos.z - hz, z1 = pos.z + hz;
    sgl_begin_quads();
    sgl_c4b(c.r, c.g, c.b, c.a);
    sgl_v3f(x0,y0,z1); sgl_v3f(x1,y0,z1); sgl_v3f(x1,y1,z1); sgl_v3f(x0,y1,z1);
    sgl_v3f(x1,y0,z0); sgl_v3f(x0,y0,z0); sgl_v3f(x0,y1,z0); sgl_v3f(x1,y1,z0);
    sgl_v3f(x0,y1,z0); sgl_v3f(x0,y1,z1); sgl_v3f(x1,y1,z1); sgl_v3f(x1,y1,z0);
    sgl_v3f(x0,y0,z0); sgl_v3f(x1,y0,z0); sgl_v3f(x1,y0,z1); sgl_v3f(x0,y0,z1);
    sgl_v3f(x1,y0,z1); sgl_v3f(x1,y0,z0); sgl_v3f(x1,y1,z0); sgl_v3f(x1,y1,z1);
    sgl_v3f(x0,y0,z0); sgl_v3f(x0,y0,z1); sgl_v3f(x0,y1,z1); sgl_v3f(x0,y1,z0);
    sgl_end();
}

static inline void DrawCubeWires(Vector3 pos, float w, float h, float d, Color c) {
    if (!_sb.gfx_ready) return;
    float hx = w * 0.5f, hy = h * 0.5f, hz = d * 0.5f;
    float x0 = pos.x - hx, x1 = pos.x + hx;
    float y0 = pos.y - hy, y1 = pos.y + hy;
    float z0 = pos.z - hz, z1 = pos.z + hz;
    sgl_begin_lines();
    sgl_c4b(c.r, c.g, c.b, c.a);
    sgl_v3f(x0,y0,z0); sgl_v3f(x1,y0,z0); sgl_v3f(x1,y0,z0); sgl_v3f(x1,y1,z0);
    sgl_v3f(x1,y1,z0); sgl_v3f(x0,y1,z0); sgl_v3f(x0,y1,z0); sgl_v3f(x0,y0,z0);
    sgl_v3f(x0,y0,z1); sgl_v3f(x1,y0,z1); sgl_v3f(x1,y0,z1); sgl_v3f(x1,y1,z1);
    sgl_v3f(x1,y1,z1); sgl_v3f(x0,y1,z1); sgl_v3f(x0,y1,z1); sgl_v3f(x0,y0,z1);
    sgl_v3f(x0,y0,z0); sgl_v3f(x0,y0,z1); sgl_v3f(x1,y0,z0); sgl_v3f(x1,y0,z1);
    sgl_v3f(x1,y1,z0); sgl_v3f(x1,y1,z1); sgl_v3f(x0,y1,z0); sgl_v3f(x0,y1,z1);
    sgl_end();
}

static inline void DrawSphere(Vector3 center, float radius, Color c) {
    if (!_sb.gfx_ready || radius <= 0.0f) return;
    const int rings = 12, slices = 16;
    sgl_begin_quads();
    sgl_c4b(c.r, c.g, c.b, c.a);
    for (int i = 0; i < rings; i++) {
        float phi0 = -PI * 0.5f + PI * ((float)i / (float)rings);
        float phi1 = -PI * 0.5f + PI * ((float)(i + 1) / (float)rings);
        for (int j = 0; j < slices; j++) {
            float th0 = 2.0f * PI * ((float)j / (float)slices);
            float th1 = 2.0f * PI * ((float)(j + 1) / (float)slices);
            sgl_v3f(center.x + radius * cosf(phi0) * cosf(th0), center.y + radius * sinf(phi0), center.z + radius * cosf(phi0) * sinf(th0));
            sgl_v3f(center.x + radius * cosf(phi0) * cosf(th1), center.y + radius * sinf(phi0), center.z + radius * cosf(phi0) * sinf(th1));
            sgl_v3f(center.x + radius * cosf(phi1) * cosf(th1), center.y + radius * sinf(phi1), center.z + radius * cosf(phi1) * sinf(th1));
            sgl_v3f(center.x + radius * cosf(phi1) * cosf(th0), center.y + radius * sinf(phi1), center.z + radius * cosf(phi1) * sinf(th0));
        }
    }
    sgl_end();
}

static inline void DrawSphereWires(Vector3 center, float radius, int rings, int slices, Color c) {
    if (!_sb.gfx_ready || radius <= 0.0f || rings < 2 || slices < 3) return;
    sgl_begin_lines();
    sgl_c4b(c.r, c.g, c.b, c.a);
    for (int i = 0; i < rings; i++) {
        float phi0 = -PI * 0.5f + PI * ((float)i / (float)rings);
        float phi1 = -PI * 0.5f + PI * ((float)(i + 1) / (float)rings);
        for (int j = 0; j < slices; j++) {
            float th0 = 2.0f * PI * ((float)j / (float)slices);
            float th1 = 2.0f * PI * ((float)(j + 1) / (float)slices);
            float x0 = center.x + radius * cosf(phi0) * cosf(th0);
            float y0 = center.y + radius * sinf(phi0);
            float z0 = center.z + radius * cosf(phi0) * sinf(th0);
            float x1 = center.x + radius * cosf(phi0) * cosf(th1);
            float z1 = center.z + radius * cosf(phi0) * sinf(th1);
            float x2 = center.x + radius * cosf(phi1) * cosf(th0);
            float y2 = center.y + radius * sinf(phi1);
            float z2 = center.z + radius * cosf(phi1) * sinf(th0);
            sgl_v3f(x0, y0, z0); sgl_v3f(x1, y0, z1);
            sgl_v3f(x0, y0, z0); sgl_v3f(x2, y2, z2);
        }
    }
    sgl_end();
}

// ---- Images, Textures & PNG Export ---------------------------------------

static inline Image GenImageColor(int w, int h, Color c) {
    Image img = { 0 };
    if (w <= 0 || h <= 0) return img;
    Color *data = (Color *)malloc((size_t)w * (size_t)h * sizeof(Color));
    if (!data) return img;
    for (int i = 0; i < w * h; i++) data[i] = c;
    img.data = data;
    img.width = w;
    img.height = h;
    img.mipmaps = 1;
    img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    return img;
}

static inline Image LoadImage(const char *fileName) {
    Image img = { 0 };
    int w = 0, h = 0, comp = 0;
    unsigned char *raw = stbi_load(fileName, &w, &h, &comp, 4);
    if (!raw) return img;
    img.data = raw;
    img.width = w;
    img.height = h;
    img.mipmaps = 1;
    img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    return img;
}

static inline void UnloadImage(Image img) {
    free(img.data);
}

static inline Image ImageCopy(Image src) {
    Image dst = { 0 };
    if (!src.data || src.width <= 0 || src.height <= 0) return dst;
    size_t bpp = (src.format == PIXELFORMAT_UNCOMPRESSED_GRAYSCALE) ? 1 : 4;
    size_t bytes = (size_t)src.width * (size_t)src.height * bpp;
    dst = src;
    dst.data = malloc(bytes);
    if (dst.data) memcpy(dst.data, src.data, bytes);
    return dst;
}

static inline void ImageFormat(Image *img, int newFormat) {
    if (!img || !img->data || img->format == newFormat) return;
    if (img->format == PIXELFORMAT_UNCOMPRESSED_GRAYSCALE &&
        newFormat == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) {
        int n = img->width * img->height;
        const unsigned char *g = (const unsigned char *)img->data;
        unsigned char *rgba = (unsigned char *)malloc((size_t)n * 4);
        if (!rgba) return;
        for (int i = 0; i < n; i++) {
            rgba[i * 4 + 0] = 255;
            rgba[i * 4 + 1] = 255;
            rgba[i * 4 + 2] = 255;
            rgba[i * 4 + 3] = g[i];
        }
        free(img->data);
        img->data = rgba;
        img->format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    }
}

static inline void ImageFlipVertical(Image *img) {
    if (!img || !img->data || img->height <= 1) return;
    size_t bpp = (img->format == PIXELFORMAT_UNCOMPRESSED_GRAYSCALE) ? 1 : 4;
    size_t row_bytes = (size_t)img->width * bpp;
    unsigned char *tmp = (unsigned char *)malloc(row_bytes);
    if (!tmp) return;
    unsigned char *base = (unsigned char *)img->data;
    for (int y = 0; y < img->height / 2; y++) {
        unsigned char *top = base + (size_t)y * row_bytes;
        unsigned char *bot = base + (size_t)(img->height - 1 - y) * row_bytes;
        memcpy(tmp, top, row_bytes);
        memcpy(top, bot, row_bytes);
        memcpy(bot, tmp, row_bytes);
    }
    free(tmp);
}

static inline void ImageResize(Image *img, int newW, int newH) {
    if (!img || !img->data || newW <= 0 || newH <= 0) return;
    ImageFormat(img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    unsigned char *dst = (unsigned char *)malloc((size_t)newW * (size_t)newH * 4);
    if (!dst) return;
    const unsigned char *src = (const unsigned char *)img->data;
    for (int y = 0; y < newH; y++) {
        int sy = (y * img->height) / newH;
        for (int x = 0; x < newW; x++) {
            int sx = (x * img->width) / newW;
            const unsigned char *sp = src + ((size_t)sy * (size_t)img->width + (size_t)sx) * 4;
            unsigned char *dp = dst + ((size_t)y * (size_t)newW + (size_t)x) * 4;
            dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2]; dp[3] = sp[3];
        }
    }
    free(img->data);
    img->data = dst;
    img->width = newW;
    img->height = newH;
}

static inline Color *LoadImageColors(Image img) {
    if (!img.data || img.width <= 0 || img.height <= 0) return NULL;
    Image tmp = ImageCopy(img);
    ImageFormat(&tmp, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return (Color *)tmp.data;
}

static inline void UnloadImageColors(Color *colors) {
    free(colors);
}

static inline Texture2D LoadTextureFromImage(Image img) {
    Texture2D tex = { 0 };
    if (!_sb.gfx_ready || !img.data || img.width <= 0 || img.height <= 0) return tex;
    Image rgba = ImageCopy(img);
    ImageFormat(&rgba, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    sg_image simg = sg_make_image(&(sg_image_desc){
        .width = rgba.width,
        .height = rgba.height,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data = { .ptr = rgba.data, .size = (size_t)rgba.width * (size_t)rgba.height * 4 }
    });
    sg_view view = sg_make_view(&(sg_view_desc){ .texture.image = simg });
    sg_sampler smp = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_NEAREST,
        .mag_filter = SG_FILTER_NEAREST,
        .wrap_u = SG_WRAP_CLAMP_TO_EDGE,
        .wrap_v = SG_WRAP_CLAMP_TO_EDGE
    });
    UnloadImage(rgba);
    tex.id = simg.id;
    tex.width = img.width;
    tex.height = img.height;
    tex.mipmaps = 1;
    tex.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    tex.sg_img = simg;
    tex.sg_tex_view = view;
    tex.sg_smp = smp;
    return tex;
}

static inline void UpdateTexture(Texture2D tex, const void *pixels_data) {
    if (!_sb.gfx_ready || tex.id == 0 || !pixels_data) return;
    sg_gl_image_info info = sg_gl_query_image_info(tex.sg_img);
    GLuint gl_tex = info.tex[info.active_slot];
    glBindTexture(GL_TEXTURE_2D, gl_tex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, tex.width, tex.height, GL_RGBA, GL_UNSIGNED_BYTE, pixels_data);
    glBindTexture(GL_TEXTURE_2D, 0);
}

static inline void SetTextureFilter(Texture2D tex, int filter) {
    (void)tex;
    (void)filter;
}

static inline void UnloadTexture(Texture2D tex) {
    if (!_sb.gfx_ready || tex.id == 0 || tex.is_rt) return;
    sg_destroy_view(tex.sg_tex_view);
    sg_destroy_sampler(tex.sg_smp);
    sg_destroy_image(tex.sg_img);
}

static inline Image LoadImageFromTexture(Texture2D tex) {
    Image img = { 0 };
    if (!_sb.gfx_ready || tex.id == 0 || tex.width <= 0 || tex.height <= 0) return img;
    unsigned char *buf = (unsigned char *)malloc((size_t)tex.width * (size_t)tex.height * 4);
    if (!buf) return img;
    sg_gl_image_info info = sg_gl_query_image_info(tex.sg_img);
    GLuint gl_tex = info.tex[info.active_slot];
#ifdef __EMSCRIPTEN__
    GLint prev_fbo = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prev_fbo);
    GLuint fbo = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gl_tex, 0);
    glReadPixels(0, 0, tex.width, tex.height, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)prev_fbo);
    glDeleteFramebuffers(1, &fbo);
#else
    glBindTexture(GL_TEXTURE_2D, gl_tex);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    glBindTexture(GL_TEXTURE_2D, 0);
#endif
    img.data = buf;
    img.width = tex.width;
    img.height = tex.height;
    img.mipmaps = 1;
    img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    return img;
}

static inline bool ExportImage(Image img, const char *fileName) {
    if (!img.data || !fileName) return false;
    Image tmp = ImageCopy(img);
    ImageFormat(&tmp, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    int ok = stbi_write_png(fileName, tmp.width, tmp.height, 4, tmp.data, tmp.width * 4);
    UnloadImage(tmp);
    return ok != 0;
}

static inline void TakeScreenshot(const char *fileName) {
    if (!_sb.gfx_ready || !fileName) return;
    int w = sapp_width(), h = sapp_height();
    unsigned char *buf = (unsigned char *)malloc((size_t)w * (size_t)h * 4);
    if (!buf) return;
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, buf);
    Image img = { .data = buf, .width = w, .height = h, .mipmaps = 1, .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    ImageFlipVertical(&img);
    stbi_write_png(fileName, w, h, 4, img.data, w * 4);
    free(buf);
}

static inline void DrawTexturePro(Texture2D tex, Rectangle src, Rectangle dst, Vector2 origin, float rotation, Color tint) {
    if (!_sb.gfx_ready || tex.id == 0 || tex.width <= 0 || tex.height <= 0) return;
    float tw = (float)tex.width, th = (float)tex.height;
    float u0 = src.x / tw;
    float u1 = (src.x + src.width) / tw;
    float v0, v1;
    if (src.height < 0.0f) {
        v0 = 1.0f - src.y / th;
        v1 = 1.0f - (src.y - src.height) / th;
    } else {
        v0 = src.y / th;
        v1 = (src.y + src.height) / th;
    }

    sgl_push_matrix();
    sgl_translate(dst.x, dst.y, 0.0f);
    if (rotation != 0.0f) sgl_rotate(rotation * DEG2RAD, 0.0f, 0.0f, 1.0f);
    sgl_translate(-origin.x, -origin.y, 0.0f);

    bool rt_blit = (tex.is_rt && !_sb.in_rt);
    if (rt_blit) {
        sgl_push_pipeline();
        sgl_load_pipeline(_sb.default_opaque_pip);
    }
    sgl_enable_texture();
    sgl_texture(tex.sg_tex_view, tex.sg_smp);
    sgl_begin_quads();
    sgl_c4b(tint.r, tint.g, tint.b, tint.a);
    sgl_v2f_t2f(0.0f,      0.0f,       u0, v0);
    sgl_v2f_t2f(dst.width, 0.0f,       u1, v0);
    sgl_v2f_t2f(dst.width, dst.height, u1, v1);
    sgl_v2f_t2f(0.0f,      dst.height, u0, v1);
    sgl_end();
    sgl_disable_texture();
    if (rt_blit) {
        sgl_pop_pipeline();
    }
    sgl_pop_matrix();
}

static inline void DrawTextureRec(Texture2D tex, Rectangle src, Vector2 pos, Color tint) {
    Rectangle dst = { pos.x, pos.y, fabsf(src.width), fabsf(src.height) };
    DrawTexturePro(tex, src, dst, (Vector2){ 0.0f, 0.0f }, 0.0f, tint);
}

static inline void DrawTexture(Texture2D tex, int x, int y, Color tint) {
    Rectangle src = { 0.0f, 0.0f, (float)tex.width, (float)tex.height };
    DrawTextureRec(tex, src, (Vector2){ (float)x, (float)y }, tint);
}

// ---- Fonts & Text --------------------------------------------------------

static inline Font GetFontDefault(void) {
    if (_sb.default_font.texture.id == 0 && _sb.gfx_ready) {
        // 8x8 white fallback pixel texture so GetFontDefault() is always valid
        Image img = GenImageColor(8, 8, WHITE);
        _sb.default_font.baseSize = 12;
        _sb.default_font.glyphCount = 0;
        _sb.default_font.texture = LoadTextureFromImage(img);
        UnloadImage(img);
    }
    return _sb.default_font;
}

static inline Image GenImageFontAtlas(const GlyphInfo *glyphs, Rectangle **recs, int glyphCount, int fontSize, int padding, int packMethod) {
    (void)packMethod;
    (void)fontSize;
    if (!glyphs || glyphCount <= 0) return (Image){ 0 };
    int pad = (padding > 0) ? padding : 1;
    int max_w = 512;
    int x = pad, y = pad, row_h = 0;
    for (int i = 0; i < glyphCount; i++) {
        int gw = glyphs[i].image.width + pad;
        int gh = glyphs[i].image.height + pad;
        if (x + gw > max_w) { x = pad; y += row_h; row_h = 0; }
        if (gh > row_h) row_h = gh;
        x += gw;
    }
    int atlas_h = y + row_h + pad;
    int pow2_h = 16;
    while (pow2_h < atlas_h) pow2_h <<= 1;

    Image atlas = GenImageColor(max_w, pow2_h, BLANK);
    Rectangle *r = (Rectangle *)calloc((size_t)glyphCount, sizeof(Rectangle));
    if (!r || !atlas.data) { free(r); UnloadImage(atlas); return (Image){ 0 }; }

    unsigned char *dst = (unsigned char *)atlas.data;
    x = pad; y = pad; row_h = 0;
    for (int i = 0; i < glyphCount; i++) {
        int gw = glyphs[i].image.width;
        int gh = glyphs[i].image.height;
        if (x + gw + pad > max_w) { x = pad; y += row_h; row_h = 0; }
        if (gh + pad > row_h) row_h = gh + pad;
        r[i] = (Rectangle){ (float)x, (float)y, (float)gw, (float)gh };

        Image tmp = ImageCopy(glyphs[i].image);
        ImageFormat(&tmp, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        if (tmp.data) {
            const unsigned char *src = (const unsigned char *)tmp.data;
            for (int row = 0; row < gh; row++) {
                memcpy(dst + ((size_t)(y + row) * (size_t)max_w + (size_t)x) * 4,
                       src + (size_t)row * (size_t)gw * 4,
                       (size_t)gw * 4);
            }
            UnloadImage(tmp);
        }
        x += gw + pad;
    }
    *recs = r;
    return atlas;
}

static inline Font LoadFontEx(const char *fileName, int fontSize, int *codepoints, int codepointCount) {
    (void)fileName; (void)fontSize; (void)codepoints; (void)codepointCount;
    return GetFontDefault();
}

static inline int _sb_find_glyph(Font font, int cp) {
    for (int i = 0; i < font.glyphCount; i++) {
        if (font.glyphs[i].value == cp) return i;
    }
    return -1;
}

static inline Vector2 MeasureTextEx(Font font, const char *text, float fontSize, float spacing) {
    if (!text || font.baseSize <= 0 || font.glyphCount <= 0) {
        return (Vector2){ text ? (float)strlen(text) * fontSize * 0.5f : 0.0f, fontSize };
    }
    float scale = fontSize / (float)font.baseSize;
    float w = 0.0f;
    for (const char *p = text; *p; p++) {
        int gi = _sb_find_glyph(font, (unsigned char)*p);
        float adv = (gi >= 0 && font.glyphs[gi].advanceX > 0) ? (float)font.glyphs[gi].advanceX : (font.baseSize * 0.5f);
        w += adv * scale + spacing;
    }
    return (Vector2){ w, fontSize };
}

static inline void DrawTextEx(Font font, const char *text, Vector2 pos, float fontSize, float spacing, Color tint) {
    if (!_sb.gfx_ready || !text || font.texture.id == 0 || font.glyphCount <= 0 || font.baseSize <= 0) return;
    float scale = fontSize / (float)font.baseSize;
    float cx = pos.x;
    for (const char *p = text; *p; p++) {
        int cp = (unsigned char)*p;
        if (cp == '\n') { cx = pos.x; pos.y += fontSize * 1.2f; continue; }
        int gi = _sb_find_glyph(font, cp);
        if (gi < 0) gi = _sb_find_glyph(font, ' ');
        if (gi < 0) { cx += fontSize * 0.5f + spacing; continue; }
        GlyphInfo g = font.glyphs[gi];
        Rectangle src = font.recs[gi];
        if (src.width > 0.0f && src.height > 0.0f) {
            Rectangle dst = {
                cx + (float)g.offsetX * scale,
                pos.y + (float)g.offsetY * scale,
                src.width * scale,
                src.height * scale
            };
            DrawTexturePro(font.texture, src, dst, (Vector2){ 0.0f, 0.0f }, 0.0f, tint);
        }
        float adv = (g.advanceX > 0) ? (float)g.advanceX : (font.baseSize * 0.5f);
        cx += adv * scale + spacing;
    }
}

// ---- Input Queries & Event Pumping ---------------------------------------

static inline int GetMouseX(void) { return (int)_sb.mouse_x; }
static inline int GetMouseY(void) { return (int)_sb.mouse_y; }
static inline float GetMouseWheelMove(void) { return _sb.mouse_wheel; }
static inline bool IsMouseButtonDown(int b) { return (b >= 0 && b < 3) ? _sb.mouse_down[b] : false; }
static inline bool IsMouseButtonPressed(int b) { return (b >= 0 && b < 3) ? _sb.mouse_pressed[b] : false; }
static inline bool IsMouseButtonReleased(int b) { return (b >= 0 && b < 3) ? _sb.mouse_released[b] : false; }
static inline bool IsKeyDown(int k) { return (k >= 0 && k < _SB_KEY_MAX) ? _sb.key_down[k] : false; }
static inline bool IsKeyPressed(int k) { return (k >= 0 && k < _SB_KEY_MAX) ? _sb.key_pressed[k] : false; }
static inline bool IsKeyReleased(int k) { return (k >= 0 && k < _SB_KEY_MAX) ? _sb.key_released[k] : false; }

static inline int GetCharPressed(void) {
    if (_sb.char_head == _sb.char_tail) return 0;
    int ch = _sb.char_q[_sb.char_head];
    _sb.char_head = (_sb.char_head + 1) % _SB_CHAR_Q_MAX;
    return ch;
}

static inline void _sb_clear_frame_inputs(void) {
    memset(_sb.mouse_pressed, 0, sizeof(_sb.mouse_pressed));
    memset(_sb.mouse_released, 0, sizeof(_sb.mouse_released));
    memset(_sb.key_pressed, 0, sizeof(_sb.key_pressed));
    memset(_sb.key_released, 0, sizeof(_sb.key_released));
    _sb.mouse_wheel = 0.0f;
}

// ---- Audio Synth (sokol_audio.h) -----------------------------------------

#ifndef PROCESSING_NO_AUDIO
#define _SB_MAX_VOICES 24

typedef struct {
    int   active;
    float freq;
    float phase1;
    float phase2;
    float phase3;
    float amp;
    float env;
    float decay1;
    float decay2;
    float env2;
    float attack;
    float pan_l;
    float pan_r;
} _SbVoice;

static bool      _sb_audio_ready = false;
static float     _sb_sample_rate = 44100.0f;
static _SbVoice  _sb_voices[_SB_MAX_VOICES];
static int       _sb_voice_rr = 0;

static void _sb_audio_cb(float *buffer, int num_frames, int num_channels) {
    float sr = (_sb_sample_rate > 1000.0f) ? _sb_sample_rate : 44100.0f;
    float dt = 1.0f / sr;
    float two_pi_dt = 2.0f * PI * dt;

    for (int f = 0; f < num_frames; f++) {
        float l = 0.0f, r = 0.0f;
        for (int vi = 0; vi < _SB_MAX_VOICES; vi++) {
            _SbVoice *v = &_sb_voices[vi];
            if (!__atomic_load_n(&v->active, __ATOMIC_ACQUIRE)) continue;

            float atk = v->attack;
            if (atk < 1.0f) {
                atk += dt / 0.002f;
                if (atk > 1.0f) atk = 1.0f;
                v->attack = atk;
            }

            float s1 = sinf(v->phase1);
            float s2 = sinf(v->phase2);
            float s3 = sinf(v->phase3);
            float sample = v->amp * atk * (v->env * (s1 + 0.10f * s3) + v->env2 * 0.28f * s2);

            l += sample * v->pan_l;
            r += sample * v->pan_r;

            v->phase1 += two_pi_dt * v->freq;
            if (v->phase1 > 2.0f * PI) v->phase1 -= 2.0f * PI;
            v->phase2 += two_pi_dt * v->freq * 2.756f;
            if (v->phase2 > 2.0f * PI) v->phase2 -= 2.0f * PI;
            v->phase3 += two_pi_dt * v->freq * 4.0f;
            if (v->phase3 > 2.0f * PI) v->phase3 -= 2.0f * PI;

            v->env  *= v->decay1;
            v->env2 *= v->decay2;
            if (v->env < 0.0002f) {
                __atomic_store_n(&v->active, 0, __ATOMIC_RELEASE);
            }
        }
        float out_l = tanhf(l * 0.72f);
        float out_r = tanhf(r * 0.72f);
        if (num_channels == 1) {
            buffer[f] = 0.5f * (out_l + out_r);
        } else {
            buffer[f * num_channels + 0] = out_l;
            buffer[f * num_channels + 1] = out_r;
            for (int c = 2; c < num_channels; c++) buffer[f * num_channels + c] = 0.0f;
        }
    }
}

static inline void InitAudioDevice(void) {
    if (_sb_audio_ready) return;
    saudio_setup(&(saudio_desc){
        .sample_rate = 44100,
        .num_channels = 2,
        .buffer_frames = 1024,
        .stream_cb = _sb_audio_cb,
        .logger.func = slog_func
    });
    _sb_audio_ready = saudio_isvalid();
    if (_sb_audio_ready && saudio_sample_rate() > 0) {
        _sb_sample_rate = (float)saudio_sample_rate();
    }
}

static inline void CloseAudioDevice(void) {
    if (!_sb_audio_ready) return;
    saudio_shutdown();
    _sb_audio_ready = false;
    memset(_sb_voices, 0, sizeof(_sb_voices));
}

static inline bool IsAudioDeviceReady(void) { return _sb_audio_ready; }

static inline void _sb_audio_tone(float freq, float amp, float dur, float pan) {
    if (!_sb_audio_ready) InitAudioDevice();
    if (!_sb_audio_ready) return;
    if (freq < 55.0f) freq = 55.0f;
    if (freq > 4000.0f) freq = 4000.0f;
    if (amp < 0.01f) amp = 0.01f;
    if (amp > 1.0f) amp = 1.0f;
    if (dur < 0.05f) dur = 0.05f;
    if (dur > 4.0f) dur = 4.0f;
    if (pan < -1.0f) pan = -1.0f;
    if (pan > 1.0f) pan = 1.0f;

    float sr = (_sb_sample_rate > 1000.0f) ? _sb_sample_rate : 44100.0f;
    int slot = _sb_voice_rr;
    _sb_voice_rr = (_sb_voice_rr + 1) % _SB_MAX_VOICES;

    _SbVoice *v = &_sb_voices[slot];
    __atomic_store_n(&v->active, 0, __ATOMIC_RELEASE);
    v->freq = freq;
    v->phase1 = 0.0f;
    v->phase2 = 0.0f;
    v->phase3 = 0.0f;
    v->amp = amp;
    v->env = 1.0f;
    v->env2 = 1.0f;
    v->decay1 = expf(-6.9f / (dur * sr));
    v->decay2 = expf(-16.0f / (dur * sr));
    v->attack = 0.0f;
    float pan_angle = (pan + 1.0f) * 0.25f * PI;
    v->pan_l = cosf(pan_angle);
    v->pan_r = sinf(pan_angle);
    __atomic_store_n(&v->active, 1, __ATOMIC_RELEASE);
}
#else
static inline void InitAudioDevice(void) {}
static inline void CloseAudioDevice(void) {}
static inline bool IsAudioDeviceReady(void) { return false; }
static inline void _sb_audio_tone(float freq, float amp, float dur, float pan) {
    (void)freq; (void)amp; (void)dur; (void)pan;
}
#endif

// ---- Minim music/sound stubs ---------------------------------------------
static inline Music LoadMusicStream(const char *f) { (void)f; return (Music){ 0 }; }
static inline void UnloadMusicStream(Music m) { (void)m; }
static inline void PlayMusicStream(Music m) { (void)m; }
static inline void StopMusicStream(Music m) { (void)m; }
static inline void PauseMusicStream(Music m) { (void)m; }
static inline void ResumeMusicStream(Music m) { (void)m; }
static inline void UpdateMusicStream(Music m) { (void)m; }
static inline bool IsMusicStreamPlaying(Music m) { (void)m; return false; }
static inline void SeekMusicStream(Music m, float pos) { (void)m; (void)pos; }
static inline float GetMusicTimeLength(Music m) { (void)m; return 0.0f; }
static inline float GetMusicTimePlayed(Music m) { (void)m; return 0.0f; }
static inline Sound LoadSound(const char *f) { (void)f; return (Sound){ 0 }; }
static inline void UnloadSound(Sound s) { (void)s; }
static inline void PlaySound(Sound s) { (void)s; }
static inline void StopSound(Sound s) { (void)s; }

static void _sb_event_cb(const sapp_event *ev) {
    if (!ev) return;
    switch (ev->type) {
        case SAPP_EVENTTYPE_MOUSE_MOVE:
            _sb.mouse_x = ev->mouse_x;
            _sb.mouse_y = ev->mouse_y;
            break;
        case SAPP_EVENTTYPE_MOUSE_DOWN:
            _sb.mouse_x = ev->mouse_x;
            _sb.mouse_y = ev->mouse_y;
            if ((int)ev->mouse_button >= 0 && (int)ev->mouse_button < 3) {
                _sb.mouse_down[ev->mouse_button] = true;
                _sb.mouse_pressed[ev->mouse_button] = true;
            }
            break;
        case SAPP_EVENTTYPE_MOUSE_UP:
            _sb.mouse_x = ev->mouse_x;
            _sb.mouse_y = ev->mouse_y;
            if ((int)ev->mouse_button >= 0 && (int)ev->mouse_button < 3) {
                _sb.mouse_down[ev->mouse_button] = false;
                _sb.mouse_released[ev->mouse_button] = true;
            }
            break;
        case SAPP_EVENTTYPE_MOUSE_SCROLL:
            _sb.mouse_wheel += ev->scroll_y;
            break;
        case SAPP_EVENTTYPE_KEY_DOWN:
#ifndef __EMSCRIPTEN__
            if (ev->key_code == SAPP_KEYCODE_ESCAPE) {
                sapp_request_quit();
            }
#endif
            if ((int)ev->key_code >= 0 && (int)ev->key_code < _SB_KEY_MAX && !ev->key_repeat) {
                _sb.key_down[ev->key_code] = true;
                _sb.key_pressed[ev->key_code] = true;
            }
            break;
        case SAPP_EVENTTYPE_KEY_UP:
            if ((int)ev->key_code >= 0 && (int)ev->key_code < _SB_KEY_MAX) {
                _sb.key_down[ev->key_code] = false;
                _sb.key_released[ev->key_code] = true;
            }
            break;
        case SAPP_EVENTTYPE_CHAR:
            if (ev->char_code > 0 && ev->char_code < 128) {
                int next = (_sb.char_tail + 1) % _SB_CHAR_Q_MAX;
                if (next != _sb.char_head) {
                    _sb.char_q[_sb.char_tail] = (int)ev->char_code;
                    _sb.char_tail = next;
                }
            }
            break;
        case SAPP_EVENTTYPE_TOUCHES_BEGAN:
            if (ev->num_touches > 0) {
                _sb.mouse_x = ev->touches[0].pos_x;
                _sb.mouse_y = ev->touches[0].pos_y;
                _sb.mouse_down[0] = true;
                _sb.mouse_pressed[0] = true;
            }
            break;
        case SAPP_EVENTTYPE_TOUCHES_MOVED:
            if (ev->num_touches > 0) {
                _sb.mouse_x = ev->touches[0].pos_x;
                _sb.mouse_y = ev->touches[0].pos_y;
            }
            break;
        case SAPP_EVENTTYPE_TOUCHES_ENDED:
        case SAPP_EVENTTYPE_TOUCHES_CANCELLED:
            if (ev->num_touches > 0) {
                _sb.mouse_x = ev->touches[0].pos_x;
                _sb.mouse_y = ev->touches[0].pos_y;
            }
            _sb.mouse_down[0] = false;
            _sb.mouse_released[0] = true;
            break;
        default:
            break;
    }
}

#endif // PROCESSING_SOKOL_BACKEND_H
