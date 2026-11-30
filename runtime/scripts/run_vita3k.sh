#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Install and run build-vita/pokerogue-<VERSION>.vpk in the Vita3K emulator (headless), save a screenshot every
# 15 s to .cache/vita3k-shots/, and print the app's log. Crash/compatibility checks only: emulator
# speed says nothing about the real Vita.
# Needs your own libshacccg.suprx in .cache/private/ (never commit or share it).
set -euo pipefail
cd "$(dirname "$0")/.."
. scripts/docker_user.sh
SECONDS_TO_RUN=${1:-120}
V3K=.cache/vita3k                    # emulator install (scripts/get_vita3k.sh)
docker build -q -t pkrb-vita3k -f docker/vita3k.Dockerfile docker >/dev/null
scripts/get_vita3k.sh
FS="$V3K/home/.local/share/Vita3K/Vita3K"
mkdir -p "$FS/ur0/data" .cache/vita3k-shots
[ -f .cache/private/libshacccg.suprx ] && cp .cache/private/libshacccg.suprx "$FS/ur0/data/"
rm -f "$FS/ux0/data/pokerogue/log.txt" .cache/vita3k-shots/*.png
# The player build writes a log only with log=1.
mkdir -p "$FS/ux0/data/pokerogue"
grep -qs '^log=1' "$FS/ux0/data/pokerogue/config.txt" || echo 'log=1' >> "$FS/ux0/data/pokerogue/config.txt"
# Pre-fill the emulator's HTTP cache from the desktop runtime's (same URLs, same cache keys), so the
# game's hundreds of asset downloads don't go through Vita3K's fragile network emulation.
# PREFILL_FROM=<data dir> (default .cache/data); PREFILL_FROM=none to skip.
PREFILL_FROM=${PREFILL_FROM:-.cache/data}
if [ "$PREFILL_FROM" != none ] && [ -d "$PREFILL_FROM/http-cache" ]; then
  mkdir -p "$FS/ux0/data/pokerogue/http-cache"
  cp -rn "$PREFILL_FROM"/http-cache/. "$FS/ux0/data/pokerogue/http-cache/" 2>/dev/null || true
  echo "prefilled $(find "$FS/ux0/data/pokerogue/http-cache" -type f | wc -l) cached files from $PREFILL_FROM"
fi
docker rm -f pkr-vita3k >/dev/null 2>&1 || true
# Renderer as in tests/run_vita3k_page.sh: Vulkan on Mesa's lavapipe by default (VITA3K_BACKEND=OpenGL
# for the other; recent builds need OpenGL 4.6, which llvmpipe reports only when told to).
BACKEND=${VITA3K_BACKEND:-Vulkan}
LVP=/usr/share/vulkan/icd.d/lvp_icd.json
docker run --rm "${DOCKER_USER[@]}" -e HOME=/root --init --name pkr-vita3k ${DOCKER_ARGS:-} -e XDG_RUNTIME_DIR=/tmp -e SDL_AUDIODRIVER=dummy \
  -e MESA_GL_VERSION_OVERRIDE=4.6 -e MESA_GLSL_VERSION_OVERRIDE=460 -e VK_DRIVER_FILES=$LVP -e VK_ICD_FILENAMES=$LVP -v "$(cd "$V3K" && pwd)":/v -v "$(cd "$V3K/home" && pwd)":/root \
  -v "$PWD/build-vita":/vpk -v "$PWD/.cache/vita3k-shots":/shots pkrb-vita3k bash -c "
    Xvfb :7 -screen 0 1280x800x24 >/dev/null 2>&1 &
    export DISPLAY=:7; sleep 2
    (cd /v && timeout $SECONDS_TO_RUN squashfs-root/AppRun --frontend sdl -B $BACKEND /vpk/pokerogue-$(cat VERSION).vpk > /shots/vita3k.log 2>&1) &
    EMU=\$!
    for i in \$(seq 15 15 $SECONDS_TO_RUN); do sleep 15; xwd -root -silent | convert xwd:- /shots/t\$i.png 2>/dev/null; done
    wait \$EMU" || true
cat "$FS/ux0/data/pokerogue/log.txt" 2>/dev/null || { echo "(no app log)"; grep -E '\|E\||\|C\|' .cache/vita3k-shots/vita3k.log | tail -20; }
