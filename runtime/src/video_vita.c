// SPDX-License-Identifier: AGPL-3.0-only
// The Vita's hardware video decoder (SceAvPlayer: H.264 in MP4). How its memory and its frames are
// handled follows what the native port of Vampire Survivors found out on the console:
//   https://github.com/Federicoilgrandebardo/vampire-survivors-vita (src/runtime.c)
//   Copyright (c) 2026 Federicoilgrandebardo, MIT License:
//   Permission is hereby granted, free of charge, to any person obtaining a copy of this software and
//   associated documentation files (the "Software"), to deal in the Software without restriction,
//   including without limitation the rights to use, copy, modify, merge, publish, distribute,
//   sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
//   furnished to do so, subject to the following conditions: The above copyright notice and this
//   permission notice shall be included in all copies or substantial portions of the Software. THE
//   SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT
//   LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
//   NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
//   DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//
// What it found: the decoder's buffers must each be the start of a memory block of their own, not a
// piece of vitaGL's pools; unmapping them while the GPU may still read a frame crashes the GPU, so
// the blocks are kept and used again; only one player at a time works. That port gives the decoder
// video RAM; contiguous main RAM is tried first here, as the game hardly uses it.

#include <malloc.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include <psp2/avplayer.h>
#include <psp2/gxm.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/sysmodule.h>
#include <vitaGL.h>

#include "host.h"

struct plat_video {
    SceAvPlayerHandle player;
    double opened; // host_now_ms
    bool started, paused, shown;
};

// ---------------------------------------------------------------- memory

static void *mem_alloc(void *p, uint32_t align, uint32_t size) {
    void *r = memalign(align, size);
    if (!r) host_log("[video] out of memory: %u KB", (unsigned)(size >> 10));
    return r;
}
static void mem_free(void *p, void *ptr) { free(ptr); }

#define MAX_BLOCKS 32
static struct { void *base; uint32_t size; bool used; } blocks[MAX_BLOCKS];
static int n_blocks;
// the player's own threads call these
static pthread_mutex_t blocks_lock = PTHREAD_MUTEX_INITIALIZER;

// A block of `len` bytes the GPU can read, NULL if there is none. Contiguous RAM asked for as vitaGL asks for
// its own, without an alignment (it comes at 1 MB): with one, 1.4.8 got nothing of 18 MB free (log358).
static void *block_new(bool video_ram, uint32_t align, uint32_t len) {
    static const struct { SceKernelMemBlockType type; bool aligned; const char *what; } ways[] = {
        {SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, true, "video RAM"},
        {SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW, false, "contiguous RAM"},
        {SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW, true, "contiguous RAM, aligned"},
        {SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_RW, false, "contiguous RAM, cached"},
    };
    if (n_blocks == MAX_BLOCKS) return NULL;
    for (int w = video_ram ? 0 : 1; w < (video_ram ? 1 : 4); w++) {
        SceKernelAllocMemBlockOpt opt = {.size = sizeof opt, .attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT, .alignment = align};
        SceUID id = sceKernelAllocMemBlock("pkr_video", ways[w].type, len, ways[w].aligned ? &opt : NULL);
        void *base = NULL;
        int r = id;
        if (id >= 0) {
            r = sceKernelGetMemBlockBase(id, &base);
            if (r >= 0 && ((uintptr_t)base & (align - 1))) r = -1; // (the base is in the log line)
            if (r >= 0) r = sceGxmMapMemory(base, len, SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE);
        }
        host_log("[video] %u KB of %s, alignment %u KB: %s 0x%08x at %p", (unsigned)(len >> 10), ways[w].what,
                 (unsigned)(align >> 10), id < 0 ? "no block" : r < 0 ? "not usable" : "ok", (unsigned)(r < 0 ? r : 0), base);
        if (r >= 0) {
            blocks[n_blocks].base = base, blocks[n_blocks].size = len, blocks[n_blocks++].used = false;
            return base;
        }
        if (id >= 0) sceKernelFreeMemBlock(id);
    }
    return NULL;
}

static void *frame_alloc_locked(uint32_t align, uint32_t size) {
    if (align < 0x40000) align = 0x40000;
    bool video_ram = video_memory() == VIDEO_VRAM;
    for (int pass = 0; pass < 2; pass++) {
        int best = -1; // the smallest free block that fits
        for (int i = 0; i < n_blocks; i++)
            if (!blocks[i].used && blocks[i].size >= size && !((uintptr_t)blocks[i].base & (align - 1)) &&
                (best < 0 || blocks[i].size < blocks[best].size))
                best = i;
        if (best >= 0) {
            blocks[best].used = true;
            return blocks[best].base;
        }
        uint32_t unit = !video_ram && align < 0x100000 ? 0x100000 : align;
        if (pass || !block_new(video_ram, unit, (size + unit - 1) & ~(unit - 1))) break;
    }
    SceKernelFreeMemorySizeInfo info = {.size = sizeof info};
    sceKernelGetFreeMemorySize(&info);
    host_log("[video] no decoder memory: %u KB asked (alignment %u KB), %d KB contiguous and %d KB video RAM free",
             (unsigned)(size >> 10), (unsigned)(align >> 10), info.size_phycont >> 10, info.size_cdram >> 10);
    return NULL;
}

// At start, right after vitaGL: the blocks the evolution's video asks for (10 MB and 768 KB, log358), so
// that whether they can be had is known, and in the log, before any video plays.
bool plat_video_reserve(void) {
    int mode = video_memory();
    if (mode == VIDEO_OFF) return true;
    bool video_ram = mode == VIDEO_VRAM;
    uint32_t unit = video_ram ? 0x40000 : 0x100000;
    return block_new(video_ram, unit, 10 << 20) && block_new(video_ram, unit, 1 << 20);
}
static void *frame_alloc(void *p, uint32_t align, uint32_t size) {
    pthread_mutex_lock(&blocks_lock);
    void *r = frame_alloc_locked(align, size);
    pthread_mutex_unlock(&blocks_lock);
    return r;
}
static void frame_free(void *p, void *ptr) {
    pthread_mutex_lock(&blocks_lock);
    for (int i = 0; i < n_blocks; i++)
        if (blocks[i].base == ptr) blocks[i].used = false;
    pthread_mutex_unlock(&blocks_lock);
}

// ---------------------------------------------------------------- playing

static void event(void *p, int32_t id, int32_t source, void *data) { host_log("[video] event %d from %d", (int)id, (int)source); }

// A GL texture whose GXM texture is pointed at the decoder's frame. Its own pixels are freed and it is
// never deleted, so vitaGL never frees the decoder's memory.
static GLuint tex;
static SceGxmTexture *gxm;

#ifdef PKR_DEBUG
static const uint8_t *last;
static int last_w, last_h;
static bool first;
bool video_first(void) {
    bool f = first;
    first = false;
    return f;
}
void video_sample(int x, int y, int *yy, int *cb, int *cr) {
    int stride = (last_w + 7) & ~7;
    const uint8_t *c = last + stride * last_h + (y / 2) * stride + (x & ~1);
    *yy = last[y * stride + x], *cb = c[0], *cr = c[1];
}
#endif

plat_video *plat_video_open(const char *path) {
    static int module; // 1 loaded, -1 failed
    if (!module) {
        int r = sceSysmoduleLoadModule(SCE_SYSMODULE_AVPLAYER);
        module = r >= 0 ? 1 : -1;
        if (r < 0) host_log("[video] the player's module: 0x%08x", (unsigned)r);
    }
    if (module < 0 && !g_cfg.video_force) return NULL;
    SceAvPlayerInitData d;
    memset(&d, 0, sizeof d);
    d.memoryReplacement.allocate = mem_alloc, d.memoryReplacement.deallocate = mem_free;
    d.memoryReplacement.allocateTexture = frame_alloc, d.memoryReplacement.deallocateTexture = frame_free;
    d.eventReplacement.eventCallback = event;
    d.basePriority = 0xa0, d.numOutputVideoFrameBuffers = 2, d.autoStart = SCE_TRUE;
    SceAvPlayerHandle h = sceAvPlayerInit(&d);
    if (!h || ((unsigned)h & 0xffff0000u) == 0x806a0000u) { // the handle is an address: may look negative
        host_log("[video] sceAvPlayerInit: 0x%08x", (unsigned)h);
        return NULL;
    }
    int r = sceAvPlayerAddSource(h, path);
    if (r < 0) {
        host_log("[video] sceAvPlayerAddSource: 0x%08x", (unsigned)r);
        sceAvPlayerClose(h);
        return NULL;
    }
    plat_video *v = calloc(1, sizeof *v);
    v->player = h;
    v->opened = host_now_ms();
    return v;
}

int plat_video_frame(plat_video *v, unsigned *out, int *w, int *h, double *t) {
    if (!sceAvPlayerIsActive(v->player)) { // it starts on its own threads
        if (v->started) return v->shown ? PLAT_VIDEO_END : PLAT_VIDEO_FAILED;
        return host_now_ms() - v->opened > 5000 ? PLAT_VIDEO_FAILED : PLAT_VIDEO_NONE;
    }
    v->started = true;
    SceAvPlayerFrameInfo f;
    if (v->paused) return PLAT_VIDEO_NONE;
    if (!sceAvPlayerGetVideoData(v->player, &f))
        return !v->shown && host_now_ms() - v->opened > 5000 ? PLAT_VIDEO_FAILED : PLAT_VIDEO_NONE;
    int fw = f.details.video.width, fh = f.details.video.height;
    if (!v->shown) host_log("[video] first frame after %.0f ms: %dx%d", host_now_ms() - v->opened, fw, fh);
#ifdef PKR_DEBUG
    if (!v->shown) first = true;
    last = f.pData, last_w = fw, last_h = fh;
#endif
    v->shown = true;
    if (!tex) {
        glGenTextures(1, &tex);
        overlay_upload(tex, NULL, 16, 16);
        gxm = vglGetGxmTexture(GL_TEXTURE_2D);
        vglFree(vglGetTexDataPointer(GL_TEXTURE_2D));
    }
    // The GPU converts to RGB as it reads.
    sceGxmTextureInitLinear(gxm, f.pData, SCE_GXM_TEXTURE_FORMAT_YVU420P2_CSC1, fw, fh, 0);
    sceGxmTextureSetMinFilter(gxm, SCE_GXM_TEXTURE_FILTER_POINT);
    sceGxmTextureSetMagFilter(gxm, SCE_GXM_TEXTURE_FILTER_POINT);
    *out = tex, *w = fw, *h = fh, *t = f.timeStamp / 1000.0;
    return PLAT_VIDEO_FRAME;
}

void plat_video_pause(plat_video *v, bool paused) {
    if (v->paused == paused) return;
    v->paused = paused;
    if (paused) sceAvPlayerPause(v->player);
    else sceAvPlayerResume(v->player);
}

void plat_video_close(plat_video *v) {
    double t0 = host_now_ms();
    sceAvPlayerStop(v->player);
    sceAvPlayerClose(v->player);
    host_log("[video] closed in %.0f ms", host_now_ms() - t0);
    free(v);
}
