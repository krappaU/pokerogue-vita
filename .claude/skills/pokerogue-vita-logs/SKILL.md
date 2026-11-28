---
name: pokerogue-vita-logs
description: Fetch and analyse PokeRogue Vita device logs (the krappaU/pokerogue-vita homebrew's dev builds upload their log.txt to the owner's log server, address in $PKR_LOG_SERVER). Use this whenever the user asks to check, read or look at "the log", "the latest log(s)", a logN id, or a play session on the Vita; when they report a crash, freeze, stutter, sound or sprite glitch, or memory growth on the console; or after a new dev build to see how it ran, even if they don't say "log server".
---

# PokeRogue Vita logs

The PokeRogue Vita dev build writes `ux0:data/pokerogue/log.txt` and uploads it to a log server: from
the game while it runs (`in-game`), and at the next start (`prev-run`, the previous run's whole log).
Reading the server needs no key. Its address is the owner's and is kept out of this public
repository: the scripts read it from the `PKR_LOG_SERVER` environment variable (`https://host`). If it
isn't set, ask the owner for it (and suggest setting it in the cloud environment's variables); never
write the address into a committed file, a commit message or a findings entry. The owner's typical request is "check the latest log": a short,
plain verdict on whether anything is wrong, backed by numbers, compared with earlier sessions.

## Workflow

1. **List and fetch.** Keep logs out of the repository (a scratch/temp folder):
   ```bash
   bash <skill>/scripts/fetch_logs.sh list 8               # newest first: id, time, kind, KB, build
   bash <skill>/scripts/fetch_logs.sh latest <dir> 3       # or: get <dir> log263 log262
   ```
   Work out which uploads belong to the same app run (same start lines and "system clock (UTC)"
   value): the later upload is a superset of an `in-game` snapshot. Analyse the newest new run, and
   glance at the end of the previous run's `prev-run` log (did it end cleanly?).

2. **Summarise.** The script pulls out what a check starts from (build, start, game build and gamefix
   rules, waves and biomes, errors and grouped warnings, memory over time, collections, sprite passes,
   JS time per frame, slow frames, how the log ends):
   ```bash
   python3 -I <skill>/scripts/summarize_log.py <dir>/logN.txt [--gamefix <gamefix.c>]
   ```
   For `--gamefix`, use the rule file at the log's commit, from the build line: in a checkout of
   krappaU/pokerogue-vita, `git show <commit>:runtime/src/gamefix.c > <tmp>/gamefix.c` (in a shallow
   clone, `git fetch --depth=200 origin main` first if the commit is missing). Today's file lists
   rules that older builds didn't have.

3. **Judge.** Read `references/log-reference.md` (sections 6-7) before calling anything a problem:
   much of what looks alarming is normal start-up work or the game's own warnings, which happen in a
   browser too. Then dig into whatever isn't explained, with `grep -n` and the lines around it, and
   with the game's code when the question is about game behaviour (the live chunk names are in the
   log; fetch `https://pokerogue.net/assets/<chunk>.js`). Logs contain the server's IP in their
   `[dev] log server` line: don't quote it. Prefer evidence over guesses: when the log
   can't say (e.g. the sampler was off), say so.

4. **Compare.** Put the numbers next to an earlier session of similar length (section 8 of the
   reference, or fetch an older log), since "JS 59 MB" means little alone and "47 -> 59 -> 59, where
   1.1.2 grew 47 -> 69" means a lot.

5. **Record** (when working in the repository): add a short entry to `docs/phase1-findings.md` in its
   style (`### <topic> (logN, <date>)`, measured facts, versions), commit "Findings: ..." and push as
   the repository's instructions say. Logs themselves are never committed.

## Reporting to the user

Lead with the verdict in one or two sentences ("Nothing abnormal: ... " or "One problem: ..."), then
only the sections that matter, in plain language:
- what was played (waves, minutes, build, whether the game updated and all gamefix rules applied);
- problems found, each with evidence (log id, line or wave) and the cause if known;
- memory and speed against an earlier session (a small table works well);
- things that look odd but are normal, briefly, so the user doesn't wonder;
- what would help next (a longer session, `audiokeep=100` to rule out a sound change, a screenshot).

The user plays on the console and isn't reading the log: avoid internal names where a plain word
does (say "decoded sounds" rather than "kept_pcm_bytes"), and never paste long log excerpts.
