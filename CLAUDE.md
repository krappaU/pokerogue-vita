# CLAUDE.md

Guidance for Claude Code sessions working on this repository.

## Project
PS Vita homebrew that runs the live pokerogue.net client in an embedded QuickJS-ng runtime with a
minimal web-API shim, plus native fast paths for Phaser's render loop. Read `docs/PLAN.md` (design,
phases, open items), `docs/development.md` (tooling and Vita gotchas) and the recent part of
`docs/phase1-findings.md` (the findings log) before starting work.

Goal: parity with the online mode of Admiral-Billy's PokeRogue App. That means the live client with
auto-updates, the same rendering, gamepad controls, online saves, and an on-screen keyboard for login
(the app's own; the owner dropped the system keyboard, whose memory now goes to the GPU).
Never fork the game. Anything the game needs is provided by the runtime. Exception (owner's decision,
2026-10-22): for performance, the runtime may change pieces of the game's code that rarely change
(`src/gamefix.c` rewrites exact pieces of the minified source as it is compiled; `js/lazy_ui.js`
patches classes found by name), as long as an update to that code makes the change not apply
rather than break, the game's results stay the same (check them both ways, as `tests/smoke` does),
and `gamefix=0` in config.txt still gives the game as published.

## Where things are
- `archive/phase0/`: the original feasibility benchmark (history only; its findings are in
  `docs/phase0-findings.md`).
- `tools/measure/`: the real game in headless Chrome (reference renders, per-frame counts).
- `runtime/`: the actual app: C host (`src/`) + browser shim (`js/`). See `runtime/README.md` for
  building, running headless, the control channel (`scripts/drive.sh`: keys, screenshots, eval) and
  how to play without an account (the offline game in a data folder, `--data .cache/offline`).
- `docs/phase1-findings.md`: the findings log: measurements, device logs and why each change was made.

## How to work
- All toolchains run in Docker (see `docs/development.md`); the host only needs Docker, git, curl
  and python3.
- Runtime loop: `runtime/scripts/build_linux.sh`, run headless with `run_linux.sh --control
  .cache/control.txt` (in the background), then drive it with `drive.sh` and read the
  `.cache/shots/*.png` screenshots and `.cache/data/log.txt`. `[perf]` lines report JS time per frame.
- If Docker builds seem to ignore a source change, `touch` the file (a timestamp mismatch was seen once).
- Loop for Vita builds: build on Linux first for fast iteration → build the .vpk
  (`runtime/scripts/build_vita.sh`) → optionally `runtime/scripts/run_vita3k.sh` as a crash check →
  test on a real Vita for timing. **Never treat Vita3K timings as real performance.**
- Before pushing: `runtime/scripts/lint.sh`, and after runtime changes `runtime/scripts/test_linux.sh`
  (and `test_vita3k.sh` for Vita changes). CI runs the same on every push; new web APIs or fast
  paths get a check in `runtime/tests/smoke/` or `runtime/tests/phaser/`.
- vitaGL needs `libshacccg.suprx`, Sony's shader compiler, which each user installs on their own
  console. Never commit, bundle or publish it; for emulator tests keep a personal copy in
  `runtime/.cache/private/` (ignored by git). CI downloads a pinned, hash-checked copy inside its
  Vita3K job only (owner's decision; see "Tests" in `docs/development.md`).
- Any native fast path that replaces Phaser code must be checked against Phaser's own output
  (`runtime/scripts/probe_verify_render.js`, `probe_verify_uniforms.js`, `probe_verify_batching.js`).
- Record measured results in the relevant README or `docs/`, with dates and game/Phaser versions.
- Device logs from the owner's console: the `pokerogue-vita-logs` skill (`.claude/skills/`) fetches and
  summarises them. The log server's address is the owner's and is kept out of this public repository:
  it comes from the `PKR_LOG_SERVER` environment variable; never commit it (nor the IP in a log's
  `[dev] log server` line).
- Releases: run the "Release" workflow (Actions, or the GitHub tools' run_workflow on release.yml)
  with `tag` and, to pin it, `commit` = the release commit's full hash (`git rev-parse <commit>`).
  Never a short hash: before 2026-11-07 the workflow's checkout failed on one (v1.1's first run); it
  now resolves short hashes too, but pass the full one anyway. Publish only when the owner says so.
- Stop heavy containers when done (`docker rm -f pkr-rt pkr-browse pkr-serve`): headless rendering
  with software GL is CPU-heavy, and leftover runtimes skew performance measurements.

## Conventions
- License: AGPL-3.0-only, the same as PokeRogue. New source files start with an
  `SPDX-License-Identifier: AGPL-3.0-only` comment.
- C11. Match the existing style in `runtime/src` (4-space indent, `snake_case`, terse comments
  that explain why).
- Third-party code is fetched by scripts into ignored folders (`third_party/`, `data/`, `.cache/`),
  never committed.
