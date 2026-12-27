# Mortal Kombat Deception Definitive Edition

An unofficial port of *Mortal Kombat: Deception* (2004) for Mac and Windows. On a Mac you can also make apps for iPhone, iPad and Apple TV. It compiles the game's decompiled code for these systems and draws it with a new renderer.

**There are no game files here. You need your own GameCube disc of the game.** This project is not connected to or endorsed by the owners of Mortal Kombat.

## Which discs you need

Use the USA versions. Only the first one is required.

| Disc | What it adds |
|---|---|
| *Deception*, GameCube | The whole game, and Frozen Katakombs, a stage that is unfinished on the disc and completed here |
| *Deception*, PS2 | Sharper textures, clearer music and voices |
| *Deadly Alliance*, PS2 | Fifteen arenas, Test Your Might, Test Your Sight, and two outfits and a third fatality each for six fighters |
| *Deadly Alliance*, GameCube | Fifteen fighters and that game's versions of six more, with their full move sets, including weapon impalement and reversals. Also the training lessons of all 21 in Konquest. Needs the PS2 disc of *Deadly Alliance* too |
| *Armageddon*, PS2 | Motor Kombat, a kart race for up to four players on one screen or eight online |
| *Mortal Kombat 4*, PlayStation | A second fatality for Johnny Cage and Reptile. Needs both *Deadly Alliance* discs too |

## The builder

The builder makes the game for you, without a command line: choose your discs, choose what to make and press Build. On a Mac with Apple silicon it makes the Mac app and, with the PS2 disc, an iPhone and iPad app and an Apple TV app that you sign yourself. On 64-bit Windows 10 and 11 it makes a folder with the game, ready to play. It needs an internet connection the first time.

Get `MK-Deception-Builder-mac.zip` or `MK-Deception-Builder-windows.zip` from the [releases](https://github.com/joaodforce/mk-deception-definitive-edition/releases). Apple does not know the app, so macOS stops its first start: open System Settings > Privacy & Security and press Open Anyway. Windows may do the same: press More info, then Run anyway. Unpack the whole .zip first. To set things up by hand instead, go on reading.

## Setup

You need a Mac with Apple silicon, or a PC with 64-bit Windows 10 or 11.

1. Download the builder from the [releases](https://github.com/joaodforce/mk-deception-definitive-edition/releases): `MK-Deception-Builder-mac.zip` or `MK-Deception-Builder-windows.zip`. Unpack the whole file.
2. Open it. The builder isn't signed, so your computer blocks it the first time. On a Mac, go to System Settings > Privacy & Security and press Open Anyway. On Windows, press More info, then Run anyway.
3. Choose your discs, choose what to make and press Build. The first build needs an internet connection.

You can also [build from the source code](docs/BUILDING.md).

## Guides

- [Controls](docs/CONTROLS.md): buttons, two players, mouse, Konquest and fatalities
- [Playing online](docs/ONLINE.md)
- [Picture options](docs/PICTURE.md): texture filter, HDR and old television look
- [iPhone, iPad and Apple TV](docs/APPLE-DEVICES.md): installing, touch controls and shared saves
- [Building from source](docs/BUILDING.md)
- [Decisions](docs/DECISIONS.md): how the port works and what is missing

## Good to know

- **AI:** this project relies heavily on AI for development and testing, so mistakes can happen. The characters, arenas, textures, music and voices come from the original discs. AI was not used to generate or replace them. [How I use AI](https://joaodforce.github.io/mk-deception-definitive-edition/#ai).
- **Accuracy:** the port is not tournament accurate. I try to keep the feel and the rules of the original, but some rules may work differently.
- **Konquest** can be played to its ending. It is new and has mostly been played by an automatic test, so it may have bugs.
- **Bugs and balance problems:** [open an issue](https://github.com/joaodforce/mk-deception-definitive-edition/issues). Don't attach files from your discs.

The port's own code is under the [MIT licence](LICENSE). [NOTICE](NOTICE.md) says where everything else comes from.
