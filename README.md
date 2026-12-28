# Mortal Kombat Deception Definitive Edition

A native port of *Mortal Kombat: Deception* (2004) to modern computers. It runs the game's own decompiled code directly, with a new renderer, and aims to look and feel exactly like the original.

This is an unofficial fan project, not connected to or endorsed by the owners of Mortal Kombat. **It contains no game files. You need your own copies of the game.**

## What works today

Arcade mode, from the main menu up the opponent tower to the ending and credits, plus versus and practice. All 26 fighters and all 22 arenas are open, with weapons, throws, blood, fatalities, hara-kiris, sound and music. Chess Kombat and Puzzle Kombat work too, against the computer or a second player. In the Krypt you can spend the koins you win, and see what you found under Kontent. Player profiles, options, the pause menu, move lists and the title videos work, and your progress is saved.

With the *Armageddon* disc you can race in Motor Kombat: five tracks, ten drivers, against the computer or with up to four players on a split screen. Up to eight players can race online.

Konquest can be played from the first lesson to the ending, with its realms, quests, training, chests and krypt keys. It is new and has mostly been played by an automatic test, so expect rough edges. It needs a player profile: the first start offers to create one. Press Change style in the main menu to choose another, and set the one to start with under Profiles, View Profile.

MK ONLINE in the main menu lets two players fight, or play Chess Kombat or Puzzle Kombat, straight from one computer to the other. There is no server. Whoever hosts gets an invite to send to the other player; on the same network, the host simply appears in the list. Both need the same version of the game, made from the same discs. Over the internet, the host's router has to let the game in. The game asks it to, and if that fails, either forward UDP port 26004 to the host's computer, or choose TAILSCALE SIGN IN on both computers. For that you need a free [Tailscale](https://tailscale.com) account, and the other player has to be on your Tailscale network. You don't need to install Tailscale. **Playing over the internet, with or without Tailscale, has not been tried yet**; so far matches were only played on one network. Only play with people you trust. [How it works](docs/DECISIONS.md#playing-online).

It runs on Macs with Apple silicon and on 64-bit Windows 10 and 11. Windows is new: the game itself is tested there, but setup and building on Windows are not yet.

## Which discs you need

| Disc (USA version) | |
|---|---|
| GameCube | Required, and enough to play |
| PS2 | Optional, for the best result: sharper textures and clearer music and voices |
| PS2, *Mortal Kombat: Deadly Alliance* | Optional: adds its Test Your Might and Test Your Sight to Kontent in the main menu, for one or two players, fifteen of its stages to the arena choice, and two outfits and a third fatality each for six fighters |
| GameCube, *Mortal Kombat: Deadly Alliance* | Optional: with the PS2 disc of the same game, adds fifteen more fighters to play as, and that game's own versions of six who are in both |
| PS2, *Mortal Kombat: Armageddon* | Optional: adds Motor Kombat, its kart racing, to the main menu, for up to four players on one screen or eight online |
| PlayStation, *Mortal Kombat 4* | Optional: with the fighters from *Deadly Alliance*, gives Johnny Cage and Reptile the second fatality they had in that game, with its sounds. The others have theirs without it |

With both, everything you see and hear comes from the PS2 disc, except Goro and Shao Kahn, who are only on the GameCube disc. You can play as them either way. [More about the two discs](docs/DECISIONS.md#two-discs).

## Setup

1. Install the tools.

   On a Mac, you need Apple's command line tools and [Homebrew](https://brew.sh):

   ```sh
   xcode-select --install
   brew install sdl3 pkg-config go
   ```

   On Windows, install [MSYS2](https://www.msys2.org), open **MSYS2 CLANG64** from the Start menu, and do this and all later steps in that window:

   ```sh
   pacman -S --needed git zsh mingw-w64-clang-x86_64-{clang,python,pkgconf,sdl3,go}
   ```

   Go is only for the built-in Tailscale, which helps two players find each other over the internet. The first build fetches Tailscale's code.

2. Get this repository.

   ```sh
   git clone https://github.com/joaodforce/mk-deception-definitive-edition.git
   cd mk-deception-definitive-edition
   ```

3. Point setup at your game: a disc image, a `.7z` or `.zip` archive with one inside, or a folder with the disc's files. If a file the port needs is missing, setup says which. Archives need about 5 GB of free space while they are unpacked, and the finished setup takes about 1 GB, or 2.5 GB with the PS2 disc.

   ```sh
   python3 setup.py --gamecube "path/to/gamecube game"
   ```

   If you have the PS2 disc too, add `--ps2 "path/to/ps2 game"`. You can also do that later.

   For the minigames, stages, outfits and fatalities of *Mortal Kombat: Deadly Alliance*, add `--deadly-alliance "path/to/deadly alliance game"`. If the game is already set up, `python3 tools/deadly_alliance.py "path/to/deadly alliance.iso"` adds only those. Do that before you build, so that the build can take the pictures of the stages.

   For the fighters of *Deadly Alliance*, add `--deadly-alliance-gamecube "path/to/deadly alliance gamecube game"` as well. They need both discs of that game, and setup has to run as a whole for them. On the character select, Select (C on the keyboard) turns the portrait of a fighter who is in both games over to the other version.

   For Motor Kombat, add `--armageddon "path/to/armageddon game"`, or run `python3 tools/armageddon.py "path/to/armageddon.iso"` if the game is already set up.

   For Johnny Cage's and Reptile's second fatalities, add `--mortal-kombat-4 "path/to/mortal kombat 4 game"`, or run `python3 tools/mk4.py "path/to/mortal kombat 4.bin"` if the game is already set up.

4. Build and play.

   ```sh
   ./build.sh
   ./scorpion
   ```

   On Windows you can also double-click `scorpion.exe`. If it stops, `log.txt` next to it says why.

After updating with `git pull`, run steps 3 and 4 again.

The game starts as the original does, with its logos and title. In Versus, a second player joins on the character select screen by pressing Start on another controller, or Enter on the keyboard. In Practice, Select (View on an Xbox controller, C on the keyboard) puts the match back to its beginning.

| Option | What it does |
|---|---|
| `--screen 1` | Straight to the main menu |
| `--select` | Straight to character select against the computer |
| `--versus` | Character select for two players |
| `--skill 0` to `--skill 4` | With `--fight`: how hard the computer fights, 2 being the original's default. In the menus, use Game Options |
| `--arena data/beetlelair.ssf --fight SCORPION SUB-ZERO` | Straight into a practice fight; the arenas and fighters are the `.ssf` files in `data`. Without `--arena` it is the Sky Temple |
| `--deep-blacks` | Darker blacks than the PS2 version. To keep them, turn on Deep Blacks in Game Options, Video |
| `--crt 50` | The vivid shades and colours of an old television, from 0 for none to 100. To keep it so, set CRT Look on the same page |
| `--lit-finishers` | The arena stays lit during finishing moves. To keep it that way, turn off Dark Fatalities in Game Options, Kombat |

## Texture filter

The textures are shown twice as fine, with smooth edges in place of jagged ones. This happens while the game runs and adds no detail. Texture Filter in Game Options, Video, also in the pause menu, switches it off and on. The game remembers the choice. On the Apple TV it starts switched off. [How it works](docs/DECISIONS.md#texture-filter).

## HDR

Frame Rate in Game Options, Video, also in the pause menu, shows how many pictures a second you get, how long the slowest one took and how many lines the picture has.

On an HDR screen, HDR in Game Options, Video makes fire, sparks, weapon trails and magic brighter than white, and the eyes of Scorpion, Sub-Zero and Smoke glow. It is off at first. Turning it on opens a short setup, where you choose how bright they get. On an Apple TV it first asks how bright your television gets. To see the setup again, turn HDR off and on.

## Apple TV

With a Mac, Xcode and an Apple developer account, you can put the game on your own Apple TV 4K. Do the setup above first, and pair the Apple TV in Xcode (Window > Devices and Simulators).

```sh
brew install xcodegen
MKD_REGISTER=1 MKD_TEAM=ABCDE12345 apple-tv/build.sh "Living Room"
```

Use your own team's ten letters and digits, and your Apple TV's name. With a paid account the app runs for a year; then run this again. The app contains files from your discs, so do not share it. `MKD_REGISTER=1` lets Xcode register the app and your Apple TV with your developer account; leave it out after the first time.

Put the game in the top row of the home screen and move up from its icon: shortcuts there open Arcade, Versus, Konquest, Chess, Puzzle Kombat or the Krypt directly. Konquest asks which profile to use if none is loaded. Top Shelf in Game Options, General turns them off.

You need a game controller to fight. The remote works in the menus: move a finger on it to go through the options, click to choose, and press Back to go back. It is also enough for Puzzle Kombat: the sides of the ring move and drop the pieces, a click turns them, Back uses the super move and Play/Pause pauses.

## iPhone and iPad

This works like the Apple TV: the setup above, Xcode and an Apple developer account. Connect the iPhone or iPad to the Mac, unlock it and trust the Mac.

```sh
brew install xcodegen
MKD_REGISTER=1 MKD_TEAM=ABCDE12345 ios/build.sh "Name of the iPhone"
```

Without a controller there are buttons on the screen. In the menus, tap what you want, also the profile at the bottom of the main menu to change it; a stroke up or down goes through a list. To pick a fighter, tap the portrait, change the outfit with OUTFIT if you like, and tap SELECT. In Motor Kombat the kart drives by itself: steer with the left thumb. Game Options, MOTOR KOMBAT has a GAS button instead, and steering by tilting the device. In Konquest, drag in the middle of the screen to look round, touch RUN to start or stop running, tap the compass for the map, and tap the calendar to meditate. The buttons go away while a controller is connected. It has been played on an iPhone; on an iPad only in Apple's simulator. [How the buttons work](docs/DECISIONS.md#iphone-and-ipad).

## Sharing saves through iCloud

With a paid Apple developer account, the Mac, the Apple TV, the iPhone and the iPad can share player profiles, with their koins, unlocks and Konquest. On the Mac this puts a signed app into the Applications folder in your home:

```sh
brew install xcodegen
MKD_TEAM=ABCDE12345 mac-app/build.sh
MKD_ICLOUD=1 MKD_TEAM=ABCDE12345 apple-tv/build.sh "Living Room"
MKD_ICLOUD=1 MKD_TEAM=ABCDE12345 ios/build.sh "Name of the iPhone"
```

Play with that app from then on. It contains files from your discs, so do not share it. All devices must use the same Apple account. Options stay separate on each device. [How profiles are joined](docs/DECISIONS.md#sharing-saves).

## Controls

The game shows the buttons of the controller you hold: PlayStation, Xbox or Nintendo, or the keys of the keyboard. It changes over when you pick up another one.

| | Keyboard | PlayStation | Xbox |
|---|---|---|---|
| Move | W A S D or arrows | D-pad or left stick | D-pad or left stick |
| Attacks 1, 2, 3, 4 | T, U, G, J | Square, triangle, cross, circle | X, Y, A, B |
| Block | Space | R2 | RT |
| Change style | Left Shift | L1 | LB |
| Throw | Left Ctrl | R1 | RB |
| Pick up a weapon | Tab | L2 | LT |
| Start, pause | Return or Esc | Options | Menu |

To change the buttons, open the controls page in the options of the main menu, or Controls in the pause menu's options. It has a page for the controller you use and one for the keyboard. Each controller keeps its own buttons if it says which one it is, as PlayStation controllers do; all others share a set. Vibration can be turned off there. The light of a PlayStation controller takes the colour of your fighter or of the realm you are in; that can be turned off there, too. A DualSense also lets you feel how hard a hit was, unless you choose the original's rumble there. Menus always use the same buttons: Return, cross or A chooses, and Esc or the button shown beside Back goes back.

The keys are those of Mortal Kombat 9 on the PC, with its Tag key picking up weapons.

**Two players.** No controller belongs to a player beforehand. Whatever you use to choose a match, controller or keyboard, is player 1. The next one to press Start (Enter on the keyboard) is player 2, on character select or, in Arcade, also during a fight. In Motor Kombat a third and a fourth can join the same way. They keep their places until you are back in the main menu. The keyboard and mouse are for one player. If a player's controller is lost, the game pauses; that controller takes its place again when it is back, and Start on a free one takes it over. In Practice, Konquest and the Krypt, and online, everything you have connected works at once.

Controllers keep working while another window is in front, and the game goes on. The keyboard and the mouse only count while the game is in front.

The select screens list what your buttons do there, such as the arena, the outfit and going back. If player 2 goes back, only player 2 leaves.

In practice, You Control in the pause menu's options lets you move the opponent, for example to put them in a corner. Quit Game at the end of the main menu closes the game.

The mouse works in the menus too: point at something to select it and click to choose it. Right-click goes back, and the wheel moves up and down. To change the profile, press Left Shift in the main menu or click the profile at the bottom. In the Krypt, click the gravestone in front of you to open it, and beside it to walk that way. On the chess board, click a piece and then a square.

In Puzzle Kombat, down speeds the pieces up, up drops them at once, attacks 3 and 4 turn them, and attack 1 uses the super move when the bar is full.

In Konquest, you walk with the left stick or the movement keys, and turn the camera with the right stick or Q, E, R and F. Unlock the small teleporters you find by interacting with them; the map then takes you from one to another. Quests in the pause menu, or on the map, lists the side quests you were given in each realm and who asked. Choose one to mark that person on the map. The map also counts the treasure you have found.

| | Keyboard | PlayStation |
|---|---|---|
| Talk, open, go in | G | Cross |
| Run | Space | R2 |
| Meditate, to let time pass | J | Circle |
| Punch | T | Square |
| Map | Left Ctrl | R1 |
| Inventory | U | Triangle |

Fatalities work as in the original: when the opponent is dizzy, enter the whole sequence within 0.83 seconds, from the right distance. Every fighter's fatalities and hara-kiri are on the last page of the move list in the pause menu; from the first page, press left. To try them without a fight first, choose Fatality Training under Kombat: the opponent stays dizzy, and the inventory button shows the move.

## More

- [Decisions](docs/DECISIONS.md): why the port is built this way, how it works, and what is missing.
- [NOTICE](NOTICE.md): where the code comes from and who owns what. Our own code is under the [MIT licence](LICENSE).
