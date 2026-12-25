// SPDX-License-Identifier: AGPL-3.0-only
// What the game's battle rules ask over and over in one frame, answered natively (src/gamefix.c sends the
// questions here, js/core.js switches it on and off): ability hooks and move effects nobody has, the
// items of a class, and the answers asked again within one enemy move choice. The game's own code still
// works everything out; it only isn't asked twice, or for nothing.

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "quickjs.h"

enum {
    B_pokemon, B_passive, B_attrs, B_hasAttr, B_getAbility, B_getPassiveAbility, B_hasPassive,
    B_battleSeedState, B_s0, B_s1, B_s2, B_c, B_COUNT
};
static const char *const b_names[B_COUNT] = {
    "pokemon", "passive", "attrs", "hasAttr", "getAbility", "getPassiveAbility", "hasPassive",
    "battleSeedState", "s0", "s1", "s2", "c",
};
static JSAtom BA[B_COUNT];
static JSPkrTable *BT;
static bool b_ready, hooks_on = true;
static unsigned st_hooks, st_skipped, st_calls, st_kept, st_random, st_attrs, st_attrs_none;

static bool b_setup(JSContext *ctx) {
    if (b_ready) return true;
    for (int i = 0; i < B_COUNT; i++) BA[i] = JS_NewAtom(ctx, b_names[i]);
    if (!BT && !(BT = JS_PkrNewTable(ctx, BA, B_COUNT))) return false;
    return b_ready = true;
}

static inline uint32_t ptr_hash(const void *p) {
    uint32_t h = (uint32_t)((uintptr_t)p >> 4) * 2654435761u;
    return h ^ h >> 15;
}

// ---------------------------------------------------------------- which classes an ability's or move's attributes have
// An ability's and a move's `attrs` are filled while the game builds them, and stay: whether one of them
// is of a class is asked once (hasAttr), and again only if the list is another one or longer or shorter.
#define MAX_NAMES 512
#define MAX_OWNERS 2048 // power of 2: ~310 abilities, ~920 moves
typedef struct {
    JSValue o, attrs; // held
    uint32_t n;
    uint32_t known[MAX_NAMES / 32], has[MAX_NAMES / 32];
} owner;
static owner **owners; // open addressing by address
static int n_owners, n_names;
static JSAtom name_atom[MAX_NAMES * 2];
static uint16_t name_no[MAX_NAMES * 2];

static int name_id(JSContext *ctx, JSAtom a) {
    for (uint32_t h = a * 2654435761u >> 16;; h++) {
        h &= MAX_NAMES * 2 - 1;
        if (name_atom[h] == a) return name_no[h];
        if (name_atom[h] == JS_ATOM_NULL) {
            if (n_names == MAX_NAMES) return -1;
            name_atom[h] = JS_DupAtom(ctx, a);
            return name_no[h] = (uint16_t)n_names++;
        }
    }
}

// What is known of o, whose list is attrs with n elements; NULL: no room.
static owner *owner_of(JSContext *ctx, JSValueConst o, JSValueConst attrs, uint32_t n) {
    if (!owners && !(owners = calloc(MAX_OWNERS, sizeof *owners))) return NULL;
    for (uint32_t h = ptr_hash(JS_VALUE_GET_PTR(o));; h++) {
        owner *w = owners[h &= MAX_OWNERS - 1];
        if (w && JS_VALUE_GET_PTR(w->o) != JS_VALUE_GET_PTR(o)) continue;
        if (!w) {
            if (n_owners >= MAX_OWNERS * 3 / 4 || !(w = calloc(1, sizeof *w))) return NULL;
            w->o = JS_DupValue(ctx, o), w->attrs = JS_DupValue(ctx, attrs), w->n = n;
            owners[h] = w, n_owners++;
        } else if (w->n != n || JS_VALUE_GET_PTR(w->attrs) != JS_VALUE_GET_PTR(attrs)) {
            JS_FreeValue(ctx, w->attrs);
            w->attrs = JS_DupValue(ctx, attrs), w->n = n;
            memset(w->known, 0, sizeof w->known);
        }
        return w;
    }
}

// Whether o (an ability or a move) has an attribute of the class called name: 1, 0; -1: an exception;
// -2: can't say (let the game's code find out).
static int has_attr(JSContext *ctx, JSValueConst o, JSValueConst name) {
    if (!JS_IsObject(o) || !JS_IsString(name)) return -2;
    JSValue attrs = JS_PkrGet(ctx, BT, o, B_attrs);
    if (JS_IsException(attrs)) return -1;
    uint32_t n;
    if (!JS_PkrElements(attrs, &n)) { JS_FreeValue(ctx, attrs); return -2; }
    if (!n) { JS_FreeValue(ctx, attrs); return 0; } // (asked of a list without any: no)
    JSAtom a = JS_ValueToAtom(ctx, name);
    int id = a == JS_ATOM_NULL ? -1 : name_id(ctx, a);
    JS_FreeAtom(ctx, a);
    owner *w = id < 0 ? NULL : owner_of(ctx, o, attrs, n);
    JS_FreeValue(ctx, attrs);
    uint32_t *known = w ? &w->known[id >> 5] : NULL, *has = w ? &w->has[id >> 5] : NULL, bit = 1u << (id & 31);
    if (w && *known & bit) return (*has & bit) != 0;
    JSValue v = JS_Invoke(ctx, o, BA[B_hasAttr], 1, &name);
    if (JS_IsException(v)) return -1;
    int r = JS_ToBool(ctx, v);
    JS_FreeValue(ctx, v);
    if (w) *known |= bit, *has = r ? *has | bit : *has & ~bit;
    return r;
}

// ---------------------------------------------------------------- the enemy's move choice
// Within one getNextMove the rules only simulate: nothing they read changes, except the battle's random
// numbers. The methods given to choiceKeep (all pure questions) are swapped on their prototypes for
// wrappers during the choice; those answer a question asked before (same `this`, same arguments; an
// options literal counts by its names and values) with the answer it got. An answer whose working out
// used random numbers isn't kept: asked again, the game would draw again.
enum { KEEP_VALUE, KEEP_LIST }; // KEEP_LIST: a list, handed out as a copy each time
#define MAX_KEPT 64
typedef struct {
    JSValue proto, wrap, orig; // orig: the method while its wrapper is in its place
    JSAtom name;
    int kind;
} kept_method;
static kept_method kept[MAX_KEPT];
static int n_kept;
static bool in_choice;

#define KEY_ARGS 3
#define OPT_MAX 10
#define MAX_ANSWERS 1024
typedef struct {
    uint32_t hash;
    int16_t method;
    int8_t argc, opt; // opt: which argument is an options literal (-1: none)
    int16_t n_opts;
    void *layout;
    JSValue self, arg[KEY_ARGS], *opts, val;
} answer;
static answer *answers;
static int n_answers;
static int16_t *answer_at; // 2 * MAX_ANSWERS places, 1-based
static JSValue c_battle, c_rnd; // the battle and Phaser.Math.RND, while a choice is made

// A Pokemon's abilities during a choice.
#define MAX_MONS 16
typedef struct { JSValue p, ability, passive; } mon; // passive: undefined if it has none that counts
static mon mons[MAX_MONS];
static int n_mons;

static uint32_t val_hash(JSValueConst v) {
    int tag = JS_VALUE_GET_TAG(v);
    if (JS_VALUE_HAS_REF_COUNT(v)) return ptr_hash(JS_VALUE_GET_PTR(v));
    if (tag == JS_TAG_INT || tag == JS_TAG_BOOL) return (uint32_t)JS_VALUE_GET_INT(v) * 2654435761u + (uint32_t)tag;
    if (JS_TAG_IS_FLOAT64(tag)) {
        double d = JS_VALUE_GET_FLOAT64(v);
        uint32_t w[2];
        memcpy(w, &d, 8);
        return (w[0] ^ w[1]) * 2654435761u;
    }
    return (uint32_t)tag * 40503u;
}

typedef struct { JSValue seed, s[4]; } random_state;
static void random_get(JSContext *ctx, random_state *r) {
    r->seed = JS_IsObject(c_battle) ? JS_PkrGet(ctx, BT, c_battle, B_battleSeedState) : JS_UNDEFINED;
    for (int i = 0; i < 4; i++) r->s[i] = JS_IsObject(c_rnd) ? JS_PkrGet(ctx, BT, c_rnd, B_s0 + i) : JS_UNDEFINED;
}
static void random_free(JSContext *ctx, random_state *r) {
    JS_FreeValue(ctx, r->seed);
    for (int i = 0; i < 4; i++) JS_FreeValue(ctx, r->s[i]);
}
static bool random_same(JSContext *ctx, random_state *r) {
    random_state now;
    random_get(ctx, &now);
    bool same = JS_IsStrictEqual(ctx, now.seed, r->seed);
    for (int i = 0; same && i < 4; i++) same = JS_IsStrictEqual(ctx, now.s[i], r->s[i]);
    random_free(ctx, &now);
    return same;
}

static JSValue hand_out(JSContext *ctx, JSValueConst v, int kind) {
    if (kind != KEEP_LIST) return JS_DupValue(ctx, v);
    uint32_t n;
    const JSValueConst *e = JS_PkrElements(v, &n);
    JSValue *c = n ? malloc(n * sizeof *c) : NULL;
    if (n && !c) return JS_ThrowOutOfMemory(ctx);
    for (uint32_t i = 0; i < n; i++) c[i] = JS_DupValue(ctx, e[i]);
    JSValue r = JS_NewArrayFrom(ctx, (int)n, c);
    free(c);
    return r;
}

static JSValue js_kept(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv, int magic, JSValueConst *data) {
    (void)data;
    const kept_method *k = &kept[magic];
    if (!in_choice || argc > KEY_ARGS || !JS_IsObject(this_val)) return JS_Call(ctx, k->orig, this_val, argc, argv);
    st_calls++;
    // the question
    JSValueConst opts[OPT_MAX];
    void *layout = NULL;
    int opt = -1, n_opts = 0;
    uint32_t h = ptr_hash(JS_VALUE_GET_PTR(this_val)) + (uint32_t)(magic * 8 + argc) * 40503u;
    for (int i = 0; i < argc; i++) {
        int n;
        if (opt < 0 && JS_IsObject(argv[i]) && (n = JS_PkrPlain(ctx, argv[i], &layout, opts, OPT_MAX)) >= 0) {
            opt = i, n_opts = n;
            h = (h ^ h >> 13) * 31 + ptr_hash(layout);
            for (int j = 0; j < n; j++) h = (h ^ h >> 13) * 31 + val_hash(opts[j]);
        } else {
            h = (h ^ h >> 13) * 31 + val_hash(argv[i]);
        }
    }
    h ^= h >> 16;
    uint32_t at = h & (2 * MAX_ANSWERS - 1);
    for (; answer_at[at]; at = (at + 1) & (2 * MAX_ANSWERS - 1)) {
        const answer *a = &answers[answer_at[at] - 1];
        if (a->hash != h || a->method != magic || a->argc != argc || a->opt != opt || a->layout != layout ||
            JS_VALUE_GET_PTR(a->self) != JS_VALUE_GET_PTR(this_val)) continue;
        bool same = true;
        for (int i = 0; same && i < argc; i++) same = i == opt || JS_PkrSame(a->arg[i], argv[i]);
        for (int j = 0; same && j < n_opts; j++) same = JS_PkrSame(a->opts[j], opts[j]);
        if (!same) continue;
        if (layout) JS_PkrFreeLayout(ctx, layout);
        st_kept++;
        return hand_out(ctx, a->val, k->kind);
    }
    // a new one: the question is noted first (the method may change the options it was given)
    answer q = {.hash = h, .method = (int16_t)magic, .argc = (int8_t)argc, .opt = (int8_t)opt, .n_opts = (int16_t)n_opts, .layout = layout};
    q.self = JS_DupValue(ctx, this_val);
    for (int i = 0; i < argc; i++) q.arg[i] = i == opt ? JS_UNDEFINED : JS_DupValue(ctx, argv[i]);
    if (n_opts && (q.opts = malloc((size_t)n_opts * sizeof *q.opts)))
        for (int j = 0; j < n_opts; j++) q.opts[j] = JS_DupValue(ctx, opts[j]);
    random_state before;
    random_get(ctx, &before);
    JSValue v = JS_Call(ctx, k->orig, this_val, argc, argv);
    bool keep = !JS_IsException(v) && in_choice && n_answers < MAX_ANSWERS && (!n_opts || q.opts);
    uint32_t n;
    if (keep && !random_same(ctx, &before)) keep = false, st_random++;
    if (keep && k->kind == KEEP_LIST && !JS_PkrElements(v, &n)) keep = false;
    random_free(ctx, &before);
    if (!keep) {
        JS_FreeValue(ctx, q.self);
        for (int i = 0; i < argc; i++) JS_FreeValue(ctx, q.arg[i]);
        for (int j = 0; q.opts && j < n_opts; j++) JS_FreeValue(ctx, q.opts[j]);
        free(q.opts);
        if (layout) JS_PkrFreeLayout(ctx, layout);
        return v;
    }
    q.val = v; // (a list: ours from here on, the caller gets a copy)
    while (answer_at[at]) at = (at + 1) & (2 * MAX_ANSWERS - 1); // answers may have been added meanwhile
    answers[n_answers] = q;
    answer_at[at] = (int16_t)++n_answers;
    return hand_out(ctx, v, k->kind);
}

// choiceKeep(prototype, name, isList): that method's answers are kept during a choice.
static JSValue js_choice_keep(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc < 3 || in_choice || n_kept == MAX_KEPT || !JS_IsObject(argv[0])) return JS_FALSE;
    JSAtom name = JS_ValueToAtom(ctx, argv[1]);
    if (name == JS_ATOM_NULL) return JS_EXCEPTION;
    for (int i = 0; i < n_kept; i++)
        if (kept[i].name == name && JS_VALUE_GET_PTR(kept[i].proto) == JS_VALUE_GET_PTR(argv[0])) {
            JS_FreeAtom(ctx, name);
            return JS_TRUE;
        }
    JSPropertyDescriptor d;
    int own = JS_GetOwnProperty(ctx, &d, argv[0], name);
    bool fits = own > 0 && !(d.flags & JS_PROP_GETSET) && d.flags & JS_PROP_WRITABLE && JS_IsFunction(ctx, d.value);
    if (own > 0) JS_FreeValue(ctx, d.value), JS_FreeValue(ctx, d.getter), JS_FreeValue(ctx, d.setter);
    if (!fits) {
        JS_FreeAtom(ctx, name);
        return own < 0 ? JS_EXCEPTION : JS_FALSE;
    }
    JSValue w = JS_NewCFunctionData(ctx, js_kept, 0, n_kept, 0, NULL);
    if (JS_IsException(w)) { JS_FreeAtom(ctx, name); return w; }
    kept[n_kept++] = (kept_method){JS_DupValue(ctx, argv[0]), w, JS_UNDEFINED, name, JS_ToBool(ctx, argv[2]) ? KEEP_LIST : KEEP_VALUE};
    return JS_TRUE;
}

// choiceBegin(currentBattle, Phaser.Math.RND) / choiceEnd().
static JSValue js_choice_begin(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (in_choice || !b_setup(ctx)) return JS_FALSE;
    if (!answers) answers = malloc(MAX_ANSWERS * sizeof *answers);
    if (!answer_at) answer_at = calloc(2 * MAX_ANSWERS, sizeof *answer_at);
    if (!answers || !answer_at) return JS_FALSE;
    c_battle = argc > 0 ? JS_DupValue(ctx, argv[0]) : JS_UNDEFINED;
    c_rnd = argc > 1 ? JS_DupValue(ctx, argv[1]) : JS_UNDEFINED;
    for (int i = 0; i < n_kept; i++) {
        kept[i].orig = JS_GetProperty(ctx, kept[i].proto, kept[i].name);
        JS_SetProperty(ctx, kept[i].proto, kept[i].name, JS_DupValue(ctx, kept[i].wrap));
    }
    in_choice = true;
    return JS_TRUE;
}
static JSValue js_choice_end(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val, (void)argc, (void)argv;
    if (!in_choice) return JS_UNDEFINED;
    in_choice = false;
    for (int i = 0; i < n_kept; i++) {
        JS_SetProperty(ctx, kept[i].proto, kept[i].name, kept[i].orig);
        kept[i].orig = JS_UNDEFINED;
    }
    for (int i = 0; i < n_answers; i++) {
        answer *a = &answers[i];
        JS_FreeValue(ctx, a->self);
        for (int j = 0; j < a->argc; j++) JS_FreeValue(ctx, a->arg[j]);
        for (int j = 0; j < a->n_opts; j++) JS_FreeValue(ctx, a->opts[j]);
        free(a->opts);
        if (a->layout) JS_PkrFreeLayout(ctx, a->layout);
        JS_FreeValue(ctx, a->val);
    }
    n_answers = 0;
    memset(answer_at, 0, 2 * MAX_ANSWERS * sizeof *answer_at);
    for (int i = 0; i < n_mons; i++) JS_FreeValue(ctx, mons[i].p), JS_FreeValue(ctx, mons[i].ability), JS_FreeValue(ctx, mons[i].passive);
    n_mons = 0;
    JS_FreeValue(ctx, c_battle), JS_FreeValue(ctx, c_rnd);
    c_battle = c_rnd = JS_UNDEFINED;
    return JS_UNDEFINED;
}

// ---------------------------------------------------------------- ability hooks
// p's ability (passive false) or passive ability; undefined: none that counts.
static JSValue ability_of(JSContext *ctx, JSValueConst p, bool passive) {
    if (in_choice)
        for (int i = 0; i < n_mons; i++)
            if (JS_VALUE_GET_PTR(mons[i].p) == JS_VALUE_GET_PTR(p)) return JS_DupValue(ctx, passive ? mons[i].passive : mons[i].ability);
    JSValue a[2] = {JS_UNDEFINED, JS_UNDEFINED};
    for (int i = in_choice ? 0 : passive; i <= (in_choice ? 1 : passive); i++) {
        if (i) {
            JSValue h = JS_Invoke(ctx, p, BA[B_hasPassive], 0, NULL);
            int has = JS_IsException(h) ? -1 : JS_ToBool(ctx, h);
            JS_FreeValue(ctx, h);
            if (!has) continue;
            a[1] = has < 0 ? JS_EXCEPTION : JS_Invoke(ctx, p, BA[B_getPassiveAbility], 0, NULL);
        } else {
            a[0] = JS_Invoke(ctx, p, BA[B_getAbility], 0, NULL);
        }
        if (JS_IsException(a[i])) { JS_FreeValue(ctx, a[!i]); return JS_EXCEPTION; }
    }
    if (in_choice && n_mons < MAX_MONS) mons[n_mons++] = (mon){JS_DupValue(ctx, p), JS_DupValue(ctx, a[0]), JS_DupValue(ctx, a[1])};
    JS_FreeValue(ctx, a[!passive]);
    return a[passive];
}

// noHook(name, params): true if applyAbAttrs(name, params) can do nothing, because none of params.pokemon's
// abilities has an attribute of that class: the game would work out whether each ability counts at the
// moment, then find no attribute to apply. A passive of true or false asks for that ability alone.
static JSValue js_no_hook(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (!hooks_on || argc < 2 || !JS_IsObject(argv[1]) || !b_setup(ctx)) return JS_FALSE;
    JSValue p = JS_PkrGet(ctx, BT, argv[1], B_pokemon);
    if (!JS_IsObject(p)) {
        if (JS_IsException(p)) return p;
        JS_FreeValue(ctx, p);
        return JS_FALSE;
    }
    JSValue only = JS_PkrGet(ctx, BT, argv[1], B_passive);
    if (JS_IsException(only)) { JS_FreeValue(ctx, p); return only; }
    st_hooks++;
    int from = 0, to = 1, none = 1;
    if (!JS_IsUndefined(only)) from = to = JS_ToBool(ctx, only);
    JS_FreeValue(ctx, only);
    for (int i = from; none == 1 && i <= to; i++) {
        JSValue a = ability_of(ctx, p, i);
        if (JS_IsException(a)) none = -1;
        else if (!i || !JS_IsUndefined(a)) {
            int has = has_attr(ctx, a, argv[0]);
            none = has == -1 ? -1 : has == 0;
        }
        JS_FreeValue(ctx, a);
    }
    JS_FreeValue(ctx, p);
    if (none < 0) return JS_EXCEPTION;
    st_skipped += none;
    return JS_NewBool(ctx, none);
}

// noAttr(name, move): true if applyMoveAttrs(name, .., move, ..) can do nothing: the move has no attribute
// of that class.
static JSValue js_no_attr(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (!hooks_on || argc < 2 || !b_setup(ctx)) return JS_FALSE;
    st_attrs++;
    int has = has_attr(ctx, argv[1], argv[0]);
    if (has == -1) return JS_EXCEPTION;
    st_attrs_none += has == 0;
    return JS_NewBool(ctx, has == 0);
}

// ofClass(list, class): list.filter((x) => x instanceof class).
static JSValue js_of_class(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    int64_t n = 0;
    if (argc < 2 || !JS_IsArray(argv[0])) return JS_ThrowTypeError(ctx, "ofClass: not a list");
    if (JS_GetLength(ctx, argv[0], &n) < 0) return JS_EXCEPTION;
    JSValue small[64], *out = n <= 64 ? small : malloc((size_t)n * sizeof *out);
    if (!out) return JS_ThrowOutOfMemory(ctx);
    int k = 0, r = 0;
    for (int64_t i = 0; r >= 0 && i < n; i++) {
        JSValue x = JS_PkrGetIndex(ctx, argv[0], i);
        r = JS_IsException(x) ? -1 : JS_IsInstanceOf(ctx, x, argv[1]);
        if (r > 0) out[k++] = x;
        else JS_FreeValue(ctx, x);
    }
    JSValue res = JS_EXCEPTION;
    if (r < 0) while (k) JS_FreeValue(ctx, out[--k]);
    else res = JS_NewArrayFrom(ctx, k, out);
    if (out != small) free(out);
    return res;
}

// battleHooks(on): noHook and noAttr answer (on) or leave everything to the game's code.
static JSValue js_battle_hooks(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val;
    if (argc) hooks_on = JS_ToBool(ctx, argv[0]) > 0;
    return JS_NewBool(ctx, hooks_on);
}

static JSValue js_battle_stats(JSContext *ctx, JSValueConst this_val, int argc, JSValueConst *argv) {
    (void)this_val, (void)argc, (void)argv;
    JSValue o = JS_NewObject(ctx);
    const struct { const char *n; unsigned v; } s[] = {
        {"hooks", st_hooks}, {"skipped", st_skipped}, {"attrs", st_attrs}, {"noAttrs", st_attrs_none}, {"calls", st_calls},
        {"kept", st_kept}, {"random", st_random}, {"owners", (unsigned)n_owners}, {"names", (unsigned)n_names}, {"methods", (unsigned)n_kept},
    };
    for (size_t i = 0; i < sizeof s / sizeof *s; i++) JS_SetPropertyStr(ctx, o, s[i].n, JS_NewUint32(ctx, s[i].v));
    return o;
}

void battle_register(JSContext *ctx, JSValue native) {
    static const JSCFunctionListEntry funcs[] = {
        JS_CFUNC_DEF("noHook", 2, js_no_hook),
        JS_CFUNC_DEF("noAttr", 2, js_no_attr),
        JS_CFUNC_DEF("ofClass", 2, js_of_class),
        JS_CFUNC_DEF("choiceKeep", 3, js_choice_keep),
        JS_CFUNC_DEF("choiceBegin", 2, js_choice_begin),
        JS_CFUNC_DEF("choiceEnd", 0, js_choice_end),
        JS_CFUNC_DEF("battleHooks", 1, js_battle_hooks),
        JS_CFUNC_DEF("battleStats", 0, js_battle_stats),
    };
    c_battle = c_rnd = JS_UNDEFINED;
    JS_SetPropertyFunctionList(ctx, native, funcs, sizeof funcs / sizeof *funcs);
}
