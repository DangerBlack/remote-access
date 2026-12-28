# Remote Access

A physics puzzle platformer for the **Nintendo DS**. You are a netrunner breaking through thirty firewalls, and your only tool is the stylus: draw a shape, pick what it is made of, and it becomes real.

**[Download the latest ROM](https://github.com/DangerBlack/remote-access/releases/latest)** · 30 sectors · English and Italian · homebrew, MIT

| | | |
|:---:|:---:|:---:|
| ![Title screen](docs/images/title.png) | ![A rubber bar sends a turret's bullet back](docs/images/reflect.png) | ![An ice block holds a button down while the player bounces on a rubber bar](docs/images/ice.png) |
| Thirty firewalls ahead | Rubber sends bullets back | Ice melts: be quick |
| ![A metal box about to fall on a lever](docs/images/catapult.png) | ![A ball about to bounce off a tilted bar](docs/images/billiards.png) | ![A bar placed in front of a turret](docs/images/siege.png) |
| Drop a weight, get launched | Set the cushion, then press | Choose your ground |

## How it plays

- **Draw anything.** An open stroke becomes a bar; a closed one becomes a circle, a box or a polygon that follows your drawing. Shapes fall, roll, stack and tip levers.
- **Five materials.** Bouncy rubber, light polymer, heavy conductive metal, ice that melts in 12 seconds, and aerogel that floats up.
- **Memory is your ink.** Every shape uses some, and erasing it gives it all back, so you never get stuck.
- **Fixed defences.** Turrets, lasers and scanners never chase you. Block them, crush them, or return the shot.
- **No lives.** You restart from the last checkpoint at once.
- **Generated 8-bit music**, with a different arrangement for each sector. You can turn it off in Options.

## Controls

| Action | Control |
|---|---|
| Move | D-pad left/right, or Y/A |
| Jump | D-pad up, X or B |
| Draw a shape | Stylus |
| Erase a shape | Tap it |
| Erase everything | SELECT |
| Change material | L / R, or tap the toolbar |
| Pin (the bar stays up and turns) | D-pad down, or tap its icon |
| Pause | START |

## Running it

**On a real DS:** copy `remote-access.nds` to your flashcard's SD card and launch it. The ROM uses an old header format on purpose, because older R4 cards hang on "Loading" with the modern one. It is developed on an original R4; other cards are untested.

**On an emulator:** open the `.nds` file. It is tested automatically in DeSmuME.

The game saves by itself to `remote.sav` in the root of the SD card. If the card can't be accessed you can still play, and the menu tells you that saving is unavailable.

## Building

You need Docker and `make`. The [BlocksDS](https://blocksds.skylyrac.net/) toolchain comes from its Docker image.

```sh
make rom         # builds remote-access.nds
make -j8 test    # tests the game logic on the PC (needs gcc)
make replay      # replays the solutions inside the real ROM (needs python3, mtools and dosfstools)
```

Among the tests, a bot solves all thirty sectors, and `make replay` feeds the same inputs to the ROM in an emulator.

| Path | Contents |
|---|---|
| `source/` | Game code. Physics, rules, levels, menus and music don't depend on the DS |
| `arm7/` | Second processor's code, adapted from BlocksDS for old flashcards |
| `tests/` | PC tests, the bot and the emulator scripts |
| `docs/DESIGN.md` | Design notes, in Italian. **Spoilers: it contains the whole story** |

Code comments and design notes are in Italian.

## Licence

[MIT](LICENCE.md). Third-party components keep their own licences, listed in [`licenses/`](licenses/README.md).

This is an unofficial homebrew project, not affiliated with or endorsed by Nintendo. It contains no Nintendo code or assets.
