// SPDX-License-Identifier: AGPL-3.0-only
// The app's own texts in the player's language (lang/*.txt, built in by scripts/make_lang.py) and
// their drawing with a 16-pixel bitmap font.
//
// The language: the one picked in the game's settings if there was a pick (<data>/language.txt,
// written by js/lang.js, which gives the game the same one), else the console's, else English.

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define UI_LANG_DATA
#include "host.h"

static int lang;        // index into lang_codes
static char console[8]; // the console's language as one of lang_codes ("en" for any other)

static int find_lang(const char *code) {
    for (int i = 0; i < LANG_COUNT; i++)
        if (!strcmp(lang_codes[i], code)) return i;
    return -1;
}

void lang_set(const char *code) {
    int i = find_lang(code);
    lang = i < 0 ? 0 : i;
}
const char *lang_code(void) { return lang_codes[lang]; }
const char *lang_console(void) { return console; }

void lang_init(void) {
    // (config.txt lang=<code> stands in for the console's setting: a language the Vita doesn't have)
    const char *sys = g_cfg.lang ? g_cfg.lang : plat_language();
    snprintf(console, sizeof console, "%s", find_lang(sys) < 0 ? "en" : sys);
    char path[600], line[64], chosen[16] = "";
    snprintf(path, sizeof path, "%s/language.txt", g_cfg.data_dir);
    FILE *f = fopen(path, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) sscanf(line, "chosen=%15s", chosen);
        fclose(f);
    }
    lang_set(chosen[0] ? chosen : console);
    host_log("[lang] console: %s%s, picked in the game: %s; the app's texts: %s", sys, g_cfg.lang ? " (config.txt)" : "",
             chosen[0] ? chosen : "none", lang_code());
}

const char *tr(int id) { return lang_texts[lang][id]; }

int tr_find(const char *name) {
    for (int i = 0; i < T_COUNT; i++)
        if (!strcmp(text_names[i], name)) return i;
    return -1;
}

void tr_fill(char *out, size_t n, int id, const char *const *args, int nargs) {
    size_t o = 0;
    for (const char *p = tr(id); *p && o + 1 < n;) {
        if (p[0] == '{' && p[1] >= '0' && p[1] <= '9' && p[2] == '}') {
            const char *a = p[1] - '0' < nargs ? args[p[1] - '0'] : "";
            for (; *a && o + 1 < n; a++) out[o++] = *a;
            p += 3;
        } else {
            out[o++] = *p++;
        }
    }
    out[o] = 0;
}

const char *tr_fmt(char *out, size_t n, int id, ...) {
    const char *args[10];
    int nargs = 0;
    for (const char *p = lang_texts[0][id]; (p = strchr(p, '{')); p++)
        if (p[1] >= '0' && p[1] <= '9' && p[1] - '0' >= nargs) nargs = p[1] - '0' + 1;
    va_list ap;
    va_start(ap, id);
    for (int i = 0; i < nargs; i++) args[i] = va_arg(ap, const char *);
    va_end(ap);
    tr_fill(out, n, id, args, nargs);
    return out;
}

// ---------------------------------------------------------------- drawing

#define N_GLYPHS (int)(sizeof glyphs / sizeof glyphs[0])

// The next character of UTF-8 text (a bad byte reads as '?').
static unsigned next_char(const char **p) {
    const unsigned char *s = (const unsigned char *)*p;
    int more = s[0] < 0x80 ? 0 : (s[0] & 0xe0) == 0xc0 ? 1 : (s[0] & 0xf0) == 0xe0 ? 2 : (s[0] & 0xf8) == 0xf0 ? 3 : -1;
    unsigned c = more <= 0 ? s[0] : s[0] & (0x3f >> more);
    for (int i = 1; i <= more; i++) {
        if ((s[i] & 0xc0) != 0x80) more = -1;
        else c = c << 6 | (s[i] & 0x3f);
    }
    *p += more < 0 ? 1 : more + 1;
    return more < 0 ? '?' : c;
}

static int glyph(unsigned c) {
    int lo = 0, hi = N_GLYPHS - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (glyphs[mid].cp == c) return mid;
        if (glyphs[mid].cp < c) lo = mid + 1;
        else hi = mid - 1;
    }
    return '?' - ' '; // the table starts with ASCII
}

#define ZERO_WIDTH 0x200b // a place a line may break

static int advance(unsigned c) {
    if (c == ZERO_WIDTH) return 0;
    int g = glyph(c);
    return glyphs[g].dx ? 0 : glyphs[g].width;
}

int ui_text_width(const char *s, int len) {
    int w = 0;
    for (const char *end = s + (len < 0 ? (int)strlen(s) : len); s < end;) w += advance(next_char(&s));
    return w;
}

int ui_text(uint8_t *px, int W, int H, int x, int y, const char *s, int len, int scale, const uint8_t rgba[4]) {
    for (const char *end = s + (len < 0 ? (int)strlen(s) : len); s < end;) {
        unsigned c = next_char(&s);
        if (c == ZERO_WIDTH) continue;
        int g = glyph(c), gx = x + glyphs[g].dx * scale;
        for (int r = 0; r < 16 * scale; r++) {
            int py = y + r;
            unsigned row = glyphs[g].rows[r / scale];
            if (!row || py < 0 || py >= H) continue;
            for (int i = 0; i < glyphs[g].width * scale; i++)
                if (row & (0x8000 >> (i / scale)) && gx + i >= 0 && gx + i < W) memcpy(px + ((size_t)py * W + gx + i) * 4, rgba, 4);
        }
        if (!glyphs[g].dx) x += glyphs[g].width * scale;
    }
    return x;
}

// Chinese and Japanese: a line may break between any two characters, except before closing and
// after opening punctuation. (Private code points: Japanese kanji forms, make_lang.py.)
static bool cjk(unsigned c) { return (c >= 0x2e80 && c < 0xa000) || (c >= 0xe000 && c < 0xf900) || (c >= 0xff00 && c < 0xffe0); }
static bool in_list(unsigned c, const uint16_t *list) {
    while (*list && *list != c) list++;
    return *list != 0;
}
static bool may_break(unsigned before, unsigned after) {
    // 、 。 」 』 ） ， ． ： ； ？ ！ ー, small kana, ) , . : ; ? !
    static const uint16_t closing[] = {0x3001, 0x3002, 0x300d, 0x300f, 0xff09, 0xff0c, 0xff0e, 0xff1a, 0xff1b, 0xff1f, 0xff01, 0x30fc,
                                       0x3063, 0x3083, 0x3085, 0x3087, 0x30a1, 0x30a3, 0x30a5, 0x30a7, 0x30a9, 0x30c3, 0x30e3, 0x30e5,
                                       0x30e7, 0x201d, ')', ',', '.', ':', ';', '?', '!', 0};
    static const uint16_t opening[] = {0x300c, 0x300e, 0xff08, 0x201c, '(', 0};
    return (cjk(before) || cjk(after)) && !in_list(after, closing) && !in_list(before, opening);
}

int ui_wrap(const char *text, int width, ui_line *lines, int max_lines) {
    int n = 0;
    const char *p = text;
    while (n < max_lines) {
        const char *start = p, *brk = NULL, *resume = NULL; // the last place to break; where the next line goes on
        unsigned prev = 0;
        int w = 0;
        for (;;) {
            const char *at = p;
            if (!*p || *p == '\n') {
                lines[n++] = (ui_line){start, (int)(p - start)};
                break;
            }
            unsigned c = next_char(&p);
            if (c == ' ' || c == ZERO_WIDTH) brk = at, resume = p;
            else if (prev && may_break(prev, c)) brk = resume = at;
            w += advance(c);
            if (w > width && c != ' ' && at > start) {
                if (!brk) brk = resume = at; // a long word (an address)
                lines[n++] = (ui_line){start, (int)(brk - start)};
                p = resume;
                while (*p == ' ') p++;
                break;
            }
            prev = c;
        }
        if (!*p) break;
        if (*p == '\n' && lines[n - 1].s + lines[n - 1].len == p) p++;
    }
    return n;
}
