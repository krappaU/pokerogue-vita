# SPDX-License-Identifier: AGPL-3.0-only
"""Generate the README's section banners (docs/readme/h-*.png) in the style of the app's LiveArea
images: the same backdrop (rocky coast by Vari, CC BY-NC-SA 4.0), pixel font and colours, from
runtime/scripts/make_livearea.py. Needs only the standard library (the backdrop is downloaded once).
Run: python3 tools/readme/make_headers.py
"""
import os
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
sys.path.insert(0, os.path.join(ROOT, "runtime", "scripts"))
import make_livearea as art  # noqa: E402

art.FONT.update({
    "H": ["#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"],
    "M": ["#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"],
    "W": ["#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"],
    "Q": [".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"],
    "&": [".##..", "#..#.", "#.#..", ".#...", "#.#.#", "#..#.", ".##.#"],
    "?": [".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."],
})

W, H, SCALE = 1280, 128, 4
SECTIONS = ["SCREENSHOTS", "FEATURES", "INSTALL", "HOW TO PLAY", "GOOD TO KNOW", "HOW IT WORKS", "BUILDING", "CREDITS & LICENSE"]


def banner(scene, title):
    img = art.Image(W, H, None)
    img.paste(scene, 0, 74, scale=SCALE)
    img.px = [tuple(int(p * 0.35 + c * 0.65) for p, c in zip(art.PANEL, px)) for px in img.px]
    w = art.Image.text_width(title, 8) + 88
    img.panel((W - w) // 2, 18, w, H - 36)
    # the double red frame of the game's own windows
    for y, h, c in ((0, 4, art.DARK_RED), (4, 4, art.RED), (H - 8, 4, art.RED), (H - 4, 4, art.DARK_RED)):
        img.rect(0, y, W, h, c)
    art.centered(img, title, (H - 7 * 8) // 2, 8, art.WHITE, shadow=art.DARK_RED)
    img.save(os.path.join(ROOT, "docs", "readme", "h-" + title.lower().replace(" & ", "-").replace(" ", "-") + ".png"))


if __name__ == "__main__":
    backdrop = art.arena()
    for s in SECTIONS:
        banner(backdrop, s)
