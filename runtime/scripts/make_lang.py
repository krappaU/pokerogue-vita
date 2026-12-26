# SPDX-License-Identifier: AGPL-3.0-only
"""The app's own texts (lang/*.txt) and the glyphs they need as a C header (run by CMake).

Usage: python3 scripts/make_lang.py <out.h>

The glyphs come from GNU Unifont (scripts/fetch_deps.sh): only the characters the texts use, plus
the Latin and Cyrillic letters (file names, error texts). Japanese texts get Unifont's Japanese
forms where they differ from the default Chinese ones, under private code points. Fails when a file
names an unknown text, a {0} went missing, a character has no glyph, or a text doesn't fit its place.
"""
import gzip
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
FONT = os.path.join(ROOT, "third_party", "unifont")
# PokeRogue's languages (its init_supported_languages), English first: the one that is complete.
LANGS = ["en", "es-ES", "es-419", "fr", "de", "it", "pt-BR", "ko", "ja", "zh-Hans", "zh-Hant", "th", "ca", "eu",
         "tr", "ru", "uk", "pl", "id", "hi", "vi", "da", "sv", "tl"]
BREAK = "\u200b"  # a place a line may break
# Widest text for each place, in pixels at scale 1 (launcher.c, osk.c, dialogs.c).
LIMITS = [
    (r"start\.(online|offline|download|update)$", 360), (r"start\.\w+_desc$", 720),
    (r"start\.(fps30|log)$", 290), (r"start\.(on|off)$", 48),
    (r"start\.(help|sending|checking|sending_checking)$", 752),
    (r"key\.(shift|delete|ok)$", 80), (r"key\.space$", 160), (r"key\.(username|password|text)$", 440), (r"key\.help$", 860),
    (r"dialog\.(close|choose|cancel)$", 264),
    (r"dialog\.no_files$|net\.(retry|title)$", 520),
]


def load(lang):
    out = {}
    with open(os.path.join(ROOT, "lang", lang + ".txt"), encoding="utf-8") as f:
        for i, line in enumerate(f, 1):
            line = line.rstrip("\n")
            if not line.strip() or line.startswith("#"):
                continue
            key, sep, text = line.partition(" = ")
            if not sep or key in out:
                sys.exit(f"lang/{lang}.txt:{i}: expected one \"name = text\" per name")
            out[key] = text.replace("\\n", "\n").replace("|", BREAK)
    return out


def read_hex(path):
    glyphs = {}
    with gzip.open(path, "rt", encoding="ascii") as f:
        for line in f:
            cp, _, bits = line.strip().partition(":")
            glyphs[int(cp, 16)] = bits
    return glyphs


def read_bdf_kanji(path):
    """Kanji of the Japanese font (all of them full 16x16 cells)."""
    glyphs, cp, rows = {}, None, None
    with gzip.open(path, "rt", encoding="latin-1") as f:
        for line in f:
            word = line.split()
            if not word:
                continue
            if word[0] == "ENCODING":
                cp = int(word[1])
            elif word[0] == "BITMAP":
                rows = []
            elif word[0] == "ENDCHAR":
                if 0x3400 <= cp < 0xA000 and len(rows) == 16 and all(len(r) == 4 for r in rows):
                    glyphs[cp] = "".join(rows)
                rows = None
            elif rows is not None:
                rows.append(word[0])
    return glyphs


def c_string(s):
    out = []
    for b in s.encode("utf-8"):
        c = chr(b)
        out.append({'"': '\\"', "\\": "\\\\", "\n": "\\n"}.get(c) or (c if 32 <= b < 127 else "\\%03o" % b))
    return '"' + "".join(out).replace("??", "?\\?") + '"'


def main():
    texts = {lang: load(lang) for lang in LANGS}
    keys = list(texts["en"])
    errors = []
    fields = lambda s: sorted(set(re.findall(r"\{\d\}", s)))
    for lang in LANGS:
        for key, text in texts[lang].items():
            if key not in texts["en"]:
                errors.append(f"{lang}: unknown text {key}")
            elif fields(text) != fields(texts["en"][key]):
                errors.append(f"{lang}: {key} must use {' '.join(fields(texts['en'][key])) or 'no {}'}")

    font = read_hex(os.path.join(FONT, "unifont.hex.gz"))
    jp = read_bdf_kanji(os.path.join(FONT, "unifont_jp.bdf.gz"))
    private = {}  # kanji with a Japanese form of their own -> private code point
    for key, text in texts["ja"].items():
        for ch in text:
            if ord(ch) in jp and jp[ord(ch)] != font.get(ord(ch)) and ch not in private:
                private[ch] = 0xE000 + len(private)
        texts["ja"][key] = "".join(chr(private[ch]) if ch in private else ch for ch in text)
    for ch, cp in private.items():
        font[cp] = jp[ord(ch)]
    combining = {}
    with open(os.path.join(FONT, "combining.txt"), encoding="ascii") as f:
        for line in f:
            cp, sep, dx = line.strip().partition(":")
            if sep:
                combining[int(cp, 16)] = int(dx)
    for cp in private.values():  # (other fonts' marks have some of these code points)
        combining.pop(cp, None)

    used = set(range(0x20, 0x7F)) | set(range(0xA0, 0x180)) | set(range(0x400, 0x460)) | {0x490, 0x491}
    for lang in LANGS:
        for key, text in texts[lang].items():
            for ch in text:
                if ch in "\n" + BREAK:
                    continue
                if ord(ch) not in font:
                    errors.append(f"{lang}: {key}: no glyph for U+{ord(ch):04X}")
                else:
                    used.add(ord(ch))
    advance = lambda ch: 0 if ch == BREAK or ord(ch) in combining else 8 if len(font[ord(ch)]) == 32 else 16
    if not errors:
        for lang in LANGS:
            for key, text in texts[lang].items():
                for pattern, limit in LIMITS:
                    if re.match(pattern, key):
                        w = sum(map(advance, text.replace("{0}", "1.12.3.3")))
                        if w > limit:
                            errors.append(f"{lang}: {key} is {w} pixels wide, {limit} at most: {text}")
    if errors:
        sys.exit("make_lang: " + "\nmake_lang: ".join(errors))

    glyphs = sorted(used)
    out = ["// Generated by scripts/make_lang.py from lang/*.txt and GNU Unifont (SIL OFL 1.1 / GPLv2+ with the",
           "// font embedding exception).", "enum {"]
    out += [f"    T_{key.upper().replace('.', '_')}," for key in keys] + ["    T_COUNT", "};", "#ifdef UI_LANG_DATA"]
    out.append(f"static const char *const text_names[T_COUNT] = {{{', '.join(c_string(k) for k in keys)}}};")
    out.append(f"#define LANG_COUNT {len(LANGS)}")
    out.append(f"static const char *const lang_codes[LANG_COUNT] = {{{', '.join(c_string(x) for x in LANGS)}}};")
    out.append("static const char *const lang_texts[LANG_COUNT][T_COUNT] = {")
    for lang in LANGS:
        out.append("    {" + ",\n     ".join(c_string(texts[lang].get(k, texts["en"][k])) for k in keys) + "},")
    out.append("};")
    out.append("// 16 rows a glyph, leftmost pixel in the top bit; dx: a mark drawn over the character before it")
    out.append("static const struct { uint16_t cp; uint8_t width; int8_t dx; uint16_t rows[16]; } glyphs[] = {")
    for cp in glyphs:
        bits = font[cp]
        n = len(bits) // 16
        rows = [int(bits[i * n:(i + 1) * n], 16) << (8 if n == 2 else 0) for i in range(16)]
        out.append(f"    {{0x{cp:04X}, {n * 4}, {combining.get(cp, 0)}, {{{','.join('0x%X' % r for r in rows)}}}}},")
    out += ["};", "#endif", ""]
    with open(sys.argv[1], "w", encoding="ascii") as f:
        f.write("\n".join(out))
    print(f"make_lang: {len(LANGS)} languages, {len(keys)} texts, {len(glyphs)} glyphs ({len(private)} Japanese forms)")


main()
