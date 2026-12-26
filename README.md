<h1 align="center">PokeRogue Vita</h1>

<p align="center">
  <img src="docs/readme/hero.webp" alt="A PokeRogue battle on a PS Vita: Darkrai answers Froslass's Blizzard with Fiery Dance" width="760">
</p>

<p align="center"><b>The real <a href="https://pokerogue.net">PokeRogue</a>, live or offline, on the PlayStation Vita.</b></p>

<p align="center">
  <a href="https://github.com/krappaU/pokerogue-vita/releases/latest"><img src="https://img.shields.io/github/v/release/krappaU/pokerogue-vita?style=for-the-badge&color=da3838&label=download" alt="Download the latest release"></a>
  <a href="https://github.com/krappaU/pokerogue-vita/releases"><img src="https://img.shields.io/github/downloads/krappaU/pokerogue-vita/total?style=for-the-badge&color=8e1f2b&label=downloads" alt="Downloads"></a>
  <a href="https://github.com/krappaU/pokerogue-vita/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/krappaU/pokerogue-vita/ci.yml?branch=main&style=for-the-badge&label=tests" alt="Test status"></a>
  <br>
  <img src="https://img.shields.io/badge/platform-PS_Vita-003791?style=for-the-badge&logo=playstation&logoColor=white" alt="Platform: PS Vita">
  <img src="https://img.shields.io/badge/state-playable-2e7d32?style=for-the-badge" alt="State: playable">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-4b345a?style=for-the-badge" alt="License: AGPL-3.0"></a>
</p>

An unofficial homebrew client for [PokeRogue](https://github.com/pagefaultgames/pokerogue). Not a
fork and not a remake: it runs the **live game from pokerogue.net**, so you always play the current
version, with your own account and cloud saves. No Wi-Fi? It can also play an **offline build from the
memory card**. Think of the online and offline modes of
[Admiral-Billy's PokeRogue App](https://github.com/Admiral-Billy/Pokerogue-App), on a Vita.

<a id="screenshots"></a>
<p align="center"><a href="#screenshots"><img src="docs/readme/h-screenshots.png" alt="Screenshots" width="100%"></a></p>

<table>
  <tr>
    <td align="center" width="50%"><img src="docs/readme/shot-wave1.webp" alt="Wave 1: Charmander against a wild Taillow" width="100%"><br>From the first wave...</td>
    <td align="center" width="50%"><img src="docs/readme/shot-battle.webp" alt="Wave 163: Darkrai against a wild Arcanine in the volcano" width="100%"><br>...to the late ones</td>
  </tr>
  <tr>
    <td align="center" width="50%"><img src="docs/readme/shot-starters.webp" alt="Choosing starters" width="100%"><br>Starter select</td>
    <td align="center" width="50%"><img src="docs/readme/shot-shop.webp" alt="The reward shop after a battle" width="100%"><br>The reward shop</td>
  </tr>
  <tr>
    <td align="center" width="50%"><img src="docs/readme/shot-party.webp" alt="The party screen" width="100%"><br>Your party</td>
    <td align="center" width="50%"><img src="docs/readme/shot-summary.webp" alt="A Pokémon's summary" width="100%"><br>Summaries</td>
  </tr>
</table>

<sub>Captured, like the clip above, from the desktop version used for development, which runs the same code at the
Vita's 960x544. It is faster than the console: see [Good to know](#good-to-know) for the Vita's frame
rates. On the Vita the game shows PlayStation button icons instead of keyboard keys.</sub>

<a id="features"></a>
<p align="center"><a href="#features"><img src="docs/readme/h-features.png" alt="Features" width="100%"></a></p>

- 🌐 **Online:** the live game, updated the moment PokeRogue is. Log in with your PokeRogue account on
  the built-in keyboard; saves are in the cloud, as in the browser.
- 💾 **Offline:** downloads the offline build used by Admiral-Billy's app (about 530 MB) and plays it
  without Wi-Fi or login. The start screen tells you when a newer build is out.
- 🎮 **Made for the console:** Vita buttons as a gamepad, the rear touchpad as L2/R2, the front
  touchscreen for tapping menus, and an optional 30 fps lock.
- 🔊 **Sound:** music, effects and cries.
- 🌍 **Your language:** the game and the app start in the console's language if PokeRogue has it (24
  languages), else in English. Another one picked in the game's settings is kept.
- 🔁 **Save import and export** from the game's Manage Data menu, usable across both modes.
- 📱 **Links as QR codes**, to open on your phone.

<a id="install"></a>
<p align="center"><a href="#install"><img src="docs/readme/h-install.png" alt="Install" width="100%"></a></p>

**You need**
- A PS Vita with HENkaku, h-encore or Ensō, and **Enable Unsafe Homebrew** on in HENkaku Settings
  (tested on firmware 3.65).
- [VitaShell](https://github.com/TheOfficialFloW/VitaShell).
- `libshacccg.suprx`, Sony's shader compiler, in `ur0:data/`. The app doesn't start without it, and it
  can't be included here: ShaRKBR33D extracts it from your own console.
- Wi-Fi to play online or to download the offline game (which needs about 550 MB free).

**Then**
1. Download the `.vpk` from the [latest release](https://github.com/krappaU/pokerogue-vita/releases/latest)
   and copy it to the Vita with VitaShell (USB or FTP).
2. In VitaShell, press ✕ on the `.vpk` to install it. Updating keeps your saves and the offline game.
3. Start **PokeRogue** and pick how to play:

<p align="center"><img src="docs/readme/shot-start.webp" alt="The start screen: play online or offline" width="560"></p>

> [!NOTE]
> The first start is the slowest: the app compiles the game's code and prepares its shaders. Both are
> kept, so later starts are faster. Online, the code is compiled again after each PokeRogue update.

<a id="how-to-play"></a>
<p align="center"><a href="#how-to-play"><img src="docs/readme/h-how-to-play.png" alt="How to play" width="100%"></a></p>

| Vita | Does |
|---|---|
| Buttons, D-pad, sticks | The game's own PlayStation gamepad controls (L and R are L1 and R1) |
| Rear touchpad, upper half | Left: L2, right: R2 (starter select: gender and ability) |
| Front touchscreen | Tap buttons and menus |
| **L + R + □** | 30 fps lock on or off |
| **START + SELECT** | Quit |

**Logging in:** select the username or password field to open the keyboard. ✕ types, ○ deletes, △ is
space, □ capitals, START done, SELECT cancel; you can also tap the keys. Then tap the login button, or
select it and press ✕.

<a id="good-to-know"></a>
<p align="center"><a href="#good-to-know"><img src="docs/readme/h-good-to-know.png" alt="Good to know" width="100%"></a></p>

- **Speed:** battles run at about 25-40 fps, depending on the map and how far into a run you are. Late
  double battles are the slowest. The 30 fps lock evens it out.
- **Short pauses** of under a second remain in places: the enemy choosing moves in double battles, the
  reward shop opening, saving after a wave.
- **Discord and Google sign-in don't work.** Use your PokeRogue username and password.
- **Playing on another device at the same time** makes the server refuse this one's saves.
- After hours in one session, memory fills up and short loading screens appear. Restarting the app
  clears it.

**Found a bug?** Turn on **Write a log** on the start screen, make it happen again, and
[open an issue](https://github.com/krappaU/pokerogue-vita/issues) with `ux0:data/pokerogue/log.txt`. Say what
you did and whether you were online or offline.

<a id="how-it-works"></a>
<p align="center"><a href="#how-it-works"><img src="docs/readme/h-how-it-works.png" alt="How it works" width="100%"></a></p>

PokeRogue is a web game, and the Vita's browser is far too old for it: no WebGL, no modern JavaScript.
No current browser engine runs on the Vita either. So this app is a **tiny browser built for one game**:

| The game asks for | It gets |
|---|---|
| JavaScript | [QuickJS-ng](https://github.com/quickjs-ng/quickjs) |
| WebGL | [vitaGL](https://github.com/Rinnegatamante/vitaGL) |
| Canvas 2D | [plutovg](https://github.com/sammycage/plutovg) |
| Web Audio | Its own mixer and decoders |
| `fetch` | libcurl |

The hottest parts of Phaser, the game's engine, run as native code instead of JavaScript, and a few small
pieces of the game's own code are swapped, as it loads, for equivalents that do less work
(`gamefix=0` in `ux0:data/pokerogue/config.txt` turns that off).

Curious? The design is in [docs/PLAN.md](docs/PLAN.md), and every measurement and dead end is in the
[findings log](docs/phase1-findings.md).

<a id="building"></a>
<p align="center"><a href="#building"><img src="docs/readme/h-building.png" alt="Building" width="100%"></a></p>

Everything builds in Docker, so that is all you need:

```sh
runtime/scripts/fetch_deps.sh
runtime/scripts/build_vita.sh     # the .vpk, in runtime/build-vita/
runtime/scripts/build_linux.sh    # the desktop version, for development
```

[docs/development.md](docs/development.md) has the details and [runtime/README.md](runtime/README.md) covers
running and testing. Every push is tested on the desktop and in the Vita3K emulator.

| Folder | Contents |
|---|---|
| `runtime/` | The app: C host and JavaScript browser layer |
| `docs/` | Plan, findings log, development guide |
| `tools/` | Measuring the game in Chrome, the log server, this page's images |
| `archive/phase0/` | The first feasibility benchmark |

<a id="credits-license"></a>
<p align="center"><a href="#credits-license"><img src="docs/readme/h-credits-license.png" alt="Credits and license" width="100%"></a></p>

- **[Pagefault Games](https://github.com/pagefaultgames)** and all contributors, for PokeRogue.
- **[Admiral-Billy](https://github.com/Admiral-Billy)**, for the PokeRogue App and the offline builds.
- **[Rinnegatamante](https://github.com/Rinnegatamante)**, for vitaGL, and the
  **[VitaSDK](https://vitasdk.org)** team, for the toolchain.
- **Vari**, for the rocky coast backdrop behind the LiveArea and this page's banners
  ([CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/); see
  [runtime/sce_sys](runtime/sce_sys/README.md) and [docs/readme](docs/readme/README.md)).

The code is [AGPL-3.0](LICENSE), the same license as PokeRogue.

<details>
<summary>Third-party components and their licenses</summary>

Fetched at build time, each under its own license: QuickJS-ng (MIT), plutovg (MIT), stb_image (MIT or public
domain), miniz (MIT), minimp3/minimp4 (CC0), faad2 (GPL-2.0-or-later), QR-Code-generator (MIT), libcurl (curl
license), OpenSSL, vitaGL (LGPL-3.0), Mozilla's CA bundle (MPL-2.0), the 8x8 bitmap font (public domain),
GNU Unifont for the app's translated texts (SIL OFL 1.1 or GPL-2.0-or-later with the font exception) and VitaShell's package header template for dev builds' installs (GPL-3.0).
The video player's memory handling follows the MIT-licensed
[Vampire Survivors port](https://github.com/Federicoilgrandebardo/vampire-survivors-vita).
</details>

---

<sub>This is a fan project, not affiliated with or endorsed by Pagefault Games, Nintendo, The Pokémon Company,
Game Freak or Sony. Pokémon and all related names are trademarks of their respective owners. The app downloads
the game from pokerogue.net (or the offline build from GitHub) when it runs; apart from the backdrop above and
the screenshots on this page, no game assets are distributed here.</sub>
