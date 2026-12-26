# SPDX-License-Identifier: AGPL-3.0-only
"""Generate the README's opening picture (docs/readme/hero.webp): a recording of the desktop runtime
(960x544) playing on the screen of a drawn PS Vita. Needs Pillow and ffmpeg.
Run: python3 tools/readme/make_hero.py <recording> <start seconds> <length seconds>
"""
import os
import subprocess
import sys

from PIL import Image, ImageDraw

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
SW, SH, FPS = 640, 363, 15   # the game's pixels are 3 wide at 960x544: exactly 2 here
W, H, S = 1064, 492, 4       # S: drawn this much larger, then scaled down
SX, SY = (W - SW) // 2, 60


def vita():
    img = Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    def rr(x, y, w, h, r, fill, line=None, lw=1):
        d.rounded_rectangle((x * S, y * S, (x + w) * S, (y + h) * S), r * S, fill, line, lw * S)

    def dot(x, y, r, fill, line=None, lw=1):
        d.ellipse(((x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S), fill, line, lw * S)

    rr(74, 2, 190, 60, 30, (58, 60, 68))        # shoulder buttons
    rr(W - 264, 2, 190, 60, 30, (58, 60, 68))
    rr(4, 10, W - 8, H - 14, 216, (28, 29, 34), (92, 95, 106), 3)
    rr(12, 18, W - 24, H - 30, 208, (18, 19, 23))
    rr(SX - 14, SY - 14, SW + 28, SH + 28, 10, (8, 8, 10), (40, 42, 48), 2)
    lx, rx = 106, W - 106
    key, edge, mark = (42, 44, 51), (74, 77, 87), (150, 154, 168)
    # directional buttons
    rr(lx - 15, 116, 30, 90, 7, key, edge)
    rr(lx - 45, 146, 90, 30, 7, key, edge)
    rr(lx - 14, 147, 28, 28, 0, key)
    for ax, ay in ((0, -34), (0, 34), (-34, 0), (34, 0)):
        x, y, t = lx + ax, 161 + ay, 5
        pts = {(0, -34): ((0, -t), (-t, t), (t, t)), (0, 34): ((0, t), (-t, -t), (t, -t)),
               (-34, 0): ((-t, 0), (t, -t), (t, t)), (34, 0): ((t, 0), (-t, -t), (-t, t))}[(ax, ay)]
        d.polygon([((x + px) * S, (y + py) * S) for px, py in pts], mark)
    # action buttons
    for ax, ay, kind in ((0, -33, "t"), (33, 0, "o"), (0, 33, "x"), (-33, 0, "s")):
        x, y = rx + ax, 161 + ay
        dot(x, y, 17, key, edge)
        c = {"t": (94, 190, 160), "o": (224, 92, 92), "x": (120, 160, 226), "s": (214, 134, 190)}[kind]
        n = 7
        if kind == "o":
            dot(x, y, n, None, c, 2)
        elif kind == "s":
            d.rectangle(((x - 6) * S, (y - 6) * S, (x + 6) * S, (y + 6) * S), None, c, 2 * S)
        elif kind == "x":
            d.line(((x - 6) * S, (y - 6) * S, (x + 6) * S, (y + 6) * S), c, 2 * S)
            d.line(((x - 6) * S, (y + 6) * S, (x + 6) * S, (y - 6) * S), c, 2 * S)
        else:
            d.polygon([(x * S, (y - 8) * S), ((x - 7) * S, (y + 5) * S), ((x + 7) * S, (y + 5) * S)], None, c, 2 * S)
    for x in (lx + 12, rx - 12):                # sticks
        dot(x, 268, 34, (12, 12, 15), edge)
        dot(x, 268, 25, (52, 54, 62), (86, 90, 101), 2)
        dot(x, 268, 15, (44, 46, 53))
    dot(lx + 26, 352, 11, key, edge)            # PS, SELECT, START
    for x in (rx - 44, rx - 8):
        rr(x - 11, 346, 22, 11, 5, key, edge)
    return img.resize((W, H), Image.LANCZOS)


def main():
    clip, start, length = sys.argv[1], sys.argv[2], sys.argv[3]
    raw = subprocess.run(["ffmpeg", "-v", "error", "-ss", start, "-t", length, "-i", clip, "-vf",
                          f"fps={FPS},scale={SW}:{SH}:flags=neighbor", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                         check=True, stdout=subprocess.PIPE).stdout
    size, shell, frames = SW * SH * 3, vita(), []
    for i in range(0, len(raw) - size + 1, size):
        f = shell.copy()
        f.paste(Image.frombytes("RGB", (SW, SH), raw[i:i + size]), (SX, SY))
        frames.append(f)
    times = [1000 // FPS] * len(frames)
    times[-1] = 1500
    frames[0].save(os.path.join(ROOT, "docs", "readme", "hero.webp"), save_all=True, append_images=frames[1:],
                   duration=times, loop=0, quality=80, method=6, minimize_size=True)


if __name__ == "__main__":
    main()
