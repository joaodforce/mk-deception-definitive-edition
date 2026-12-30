# Building from source

The [builder](../README.md#setup) does all of this for you. Follow this guide if you want to change the code. Building by hand on Windows has not been tested yet.

## 1. Install the tools

On a Mac, you need Apple's command line tools and [Homebrew](https://brew.sh):

```sh
xcode-select --install
brew install sdl3 pkg-config go
```

On Windows, install [MSYS2](https://www.msys2.org), open **MSYS2 CLANG64** from the Start menu, and do this and all later steps in that window:

```sh
pacman -S --needed git zsh mingw-w64-clang-x86_64-{clang,python,pkgconf,sdl3,go}
```

Go is only for the built-in Tailscale, which helps two players connect [over the internet](ONLINE.md). The first build downloads Tailscale's code.

## 2. Get the code

```sh
git clone https://github.com/joaodforce/mk-deception-definitive-edition.git
cd mk-deception-definitive-edition
```

## 3. Set up your discs

Each disc can be a disc image (`.iso`, `.bin` with or without its `.cue`, `.img`, `.mdf`, and for the GameCube also `.gcm`, `.ciso` or `.rvz`), a `.7z` or `.zip` archive with one inside, or a folder with the disc's files. If a file is missing, setup says which.

```sh
python3 setup.py --gamecube "path/to/game"
```

Add an option for each other disc you have:

| Disc | Option |
|---|---|
| *Deception*, PS2 | `--ps2 "path/to/game"` |
| *Deadly Alliance*, PS2 | `--deadly-alliance "path/to/game"` |
| *Deadly Alliance*, GameCube | `--deadly-alliance-gamecube "path/to/game"`, together with the PS2 disc |
| *Armageddon*, PS2 | `--armageddon "path/to/game"` |
| *Mortal Kombat 4*, PlayStation | `--mortal-kombat-4 "path/to/game"` |

Unpacking archives needs about 5 GB of free space. The finished setup takes about 1 GB, or 2.5 GB with the PS2 disc of *Deception*.

To add a disc later, run setup again with all your discs. Three of them can also be added alone. Do that before you build, because the build takes the pictures of the arenas:

```sh
python3 tools/deadly_alliance.py "path/to/deadly alliance.iso"
python3 tools/armageddon.py "path/to/armageddon.iso"
python3 tools/mk4.py "path/to/mortal kombat 4.bin"
```

The first of these adds the arenas, minigames, outfits and third fatalities. The fighters of *Deadly Alliance* need the whole setup.

## 4. Build and play

```sh
./build.sh
./scorpion
```

On Windows you can also double-click `scorpion.exe`. If the game stops, `log.txt` next to it says why. `log-before.txt` is the log of the run before.

After updating with `git pull`, do steps 3 and 4 again.

## Options for `scorpion`

| Option | What it does |
|---|---|
| `--screen 1` | Starts at the main menu |
| `--select` | Starts at character select, against the computer |
| `--versus` | Starts at character select, for two players |
| `--arena data/beetlelair.ssf --fight SCORPION SUB-ZERO` | Starts a practice fight. The arenas and fighters are the `.ssf` files in `data`. Without `--arena` it is the Sky Temple |
| `--skill 0` to `--skill 4` | With `--fight`: how hard the computer fights. The original's default is 2 |
| `--deep-blacks` | Darker blacks than the PS2 version |
| `--crt 50` | The look of an old television, from 0 to 100 |
| `--lit-finishers` | The arena stays lit during finishing moves |

The last three only count for that start. To keep them, use Deep Blacks and CRT Look in Game Options, Video, and Dark Fatalities in Game Options, Kombat.
