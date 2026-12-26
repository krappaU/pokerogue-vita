// SPDX-License-Identifier: AGPL-3.0-only
// Video: the picture of the game's <video> elements (js/dom.js), one at a time. The platform decodes
// the file and gives each frame as a GL texture (plat_video_*: the Vita's hardware decoder; on the
// desktop a test picture, made from the file's header). When Phaser uploads the element into its own
// texture (gl.c, texImage2D), the frame is drawn into that texture on the GPU, so nothing but this
// file and the platform's ever holds the decoder's memory.
//
// Where the decoder's memory comes from is decided at start, before vitaGL takes it (video_memory):
// <data>/video/memory.txt holds "<mode> <starts that didn't end well>". A video that crashed the
// app or gave no picture twice moves on to the next mode, the last one being no video: otherwise a
// save made before an evolution could never get past it.

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "gles.h"
#include "host.h"

static plat_video *cur;
static unsigned frame_tex;
static int frame_w, frame_h;

// ---------------------------------------------------------------- the memory mode

static int mode = -1, tries;

static void state_path(char *out, size_t n) { snprintf(out, n, "%s/video/memory.txt", g_cfg.data_dir); }

int video_memory(void) {
    if (g_cfg.no_video) return VIDEO_OFF;
    if (mode >= 0) return mode;
    mode = VIDEO_CONTIGUOUS;
    char path[600];
    state_path(path, sizeof path);
    FILE *f = fopen(path, "r");
    if (f) {
        int m, t;
        if (fscanf(f, "%d %d", &m, &t) == 2 && m >= 0 && m <= VIDEO_OFF && t >= 0) mode = m, tries = t;
        fclose(f);
    }
    if (g_cfg.video_mem >= 0) {
        if (mode != g_cfg.video_mem) tries = 0;
        mode = g_cfg.video_mem;
    } else if (tries >= 2 && mode < VIDEO_OFF) {
        mode++, tries = 0;
        host_log("[video] two videos in a row failed: %s from now on (delete video/memory.txt to try again)",
                 mode == VIDEO_OFF ? "no video" : "the decoder gets video RAM");
    }
    return mode;
}

static void state_save(int t) {
    if (t == tries) return;
    tries = t;
    char path[600];
    snprintf(path, sizeof path, "%s/video", g_cfg.data_dir);
    mkdir(path, 0777);
    state_path(path, sizeof path);
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "%d %d\n", mode, tries);
    fclose(f);
}

void video_reserve(void) {
    if (plat_video_reserve() || g_cfg.video_mem >= 0) return;
    host_log("[video] this memory can't be had: %s from the next start", mode + 1 == VIDEO_OFF ? "no video" : "video RAM");
    int m = mode;
    mode = m + 1, tries = -1;
    state_save(0);
    mode = VIDEO_OFF; // for this run: vitaGL has its share already
}

// ---------------------------------------------------------------- playback

static void close_cur(void) {
    if (!cur) return;
    plat_video_close(cur);
    cur = NULL;
    frame_tex = 0;
}

// videoFileSize(relPath) -> bytes, -1 if there is no such file in the data folder
static JSValue n_file_size(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    const char *rel = JS_ToCString(ctx, argv[0]);
    char path[1024];
    struct stat st;
    snprintf(path, sizeof path, "%s/%s", g_cfg.data_dir, rel ? rel : "");
    long long size = rel && !strstr(rel, "..") && stat(path, &st) == 0 ? (long long)st.st_size : -1;
    JS_FreeCString(ctx, rel);
    return JS_NewInt64(ctx, size);
}

// videoOpen(relPath) -> bool: starts playing the file, instead of the one before
static JSValue n_open(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    close_cur();
    if (video_memory() == VIDEO_OFF) return JS_FALSE;
    const char *rel = JS_ToCString(ctx, argv[0]);
    if (!rel || strstr(rel, "..")) {
        JS_FreeCString(ctx, rel);
        return JS_FALSE;
    }
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", g_cfg.data_dir, rel);
    JS_FreeCString(ctx, rel);
    state_save(tries + 1); // taken back in n_close or at the end: a crash leaves it
    double t0 = host_now_ms();
    cur = plat_video_open(path);
    host_log("[video] %s: %s, %.0f ms", path, cur ? "started" : "could not be started", host_now_ms() - t0);
    return JS_NewBool(ctx, cur != NULL);
}

// videoFrame() -> null: no new frame; [seconds, width, height]: a new frame, which the next upload of
// the element takes; false: the video has ended; undefined: it failed
static JSValue n_frame(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (!cur) return JS_UNDEFINED;
    double t = 0;
    glActiveTexture(GL_TEXTURE0); // the platform binds its texture; both put back as the game had them
    int r = plat_video_frame(cur, &frame_tex, &frame_w, &frame_h, &t);
    gl_restore_state();
    if (r == PLAT_VIDEO_NONE) return JS_NULL;
    if (r == PLAT_VIDEO_FRAME) {
        JSValue a = JS_NewArray(ctx);
        JS_SetPropertyUint32(ctx, a, 0, JS_NewFloat64(ctx, t));
        JS_SetPropertyUint32(ctx, a, 1, JS_NewInt32(ctx, frame_w));
        JS_SetPropertyUint32(ctx, a, 2, JS_NewInt32(ctx, frame_h));
        return a;
    }
    bool shown = frame_tex != 0;
    close_cur();
    if (r != PLAT_VIDEO_END || !shown) return JS_UNDEFINED;
    state_save(0);
    return JS_FALSE;
}

static JSValue n_pause(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (cur) plat_video_pause(cur, JS_ToBool(ctx, argv[0]) > 0);
    return JS_UNDEFINED;
}

static JSValue n_close(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    if (!cur) return JS_UNDEFINED;
    bool shown = frame_tex != 0;
    close_cur();
    if (shown) state_save(0);
    else state_save(tries > 0 ? tries - 1 : 0); // closed before its first frame: says nothing
    return JS_UNDEFINED;
}

// The frame to upload when `obj` is the <video> playing now (js/dom.js marks it with _playing).
bool video_source(JSContext *ctx, JSValueConst obj, unsigned *tex, int *w, int *h) {
    if (!cur || !frame_tex || !JS_IsObject(obj)) return false;
    JSValue v = JS_GetPropertyStr(ctx, obj, "_playing");
    bool ok = JS_IsBool(v) && JS_ToBool(ctx, v) > 0;
    JS_FreeValue(ctx, v);
    *tex = frame_tex, *w = frame_w, *h = frame_h;
    return ok;
}

void video_register(JSContext *ctx, JSValue native) {
    static const JSCFunctionListEntry funcs[] = {
        JS_CFUNC_DEF("videoFileSize", 1, n_file_size), JS_CFUNC_DEF("videoOpen", 1, n_open),
        JS_CFUNC_DEF("videoFrame", 0, n_frame),        JS_CFUNC_DEF("videoPause", 1, n_pause),
        JS_CFUNC_DEF("videoClose", 0, n_close),
    };
    JS_SetPropertyFunctionList(ctx, native, funcs, sizeof funcs / sizeof *funcs);
    JS_SetPropertyStr(ctx, native, "video", JS_NewBool(ctx, video_memory() != VIDEO_OFF));
}
