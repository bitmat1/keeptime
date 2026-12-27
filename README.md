# Keep Time

A tower defence game for the **M-VAVE FM-1** where the defence is the song. Monsters march in tempo, each tower fires its own synth or drum sound as they pass, and where you build decides what you hear.

**[Play it in the browser](https://bitmat1.github.io/keeptime/web/)**, on a phone or a computer. Turn the sound on.

![Title](docs/img/title.png) ![A wave](docs/img/wave1.png) ![Jam](docs/img/jam.png) ![Sequencer](docs/img/seq16.png) ![Sci-fi](docs/img/scifi8.png) ![Underwater](docs/img/water8.png) ![Insects](docs/img/insects9.png)

**Status: 0.8.** It builds and passes every check in fm1-base's simulator. An earlier build runs on an FM-1, with the CPU at 33 % with lots of towers firing; 0.8 itself has not been tried there yet.

## Play

| Control | What it does |
| --- | --- |
| SELECT | Step through the build squares, left to right along each row. Every square off the path takes a tower. In the shop: choose the tower |
| SEL | Empty square: open the shop, then buy. Tower: then a key, to set its auto-fire note |
| PRESET | Choose the tower's sound, in the shop or once it is built |
| ALGORITHM | Choose the tower, in the shop |
| Piano keys, on a tower | Play its sound and fire by hand |
| Piano keys, on an empty square | Switch the towers on and off, in reading order: half lit on, dark off, bright as they fire. OCT for the next 27 |
| SEQ | The tower's 4, 8, 16 or 32 step sequencer. White keys switch steps 1 to 16, OCT+ shows 17 to 32. SELECT picks a step; K1 length, K2 speed, K3 hits (1 to 4 quick shots on the step), K4 note |
| REC | Fill the steps by playing notes |
| K1 to K4 | Tone, decay, level, pan; ENV, LFO and FX change what they do |
| EDIT | Upgrade, buy double speed, move or sell (between waves) |
| ARP | Off, octaves, chord |
| GLO | Theme, tempo, scale, key, sounds, difficulty, MIDI clock, load a song, leave the game. Also shows the CPU load |
| PLAY | Start the wave, pause, resume. In a jam: pause, resume |
| SAVE | Save the towers and the game into one of 20 songs (GLO, Load song brings one back). The game itself is also saved after each wave, for Continue |

Each tower has a sound engine of its own, with 8 presets (12 for the drums):

| Tower | Engine | Presets |
| --- | --- | --- |
| Ticker | LOFI | Pulse, Triangle, Zap, Arcade, Chirp, Coin, Minor, Crunch |
| Thumper | DRUM | Kick, Snare, Hi-hat, Tom, Deep kick, Rimshot, Clap, Open hat, Cowbell, Conga, Woodblock, Shaker |
| Cracker | PHASE | Lead, Reso, Clav, Sweep, Nasal, Bite, Hollow, Growl |
| Plucker | PHYS | String, Marimba, Harp, Koto, Kalimba, Glocken, Banjo, Upright |
| Growler | ANALOG | Bass, Square, Pad, Acid, Brass, Sub, Strings, Stab |
| Choir | VOICE | Aah, Ooh, Eeh, Yoi, Oh, Choir, Wow, Robot |
| Fogger | GRAIN | Cloud, Breath, Shimmer, Rain, Bubbles, Swarm, Frost, Wind |
| Bell | FM6 | Bell, E-piano, Brass, Wood, Organ, Glass, Bass, Gong |

One sequencer step is one monster passing. **SPEED** runs a tower's sequencer at half speed (free: a step every second monster), normal, or double (two steps a monster). Double speed is bought once for each tower, at its full price, between waves: turn K2 up, then SEL. Shots cost nothing: coins are for towers (50 to 200 each), upgrades and double speed (both at the tower's price). A wave won without losses pays for about two more, and the next wave's monsters are matched to that. A step's hits share its damage, so rolls are there for the sound. Rests charge a tower: the more monsters it lets by, the harder its next note hits. Playing by hand is weaker, and doubled when in time. The tune keeps playing when no monster is near (unless SOUNDS is Hits only), but only monsters are shown on the path.

**Jam**, on the title page, has no monsters, waves or money. Notes march along the path instead, every tower and upgrade is free, and SAVE keeps the result as a song.

**Waves** never end. Each has its own chord, which the towers follow, and its own spacing of monsters, which is its rhythm. Every ten waves the tempo goes up by 5 BPM and the monsters come round again, tougher.

**Difficulty** (GLO): Easy, Normal (monsters have 60 % more health than on Easy) and Hard (110 % more). The extra comes in over the first six waves. Boss solos start at four, five and six notes.

**Boss solos.** Every tenth wave ends with a boss. Twice, it plays a phrase and lights the keys. Play the same notes back in order (any octave) on a tower within ten squares of it: each solo won takes half its health. On Easy the next key glows.

**MIDI clock.** Follow takes clock, Start and Stop from USB or the TRS jack; Start lines the bars up, Stop pauses the wave. Send puts the game's clock out over USB.

## Install

Back up your FM-1 first. Download the `.fwsc` file from the [latest release](https://github.com/bitmat1/keeptime/releases/latest), or build it (below), and install it with M-Flasher or `fm1-base/tools/fm1_install.py`. Keep Time cannot read what another firmware saved, and saving in it may overwrite that work. To go back, install any other firmware the same way; if it does not start, hold OCT- while switching on.

## Build

```sh
git clone --recursive https://github.com/charlesvestal/fm1-base base   # once
base/tools/setup_toolchain.sh   # once: JieLi's toolchain. On macOS, Docker or podman must be running
./build.sh        # app/build/keeptime.fwsc; --release X.Y for keeptime-X.Y.fwsc. Uses ../FractalScope/base (or FM1_BASE, or a clone in base/)
host/run.sh       # every check that needs no FM-1; screenshots and WAVs in build/
```

`web/` is the whole game for a phone or a computer: open `web/index.html`. Its art is the source of the firmware's sprites (`tools/gen_art.py`), and its rules must match the firmware's (`host/parity.sh`).

## Licence

MPL-2.0. Built on [fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp). `app/dsp/fmath.h` and the reverb's line format come from FractalScope.
