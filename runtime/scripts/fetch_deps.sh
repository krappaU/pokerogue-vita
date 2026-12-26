#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
# Fetch pinned third-party sources into third_party/ (not committed).
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p third_party
clone() { # name url tag
  [ -d "third_party/$1" ] || git -c advice.detachedHead=false clone -q --depth 1 --branch "$3" "$2" "third_party/$1"
}
clone quickjs https://github.com/quickjs-ng/quickjs v0.17.0
# Our patches (patches/quickjs-*.patch): a stack sampler for the built-in profiler, faster array paths.
git -C third_party/quickjs checkout -q -- .
for p in patches/quickjs-*.patch; do git -C third_party/quickjs apply "$PWD/$p"; done
clone plutovg https://github.com/sammycage/plutovg v1.3.3
mkdir -p third_party/stb
STB=f58f558c120e9b32c217290b80bad1a0729fbb2c   # nothings/stb, 2025-05-26 (stb_image 2.30)
for f in stb_image.h stb_image_write.h; do
  [ -f "third_party/stb/$f" ] || curl -sfL "https://raw.githubusercontent.com/nothings/stb/$STB/$f" -o "third_party/stb/$f"
done
ls third_party

# CA certificates for HTTPS on the Vita (Mozilla's bundle as published by curl; MPL 2.0).
[ -f third_party/cacert.pem ] || curl -sfL https://curl.se/ca/cacert-2025-09-09.pem -o third_party/cacert.pem \
  || curl -sfL https://curl.se/ca/cacert.pem -o third_party/cacert.pem

# 8x8 bitmap font for on-screen status messages (public domain, Daniel Hepper)
[ -f third_party/font8x8_basic.h ] || curl -sfL https://raw.githubusercontent.com/dhepper/font8x8/8e279d2d864e79128e96188a6b9526cfa3fbfef9/font8x8_basic.h -o third_party/font8x8_basic.h

# GNU Unifont (SIL OFL 1.1 / GPLv2+ with the font embedding exception): the characters the app's own
# texts use are built in (scripts/make_lang.py).
mkdir -p third_party/unifont
unifont() { # <file> <name at ftp.gnu.org> <sha256>
  [ -f "third_party/unifont/$1" ] && return
  curl -sfL "https://ftp.gnu.org/gnu/unifont/unifont-16.0.04/$2" -o third_party/unifont/tmp \
    || curl -sfL "https://mirrors.kernel.org/gnu/unifont/unifont-16.0.04/$2" -o third_party/unifont/tmp
  echo "$3  third_party/unifont/tmp" | sha256sum -c - >/dev/null
  mv third_party/unifont/tmp "third_party/unifont/$1"
}
unifont unifont.hex.gz unifont_all-16.0.04.hex.gz 20e8b505f602488697979eefc69857f7f6106bceab702f5ac559f4f84e0e7494
unifont unifont_jp.bdf.gz unifont_jp-16.0.04.bdf.gz bc781faf25c8902e3fce569acf1de9cb5c451783d0822512211ee04dd0e16884
unifont combining.txt unifont-combining-16.0.04.txt 0fe9955bc0ffb51c6854a50584240f79a44d250644f2abcb9a4730c04d122c6e

# miniz (MIT): unpacks the offline game's zip on the console.
if [ ! -f third_party/miniz/miniz.c ]; then
  mkdir -p third_party/miniz
  curl -sfL https://github.com/richgel999/miniz/releases/download/3.1.2/miniz-3.1.2.zip -o third_party/miniz/miniz.zip
  (cd third_party/miniz && unzip -oq miniz.zip miniz.c miniz.h && rm miniz.zip)
fi

# Audio decoders: minimp3 (MP3) and minimp4 (MP4/M4A demuxing) by lieff, CC0 / public domain.
# AAC (the game's .m4a cries) is decoded with faad2 (GPL-2.0-or-later): VitaSDK's package on the
# Vita, Debian's libfaad-dev on the desktop build.
MINIMP3=ea99364f61c14656440e8d77e9c233ccf3124633
MINIMP4=2a3014a7753cfcba4442adeb469431967238fe6a
mkdir -p third_party/minimp3
for f in minimp3.h minimp3_ex.h; do
  [ -f "third_party/minimp3/$f" ] || curl -sfL "https://raw.githubusercontent.com/lieff/minimp3/$MINIMP3/$f" -o "third_party/minimp3/$f"
done
[ -f third_party/minimp3/minimp4.h ] || curl -sfL "https://raw.githubusercontent.com/lieff/minimp4/$MINIMP4/minimp4.h" -o third_party/minimp3/minimp4.h

# QR codes for links the game opens (shown on screen to scan): Nayuki's QR-Code-generator, MIT.
QRCODEGEN=3c6d0b3cefb4e049dc337e82237c9644399716a8
mkdir -p third_party/qrcodegen
for f in qrcodegen.c qrcodegen.h; do
  [ -f "third_party/qrcodegen/$f" ] || curl -sfL "https://raw.githubusercontent.com/nayuki/QR-Code-generator/$QRCODEGEN/c/$f" -o "third_party/qrcodegen/$f"
done

# The package header template the Vita's installer needs in sce_sys/package/head.bin (filled in for
# each app by scripts/make_head_bin.py): VitaShell's, GPL-3.0, data only.
VITASHELL=81af70971ba18b8ce86215b04180f1e3d21cdfc9
mkdir -p third_party/vitashell
[ -f third_party/vitashell/head.bin ] || curl -sfL "https://raw.githubusercontent.com/TheOfficialFloW/VitaShell/$VITASHELL/resources/head.bin" -o third_party/vitashell/head.bin
echo "cbb88299319048e19115a1fc9c76b04e33745291749de0e08963b9b425623f45  third_party/vitashell/head.bin" | sha256sum -c --quiet

# PokeRogue's own shaders for the dev build's shader benchmark (bench/) and tests/shaders.
scripts/fetch_pokerogue_shaders.sh
