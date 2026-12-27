# Keep Time: a guide for AI assistants and contributors

Tower defence firmware for the M-VAVE FM-1 on fm1-base. README.md has the controls and the build commands.

- **State:** 0.8 builds with all of fm1-base's checks `ok` and passes `host/run.sh`. The owner has tested 0.8 on their FM-1 (27 December 2026); an earlier build showed CPU up to 33 % with lots of towers firing. Never say a later version works there until the owner confirms it. Still to ask for: whether the screen keeps up, whether hand-played notes feel immediate, the boss solos, MIDI clock.
- **Settled by the owner:** the name Keep Time; 0.8's difficulty ("just the right level"); loading a song brings back everything (towers, money, wave, tempo, scale, key, theme, difficulty); shots cost nothing (no ammunition); no phantom notes in the game, only in the jam.
- **Published:** github.com/bitmat1/keeptime; GitHub Pages serves `main`'s root, so `web/` is the browser version at bitmat1.github.io/keeptime/web/ (keep its links relative). `fmhub.json` is the card on thefirmwarehub.com. The identity prefix is `FM-1_76` (84 was in KickSide SideKick's range): never change it now.
- **Jam** (`G.jam`, a byte in the save): no waves, `spend` is free, the endless line of notes is drawn. In the game that line still runs, unseen, and keeps the tune going.
- **Layout:** `app/game.[ch]` the rules (pure logic, Q8 steps); `app/dsp/engine.[ch]` the sound (audio interrupt); `app/art.c` sprites, `app/art_data.h` generated; `app/app.c` clock, controls, screens (a unity build), `app/sync.c` MIDI clock. `web/` the browser prototype; `host/` the checks.
- **Change a rule in both** `app/game.c` and `web/core.js`; `host/parity.sh` must stay all alike.
- **Timing:** the rules run 80 ms ahead of the sound; each shot is queued with the exact audio frame it starts on. What is seen follows what is heard (`step_seen`).
- **Sequencer speed** (`speed`: half, normal, double) counts steps against passing monsters; double needs `fast`, bought at `fast_cost`. The charge counts monsters, not steps, so one rhythm hits alike at any speed. A step's hits (`hits`, 2 bits a step) share its damage.
- **One tower, one engine** (`TYPES[].engine`, `type_of`), as the owner asked: PRESET picks the sound, ALGO and SELECT pick the tower in the shop. Songs from before 0.7 keep their sounds and the tower follows the engine (`unpack`). Presets are saved by number: add at the end of an engine's list (`ENG_PRESET`, `ENG_NP`, `web/sound.js`), never reorder.
- **Saves** are KTG3 (`save_t`, 3,804 of 3,840 bytes: a tower is 64 bytes, 59 squares; there is no room to grow without packing). KTG1 and KTG2 convert on load (`save_old`). The game is object 2, the songs objects 3 to 22.
- **Waves** are worked out by `game_wave`: ten written ones, then the same monsters on a rising curve with the `RHYTHM` table's spacings. The purse (`pay`, `bonus`) is 236 to 400 coins a wave, about two towers, as the owner asked; health follows the firepower that buys. The wave table is Easy's health; `DIFFS` scales it (Normal 160 %, Hard 210 %, coming in over the first six waves: the owner found 100 % too easy). Tune with simulated players before changing them, above all ones that fill every step.
- **The interface's text:** build messages in `char m[80]`; `cat` does not check. Look at the longest theme names.
- **There is no swing.** The owner tried it and had it removed. Monsters are evenly spaced.
- **The chip's rules** (FractalScope's CLAUDE.md has the full list): no 64-bit multiplies, no `double`, no libm, malloc or stdio; big buffers in `PLAT_POOL`; the audio interrupt never draws, saves or waits; `PLAT_RAM_CODE` functions call only inlined helpers. Never renumber store objects.
- Every source file starts with the MPL-2.0 SPDX line.
