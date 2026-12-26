// SPDX-License-Identifier: AGPL-3.0-only
// The desktop's stand-in for the Vita's video decoder (video_vita.c): reads the size and duration of
// an MP4 from its header and plays a test picture of that size at 15 fps: red, green, blue and white
// quarters (left to right, top to bottom), like the frames of tests/videos/quarters.mp4, with a black
// square that moves along the middle.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gles.h"
#include "host.h"

#define FPS 15

struct plat_video {
    int w, h, last;
    double duration, t, prev; // seconds; prev: host_now_ms at the last look
    bool paused;
    uint8_t *px;
};
static GLuint tex;

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static void boxes(plat_video *v, const uint8_t *p, const uint8_t *end) {
    while (end - p >= 8) {
        size_t n = be32(p);
        if (n < 8 || n > (size_t)(end - p)) return;
        const uint8_t *b = p + 8, *e = p + n;
        if (!memcmp(p + 4, "moov", 4) || !memcmp(p + 4, "trak", 4) || !memcmp(p + 4, "mdia", 4) || !memcmp(p + 4, "minf", 4) ||
            !memcmp(p + 4, "stbl", 4))
            boxes(v, b, e);
        else if (!memcmp(p + 4, "mvhd", 4) && e - b >= 20 && be32(b + 12)) v->duration = (double)be32(b + 16) / be32(b + 12);
        else if (!memcmp(p + 4, "stsd", 4) && e - b >= 44 && !memcmp(b + 12, "avc1", 4)) v->w = b[40] << 8 | b[41], v->h = b[42] << 8 | b[43];
        p = e;
    }
}

bool plat_video_reserve(void) { return true; }

plat_video *plat_video_open(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    uint8_t *d = malloc(n > 0 ? n : 1);
    size_t got = fread(d, 1, n > 0 ? n : 0, f);
    fclose(f);
    plat_video *v = calloc(1, sizeof *v);
    boxes(v, d, d + got);
    free(d);
    if (!v->w || !v->h || v->duration <= 0) {
        free(v);
        return NULL;
    }
    v->last = -1;
    v->prev = host_now_ms();
    v->px = malloc((size_t)v->w * v->h * 4);
    return v;
}

int plat_video_frame(plat_video *v, unsigned *out, int *w, int *h, double *t) {
    double now = host_now_ms();
    if (!v->paused) v->t += (now - v->prev) / 1000;
    v->prev = now;
    if (v->t >= v->duration && v->last >= 0) return PLAT_VIDEO_END;
    int n = (int)(v->t * FPS);
    if (n == v->last) return PLAT_VIDEO_NONE;
    v->last = n;
    static const uint8_t c[4][4] = {{255, 0, 0, 255}, {0, 255, 0, 255}, {0, 0, 255, 255}, {255, 255, 255, 255}};
    static const uint8_t black[4] = {0, 0, 0, 255};
    int s = v->h / 8, x0 = (int)(v->t / v->duration * (v->w - s)), y0 = (v->h - s) / 2;
    for (int y = 0; y < v->h; y++)
        for (int x = 0; x < v->w; x++)
            memcpy(v->px + ((size_t)y * v->w + x) * 4,
                   x >= x0 && x < x0 + s && y >= y0 && y < y0 + s ? black : c[(y >= v->h / 2) * 2 + (x >= v->w / 2)], 4);
    if (!tex) glGenTextures(1, &tex);
    overlay_upload(tex, v->px, v->w, v->h);
    *out = tex, *w = v->w, *h = v->h, *t = (double)n / FPS;
    return PLAT_VIDEO_FRAME;
}

void plat_video_pause(plat_video *v, bool paused) { v->paused = paused; }

void plat_video_close(plat_video *v) {
    free(v->px);
    free(v);
}
