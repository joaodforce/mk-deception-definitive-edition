# Decisions

Why the port is built the way it is, how the parts fit together, and what is still missing.

## Goals

- **Keep the look and feel.** Where speed or a new feature would change how the original looks or plays, the original wins. The PS2 version is the reference.
- **Be a real port.** The game runs as an ordinary program. It does not imitate a console while you play, so an old game costs a modern machine very little.
- **Take the time to do it well.** macOS on Apple silicon comes first, then Windows. Comfort features for casual play come after the original is complete.
- **Publish no game files.** Everything that belongs to the game comes from your own discs.

## Branches

- `main` holds what is released. It only changes when a new version is published.
- `dev` is where new work goes. Start from it, and send pull requests to it.

## Why not a recompilation

A static recompilation of the PS2 version already existed ([ps2-native-recomp](https://github.com/exoteric33/ps2-native-recomp)), so we tried it first. It worked: every offline mode started on an Apple M5, and a fight ran at 60 frames per second at double resolution.

It translates the PS2 program, though, and then has to imitate the PS2's graphics chip while the game runs. At triple resolution the same fight fell to 44 frames per second. It is also hard to extend, because the translated code is not readable source.

We stopped working on it and kept it as a reference: we compare our pictures with the ones it draws. None of its code is in this repository.

## The approach we chose

The game is built on RenderWare, a graphics library that already separates the game from the machine. That is the right place to cut:

| Layer | What we use |
|---|---|
| Game rules, moves, camera, scripts | Decompiled C from [mk-deception](https://github.com/ShulkMaster/mk-deception), with small patches |
| RenderWare core (models, skeletons, materials) | [gameware](https://github.com/ShulkMaster/gameware), with small patches |
| Drawing | Our own renderer on SDL 3's GPU interface |
| Sound | Our own mixer, following the rules of the original sound library |
| Window, keyboard, controllers | SDL 3 |

In our tests of the first prototype, a frame took 1.2 to 2.1 milliseconds at 4K on an M5. A 60 frames per second game has 16.7.

### Why the GameCube code

The PS2 and GameCube versions are nearly the same game, and the GameCube one is the version being decompiled into readable C. Its shipped disc also includes names for the program's functions. The two versions do number some things differently, such as sounds and script functions, so the port translates between them.

### Why the PS2 art

We compared the files on all three versions:

- **Xbox and PS2** are close to identical. Of 5,312 textures they share, 4,799 have exactly the same colours, and all 12,580 animations match byte for byte. The Xbox adds some better files: clearer Konquest voices, larger character biographies and a few bump maps.
- **GameCube** is the weakest: compressed textures, lower quality voices and smaller videos. It is the only one with Goro and Shao Kahn as playable fighters.

So the PS2 version is the base. Better Xbox files may become an optional extra. Bump maps would be off unless you turn them on, because they change how the PS2 version looked.

## Two discs

The GameCube disc is enough to play. If you add the PS2 disc, its files take over, because they are better.

| What | GameCube disc only | Both discs |
|---|---|---|
| Data tables inside the program (moves, reactions, text) | GameCube | GameCube |
| Models, textures, animations, scripts, menus | GameCube | PS2 |
| Sound and music, and their tables | GameCube | PS2 |
| Goro and Shao Kahn | GameCube | GameCube |
| Character select | GameCube | GameCube layout, PS2 pictures |

`setup.py` leaves a marker in `data/`, and `build.sh` then builds for that disc. The two discs number their files, sounds and script functions differently, so one program cannot simply take files from both.

`tools/gamecube.c` turns the numbers in the GameCube's files around once, at setup, because that console stores them the other way round. Textures and model corners keep the GameCube's layout and are unpacked while loading (`src/gctexture.c`, `src/gcmesh.c`). Alpha is often a second picture, which is joined with the first. Moving pictures without one, such as the clouds of the Sky Temple, keep the alpha of the picture they replace, as on the console (`frame_keeps_alpha` in `src/sections.c`). That includes the dark Raiden's lightning, which is marked as red at the same time (`turn_red` in `src/assets.c`); the two marks have to live side by side. `tools/gamecube_sounds.py` rearranges the sound banks; the sounds stay in the GameCube's own compression.

We compared the two sets of files. Of about 23,000 animations, 21,935 are exactly the same. All 13,138 sound commands in the banks we could match are the same, and the 6,151 waves we could match rise and fall together. All arenas and fighters were compared side by side and look nearly the same. These differences belong to the disc:

- Skies and some textures are a little blocky, and music is at 22 kHz instead of 32.
- Flames and a few other glowing parts have colours where the PS2 only has shades of grey.
- The rubble on Falling Cliffs is orange, where the PS2 has grey.
- Hotaru, Jade and Raiden have no grunts of their own on the GameCube and use Dairou's, Li Mei's and Sub-Zero's. Raiden's crackling lightning is silent.

The GameCube's code reads one row past a table when Goro strikes while turned around. We added the row the console found there.

### Goro and Shao Kahn beside the PS2's fighters

The PS2 disc does not have them. We compared every script that both discs have, word by word, and that showed which numbers differ: script functions, sounds, sound banks and one column of the move lists. `tools/bosses.py` changes those numbers once, at setup, and adds the two to the PS2's files. The game itself has no special case for them.

- Their models, animations and voices are the GameCube's, so their textures are a little softer than the others'.
- The announcer's lines for them come from the GameCube too.
- Character select uses the GameCube's layout, because the PS2's has 24 places and this one has 27: the two of them and a random fighter. Pictures come from the PS2 wherever it has the same one. The fighters are in the GameCube's order. The sky, its lightning and the turning light behind VS are the PS2's, because the GameCube's screen does without most of their movement.
- The main menu shows a random fighter you can play. The PS2 has no large picture of these two, so theirs is the GameCube's.
- Three finishing moves have another version for when Goro is the loser: one each of Dairou's, Kenshi's and Sub-Zero's. Those come from the GameCube. Its other small changes to scripts stay out, so the PS2's 24 fighters play as they do on the PS2.

### Which copies work

`tools/discs.py` knows a game by the files in it, not by a hash, so a changed or repacked copy works if it has the files the port reads. It opens disc images and folders with the files already taken out, also when the names are in small letters or the game is one folder further down. A missing or cut-off file is named.

The main program is the exception. Its tables are read from fixed places, so it has to be laid out as in the USA version: the same parts, with the same addresses and sizes. Another region's program is refused.

## How setup works

`setup.py` leaves you with four folders that Git ignores:

- `game/`: the decompiled sources at fixed versions, with `patches/` applied.
- `geninclude/`: tables generated from the programs on your discs. The decompilation leaves this data out of its own repository, and so do we.
- `data/`: the files that the current build uses, from the PS2 disc or the GameCube disc.
- `icons/`: the app's icons, see below.

It checks that every file the port reads is on your discs, and that the main programs are those of the USA versions, because tables are read from known places in them ([which copies work](#which-copies-work)). It fetches [decomp-toolkit](https://github.com/encounter/decomp-toolkit) to read the GameCube program. It does not need the original compilers, because it does not rebuild the original.

We publish patches instead of a modified copy of the decompilation. That keeps other people's work in its own place, shows exactly what we changed, and makes moving to a newer version a deliberate step.

`build.sh` compiles everything. `stubs.py` then writes placeholders for the game functions that are not ported yet. A placeholder that is reached prints `not ported yet: ...` once and does nothing.

### The icons

The icon is the game's title screen. Its picture is a part of the game, so the repository has only the recipe: `tools/icon.c` cuts the layers out of the title screen's video on your disc, and `tools/icon.py` packs them for Windows (`icons/mkd.ico`), for a Mac (`icons/mkd.icns`) and for an Apple TV (`apple-tv/Assets.xcassets`). Run `python3 tools/icon.py` to make them again.

- The finished screen is a loop in which PRESS START blinks. We take the mean of the pictures where it is darkest, which also removes the video's noise.
- An Apple TV moves an icon's layers against each other. Ours are the rays, the emblem, and the figure together with the lettering. No picture of the video shows those last two apart, so cutting between them would mean inventing what is behind the letters.
- The smallest icons for Windows and the Mac show only the emblem, because the lettering cannot be read there.
- The GameCube's video is the same film in another shape, so its icon looks the same, only softer.

## Running 32-bit code on a 64-bit machine

The game assumes that an address fits in 32 bits, and its scripts and tables store addresses that way. Rewriting every structure would have meant touching most of the code.

Instead, all of the game's memory sits in the same 4 GB region as the program. The upper half of every address is then the same, and `WIDE()` in `compat/runtime/wide.h` puts it back. Structures that scripts share with C get 32-bit twins.

This can fail silently: a field that is a number in one place and an address in another keeps only half of the address. That is how everybody in Konquest lost the gestures they make while they talk, such as the runner who sulks after losing his race. We then went through every script on the disc for tables that are passed as numbers, and found no other case.

Byte order matters too. Scripts set an object's flags by number, and the GameCube counts them from the other end of the word than a Mac or PS2 does.

Two more pieces depend on the machine:

- **Processes.** The game runs hundreds of small tasks that can sleep in the middle of a function. The original switched between them in assembly, and `src/proc.c` does the same for Apple silicon and for 64-bit Windows.
- **Rematches.** `src/snapshot.c` saves the whole state of the game once an arena is ready and restores it for the next match. Nothing is loaded again.

## Windows

The same source builds for both systems. What differs is small:

- **Addresses.** The program is linked at a fixed place below 4 GB and the game's memory goes there too, so the upper half of every address is zero. The memory stays below 2 GB, because some of the original's numbers are signed.
- **Alignment.** Intel processors stop on some 16-byte values that do not start at a multiple of 16, where a Mac does not mind. All of the game's memory now starts at one.
- **`long`** is 32 bits on Windows, so a structure that holds an address must not use it.
- **`longjmp`** in Windows walks back through every call and does not know the game's own stacks, so `src/windows_host.c` has a plain one.
- **The stack** is there in full from the start. Windows adds to it one page at a time, and a function with 64 KB on it stepped over the next page. The menus' videos crashed that way.

### Shaders

All shaders are in `src/shaders/shaders.glsl`. `tools/shaders.py` turns them into Metal's language, into SPIR-V for Vulkan, and into Direct3D's language, which Windows compiles when the game starts. The result, `built.h`, is kept in the repository, so only those who change a shader need `glslang` and `spirv-cross`.

On Windows, the game uses Direct3D 12 or Vulkan (`reach_card` in `src/renderer.c`):

- Direct3D 12 is the usual one. AMD cards from before the RX 5000 series get Vulkan. A player with an RX 570 had crashes in Konquest and a frozen PC with Direct3D 12, and none with Vulkan. We have no such card, so the cause is not known. The game tells these cards by how many numbers they work on at a time (`windows_old_amd` in `src/windows_host.c`), which also finds those inside a processor.
- Where one is missing or cannot open the window, the game takes the other. If Direct3D 12 loses the card, or a start shows no pictures, the next start uses the other one and stays with it.
- The Vulkan line in Video goes before all that, and counts from the next start on. Reset gives the choice back to the game. It is kept for each computer in `profiles.mkd.graphics`, and hidden during online matches like Full Screen.
- `SDL_GPU_DRIVER=vulkan` or `direct3d12` goes before everything and changes nothing that is kept.
- For tests, `MKD_OLD_AMD=1` stands for such an AMD card and `MKD_WITHOUT=vulkan` or `direct3d12` for a missing one.

The Windows builder brings its own build of SDL (`builder/sdl_windows.sh`), made from the official source with one line changed. With Direct3D 12, SDL notes the samplers of a picture in a table with 2048 places and takes a new table when the old one is full. It only looked whether the table was full, not whether the next ones still fit. Each piece of scenery needs seven, so a picture with about 300 pieces or more wrote past the end. Konquest's village does that in the rain, when the scenery is drawn a second time for the puddles. A player with an RX 6400 crashed there with 1.0.2, at an address that fits the end of such a table. The Frozen Katakombs do it in an ordinary fight too, and a player on 1.0.1 crashed there in the same call. On our NVIDIA card nothing happens, but counting shows the writes. Vulkan is not affected. SDL knows of it ([issue 16369](https://github.com/libsdl-org/SDL/issues/16369)); take the official file again once a release has the correction.

The game's processes have stacks of their own, and Windows only asks a program's crash handler about faults it can follow to the end of the thread's own stack. So until 1.0.2 a crash in a process, such as any in a Motor Kombat race, closed the game without the `stopped by` line in `log.txt`. `native_begin` in `src/proc.c` now has a handler where each of those stacks ends. The arenas' names wait in a buffer until the game closes, so a log of 1.0 to 1.0.2 that has them is from a game that closed by itself or was closed, and not from one that crashed.

Windows can take the graphics card away from a program, when its driver starts again or its memory is full. SDL then hands out no more memory and may itself stop at an address of 0, so both `src/renderer.c` and the crash handler in `src/windows_host.c` look for that error, show a message and close the game. `MKD_LOSE=300` takes the card away before picture 300, for tests with Direct3D 12. The log begins with the version (`src/version.h`, set before each release), Windows and the graphics cards.

### How it was tested

We ran the same fights on a Mac and on a Windows 10 PC with a GeForce GTX 960, and compared the pictures: every arena, every fighter's finishing moves, character select, rematches, practice and the computer opponent. With Direct3D 12 they match, except for single dots on edges and in fine patterns such as lattices, where graphics cards round differently. On that PC, drawing a 1080p frame with 4x edge smoothing takes about 3 milliseconds.

## Apple TV

`apple-tv/build.sh` turns the same source into a tvOS app. Xcode only links, signs and packs it; the game is compiled by the ordinary `build.sh`. What differs is small:

- **Game files.** An Apple TV app cannot keep files of its own for good, and there is no way for a player to copy some onto it. So `data/` goes inside the app. That makes it an app for your own Apple TV only: never pass it on.
- **Addresses.** The system moves the program to a different place each time, but it stays in the same 4 GB region as on a Mac, and the game's memory fits there too.
- **`new` and `delete`.** The game's C++ code brings its own. Seen from outside the program, they replaced the system's as well, and Apple's shader compiler crashed on the game's memory. Now only `main` can be seen from outside, on the Mac too.
- **Leaving.** The home screen can take over at any time. The game then stops drawing, and a fight is paused when you come back.
- **Shortcuts.** The row above the home screen (Top Shelf) comes from a small extension, `apple-tv/shelf/`. Each picture opens an address such as `mkdeception://chess`, and `src/shortcut.c` takes the game there: whatever runs gives way to the main menu, which goes on at once as if the player had chosen that line. So a missing gamepad or profile is refused in the same place and words as in the menu. For Konquest with saved profiles but none loaded, the list of profiles opens and Konquest follows the choice. A shortcut to what is already running only brings it back. Leaving Konquest this way saves whenever its pause menu would.
- **The shortcuts' pictures** are drawn by the game itself from your discs while the app is built (`apple-tv/shelf/pictures.swift`), so the repository has only the recipe. The extension needs no registration of its own with Apple.
- **Turning the shortcuts off.** The extension is a separate program and cannot read the game's settings. The usual shared place, an app group, has to be registered, so the choice goes into the app's part of the keychain, which the extension may read (`src/topshelf.m`). The home screen follows within a few seconds. For tests, `MKD_TOP_SHELF=1` shows the option on a Mac; with `MKD_SAVES`, an Apple TV's home screen changes only if that is set too.
- **The remote** counts as a very small controller. It helps player 1 through the menus and never takes a player's place. See "Controls".

**What is solid is drawn as solid.** A graphics chip leaves out what stands behind a solid wall, but only where it knows that the wall is solid. Most walls and roofs of Konquest and of many arenas are in the see-through part of the game's order, and count 255 as full strength rather than 128, so they were all taken for see-through. They count as solid now when every corner is at full strength and the picture has no hole and at most one dot in fifty that is slightly faint. Street lanterns light only the pieces that they touch, only what lies flat at the ground's height goes through the reckoning for rain, and what is the same everywhere is worked out once in small pictures: where the ground lies low, which gives the puddles their shapes (`make_low`), the rings of the drops (`rings_fragment`) and the reflection as rough ground shows it (`dull_fragment`). Soft shadows are softened in a picture of their own, with half the lines when the whole one has more than 1200, and a dot that no lantern reaches skips the rest of the reckoning. In dry weather that brings the village back to about what it took before the lanterns, shadows and grass were added.

**What walls will cover is not worked out.** The game paints an arena from the back to the front: in Quan Chi's Fortress, four layers of sky and cloud over the whole picture, and then the walls over them. So the depth of the solid pieces goes first (`draw_depths` in `src/renderer.c`), and the graphics chip leaves out what lies behind it. This changes nothing in the picture, except where something see-through that is painted before a wall stands in front of it and fills in the depth, such as the Fortress's pools: there the original shows what was painted before the pool, and never the wall. A piece that such a see-through part may cover is left out of the depth that goes first. It makes the Fortress about a quarter cheaper and the Portal about a sixth.

**What lies outside the picture is not sent.** The game leaves out whole objects beyond the picture's edges, but buildings and rocks that stand in many places are drawn here as copies of one object, and every copy went to the graphics chip, twice. In the Netherrealm that was two thirds of the scenery. Now each piece of each copy is checked against the picture's edges first (`out_of_view`), which leaves the picture the same and takes 0.2 ms of 0.5 from the processor on a Mac.

**What black bars will cover is not worked out either.** Talks in Konquest have bars above and below that cover a third of the picture, and the scene under them used to be drawn in full. `find_bars` in `src/renderer.c` looks for solid pictures over the whole width at the upper or lower edge, and the scene keeps to what is left between them. A close-up talk is about 17% cheaper.

**Thin things in large pictures are cut down to what shows.** A raindrop or a shaft of light is 4 dots wide in the middle of a picture of 64, on the disc as well. In a stage with many of them, such as the Dark Prison, the empty rest covered the screen almost four times over. `trim` in `src/renderer.c` cuts each one down to the part with something in it, with room for the soft edge. The picture is the same, and the Dark Prison is about 30% cheaper.

**Fewer lines where 4K is too much** (`src/ease.c`). On an Apple TV with the texture filter, HDR and the CRT look on, a few arenas and Konquest's streets take longer than a sixtieth of a second in 4K. When four of 120 pictures come late, the picture goes from 2160 lines to 1800, then 1620, then 1440. After twenty calm seconds it goes one step back up, as something else on the box may have been in the way for a moment; where a step up does not last, the next try waits twice as long, up to about ten minutes. What a place needed is remembered until the game is closed. `--size` turns this off. For tests elsewhere, `MKD_EASE=1` counts every picture above 1 ms as late.

## iPhone and iPad

The same program as on the Apple TV, built by `ios/build.sh` for iOS 15 and later. The picture has the screen's own shape, with at most 1440 lines, as more would only cost battery. A screen with 120 pictures a second still gets 60, because the game moves 60 times a second. With PORTRAIT MODE an iPhone, iPad or Android phone can be held upright, see below. Without it the game always lies down.

`src/touch.c` turns fingers into the original controller's buttons, and `src/touchart.c` draws the signs with the system's fonts:
- The buttons only show while no controller is connected. Touch is a device of its own in `src/input.c`.
- The attack buttons lie as on a PlayStation controller. Pick up is above them on the left and only appears next to a weapon that can be picked up. Style is above on the right, throw below on the left and block below on the right.
- A finger may slide from one button to the next, and a button takes touches a little beside it.
- The stick gives eight directions. In fights it stays in its place; in Konquest it is where the thumb comes down.
- TOUCH D-PAD puts a D-pad in the stick's place in fights, for those who want to see and hit each direction, such as for combos. Off at first. Everything else keeps the stick.
- The fight buttons can be moved and resized, in Controls, TOUCH. Only those: João finds Konquest, Puzzle Kombat and Motor Kombat good as they are. The stick and the D-pad are placed separately and can both be there.
- **PORTRAIT MODE** (Video, off at first) lets the screen turn upright with the phone. It is stored beside the saves and not in them, as it belongs to the device.
  - The picture is at the top and as wide as the screen. The camera sees as much from side to side as in the original's 4:3, and more above and below, so the fighters and the play area keep their size and only more sky and floor show (`renderer_taller`). The life bars and everything else that lies flat stay on the 4:3 in the middle, clear of the phone's camera.
  - At least 300 points stay free for the thumbs, so on a short phone the picture is less tall.
  - Menus are laid out for 4:3 then, and their lines are small on a phone, so a D-pad and SELECT are under them. Tapping a line still works.
  - Online both still run the same 16:9 game. Only the picture differs, so one player can hold the phone upright and the other not.
  - Turned in the middle of a fight, the life bars stay as they were laid out until the next fight.
- A window that is higher than wide has places of its own. Each place is kept from the nearest edges, in points, so it stays under the same thumb in another window. What was never moved stays where `buttons()`, `usual_stick()` and `pause_at()` in `touch.c` put it; `buttons_now()`, `stick_home()` and `pause_now()` are the player's.
- The places belong to the device, so they are in a file beside the saves (`profiles.mkd.touch`) and are not shared. They are written after every change, as a phone can close the game at any time.
  - It is in Game Options under Kombat and in the pause menu's Kombat page, and only on phones and tablets (`by_touch`). In an online match the pause menu leaves it out, as the page runs on both devices alike and the other may not have the line.
  - Each arm is exactly where the stick gives one direction alone, and between two arms it gives both, so a thumb can slide all the way round without lifting. The arms that are pressed light up, two for a slanted direction (`dpad_signs`).
  - If a quick slide crosses the middle between two steps of the game, only the side where the thumb is now counts, with the stick too. Before, left and right could arrive together.
  - For tests, `MKD_DPAD`, 0 or 1, stands for the option.
- In Konquest a drag in the middle of the screen turns the camera, and run stays on until it is touched again.
- Konquest has its own buttons, which say what they do: interact, punch and items, and a small one beside the stick for running. A tap on the compass opens the map, and one on the calendar starts or ends meditating. Hints that name a button say this instead.
- Puzzle Kombat has three buttons beside the right board: SUPER, and two arrows that turn the pieces the way they point. Cross turns to the left and circle to the right.
- The names of the fighting styles, and the realm's name in Konquest, move up to make room.
- Koins you get are shown beside the compass in Konquest and under the style's name after a fight, as the stick covers their usual place.
- Where one picks a fighter, the first touch on a portrait only shows who it is, and a finger can slide over the portraits. SELECT, under the right thumb, takes the fighter. OUTFIT and VERSION are beside the large picture, and only there if the fighter has more than one. In online matches these are the same presses as on a controller, so both players see the same.
- Motor Kombat has its own buttons, and two options on a page of their own in Game Options and in the race's pause menu. They are only there on an iPhone or iPad with the Armageddon disc (`motor_by_touch`).
  - AUTO ACCELERATE, on at first: the kart drives by itself, as a thumb that holds the gas has little time for the rest. Turned off, there is a GAS button in the corner. A thumb that has begun on GAS can go on to another button and keeps the gas until it is lifted or goes to BRAKE. The brake always wins, and backs up.
  - TILT TO STEER, off at first: the device is turned like a wheel, instead of the stick. Nothing happens within 2 degrees, and 26 are all the way (`touch_sticks`). `src/tilt_apple.m` asks the system which way is down, so it works the same however far the device leans back. The sensor only runs during a race with this option. Where there is none the stick stays. The left thumb is free then, so it has BRAKE, LOOK BACK and the lunge to the left. The lunge to the right is at the same height on the other side, and FIRE is where it was.
  - The dial is under the laps to make room, and the pause sign is at the top beside the middle, as the race tells its news at the bottom and the wrong way in the middle.
  - For tests: `MKD_TILTS` and `MKD_GAS`, 0 or 1, stand for the two options, and `MKD_TILT=tick:degrees,...` for the sensor, which a simulator does not have. `MKD_BY_TOUCH=1` shows the options on other computers.
- The sign for going back, at the top left, only shows where nothing else on the screen leads back (`pointer_wants_back` in `src/pointer.cpp`): not on the main menu, and not on a page with a line such as BACK or RESUME. On the chess board it shows while a piece is picked up. It waits a moment before it comes, so that it does not flash up between two pages.
- The buttons go away while somebody in Konquest speaks, and SKIP at the top right ends the talk, in place of the line that names a button. A touch before the first word counts too. They also go away during finishing moves, those of Puzzle Kombat too.
- In the menus a tap is a click of the mouse, so everything the mouse can do works by touch. On the page for the first profile the two choices have frames without a controller, as nothing else showed that they can be touched (`touch_choices` in `src/sprites.c`).

When the app goes to the background the game stops, and a fight is paused when you come back.

**Old iPhones** (`how_weak` in `src/main.c`). iOS 15 is the last system of the iPhone 6s, whose A9 is also the oldest chip that SDL's graphics can use. iPads with an A8 have iOS 15 too, but the game cannot start there.
- With a chip up to the A11 (iPhone 6s to X) the picture has at most 750 lines, edges are smoothed with 2 dots instead of 4, and pictures on slanted ground are looked up less carefully. The texture filter, the CRT look, Detailed Chess and Konquest's Playable Fighters, Detailed People, Warm Lamps, Soft Shadows, Grass, Wet Ground and Lava Glow start turned off (`settings_for_weak` in `game/src/game/settings.c`). Everything can be turned on in the options, and RESET goes back to this.
- Where that is still too slow, `src/ease.c` goes down to 625, 562 and 500 lines, as on the Apple TV. An A12 or A13 gets only this, from its usual lines. Newer chips stay as they were.
- `MKD_WEAK=2` or `1` does the same elsewhere, for tests. On a Mac the lighter level took at most 484 MB. No old iPhone has run the game yet, so its speed is not known.

The simulator's graphics report too few features for SDL, so `ios/simulator.m`, which is only in simulator builds, claims the missing ones.

## Android

The same program as on an iPhone, with the same touch controls, built by `android/build.sh` for 64-bit ARM and Android 10 or later.

- **Memory.** The game's scripts keep addresses in 32 bits, so the program, its memory and its stack have to lie in one window of 4 GB (see [Running 32-bit code](#running-32-bit-code-on-a-64-bit-machine)). Android puts an app's libraries anywhere. So the app only starts a small program (`android/main.c`), which reserves the window and has the system load the game into it (`android_dlopen_ext`). The game runs on a thread whose stack is in the window too. Android's tagged addresses are turned off for the app, as the tag would not survive 32 bits.
- **The discs' files** are in the app, not packed, so the game reads them where they lie (`src/android_host.c`, `src/datafile.c`). An app file can have up to 4 GB. A folder `data` in the app's own folder on the shared storage comes first. Tests use that, because then only the small program has to be sent again.
- **Pictures** go through Vulkan. SDL asks for some features by default that many phones lack, and the game does without them on Android: nothing is cut at a distance by the shaders, and what depth clamping did is done by moving depths in the matrix (`fit_depth` in `src/renderer.c`).
- **Smaller copies of textures** are made by ourselves on Android. SDL's own way asks for a copy 0 dots wide where a texture is not square, and Mali chips stop at that.
- **Rhythm.** Waiting for the screen in the usual way left the graphics chip idle in between. The phone took this for having time and kept the chip slow, so an S10e showed about 40 pictures a second. Now the newest picture is always shown (mailbox), and the game moves when Android announces a refresh of the screen (`android_beat`). The same fight then runs at 60 with the full 1080 lines, at half the chip's top speed. Screens with 90 or 120 pictures a second are asked for 60.
- Where a device is still too slow, `src/ease.c` lowers the number of lines, as on the Apple TV.
- **No Gradle.** The app is put together by Google's own small tools, `android/pack.py` and `tools/apk.py`. SDL's Java part is used as it is, and `Game.java` adds little to it.
- **Tests.** `MKD_TEST=1 android/build.sh install` makes a small app without the files, `MKD_PUSH=1` with it sends them. It takes the program's options from adb and is silent unless told otherwise: `adb shell am start -n dev.joaodforce.mkdeception/.Game --es args "'--fight SCORPION BARAKA --cpu 3 --window-test 900'"`.

## Speed

- **Hidden scenery.** Parts of an arena that let nothing through are drawn by a shader that says so. Apple's graphics chips then skip whatever such a part covers. In Beetle Lair that saves about a third of the drawing. Single dots on edges come out slightly different; nothing else does.
- **Keeping step.** The game moves in ticks of a 60th of a second. The time between two pictures is rounded to whole refreshes of the screen, so that on a 60 Hz screen each picture shows exactly one tick, not sometimes none and sometimes two.

## Matching the original picture

- Scenery colours are baked into the models, with 128 as full strength. The arena's all-round light is added to them, and the sum stops at 128.
- Eight arenas have distance haze, whose colour and reach are in the arena's file. The backdrop is drawn first and gets neither haze nor the all-round light.
- Fighters use the arena's own lamps. Some states bring their own lamps, such as being frozen or being an ice clone.
- A fighter on the right side is the same model with everything mirrored.
- The strength of the ice reflection comes from the PS2 code. How it mixes and mirrors was fitted to pictures of the PS2 version.
- In the practice arena, we checked all 136 parts against the original's memory.

- During a finishing move the scenery fades to black with distance, over half a second. Fighters and blood keep their full colour. We checked this against a finishing move in the PS2 version.

"Finish him" is placed relative to the original 640-wide screen. Following the window's width had pushed it up over the health bars.

In a wide window the timer stays in the middle, and the blades, names, icons and style names stay as far from the edges as on a 4:3 screen. Only the straight part of each health bar grows to meet the timer; the blades keep their shape. On a 4:3 screen nothing moves.

The bars stand 20 of the screen's 480 lines higher than on the PS2 (`NATIVE_BARS_UP`), with the timer, names, icons, lights and round markers. The original left that space for televisions that cut off the picture's edges. The horns and blades are now about as far from the top as the blades are from the sides. A television that still cuts off 5% takes the tips of the horns and blades; the bars, names and timer stay whole.

Two small changes from the original, in both shapes. The timer lies over the ends of both bars; the original drew the left bar over its rim. The three small lights sit two lines higher, against the bar, and the shadows run on under the timer. The original left a strip of shadow between bar and lights, and the shadows stopped in square edges beside the timer.

Noob-Smoke is two fighters. The game loads and moves both, and hides the one who is away. The renderer draws up to four fighters, two players and their partners, each with a shadow. Noob or Smoke alone has no finishing moves. When the computer plays one of them and tries, the console writes to address 0 and nothing happens; here the game leaves that step out, as it used to crash.

**Colours hidden in positions.** Some of the PS2's models store only the blue and the opacity of each corner's painted colour. The red and green are the lowest bytes of the corner's x and y, too small to move it. The port took the blue for a grey, which left the billets, trays and press of Hell's Foundry without their golden light. The same goes for rails in the Dark Prison, stones on the Falling Cliff and lamps on the Krypt's graves.

## Lamps that follow the camera

In 16 of the 22 arenas, the lamps that light the fighters turn with the camera, so a fighter never shows only their dark side. The angle is the one in the arena's file plus the camera's own turn. We checked it against the original's memory.

## Soft edges of plants and fences

In Konquest, leaves, flowers, lattices and rails are flat pictures with soft edges. The original draws them in one go, and even a dot that is almost invisible fills in the depth. What lies behind it and comes later is then missing, and a line of the wall or sky farther back shows around the plant. A television hid that; a sharp picture does not.

So their firm dots, above 80%, are drawn as solid. The soft edges follow once everything solid is there, the farthest first, and do not fill in the depth. This holds for pictures that are mostly either clear or solid, so glows and light beams stay as they were. It also leaves out what lies flat on the ground, which has to stay under people's shadows.

Deadly Alliance's stages and its ladder's globe get the same treatment, with one difference: the leaves of the Wu Shi Academy's trees are so thin that much of their picture is in between, so there a picture may be softer and still count. A part that is painted faint as a whole, such as the ghosts in the House of Pekara, does not count: its soft dots would come after the light beams in front of it and be hidden by them.

**Parts at one distance** (`turn` in `src/arena.c`). Many see-through parts of a scene are listed at the same place, so sorting them by distance leaves their order open. Deception draws them as they are listed. Deadly Alliance puts a new part before those with the same distance, so it draws them the other way round: we read that from its program (`BTreeInsert`). The scenes were built for it. The ladder's Wu Shi Academy has a haze listed first, and drawn first it hid half of the island behind it.

## See-through clothing

Some capes, veils, straps and fringes are marked in the model file as see-through. They are drawn after everything solid, lowest number first, and mixed with what is behind them by the alpha in their picture. As in the original, this takes two passes: first the sides that face away from the camera, from the highest number down, then the sides that face it, from the lowest up. The lowest number is the innermost layer. Until 2026-12-26 we had the two passes the wrong way round, which tore holes in the fur on Sub-Zero's neck: its upper rows were drawn first and hid the lower ones. Pieces marked with 0x80000000, such as Liu Kang's ghost, skip the first pass, so the chest does not show through the back; that rule comes from the GameCube's code and was not compared with the PS2.

These parts fill in the depth as well, so see-through scenery behind them must be drawn first, or it goes missing there. In Deadly Alliance's Palace Grounds, whose far background is see-through, the lights on Kabal's back left a grey cone. Each fighter's parts now wait for the scenery behind that fighter.

Some of their pictures move by themselves, at the speed in the model file. That makes the lights on Kabal's back go on and off, and Smoke's smoke drift. The place of the picture is worked out from the game's clock, so nothing is added to what online play compares.

Fighters' scripts also give some pieces a small depth bonus, so that a layer lying just behind another can still win. Mileena's skirt depends on it: its dark layer is 5 mm behind the bright one. A bonus of -0.05 is worth 0.001 of the PS2's depth range, which we measured there and convert to ours.

That bonus is a fixed step in the depth buffer, so its real length grows with the square of the distance: 4 cm at 3 units from the camera, 14 cm at 6, and 29 whole units at 100. From afar, Tanya's back hair came through the face, loincloths came through legs, and robes showed through the ground in Golden Desert's intro. This is one place where we leave the original's arithmetic, for all fighters alike (`draw_fighter`):

- From 4 units on, the bonus keeps the length it has there. Below 4 units it is the original's. We compared 2, 2.5, 3 and 4: shorter ones cut off Shujinko's front cloth and opened gaps in Tanya's hair.
- On pieces of the head it shrinks to 15% from the chin up (`find_chin`), so hair beside the face cannot cover the cheeks, while hair that hangs down still lies over the back.

## Highlights brighter than full

The PS2's graphics chip counts 128 as full strength, so a highlight can reach almost twice the lamp's colour before it is cut off. We cut it off at the same point, after the highlight has its shape. Cutting it off earlier made shiny metal about half as bright.

## The picture follows the window

A MacBook's screen is taller than 16:9, and the game used to leave black bars there. The picture now takes the window's shape, from 4:3 on.

- Its height always shows what the original shows, and a wider window adds scenery at the sides. So a MacBook sees a little less at the sides than a 16:9 television, and nothing above or below the original's view, where arenas may have gaps.
- Bars, names and menus are placed when their screen begins. If the window changes later, the scene fills it at once and these stay together in the middle until the next screen. The main menu is placed again right away.
- While somebody drags the window's edge, the old picture is shown as large as fits. The new size comes a few pictures after the window stops changing.
- Online matches stay 16:9 for both players, and the Apple TV keeps its size.
- For tests, `MKD_RESIZE=300,1.585` changes the shape in tick 300 of a run with `--shot`.

## How far one sees

An arena's table says how far its scenery and sky are drawn. The Sky Temple's death trap looks up from the ground, where the sky's top is further away than that, and its script asks for 3000 units. We ignored that, so a black circle was cut into the sky. We now draw as far as the script asks.

## Reflections on weapons

Drawn weapons reflect a small picture with two bright bands. The PS2 always computes the position for a picture 128 wide, but this one is 32 wide, so most directions get its dark edge and only a few flash. We do the same. Spreading the picture over all directions made blades almost white.

## Sound

`src/msl.c` follows the rules of Midway's sound library, and the game's own code decides what to play. The sounds stay in the disc's compressed format until they are played. Numbers in the C code are the GameCube's and are translated; numbers in the PS2 disc's scripts are its own. `tools/sounds.py` finds most translations by name; the arenas' music is in one bank on the GameCube and one for each arena on the PS2, so those are matched by their order. The GameCube also keeps the music of character select, Puzzle Kombat and the Dragon King's fight together in one bank that the PS2 does not have. There, each is in the bank of its own part of the game. Yin Yang Island's C code asks for its music that way: one tune by day, one in the dark. A number that the C code hands to a function that scripts call as well is translated at that call (`source_sound`), and the numbers of Puzzle Kombat's sound files are moved by `PUZZLE_BANKS_MOVED`.

**Sounds chosen at random.** The game has 181 groups of them, such as Liu Kang's shout when he wins, rolling in pain, footsteps and voices in Konquest, and the tunes of Puzzle Kombat. With the PS2's files, `tools/sounds.py` makes that table; with the GameCube disc alone it is the source's own `sound_groups.c`. That file was missing from the build, so the GameCube-only version left all of these out without a word. Picking one also draws a random number, so a fight takes another course than before and online play got a new version number.

## Weapon trails

The PS2 shows a trail's picture at full strength from its first moment to its last. The script fades the trail in and out, but the PS2's trail models take neither light nor material colour, so the fade changes nothing there. Only the GameCube's models fade, which left our trails at a third of their strength. The picture is multiplied by its own alpha and then added to the scene; without the alpha the flames of Scorpion's sword come out too red and too bright. Checked with the material in the PS2 version's memory and with its pictures of the same swings.

A trail's model is a fan of strips that all lie on each other until its bones spread them out. The GameCube's models come as strips of triangles, and those with two corners in the same place used to be left out when unpacking, which took away nearly all of every trail. Now only triangles with the same corner twice are left out (`same_corner` in `src/gcmesh.c`).

## Lightning on the Sky Temple

Each stroke lights up the whole place. The arena's script turns its lamps up (`bgnd_light_set_color`) and swaps the floor's second layer for one with the pillars' shadows. Our lamps are not RenderWare's, so the call has to be passed on to them (`native_lamp_color` in `src/arena.c`), and a second layer is looked up every tick like the first. The floor then reaches the PS2's brightness, about twice the usual. The bolts and the flames in the bowls already had the PS2's colours.

## Glows from hits and projectiles

There are at most two at a time, as in the original; a third puts out the oldest. Colour, reach and place come from the fighter's script. On scenery the light weakens with distance from each vertex. On a fighter it has one strength for the whole body, and the arena's own lamps are dimmed by up to half while it lasts. That rule is in the GameCube source, and pictures of an ice ball arriving on the PS2 version fit it. The ice ball itself is lit by nothing: only its painted colours count.

What fighters throw is often painted on its corners as well as lit: Sindel's scream, Raiden's bolt. Three things follow from that, checked against the PS2.

- The paint counts together with the lamps, as on an arena's parts. Without it the sparks in the scream are nearly black.
- Such a model fades before its strength is stopped at full, so it stays strong for longer. An arena's shadows and windows, with the same numbers, are stopped first.
- One model can stand for several pieces, such as those sparks or the rocks that fall in the Lost Warriors' arena. It is drawn at each of their places.

One thing differs from the original on purpose. The scream goes where Sindel faces, and when the other fighter sidesteps around her meanwhile, the camera swings round and the waves fly at it. The PS2 version then fills the picture with one for a moment. Here a wave fades out before it gets there. Screams seen from the side stay further away than that, and her fatalities are left as they were.

## Dark scenes without coloured bands

When an arena goes dark for a finishing move, only the first few brightness steps of an 8-bit picture are left. Red, green and blue round to whole steps at different places, so a brown wall broke up into red, green and purple patches. The picture is now drawn with 10 bits per colour, and the last step to 8 bits varies the rounding from dot to dot. No dot moves by more than a few steps out of 255.

The darkness itself is the original's: it pulls black fog in to 10 units around the camera. [Dark Fatalities](#options-of-our-own) in the options turns it off.

Which lamps and fog reach an object follows its `light_flags`, as in the original. An arena without its flags gets neither, which is how finishing moves once stayed lit in matches started from the menus.

## Moving scenery, blood and flat effects

The GameCube program starts several small services once, between its menus and a fight. The port starts fights its own way, so each has to be started by hand: pictures that scroll across scenery, such as clouds, water and flames, blood that stays on the floor, and the zones that set off a death trap. `prepare_arena_effects` and `start_uv_scroll_proc` do this. The Slaughterhouse's grinder is started by the game's own code, but the camera that follows it has another number in the PS2's script than in the GameCube's, so the port looks it up by name. We compared the script numbers of all arenas: only the Slaughterhouse's differ.

Flat effects such as sparks turn to face the camera. They look up where it is in RenderWare's frame, which has to be marked as changed whenever a finishing move places the camera directly.

A script can hide a fighter, as when the statue in Golden Desert lands on them. `src/stage.c` passes that on to the renderer.

Jade's boomerang and Ashrah's wooden doll are models with a single bone that the game never sets up. RenderWare then draws the model as one stiff piece, and so does `src/arena.c`; for a while it left them out.

## The PS2's lighter picture

The PS2 game draws every finished picture once more, health bars included, as `picture x 122/128 + 14`. Blacks become dark grey and contrast drops a little. We do the same, because the arenas and fighters were made to be seen this way. Deep Blacks in Game Options, Video leaves it out.

The PS2 also keeps only 5 bits per colour, and dropping the rest makes every shade about 4 out of 255 darker. We draw with full precision, so for a while our picture was that much too light everywhere, and its colours paler. `level` in `src/renderer.c` now takes it off. In the same view of the Sky Temple's lower stage, the dark shades that fill most of the picture are the PS2's.

## CRT look

João compared the port with a real PS2 on a CRT: our colours were muted, and fire and lightning hardly glowed. In the same arena the PS2 sends out the same dark picture as we draw, so it is the television that makes it vivid. CRT Look in Game Options, Video does what the television does, from Off in steps of 10% to 100%.

- **Brighter middle shades and stronger colours.** This is most of what João's recording of the CRT shows: the floor of the Beetle Lair is middle grey instead of nearly black, and its banners are a strong red. Black and white stay as they are, and hues are kept. At 100% the picture comes near the recording, judged by eye; a phone's camera changes shades too, so it cannot be measured exactly.
- **A tube's darker shadows.** We work out the light a tube would give (a power of 2.4) before that. Without HDR, a screen darkens shadows itself, so only the difference is added.
- **A little glow.** Only really bright places, such as fire and lightning, light up what is around them, worked out on a picture a quarter as large (`tube_glow` in `src/renderer.c`). The first version let everything glow, and João found that it looked greasy and blurred.
- **It starts at 20%** on a Mac and a PC. On the Apple TV it starts off, as some arenas leave little time to spare there and its cost is not measured yet.
- There are no scan lines and no softening.
- It takes about 1 ms more per picture at 4K on a MacBook Air, and 0.3 to 0.5 ms at 1920x1080 on a GTX 960.

## Texture filter

The game's textures were drawn for a television, most of them 128 or 256 dots wide. On a sharp screen their edges show as steps. The graphics chip makes each texture twice as wide and high the first time it is drawn, by a method that follows edges, and sharpens it lightly (`finer` in `src/renderer.c`). A new dot never gets a colour outside those of its four neighbours before the sharpening.

- **Everything gets it**, letters and menus included. Only videos and the highlight pictures on metal do not.
- **Only the nearest view changes.** It replaces a texture's finest level alone. From where the original's own dots are enough, those are shown, so distant scenery cannot change.
- **It costs memory rather than time.** A filtered texture takes about four times the original's memory, and the original stays beside it so that switching is instant. On a GeForce GTX 960 at 1080p, a picture takes 0.15 to 0.3 ms longer, and the first switch in a fight stops the game for about 0.1 seconds.
- **It is on from the start** on a Mac and a PC, and off on the Apple TV, where the cost is not measured yet. The settings keep "no choice yet" apart from ON and OFF, so this can change without overruling anyone.

We also tried Real-ESRGAN, an AI model, on the 3,541 textures of fighters, arenas and Konquest. The result took 388 MB, could not be checked by eye, wiped away some of the grain of sand and stone, and was barely noticeable in play. So we dropped it.

## HDR

On a screen with room above white, HDR in Game Options, Video lets fire, sparks, sword trails, magic and the brightest highlights shine brighter than white. It is off by default. Turning it on opens a setup with seven strengths and an example of each. Everything else keeps its brightness and colour.

- The original never went beyond white, so the port has to choose what shines. Nearly all its light effects are added to the picture instead of drawn over it, and what adds is light. The same rule covers all arenas and finishing moves, with no list to keep.
- The picture is still mixed exactly as without HDR, in the same steps up to white. Its fourth channel, unused before, collects how much light was added at each dot, and what is drawn in front takes that away again. Letting the colours themselves go beyond white would be simpler, but smoke in front of a fire would then come out brighter than without HDR.
- Only at the end does each dot get brighter, by that amount and by how bright it already is. So thin haze stays as it is, and the brightest dots approach the screen's limit without reaching it.
- Added light alone left fire and weapon trails too modest, so flames, embers, lava, lightning and weapon trails shine several times stronger, Scorpion's flaming sword trail most of all. They are found by the names of their pictures (`glare_of` in `src/assets.c`).
- The eyes of Scorpion, Sub-Zero, Smoke, Sindel, Tanya, Hotaru, Havik and Shao Kahn glow, in all of their costumes, Raiden's red in this game's outfits and blue-white in Deadly Alliance's, and Noob's both as a shadow and as a man. So do those of the Netherrealm's zombies in Konquest, whose eighteen faces have them at the same place in the picture; an empty socket stays dark, and the Oni are left as they are. Ermac has a faint green spark on each eye from the game itself; with HDR it is drawn once more as added light, so it is a little more vibrant. A strong glow of our own was too much for João. Only the part of the head's picture that the eyes are painted on does (`give_eyes`), so nothing shows from behind or on the rest of the head. Shao Kahn's mask has no eyes, only sockets, so light fills those. The hood of Havik's other outfit hides his eyes from most angles, so they light his face too. Without HDR all are as in the original.
- Cyrax's Pulse Blade, Sub-Zero's Kori Blade and Frost's daggers have light around them (`src/weaponglow.c`), all at the same level. Cyrax's shone like a light saber at first, with a trail to match, but João found that too distracting in a fight. The console never did this. The models stay as they are: a soft shape as long as the blade, turned to the camera, adds the light. A blur over the whole picture would do it for everything that shines, but costs too much on an Apple TV; this is a few small quads a weapon and could not be measured at 4K. The light around the Pulse Blade follows its outline, which is written down there row by row. Without HDR nothing changes.
- Videos stay as they are. With HDR off, or on a screen without room above white, nothing here applies.
- It takes 1.2 to 1.5 ms more per picture at 1920x1080 on a GTX 960. 
- SDL does not tell an Apple TV's HDR, and tvOS gives no usable brightness for the television. The port asks tvOS whether the television has HDR, and the setup asks the player to raise a square until it no longer stands out from the brightest white. The picture itself goes out the same way as on a Mac.

## Bruises

A fighter who is hit often gets a bruised and bloody face, in four steps. The game changes the face's picture for that, and until the outfits were added we read a fighter's pictures only once, so nobody showed it.

## Scorpion's spear and what stands in its way

In the original, projectiles only look at how far the opponent is, never at what stands between. So the spear hits through a statue, but the opponent, once pulled, hangs on the statue until the pull is given up, with the spear left in them.

- Whatever a blow can break, the spear breaks as it flies through, whether it hits anybody or not. It uses the same call as a blow, so each stage does what it does for a blow. Only the fall of an opponent who is thrown about right next to a statue, spire or column of Deadly Alliance's stages is left out, because the spear would miss them.
- What does not break lets the spear through, as it does Sub-Zero's ice. The opponent is pulled round it, on the nearer side and at the same speed.
- With nothing in the way, no number of the throw or the pull changes. We compared 34 throws tick by tick with the build before, also blocked, ducked and missed ones.
- If a pull still has to be given up, the spear goes back to its owner instead of staying in the opponent.
- `src/spear.c` does all this. Fatalities and Puzzle Kombat keep the spear as it was.

## Nothing in front of the fighters

The original keeps the view clear in two ways. Each arena's script lists walls that go when the camera looks from their side, and a few objects turn see-through. The second test only asks whether an object's middle lies between the fighters, so a column beside it can cover one of them. Most objects are on no list at all: the Netherbelly's rails, the Lost Tomb's sarcophagi, the Sky Temple's hammer.

- **A real test.** `clear_view` in `src/arena.c` draws 18 lines from the camera to the two fighters each tick. When three of them meet something solid, all that has a share in it fades over 8 ticks and comes back when the view has been clear for 40. Only parts of the arena fade, never the ground, a hall made in one piece, a weapon or a projectile. It runs under the fight's own camera, not in entrances, falls and fatalities.
- **Only the drawing.** The fight itself knows nothing of it, so online play and replays stay the same. It takes up to 0.1 ms a tick on the Mac.
- **Deadly Alliance's walls.** A round's start empties the list of walls and has the level's script fill it again. Our versions of that game's arenas have no such script, so nothing was hidden in eight of them. `bgnd_swap_level` now keeps their list.
- **Checking it.** `python3 tools/clear_view.py` leads two fighters round the edge of every arena and says what blocks the view; with `fights` it lets two computer players fight. `MKD_CLEAR=0` switches the fading off.

While a fighter is knocked through to another floor, nothing fades. Otherwise the wall that they broke turned see-through, as they were behind it, and the Beetle Lair showed the red painted scenery behind its wall. On the PS2 the wall stays solid round the hole.

## One fix to the original picture

In the Beetle Lair, the corridor behind the closed door runs behind the windows to its left. Up close, the PS2 shows it as a dark slab outside. We draw it only where it is seen through the doorway, so the windows show sky. This is the only place where we knowingly leave the original's scenery.

## Menus, arcade mode and profiles

These are the game's own code. The menu engine reads the disc's screen files, so layout, letters, pictures and sounds are the disc's. Character select is the exception: it has [the GameCube's layout](#goro-and-shao-kahn-beside-the-ps2s-fighters) with either disc.

- **From one screen to the next**, the console took down everything it had built and kept some of its variables. We put all of the game's memory back to how it was at the start and carry over what the console kept (`src/flow.c`, and `OUTLIVES` in the game's code). A screen therefore cannot be disturbed by the one before it. If something is forgotten between screens, look there first.
- **Shape.** Menus were made for a 4:3 screen, and most of their pictures end just past its sides. In a wide window they fill the width, and nothing is stretched out of shape. At 4:3 the layout is the original's.
  - Lists, dialogs and grids keep their size and stay in the middle. On the main menu, the banner and the list stand at the left edge and the fighter at the right one. The half-hidden pills on the select screens stay at the edges.
  - Clouds and mist repeat further out, plain shades reach the edge, and painted scenery goes on in a mirror. On the options pages the building stands at the right edge, and the mountains and the lake go on to the left.
  - `Places` in `src/screens.cpp` says which picture does what, and `native_widen` in `src/sprites.c` does it.
  - The main menu's painting and its fighter end just below the PS2's 448 lines, and our screens have 480. The painting goes on below in a mirror, and the fighter stands 28 lines lower, so neither leaves a dark strip.
  - Windows wider than 16:9 show the menus at 16:9 in the middle. The scenery would need too much mirroring to fill them.
  - Fights, the opponent tower and the champion picture fill any width. Endings, title pages and Kontent's full pages stay 4:3, because each is one finished picture. An ending watched from Kontent is played on that wide page, in the middle, where the whole width of its picture shows, as in the original's widescreen mode. Over a fight, the pause menu's dimming covers the full width.
- **Arcade mode** is the original's from the tower to the ending and the credits, with its difficulty steps, continue screen, clock and koins.
- We compared one fight with an idle player against the PS2 version at the default difficulty. The computer took health at about the same pace: a quarter to a half in 40 seconds.
- All 26 fighters and all 22 arenas are open from the start. The original unlocks some of them in other game modes, which are not ported.
- Letters are enlarged on modern screens. Each is kept to its own part of the picture, or slivers of its neighbours would show.
- Entries for parts that are not ported yet are still in the menus. Choosing one leads back to the main menu.
- The PS2's Kontent list has a demo of another game, Area 51. The GameCube's leaves it out and moves the credits up, and we do the same to the PS2's (`KontentList` in `src/screens.cpp`).
- **One press, one screen.** The console took a while to load the next screen, and by then a button was up again. Here the next screen is there at once, and one press used to lead from the logo past the opening and the title screen into the main menu. A button that is still down when a screen comes up now counts only after it was let go (`fight_new_screen` in `src/fight.c`).
- **Quit Game** is a line of our own below the main menu's last one, because a console has a power button instead. It is a copy of the Puzzle Kombat line (`QuitLine` in `src/screens.cpp`), and the original's lines stay where they were. It fades out and closes the game without asking, since nothing is unsaved in the main menu.
- **Versus starts against the computer**, and a second player who presses Start on character select takes over the other side. The original's Versus always waits for two.
  - Until then, player one picks both fighters and the arena on the original's practice select screen (`native_single`). After the match comes that screen again.
  - Joining begins the original's screen for two, with player one's box where it was. From then on it is the original's Versus until somebody goes back to the main menu.
  - Player one is whoever opened Versus. The list on the other side says how the other device joins: Start on a gamepad, Enter (or Space) on the keyboard, as during a fight in the tower. Its other buttons do nothing. The same holds on the select screens of the tower, Chess Kombat and Puzzle Kombat, where the original's "Press Start button" stands on the second player's side. There those words name Enter when the keyboard is free (`joins_say` in `src/screens.cpp`).
  - When player two goes back, only they leave (`p_second_leaves` in `pselect.c`): the screen begins again for player one alone, in Versus and in the tower. Player one going back ends it for both.
  - Nobody can join once the match has begun. That stays the arcade tower's own, where it works as in the original: "Player 2 has entered the tournament".
  - Matches against the computer give no koins. It plays as in the middle of the tower (`get_ladder_position`), and the Kombat difficulty option counts as always.
- **The first screen, with GameSpy's name on it, can be skipped** with the buttons that skip the films after it. The original shows it for five seconds.
- **Edges.** Cut-out pictures have a colour, mostly white or black, where nothing shows. Enlarging them for a modern screen mixed it into their edges, as thin pale lines on roofs and hills. The renderer now gives those dots the colour of the picture next to them (`clean_edges` in `src/renderer.c`).
- **Fighting style names** at the start of a fight are skipped while a loading picture is still up. Ours could end a moment after the fight began, so the fight now waits for it.
- **Loading pictures** lie as on the console's 640 by 480 screen: a wider screen shows the picture, the LOADING sign and its bar larger, all by the same measure, from edge to edge (`loading_part` in `game.c`). On screens wider than about 2 to 1, which is most phones, the left half used to be taken for a flash, which is stretched over the whole screen: a dark band on the left and too wide a picture. In Puzzle Kombat every wider screen moved it to the right, as that game is laid out for 640. `native_more = 8` marks what was placed for the very screen it is on, and `native2d_draw` leaves that alone. From 21:9 on the picture stops growing, or its lines would leave the screen, and stands in the middle. Puzzle Kombat's picture also stays for a second now, as in a fight. It was gone after three ticks. By touch there are no buttons on these pictures.

### Goro's Foot Planter in the move list

The disc's list says attacks 2 and 4 for this combo of Goro's Shokan style (triangle, circle). His script goes on from attack 2 only with attack 3 (triangle, cross), so the listed buttons never worked, in the original either. We correct the list (`correct_buttons` in `acb.c`) and leave the move alone. We compared the listed combos of all playable fighters with their scripts, and this is the only one that differs.

### Finishing moves in the move list

The original keeps finishing moves out of its move list. We added a page for them after the special moves, with the two fatalities, the hara-kiri and the distance for each.

- The inputs are not a list of our own. `finisher_inputs` in the game's `moves.c` reads them from the tables the game compares button presses with, and the distances from each fighter's own numbers. So the page cannot disagree with the game.
- The distances of all fatalities fall into three groups: 0 to 2, 2 to 4 and 5 to 9. The page calls them close, sweep distance and far.
- The page's sign is on the discs, unused, drawn in the lettering of the other signs.
- We checked all 78 inputs by pressing them in a fight: `MKD_FINISH=0,11` presses what the page says for the first fatality, `12` the second and `13` the hara-kiri.

- **The champion picture** has 448 lines, the height of the PS2's screen. Our screens are 480 high, so it left a gap at the top. We enlarge it to the full height, and on wider screens up to 16:9 to the full width, which cuts about 5% off its top and bottom.

### Options of our own

The original has one page, Gameplay, for everything that is not sound, picture or controller. With our own settings it had 13 lines, so it is now a page for each topic, chosen straight from Game Options:

| Page | Lines |
|---|---|
| Kombat | Kombat CPU, Rounds to Win, Round Time, Death Traps, Blood Level, Dark Fatalities, Detailed Tower, Random Tower, Minigame Every, Tower Katakombs |
| Chess and Puzzle | Chess CPU, Puzzle CPU, Puzzle Rounds, Puzzle in Front |
| Konquest | Waypoints, Treasure on Map, Village Gate, Playable Shujinko, Playable Fighters, Detailed People, Warm Lamps, Soft Picture, Lit Windows, Leaves and Embers, Soft Shadows, Grass, Waypoint Light, Glowing Chests, Wet Ground, Smoke, Lava Glow, Birds and Crickets, Footprints |
| General | Skip Loading, and Top Shelf on the Apple TV |

- `option_topic` in `settings.c` says which page a setting is on. A new setting needs a line there and in `extra_options` (`src/screens.cpp`). Each line is made from the one before it, so one that a device does not have is hidden by `option_topic` and never left out.
- It is still the original's page. It shows only the topic's lines, and Reset only resets those. Where and how settings are saved has not changed.
- The list in Game Options is shared with Kombat, Kontent and Profiles, so its lines get events of their own for Game Options (`ListMenus` in `src/screens.cpp`). Each says below the list what is behind it, and coming back from a page, its line is chosen again.
- Profiles is the last line of Game Options and no longer one of the main menu. It shows the original's list with Create, View and Delete Profile, and the back button leads from there to Game Options.

These lines are not in the original:

| Line | Default | What it does |
|---|---|---|
| Dark Fatalities | On | The original darkens the arena during finishing moves. Off keeps it lit |
| Skip Loading | Off | On goes through a short black screen in place of the loading pictures, which the original keeps up for a set time |
| Detailed Tower | On | [The arcade tower with full models](#the-arcade-tower). Off is the original's |
| Random Tower | Off | [Other opponents each time](#the-arcade-tower). Off keeps the original's 14 towers |
| Minigame Every | 5 fights | [Test Your Might and Test Your Sight between fights](#minigames-test-your-might-and-test-your-sight). Only with Deadly Alliance's files |
| Waypoints | On | [Fast travel in Konquest](#konquest) |
| Treasure on Map | On | [Treasure in Konquest](#konquest) |
| Village Gate | On | [The way back to the village](#konquest) |
| Playable Shujinko | On | [Shujinko's fighter model in Konquest](#konquest). Off is the original's small one |
| Playable Fighters | On | [The other fighters in Konquest as they are in fights](#konquest). Off is the original's small ones |
| Detailed People | On | [Rounder people who look at Shujinko](#konquest). Off is the original's |
| Warm Lamps | On | [Lanterns, lamps and fires that give light](#konquest). Off is the original's |
| Soft Picture | Off | [A picture as soft as a PS2 on a television](#konquest), in Konquest only |
| Lit Windows | On | [Windows with light behind them in the evening](#konquest). Off is the original's |
| Leaves and Embers | On | [What drifts through the air](#konquest): leaves, fireflies, embers |
| Soft Shadows | On | [Shadows of people that get softer away from the feet](#konquest) |
| Grass | On | [Tufts of grass on lawns and meadows](#konquest) |
| Waypoint Light | On | [Unlocked waypoints light what is around them](#konquest) |
| Glowing Chests | On | [Light in closed chests, gold or silver](#konquest) |
| Wet Ground | On | [Puddles and reflections in the rain](#konquest). Off is the original's |
| Smoke | On | [Smoke over roofs and fires in Konquest](#konquest) |
| Lava Glow | On | [Lava that lights what is beside it, and air that shimmers](#konquest) |
| Birds and Crickets | On | [A few birds by day, a cricket at night](#konquest) |
| Footprints | On | [Faint prints, dust and splashes under his feet](#konquest) |
| Lived-in Homes | On | [Furniture and people in the village's houses](#konquest). Off is the original's |
| Koin Trader | On | [Somebody who changes koins of one colour into another](#konquest) |
| Door Challenges | On | [A dojo and Test Your Might behind doors](#konquest) |
| Fighter Training | On | [Deadly Alliance's lessons, from its fighters](#deadly-alliances-training). Only with that game's files |
| Detailed Chess | On | Chess Kombat's pieces are the playable fighters. Off shows the small models of the original |
| Puzzle in Front | On | Puzzle Kombat's boards and pieces cover the fighters. Off draws them behind the fighters, as the original does |
| Top Shelf | On | Only on the Apple TV: the home screen shows [the shortcuts](#apple-tv). Off shows the game's title picture there |

- The lines are copies of the Death Traps line, made when the screen is loaded (`ExtraOption` in `src/screens.cpp`), so they look, sound and light up like the others. A page has the original's eight places. With more lines than that, they move through them as the player goes up and down. The game's own small arrow, turned, shows where there is more. The water reflects the lowest three lines on the page, as in the original.
- They are saved in places in the profile file that the original leaves at zero, and zero means the default. Older files therefore stay valid. Minigame Every is where the console kept its colour setting for red, which is 50 in every older file and also means the default. It takes only the first 8 bits there, as the Konquest options are above them.

The Video page set up a television: contrast, brightness, widescreen, progressive scan and the picture's position. The port sets the picture's shape from the window, and the others did nothing, so they are gone. The page now holds four lines: Deep Blacks, off by default, which leaves out the PS2's lighter picture, [CRT Look](#crt-look), [Texture Filter](#texture-filter) and [HDR](#hdr). Frame Rate and [Full Screen](#full-screen) came later.

### Full screen

João wants it borderless only, never exclusive. The window is given no screen mode of its own, so SDL makes it as large as the desktop and takes its frame away. The screen's resolution stays as it is.

- Alt+Enter, F11 and the Full Screen line in Video switch it (`renderer_whole` in `src/renderer.c`). On a Mac the green button does too, and the line shows what it did. An iPhone, iPad or Apple TV always has the whole screen and does not have the line.
- It is remembered in a file of its own beside the profiles, `profiles.mkd.window`. It belongs to one computer's screen, so it is not shared with other devices, and it is known before the window is made.
- In an online match the pause menu leaves the line out: the game goes back over ticks there and would switch it again. The keys work.

### Deadly Alliance's fighters falling off the Sky Temple

The deadly fall takes seven seconds, and the longest screams from Deadly Alliance last one and a half to three. Armageddon has the same arena and all of these fighters, and each fighter's bank ends with a scream of about seven seconds. With Armageddon's disc they have those, for this one fall only.

- `tools/armageddon.py` writes `data/sound/armageddon_falls.bank`, one scream for each of the 21 fighters. `falls_from_temple` in `src/deadly.c` plays it where the arena asks for shout 90.
- Armageddon gives Sonya and Li Mei the same recording.
- Without that file the longest scream from Deadly Alliance is heard, as before.
- **Online** the game counts with the length of that one in either case (`sound_in_place_of` in `src/msl.c`), so who has the disc and who has not stay in step.

### Scorpion's spear in his Deadly Alliance form

Two of his fatalities there are Deception's. The spear is thrown by the same code as a special move, where he makes the sound himself, so it was silent in the fatality. It now has Deadly Alliance's own throw there.

### RETURN TO MAP after a lesson

With the PS2's files the box after a failed lesson or challenge only listened to square, while its sign, Esc and a controller's back button all stand for triangle. Both go back now, and so does a click on the words.

### Options in the pause menu

The pause menus of the fights, Chess, Puzzle and Konquest have a line OPTIONS that the original does not have. It opens a page at the side of the paused picture, without the menu's dimming, so each change shows at once.

- It has the same topics as Game Options, as far as they have something to change here: Kombat, Audio, Video and Controls, and Konquest while that is played. Back goes from a topic to their list, Start closes it all.
- It holds what can change in the middle of a game and leaves the game itself as it is: CRT Look, Texture Filter, HDR, Deep Blacks, Blood Level, Dark Fatalities and the five volumes. Without blood there are no fatalities, so the page only goes from Low to Max; None stays in Game Options, and the line is away while it is chosen there.
- The line is a copy of the menu's last one (`PauseLine` in `src/screens.cpp`). The page is our own (`src/pauseoptions.c`).
- **Room between the lines.** They stand as far apart as on the PS2, 29 to 29.5 of its 480 lines, and the frame is longer where there are more of them than there: by one line in fights, by three in Konquest. In Chess, Puzzle and the minigames they fit into the frame as it was. For a while they were squeezed into the original's frame and overlapped.
- **The faint lines** above and below what is not chosen are the original's. On the PS2 they can hardly be seen, and they only stood out here while they overlapped.
- The page's own lines are 28 apart. More than eleven roll, with a bar at the side: so far only Konquest's.
- The page's window is built from the pause menu's own pieces, which are in memory in every mode: roof, sides, foot, the line under the title, the textured background, the letters and the light behind the chosen line (`src/window.c`). They stand to each other as in the menu and only the straight parts are longer, so Konquest gets its red cloth and the other modes their brown leather and the dragon. The quest list uses the same window.
- Music and surroundings go on while the page is open, and sounds that are already playing follow a new volume. The original only used it for the next sound.
- The page saves its own settings when it closes, and nothing else that may have changed since the last save.
- **Online**, only the player who paused sees the page and changes only their own game. Blood Level and Dark Fatalities are the host's rules, so they are not on it. HDR turns on without its setup. The page is part of what both computers play, by the buttons alone, so they stay in step; the changes are saved after the match.
- The Krypt has no pause menu in the original, and so no such line.
- For tests, `MKD_VISIT=180` goes to each waypoint of the realm in turn and unlocks it, `MKD_ONLY=,3,7,` only to these, and `MKD_NEAR=0.5` stands on them. `MKD_WAYPOINTS=1` prints what happens, `2` has all of them unlocked and `3` turns the setting off. `MKD_SPOTS=x,z,x,z` prints open places near those.
- For tests, `MKD_TOUR_END=n` stops Konquest's automatic play after n ticks and leaves the rest to `--input`, and `MKD_STAY=1` goes on after an online match.

### The arcade tower

The original shows simplified models from Konquest on the tower, and Onaga only once you reach him. We show everyone's full model, with moving hair and clothes, and Onaga at the top from the start.

- Poses, places and camera are the original's. The poses were made for the simple models' skeleton, so `full_model_bones` in `ladder.c` says which bone is which. Hands are set apart, because the simple models have no fingers.
- Each fighter's own script says which hair and clothes move, as in a fight. It runs with a stand-in player, so it must not reach for a match (Baraka's blades and Jade's boomerang did).
- Each stands on a ledge at a different height, so cloth there stops at the wearer's own ledge and not at the arena's floor.
- Other outfits are set up on copies of joints, made for limbs that come off. Cloth hung there needs the joint that was copied worked out too, or sleeves turn into long stiff rods.
- **Random Tower** (`draw_random_ladder` in `ladder.c`) draws six different fighters for every new tower. Noob-Smoke and Onaga keep the top two places, and Onaga his arena.
  - Every other opponent, on average, wears one of their other outfits, Deadly Alliance's included.
  - The arenas are Deception's and, with that disc, Deadly Alliance's, whose own pictures go on the tower.
  - It picks from the fighters, outfits and arenas that are open, so whatever is added later takes part by itself. Goro and Shao Kahn, who are on none of the original towers, do too. They have no simple model and always stand there with the full one.
  - With Detailed Tower off, the simple models only have the usual clothes, also for an opponent who comes in others.
  - Losing and going on keeps the tower.
- It adds about 37 MB and one frame of about 80 ms while the screen is black. Drawing takes less than a fight does.

### Deadly Alliance's ladder and the endings

With both of that game's discs, KOMBAT has a line DEADLY ALLIANCE below ARCADE. It is that game's own arcade ladder: eleven fights on its stages, the last three against Moloch, Quan Chi and Shang Tsung, with the globe that turns from one stage to the next in between.

- **The globe, its small stages, the lists of opponents, the lamps, times and koins** are the original's (`src/deadly_ladder.c`). The files come from the PS2 disc (`tools/deadly_ladder.py`), and so do the places of the texts, which the GameCube version has lower.
- **Its loading pictures** come before the fights of this ladder: 41 of them, in the original's order, with its own sign and bar where it has them. They are from the PS2 disc (`tools/deadly_loading.py`, `src/deadly_loading.c`). The next one is counted in Deception's saved counter, so the two share it. An older setup without `data/da_loading.ssf` shows Deception's pictures, and Skip Loading leaves them out as it does those. The disc has pictures of their own for Test Your Might and Test Your Sight, which are not used: the minigames start here without a loading screen. For tests, `MKD_LOADING=n` shows one of them.
- **Only its own stages are on it**, because there are small models of no others. Quan Chi's Fortress and the Kuatan Palace are in both games: the globe shows Deadly Alliance's small ones, and the fight takes place in Deception's.
- **Who is in both games** comes as they were in Deadly Alliance.
- **Without Moloch's files** in the setup, Drahmin, the other Oni, waits in Moloch's Lair and is on its small stage's picture.
- **Everything around the fights** is as on the tower: the clock, going on after losing, and the minigames in between. Random Tower only changes Deception's tower. A whole ladder pays 4,250 koins.
- **An ending belongs to the fighter**, whichever ladder was won: Hotaru has Deception's after either, and Cyrax Deadly Alliance's. Fighters in both games have the ending of the version that was chosen. The champion's picture before it belongs to the ladder.
- **The endings** need only the PS2 disc. They are in a list of their own (`src/endings.c`), so that others can be added, and Kontent shows the ones that were seen. Their texts use Deception's letters. Moloch has none: his place on the disc only repeats Scorpion's pictures.
- **Wide windows** show more of the globe. The sky's picture is only as wide as a television's screen, so it is stretched to the sides.

### The Krypt and Kontent

The Krypt, its prices, its prizes and the Kontent pages are the game's own code and data. We compared the stones, the wallet, the dialogs, a reward page, and Kontent's pictures and biographies with the PS2 version in an emulator.

- **Differences between the discs.** The two consoles' versions differ in lettering, brightness, buttons and the list of prizes. With the PS2's files we follow the PS2: gold and silver lettering, letters and koins on the stones at about half the GameCube's brightness, triangle to leave, and biographies in larger letters in a narrower column. With the GameCube disc alone, those details are the GameCube's.
- **Koins** come from arcade fights, only with a profile, as in the original. A whole tower pays 2,250 at the default difficulty.
- **Koffins that stay shut.** 73 of the 400 need a key from one of Konquest's gold chests, as in the original.
  - 51 of them hold something the port has open anyway: fighters, second costumes and arenas, those of Puzzle Kombat too, and Shujinko's moves. In Konquest itself he has only the moves you opened here.
  - The other 22 hold ten biographies, six pieces of music, five practice videos and a storyboard.
- **Wide windows.** The open wallet covered the labels next to it on a 4:3 screen. On a wide one they would stick out, so they are hidden while it is open.
- **Kontent's pictures** have 448 lines, like the champion picture, and are enlarged to the full height in the same way.
- **A bug of the original's:** the longest descriptions in Kontent are over twice the size of the space the game writes them to. The space is larger here (`temp_string_buf`).
- **Memory.** The Krypt's pictures fill 175 MB. Files over 64 MB are read piece by piece and not kept in memory (`src/files.c`).

### Deadly Alliance's Krypt

With that game's PS2 disc, THE KRYPT asks which one to enter: DECEPTION or DEADLY ALLIANCE. Without it, the line leads straight to Deception's, as before.

- **The room** (`src/deadly_krypt.c`, `tools/deadly_krypt.py`) has all 676 koffins, AA to ZZ, with the original's prices, contents, sounds, lamp and mist. We compared the room, buying and an opened koffin with the PS2 version in an emulator. Its lamp, base light and mist were read from that version's memory.
- **One purse.** Both games have the same six kinds of koins, so both Krypts spend those of the profile. All of Deadly Alliance's koffins cost 245,935 koins together, and 76 of them give back 16,843.
- **Nothing is locked.** 38 koffins held an outfit or an arena in the original. The port has always had those open, so these koffins add their picture and text to Kontent, and give half their price back in the next kind of koin: 27 to 2,111, and 23,934 in all.
- **Kontent** shows what was found after Deception's own items, on the same pages: outfits and biographies with the characters, arenas and the story's places with the arenas, sketches with the production art, films with the movies, and the rest with the photos. Koffins with koins, hints or nothing in them are not there.
- **Looking again is free.** The original asked for the full price again each time.
- **The way in** is the original's: the camera rises out of the mist and flies over the koffins to AA. We compared its path with the PS2 version's memory.
- **Opening a koffin is quicker.** For a dear one the original takes over seven seconds from YES to the picture, ours a little over four: the koins count down twice as quickly, and the camera and the lid wait less. The button ends each wait. Saving takes only 0.05 seconds. It happens before anything is shown, with the koins that are in the koffin, so closing the game then loses nothing.
- **The beams of light** do not fill in the depth. Otherwise they hide the letters, koins and mist drawn after them.
- **Wide windows.** The original has nine koffins side by side near the camera, which leaves the sides of a wide picture empty. The same models are drawn again beside them. The mist reaches further too: 5,400 puffs instead of 3,000. They are too many for the memory all particles share, so they are drawn from the room's own (`deadly_krypt_mist`).
- **The profile** keeps the opened koffins in 85 bytes that were unused before, so older saves work as they are. When two devices sync, a koffin opened on either one stays open.
- **The films** are of the PS2's own kind (`.PSS`). `src/movie_file.c` reads both kinds.
- **Size:** 228 MB of pictures, 525 MB of films and 9 MB of sounds. The films that Deadly Alliance's Kontent shows without a koffin, about 1.9 GB, are not taken.

### Chess Kombat

The rules, the computer's play, the spells and the camera are the game's own code. We compared the board, the menus and the way into a fight with the PS2 version.

- The PS2 shows whose turn it is with a sign at the top of the board. The GameCube has the pictures but never shows them. We show the sign with either disc.
- **The pieces are the playable fighters**, with their moving hair and clothes, instead of the small models from Konquest.
  - The original had to use the small ones. A fighter's files are 2 to 2.7 MB and the board needs up to ten fighters, more than 20 MB in a console with 24 or 32 MB for everything. A small model is about 0.1 MB.
  - Here a full board takes about 80 MB more on a PC, or 250 MB on a Mac (510 to 760), where the graphics share the memory. It needs 0.3 seconds more to load, and 0.7 ms of work per tick instead of 0.15 (2014 desktop processor). Drawing it at 1920x1080 takes 3.1 ms instead of 2.6 (GeForce GTX 960).
  - The animations are the original's, made for the small models' skeleton, as on the arcade tower. `src/fullmodel.c` does what the two have in common. Goro's lower arms, which the small model lacks, are held folded by his own animation. That is the movement of folding them, so it stands still at its end (`3`); looped, the arms swing all the time. Setting it lets go of the foot that the pose holds to the ledge, so that is put back; otherwise he floats in front of the tower at its third place.
  - Pieces are drawn 2.2 times as large as in a fight. The game's cloth would stretch at that size, so it is worked out at the fighter's own size (`cloth_resize` in `cloth.c`).
  - A piece is solid except while a spell or the end fades it. Otherwise pictures with soft edges, such as hair, would show the board through the body.
  - Detailed Chess in the options brings the small models back. Deadly Alliance's fighters have none and always stand there with the full one.
- **Every fighter can be chosen**, those from Deadly Alliance too. The select screen has the fight's board of eleven by four, or nine by three without that disc. The PS2's has 24 places for 26 fighters and a random one, so Darrius, Kira and Liu Kang could never be chosen there.
  - Their portraits beside the board and the large pictures on the select screen are cut from the pictures Deadly Alliance has of them (`src/deadlypage.c`).
  - A fighter who is added to the fight's board is on the chess board too (`chess_fighters` in `mk_chess.c`). If he carries something besides his clothes, such as Kung Lao's hat, `deadly_worn` in `deadly_moves.c` has to name it. The tower uses the same line.
- Seven texts are in the PS2's program and not in its text file, such as "TAKES THE SQUARE". We supply them for the PS2's files (`mk_chess_string` in `mk_chess.c`).
- Both consoles draw the results picture so low that its foot is cut off. We moved it up, and its texts with it.
- Goro and Shao Kahn can be pieces with either disc. `tools/bosses.py` adds them to the PS2's list of pieces.
- The board's music is named in the board's own table in the disc's script, so its number is the disc's own and is not translated (`CHESS_MUSIC` in `mk_chess.c`).
- A fight for a square has the arena's own walls, as on the PS2: eight of them, 9.2 units from the middle, just before the raised floor. The game asks for them in Chess Kombat's own place in memory (`0x8003D` in `sections.c`).
- The console keeps parts of the board's files in memory during a fight. Here every change of screen starts from a clean state, so those parts are loaded again, and `OUTLIVES` marks what the match has to remember.

### Puzzle Kombat

It is the game's own code, with the PS2's numbers for pictures and sounds where the two discs differ.

- **Shape.** The board is laid out for 480 lines as on the GameCube, with the PS2's pictures, so its pieces are square. The PS2 has 448 lines, which makes everything about 7% taller on a TV.
- **Wide windows.** The boards stay in the middle, and the place behind them grows evenly to fill the width, so a little of its top and bottom is cut. The Puzzle Champion picture shows its full width, a part of which the console cut, with black at the sides. Filling the width would have cut the logo.
- **NEXT.** The PS2's program puts the coming pieces two pixels further right than the GameCube's, in the middle of the PS2's frame. With the PS2's pictures we do the same.
- **Sounds.** The winner's name, the places' sounds in the fatalities and a fighter's fall need the disc's own numbers, see Sound. Some sounds of the ordinary fights, such as a fighter's own special moves, stay silent here with the PS2's files: that game asks for them too, but its list for Puzzle Kombat does not load them.
- **Order of drawing.** The original draws the boards and pieces behind the fighters, who sometimes hide the playing field. We draw them in front, and the option Puzzle in Front turns that off. The place itself always stays behind the fighters, and so do the boards during a fatality, when they are only a dark backdrop. `sprites()` in `src/scene.h` lists the layers.
- **All twelve fighters** are open from the start, like the fighters of the other modes.
- **Idle players.** When nobody presses a button for a whole round, the match ends and the title loop starts. The original does this too.
- **The GameCube's weights** in the Beetle Lair are blank. "1 TON" is written only on the PS2's.
- Two mistakes in the original's code read or wrote outside of their memory without harm on a console: counting the pieces of an empty column, and a message that outlived its match. Both are fixed.

### Minigames: Test Your Might and Test Your Sight

*Mortal Kombat: Deadly Alliance* (2002), the game before this one, has both. Its disc is optional. With it, the two are lines of Kontent, above Kredits (`tests` in `src/screens.cpp`); without it, those lines are not there. For a while they had a page of their own, Minigames, in the main menu.

- **From its disc.** Both games keep their files almost alike. `tools/deadly_alliance.py` brings the rooms, objects, crowds, movements and sounds up to Deception's format, in `data/tymight.ssf`, `data/tysight.ssf` and a bank of sounds for each. Only the USA PS2 disc is read so far.
- **What is shown over them.** Both have Deadly Alliance's own display: the bars with their skulls, the wooden boards, the clock, the signs and the large words, at the places its program has (`src/might.c`, `src/sight.c`). For a while they had Deception's bars, ring and letters, but the originals suit them better. The pause menu, the pictures of the buttons, the dust and the flames in the rooms are this game's.
- **Sounds as in a fight.** Both load what a fight loads, so the fighters' voices and the sounds of the pause menu are there. The original's announcer says nothing about a win or a loss in Test Your Might, except when both of two players fail; there it is the fighter's shout, a fanfare and the crowd's jeers. The end waits until the fanfare is over, or for a button.
- **Kenshi is blind.** In Test Your Sight, Kenshi listens with a hand to the ear while the jars change places, as in the original.
- **Written anew.** The rules follow that game's program. For Test Your Might (`src/might.c`): ten seconds, how much each press adds and how fast the bar falls, how high it has to be for each object, the five camera flights, the lamps, the dust and the koins. For Test Your Sight (`src/sight.c`): three to six jars, how many times and how fast they change places, the camera that sways from the fourth level on, five seconds to choose, and the koins. Winning leads to the next level, losing to the one before.
- **Buttons for the jars** are shown as those of the controller or keyboard in use, in the original's order: on the PS2's controller square, cross, circle and triangle, with L1 before them and R1 after them when there are more jars. Two players see one row, or one each with their names if they hold different things.
- **Not skippable there, but here:** a button ends the camera's flight and the opening words of Test Your Sight.
- **Deception's fighters** do the movements of Deadly Alliance's. In Test Your Might, those who are new move like the one there who is most like them.
- **Two players** stand side by side. The second one joins at character select, as in arcade mode.
- **Between fights** (`src/between.c`), as in that game: in Arcade and Versus one of the two comes before the next fight once enough fights are over, Test Your Might first, then in turns. A lost fight counts too. MINIGAME EVERY in Game Options, Kombat, goes from 3 to 10 fights or off; that game's 5 is the default. The players keep their fighters, and only people play, not the computer's fighter. Never online.
- **Koins only there,** and behind Konquest's door. Each win between fights pays silver or onyx koins, by chance, as many as that game gives. In Test Your Might each of two players has a chance of their own, in Test Your Sight both play for the same. Played on their own from the menu they pay nothing, and the boards show none.
- **The level between fights** is kept in the profile, as in that game, one for each of the two (two bytes of the profile that Deception leaves at zero). Of two players, the one who has come further decides. That game's counter starts at -1, so its first one comes a fight later than the setting says; ours does not.
- `might_begin()` or `sight_begin()` and the select screen are all it takes to start one, so that they can be opened from other places later.

### Choosing a stage

The original has a small window with one arena at a time. With up to 38 stages that is a long way, so there is a page of its own (`src/stagepage.c`):

- **The marked stage itself** is behind the page, drawn live, with a camera that sways round the place where the fighters begin. It is read once it has been marked for a quarter of a second; until then its picture covers the screen. As for [Motor Kombat's tracks](#motor-kombats-screens), all is remembered before the first one is read and put back before the next.
- **The cards** stand in two rows that roll: Deception's 22 arenas, the Katakombs and RANDOM, then Deadly Alliance's fifteen if that disc is there. The frame, the name plate and the signs for a weapon, more floors and a death trap are the original window's.
- **The original's window** is still there and in charge, but not drawn. The page comes when it opens, takes the buttons and closes it with the choice. Chess and Puzzle Kombat keep that window.
- **Online** (`src/stagepick.c`) the same cards stand in three rows of eight without rolling, so that each player always sees the other's mark. That is all there are, as Deadly Alliance's are not offered there. Behind them is only a picture: a stage read for the one who marks it would make the two games differ. How the choice is made did not change, so the online version number did not either. The character select's music goes on until the stage is chosen; before, it faded away with that screen, and the page was silent.

### Motor Kombat

*Armageddon*'s kart racing, as a mode of its own. It appears in the main menu once `tools/armageddon.py` has read it from that disc.

- **The race** is written anew in C from what the original does (`src/motor.c`, `motorarms.c` and `motorland.c`). Whole races were compared with the original's own code, step by step, and gave the same numbers.
- **All of a race is in one block without pointers** (`Race` in `src/motor.h`), with room for eight karts and four views. So it can be copied and taken back, which playing online would need.
- **What is seen and heard** only listens to the race (`motorhud.c`, `motorfx.c`, `motorsound.c`, `motordriver.c`, `motorthings.c`), and never changes it.
- **Split screen:** two halves one above the other, as in the original. For three and four there are quarters, from tables that are on the disc though its menus never offer them. The third and the fourth join with Start where one picks a driver.
- **One change to the original:** its list at the end could put somebody else first after a close finish. Here the winner always leads it.
- **Far scenery:** from each part of a track the original shows the pieces near by in full, others by a simpler model, and the rest not at all. The track's file has the lists. `motor_unseen` in `src/motorgame.c` follows them for each player's own view, and what hangs on a piece goes with it. Without this, rock was missing in the distance on the Netherrealm track, and the jungle's gate stood inside a simpler copy of itself.

### Motor Kombat's screens

The page where one picks the track, and what is shown while it is read, are Armageddon's screens in this game's look:

- **The page with the tracks** shows the marked track itself, drawn live over the whole screen, with the flight over it that comes before a race, again and again (`motor_preview_load` in `src/motorgame.c`). Its lifts, flames, water and snow move; karts and sounds are left out. Below are all five tracks as cards, with BACK and SELECT as large buttons, so that a finger can hit them: a tap on a card marks that track, another takes it. Buttons do what they always did. The frame of the title and the name plate are the arena window's.
- **One track after the other.** Nothing in the game takes an arena down again without leaving the screen. So the page is remembered before the first track is read, and put back before the next (`motor_tracks_between` in `src/motormenu.cpp`, with a snapshot of its own). A track is read once it has been marked for a quarter of a second; until then its picture covers the screen. If somebody has joined since, the screen begins afresh. On a Mac the change takes about a tenth of a second at most, and the page costs less to draw than a race.
- **Armageddon's window** is still behind that page and does what it does, but is not drawn (`motor_window` in `src/screens.cpp`). Only its count of left and right is not used, as it goes back with the snapshot.
- **Online** only the host sees the page. The others go straight to the drivers, as before.
- **The loading screen** keeps the drivers passing by. The band is as high as the pictures before a fight, between the same two lines, with the same bar (`motor_wait`, and `meter_up` in `src/motormenu.cpp`). It gets darker towards the bottom, because the bar can't be read on snow otherwise.
- With only the GameCube's disc, the letters and the pictures of buttons go by that disc's names.

### Motor Kombat's map

Armageddon shows no map during a race, only a small drawing on each track's picture. Ours is drawn by `motorhud_map_draw` in `src/motorhud.c`:

- The line goes through the gates that the laps are counted with, so it is right for every track, and it is turned the way those drawings are. A red mark is the start.
- Every racer is on it with the face from the list at the end of a race, on the colour of the driver. The players at this screen are larger, with a golden ring, and lie on top.
- **One player:** below at the left, across from the dial. With buttons to touch the left thumb is there, so it goes to the top, beside the place. **Two:** on the line between them, at the left. **Four:** in the middle, where the four parts meet; what the race tells goes below it.
- **Three** get a quarter each, and the map fills the last one. Armageddon's own data has the first of three on the whole upper half; the cameras and the display are those for four.

### Motor Kombat's koins

Armageddon has one kind of money, so its koins are all red, and each spot on a track always has the same one. Here they are the six kinds that the Krypt takes:

- **The koin** is Armageddon's own model. The red in its picture is turned into the colour of each kind when a race begins, and so is the cloud around whoever takes one (`dye` in `src/motorthings.c`, `motorfx_dye` in `src/motorfx.c`). Nothing new is kept on disk.
- **Where and when.** They lie only on the original's spots, six to nine on a track. Which of them have one is up to chance: a koin that is taken is gone for everybody, and another one comes 8 to 20 seconds later. One that nobody takes makes room for another after a while, but never while a player is close.
- **Which and how much.** Jade, sapphire and ruby come a quarter of the time each, gold, platinum and onyx one time in twelve each. Each is worth 5 to 100.
- **Whose.** The computer's drivers leave them alone. The first and the second player's go to their profiles at once, and are saved when the race ends or is left. The third and the fourth have no profile, so theirs only count for the display.
- They have a chance of their own in the race's state (`koin_seed`), so the race itself still goes exactly as the original's.

### Deadly Alliance's stages

The same disc adds fifteen stages to the arena choice, after Deception's own: House of Pekara, Wu Shi Academy, the Palace Grounds, Shang Tsung's Palace, the Lost Tomb, the Nethership, the Acid Bath, the Lin Kuei Temple, the Lava Shrine, the Dragonfly, the Drum Arena, the Lung Hai Temple, the Sarna Ruins, Moloch's Lair and the Portal. Those that Deception already has, such as Kuatan Palace, are left out. Deception has a Portal too, but another place, so this one is called DEADLY ALLIANCE PORTAL. Without the files they are not listed.

- **Ordinary arena files.** `tools/deadly_alliance.py` writes each as an arena of Deception, `data/da_*.ssf`, with its lamps, fog, walls and size from that game's program, and its sounds in a bank of its own. What the program did besides is in `src/stages.c`: ghosts, hail, lightning and thunder, flames, souls, a ship that rides the waves, snow, falling rocks and lava, beating wings, a crowd and its drummers, rowers, waterfalls, a tornado and blowing sand, wood and scraps that fly out of a portal, a boat that rocks, and walls that hide when the camera is behind them.
- **The statues in the Lost Tomb** rock when a fighter walks into them and break when hit. The whole statue and its broken pieces stand in one place, so the pieces stay hidden until then. They are breakable obstacles of Deception's own kind, so the computer's fighters know them too. The six spires of ice in the Lin Kuei Temple work the same way: hit one, or throw somebody into it, and its top falls and shatters. Obstacles have to be numbered from 61 on for that; the game does not report the lower ones.
- **The columns in Moloch's Lair** break when somebody is thrown at them, and the skull on top falls off and takes the foot with it.
- **Its torchlight** needed a lamp that shines from one spot, which Deception's scenery does not have. The renderer now gives scenery one such lamp.
- **People and things with bones** in the scenery, such as the drummers, stand in the scenery's lamps. Those with their light painted on them, such as the tornado and the Dragonfly's wings, keep it.
- **The Acid Bath's statues** spit at whoever stands before them, and it costs life.
- **The Acid Bath's mist** is a curtain before the hills, drawn ahead of the trees behind it. It fills in no depth; otherwise it cuts off their trunks and they float in the sky.
- **The firelight in Shang Tsung's Palace** on the side walls fills in no depth either; otherwise it hides the torches and part of the windows behind it. Those parts have no number, so the stage gives them one.
- **No lamp for some parts.** Scenery whose models say so takes no lamps and no light all round, such as the sky and hills of the Palace Grounds and the trees of Wu Shi Academy. The ground of the Sarna Ruins and the Dragonfly takes none either, as that game's program turns them off there.
- **Fog** also colours what lies behind everything, and the Dragonfly's sky fades into it.
- **The pace of moving things** is that game's, which moves most of them every other tick: the small drummers and the rowers play at half the speed their animations suggest. The big drummer's beats follow the tune.
- **A second texture layer** lies over many walls and floors, mostly shadows and reflections. It is drawn as that game does, in all of them. What the ice mirrors is drawn before the ice.
- **The weather on the Nethership** is that game's: rain three times in four, and otherwise waves that break over the side.
- **Music** is the stage's own: its tune during the rounds, one for the finishing move and one for the end.
- **Stages in both games.** Kuatan Palace and Quan Chi's Fortress are not added a second time, but with that game's disc each match there has Deception's music or Deadly Alliance's, as chance has it, and a rematch picks again. The finishing move and the end go with it. The pick only looks at the fight's own chance and takes nothing from it, so online play stays in step and both players hear the same when both have the disc. The two Portals are different places that are both in the arena choice, so each keeps its own. `MKD_TUNE=0` or `1` settles it for tests.
- **Where the fighters start** is that game's: the same side in every stage. They stand as far apart as in Deception's arenas.
- **Pictures for the arena choice** are not on that disc in a form we use. `tools/stage_pictures.py` takes them with the game itself at the end of a build.
- **Only by choice.** Deception's arcade tower, unless [Random Tower](#the-arcade-tower) is on, and random arenas keep to Deception's, and the stages are not offered online, as the other player may not have the disc.

### Frozen Katakombs

Deception's discs carry one stage that its makers never finished: artwork for two floors and a giant worm, and a script that only starts the snow and the flames. We finished it (`src/katakombs.c`, `src/worm.c`). It needs nothing but Deception's own disc, PS2 or GameCube.

- **The ice.** The first two strong uppercuts in the middle crack it, the third breaks it, with the disc's own broken pieces. The Slaughterhouse counts to three too. Until the first crack the ice is drawn as whole slabs, as the pieces have sides that one sees through it. The victim falls 20 metres and the other one jumps after, as in the Slaughterhouse. A new match starts upstairs on whole ice, and so does the round after a death trap.
- **The lower floor.** The disc has its walls and invisible ground, but nothing to stand on that one could see. It borrows the upper floor's slabs, one wall and the gate, moved down. The sky is hidden there, as it would show through gaps, and it does not snow. A frame closes the strip round the ice. The disc has two torch flames there without a torch, so they got the stands of the others, and flames for only half of the lanterns and none for the torches painted on the far walls, so the others got one too.
- **Reflections.** The ice mirrors the fighters and the place, with the picture that Konquest's puddles use, which now works at any height. The disc's painted reflection upstairs is hidden for it. It is drawn at half the size and costs 0.3 to 0.7 ms a frame at 1920 by 1080 on a MacBook Air; `MKD_NO_ICE=1` turns it off to compare.
- **The snow.** As the stage's script has it there are always 800 flakes in the air, through which one hardly sees the fight. We keep it to 155 by letting none fall while there are that many: a flake lives so long that a lower rate alone still fills it to 800. Do not lower the total from outside; the groups of falling and lying flakes have counts of their own, and flakes then hang in the air.
- **The edges.** East and west are open. Invisible walls keep fighters from walking off, as in The Pit; a strong blow throws them over when death traps are on. Then a red line pulses along both, as wide and as fast as the Sky Temple's. It uses the part of the disc's painted reflection, which the ice does not need. Whoever is thrown over screams as in The Pit, and goes on from inside the worm, fainter, until it is gone. Cyrax has no such scream, so he gives his longest cry. The line is sent to the graphics chip afresh once it has its shape: until 2026-12-29 only its corners were, and if the reflection had been drawn before, its old triangles between the new corners covered the picture in red.
- **The worm.** On the disc it is one stiff shape in two parts, skull and jaw. `worm_pose` bends the body along a line, grows it from the neck's open edge and turns the jaw, each tick from a few numbers, so going back in time online costs nothing extra. Now and then it peeks over the edge on the side where nobody stands, side on, so that its jaws open along the gap, and it swallows whoever is thrown over. Then its flat underside is towards the ice and the camera, the jaw stays and the skull bends back. The gap is 6 metres by 11.6 and the worm 5.2 thick, so it keeps to the middle of it: measured in the furthest positions, it touches nothing. The game moves the frame that it hangs in once the stage stands, by 1.9 metres to the west, which `worm_frame` takes back; before that it cut through the ice in the east. It is drawn before the see-through ice. The victim is hidden once its mouth is shut.
- **Sounds** are the discs': Sub-Zero's ice, the Beetle Lair's rumble, and for the worm the Dragon King's roar played lower with a snake's hiss.
- **Stage selection.** It carries the marks for a way down and for a death trap.
- **Music.** With Deadly Alliance's disc it is the Lin Kuei Temple's tune. Without it, it is the one that the stage's own table names, which the Nexus and Kuatan Palace have too. Online each side hears what it has.
- **Every flame moves.** The disc's script sets eight flames in motion, the five upstairs and the three on the lower floor's stands. It leaves out the lower floor's far lanterns, and for the four round the ice it names a number that a heap of snow also has, so the snow slid instead. Now those flames, and the ones we added on the far walls, rise at the same speed as the others, and the snow lies still.
- **Every flame faces the camera.** The disc's flames are flat and stand one way for good, and from the side a thin line was all one saw of them. Now each turns about its own middle and stays upright, as Deadly Alliance's do (`katakombs_fires`). Only the picture knows of it, so online play is not concerned. The flames on the far walls stand 0.3 metres further out for it, so that none turns into its wall. `MKD_STILL_FIRES=1` shows them as before.
- **Arcade tower.** On every other tower it takes the place of one of the first six arenas; TOWER KATAKOMBS in Game Options, Kombat, leaves it out. A random tower draws it like any other.
- For tests: `--arena data/katakombs.ssf`, `MKD_LEVEL=1` starts below, `MKD_WORM=1` or `-1` has the worm come at once on that side and `MKD_WORM_Z` says where along it. `MKD_ROUND=16` keeps the camera going round, `MKD_LIFE=tick,first,second` sets how much life is left, and online `MKD_STAGE=51` on both sides picks it. A fight started with `--arena` has no snow; one through the menus has.

### Outfits

One button on the character select, square or X, changes the outfit of the fighter one is on. The large picture and a line above the name show which it is, and holding Start while choosing still gives the second outfit. With only the GameCube disc square goes back, so circle does it there; on an Xbox gamepad it is X with either. A click or touch on the large picture works too, a phone has an OUTFIT button beside it, and Play/Pause on the Apple TV's remote.

- **From Deadly Alliance** come both outfits of Raiden, Scorpion, Sub-Zero, Li Mei, Kenshi and Bo' Rai Cho. `tools/deadly_outfits.py` brings them into the shape Deception's have and writes `data/outfits.ssf`. The fighter's own file is still loaded, for the weapons, wounds and movements; the outfit goes on top of it, where things are looked for by name first (`src/sections.c`).
- **Limbs.** In Deception's models each part that can come off is a small skeleton of its own. Deadly Alliance's have one for the whole body, so the tool cuts it up in the same fifteen places, and the cut ends come from the fighter's own outfit.
  - Those ends are too small for the torn edge that the cut leaves, so one could look into the body, and fighters who are only in Deadly Alliance had none. `src/cut_ends.c` follows the edge of every cut while the body is loaded and closes it with flesh, on the part that flies off and on the one it leaves. It uses Deception's own picture of flesh, so the orange in it is the original's. Triangles that lie across a cut, as on Sub-Zero's thighs, used to leave a row of long points, so what stands out is first cut off straight and given to the other part. The waist and the neck keep their own edge, as belts lie in an order of their own and the face moves by its own corners. `MKD_JAGGED=1` leaves the points. The flesh lies a little under the torn cloth and is hidden until the limb is lost. `MKD_CUTS=1` prints each cut for tests. Hands are left alone, as they are pieces of their own.
- **Four bones.** Deception's models hang each point on three bones at most. A few of Deadly Alliance's use four: the skeleton that Sub-Zero pulls out, Raiden's lightning, blood. `posed()` in the shaders gives the fourth what the other three leave; without it those points are drawn towards the model's root as long strips.
- **Loose cloth** hangs as that game's program sets it up. `src/outfits.c` has those steps as tables.
  - One exception: the chests of Sonya, Kitana, Frost, Nitara and Li Mei. Deadly Alliance hangs them much looser than Deception does its own fighters', most of all Nitara's, and they swing on after each move. Side by side that looked exaggerated. They now use the settings of Deception's Sindel, and Sonya's first outfit those of her second (`calm_chest`). Deception's own fighters are untouched: Mileena's movement was compared with the PS2 game tick by tick and is the same.
- **Cloth on a body that comes apart.** Skirts and robes that hang from the hips go with the upper body, or an empty bell of cloth would stay behind. When a part comes off, its cloth keeps the folds it had. Deception's own outfits stiffen into their first shape there, as in the original.
- **Effects.** The fire on Scorpion's skull, the lightning about Raiden with its crackle, and the mist behind Sub-Zero's arms are that game's. The effects' pictures are taken by the PS2 program's numbers: the GameCube's count differently, which gave the mist a brownish picture at first.
- **The dark Raiden's lightning is red.** In this game's outfits he also has the lightning that Deadly Alliance puts about him, and it, his moves and his fatalities are red; in Deadly Alliance's outfits it stays blue. The pictures are turned red as they are read (`turn_red` in `src/assets.c`) and blue tints as particles are drawn. All of it hangs on `outfit_dark_raiden` in `src/outfits.c`: when that returns 0, he is as on the disc.
- **Faces** move as that game moves them, since each head has bones of its own for it. With Deception's movements the burning skull's jaw hung open.
- **The same outfit twice:** the second player gets its other colours, as in both games.
- **Remembered.** Each player's last choice for each fighter is kept in a small file beside the profiles, also after closing the game. It counts once the fighter is chosen. Online it is left out.
- **The Monster** is in Deception itself: `freak.ssf`, a skin of Scorpion's that can otherwise not be chosen. It is there without the other disc. No disc has a picture of him for the character select, so `tools/stage_pictures.py` takes one with the game.
- **Liu Kang's ghost** is in Deception too, in both discs: `liukang_ghost.ssf`, the spirit seen in Konquest, a fighter by himself with the same moves as Liu Kang. As an outfit he goes over the second one, the living Liu Kang, whose bones, face and movements he shares; his hair hangs by the numbers in his own script. The second player's ghost is blue, which is the disc's other colour for him. On the disc he is so thin that he can hardly be seen on a bright stage, so his pictures are twice as dense, as they already were for the full model in Konquest (`turn_dense` in `src/assets.c`; `MKD_GHOST=1` shows him as on the disc). His picture for the character select is taken with the game, like the Monster's.
- **The ghost's fireballs.** On the disc the ghost throws a ball of flame, high and low, where Liu Kang throws a dragon. The flames for the ball are in Liu Kang's own file too, so nothing else is needed. With the outfit on, only the look changes: the ball in place of the dragon, and no light on the ground. The disc's ghost also throws faster and hits a little differently; the outfit keeps Liu Kang's own speed, reach, damage and sounds, as an outfit must not change how one plays. The dragon still flies along unseen, because without a model the ball would start one tick later. Compared tick by tick over a round, with the ball and with the dragon: every place and every life bar was the same (`src/game/projectile.c` in `game/`).
- **Not locked.** Deadly Alliance's outfits, the Monster and the ghost are there from the start. Deception's second ones still come from the Krypt.

### Deadly Alliance's fighters

Fifteen fighters whom Deception does not let you choose come from Deadly Alliance: Jax, Shang Tsung, Kung Lao, Johnny Cage, Sonya, Kitana, Frost, Nitara, Quan Chi, Drahmin, Kano, Mavado, Reptile, Cyrax and Hsu Hao. So do Deadly Alliance's own versions of the six who are in both games. They keep the whole feel they have there: their three styles, combos, distances, damage and special moves are read from Deadly Alliance's own scripts and animations (`tools/deadly_fighters.py`), and what its code does for them is in `src/deadly.c`. That takes both of its discs: the PS2's has the better models, pictures and sounds, and the GameCube's program still has the names of everything in it, which is how the scripts are read.

- **Breaker** is the one thing they gain from Deception. Weapon impalement and the reversal, which Deception dropped, work for them.
- **The select screen** has a board of eleven by four, so that all of Deadly Alliance's cast fits around Deception's, whose fighters stay in their rows. It does not scroll, because two players choose at the same time. The places are three quarters of their size, so the board is as high as before. It is put together from pieces of the game's own frame (`WideGrid` in `src/screens.cpp`).
- **Who is not in the game yet** stands there dark and without colour, as Deception shows who is still locked, and the cursors go past them. Two places in the last row are empty for later ideas.
- **Their faces there** are cut from the large pictures that game has of them, because its small ones are only 52 pixels wide. Deception's cast keeps its original faces. Chess Kombat has larger portraits, but for many it shows another pose, and a mix did not look like one set.
- **The computer** plays them with Deception's decisions and difficulty settings, which look like a later version of Deadly Alliance's own. What it can choose from is theirs: the attacks for each distance, the combinations, the throws, and the special moves with the distances that Deadly Alliance's program lists for each.
- **Yellow style names.** The name of their fighting style in the fight keeps the lettering it has in Deadly Alliance: yellow, or silver for a weapon. With the six who come in both games' versions, this tells them apart.
- **REVERSAL.** The word slides in as it does there.
- **No hara-kiri without one.** The computer does not try to finish itself with a fighter who has none. That also goes for Deception's own bosses, who fell over instead.
- **The six who are in both games:** Scorpion, Sub-Zero, Raiden, Kenshi, Li Mei and Bo' Rai Cho. Deadly Alliance's version of each is a fighter of its own, with that game's styles, special moves, outfits and fatality.
  - The Select button (C on a keyboard) turns the portrait under the cursor over to it and back, as Mortal Kombat Trilogy did with its older versions. A line above the outfit says which of the two it is and shows the button, and it can be clicked or tapped. On the Apple TV's own remote, which has no button to spare, Play/Pause goes through the outfits and then turns the portrait.
  - Each player can stand on or choose either version, also in Chess Kombat, practice and online.
  - Whenever the game chooses somebody, it is Deception's: at random, on the tower, on the computer's chess board, in Konquest and in the menus. `deadly_usual` gives Deception's number for one of them.
  - Deception's versions keep their Deadly Alliance outfits and the third fatality.
  - Raiden's lightning hits whoever touches him, and misses only when the other stands against a wall, as in Deadly Alliance on the PS2 (seen in PCSX2). There, a step into the other throws him back faster than Deception does, so `bolt_meets` in `src/deadly_moves_both.h` counts his place beside the hand.
- **Animations.** After an animation's tracks comes the place where the last one ends, and it moves with the longer header like the tracks themselves. We left it 16 bytes early until 2026-12-26, so in the second half of an animation the last track, usually the face or a hand, was read from the one before it: Frost shut her eyes with every breath. `tools/deadly_ends.py data` repairs files made before that.
- **Frost's face.** In her first outfit the jaw, lids and brows are numbered 4, 1, 2 and 3 instead of 1, 6, 7 and 8 (`frost_face` in `src/outfits.c`). All the other outfits agree with the table in the PS2's program, except Kenshi's, Drahmin's and Cyrax's first, whose faces are covered.
- **With either of Deception's discs.** The fighters are made the same way when Deception was set up from the GameCube disc alone. Its scripts number functions as the source does, count the sounds of fights 53 lower and have a column less in the lists of moves, and `tools/deadly_fighters.py` writes them so. Until 2026-12-26 it only knew the PS2's files and stopped halfway on the GameCube's, with some already changed, and fights crashed. Now it writes nothing before everything is ready, so a stop leaves the game as it was. It needs both of Deadly Alliance's own discs: the GameCube's for its program with names, and the PS2's for models, pictures and sounds.
- **Started and left in Deception.** Its disc has unfinished versions of some of them, with styles changed or missing. Nothing of those is used, except the small face under the life bar of Jax, Shang Tsung, Kung Lao, Cage and Quan Chi. For the others, setup cuts that face from their large picture in Deadly Alliance (`small_face` in `tools/deadly_fighters.py`).
- **Victory poses, winner's name and shells.** All have their own pose, the announcer says their names, and Jax's shells fall and ring on the floor.
- **Their own fatality.** Each has the one from Deadly Alliance, with its buttons, animations, camera and sounds. It runs like the third fatality below. Shang Tsung's beam and souls and the pieces on the floor are drawn by `src/deadly_fatal.c` with that game's pictures. The large pools of blood are several of Deception's side by side, which makes them a little brighter than there. The time after Shang Tsung's is longer, because the souls keep coming.
- **No hara-kiri**, as in that game. The computer does not try one with them.
- **Quan Chi's second fatality** is the Leg Beat he had in Mortal Kombat 4, which João asked for: towards, down, towards and the fourth button. Both fighters move as they did there: João chose to build in that game's movement for this one scene, an exception to the rule that nothing from a disc is kept in the repository. `tools/leg_beat.py` turned it from the PlayStation disc's file into `src/leg_beat_moves.h`, so players do not need that game. `src/leg_beat.h` plays it on any two fighters and adds what the original left out. His hands close on the ankle, whatever the size of the opponent. The torn leg is the opponent's own and loose at the knee. Each blow is led down onto the back of whoever lies there, which that game left hanging above it. The beating runs at that game's own speed, a frame every sixtieth of a second and so about two blows a second. The part before, until the leg is off, is slower than there, because João found it too fast to follow. A blow stops it for two or three of those and shakes the body, and he gathers himself longer for every third. The cameras are ours. He beats on until the picture goes dark, as there.
- **A second fatality for everybody.** Deadly Alliance gave each fighter one. João asked for a second, and for a fighter of Deception to lend it where one fits. The six fighters who are in both games have the same fatalities in both versions, as João wanted: Deception's two and Deadly Alliance's one, and for Scorpion and Sub-Zero what was added for them. A borrowed one keeps the buttons it has in Deception. The moves list, Fatality Training and the computer know all of them. A fighter can have several rows in `seconds` (`src/lent_fatal.c`), up to DEADLY_MORE. A borrowed script asks for some pictures by number, and those come from the lender's files (`by_id` in `src/sections.c`); Bo' Rai Cho's gas was drawn with a blood picture before.
  - Who lends what: Darrius's first to Jax, Kira's first to Kano, Mileena's second to Kitana, Liu Kang's second to Shang Tsung, Nightwolf's second to Kung Lao, Li Mei's second to Sonya, Shujinko's second to Cyrax, Kabal's second to Nitara and first to Mavado, the freeze of Sub-Zero's first to Frost, Shao Kahn's first to Drahmin, Kobra's second to Hsu Hao. The table is `seconds` in `src/lent_fatal.c`, with the buttons. None is the end of a special move or of another fatality.
  - Kitana's second is Mileena's (João's idea: Mileena is Kitana's clone). A folded fan lies in its model as a sai does, so the hold, the throw and the kick fit as they are. `p_fans` in `src/lent_fatal.c` keeps her hands closed around the handles, opens each fan in the air, whirls it about its middle with its face to the camera (`whirl`), and folds it to a blade when it is kicked. Kira's dagger fatality was tried first and dropped. Only the first one sticks in the chest. The second stays open, tips over until it is nearly flat, takes the head off and flies on (`through_neck`, `src/fan_cut.h`); the victim screams from the first hit until that very moment and is silent after it, and Kano's red eye goes with his head.
  - Cyrax's second is João's idea: Shujinko's two swords as two Pulse Blades that go through whatever they meet (`src/saber.h`). The first cut takes the head, the second both arms, the third both legs. Time nearly stops at each, and he stands a moment longer before he falls apart. Then the script's time runs on while Cyrax plays the end of the kata with two broadswords from Deadly Alliance's own demonstration, which `tools/deadly_kata.py` adds to his file. Li Mei's flurry with his bomb and a spin into the pose were tried first and dropped. The blades' sounds come from no disc: `src/blade_sounds.c` works them out.
  - Cyrax's chest doors are shut by the code that watches his bomb, also when a blow interrupts him. It has to turn the bone's `rotation`: `rotation_90` is worked out from it again on every tick, and the doors stayed open until his next bomb.
  - Deadly Alliance's Sub-Zero has the spine rip of Deception's Scorpion, whose first fatality it is here. João: it was Sub-Zero's in the first game. Both Scorpions have it as well, and so does Deception's Sub-Zero.
  - Scorpion has one of his own (`src/mask_off.h`), after his oldest one: he takes his hood or mask off, the burning skull of his second Deadly Alliance outfit is under it, and he breathes fire over the victim until only the skeleton stands there, which falls to pieces. It works in every outfit of both versions: the head is cut from the model where the neck begins to move it more than the head does, and in the classic outfit where its picture is the body's (`cut_neck`), so that the neck stays on him. In that second outfit, a skull already, he starts with the breath. The monster outfit's head looks like a skull as well, so João had him keep it: he lowers it, throws it back, and it goes up in flames. It needs Deadly Alliance's disc. The hand at the hood is from Liu Kang's second, the breath is Onaga's, the victim writhes as in the flames that this game's Scorpion calls up. The skeleton is Deadly Alliance's, from Sub-Zero's own fatality there: Deception's (`SKULLY` of the Dead Pool) is only the upper body in one stiff piece. It has a fighter's bones and goes with the victim's joint for joint from the first flame on. There is no swap: the shaders burn the victim away (`eaten`, for any fighter through `arena_burns`), black first, then with glowing cracks, then in ragged holes from the chest outwards, and the skeleton is only drawn where the fire has been. That needs dots left out, which costs time, so it has pipelines of its own. Onaga sweeps his head from side to side as he breathes; here the skull and half the neck face the victim instead, and the dip to the ground is left out. The running clip writes its pose anew every tick, so that turn goes on after it (`adds` in `src/carry.h`); a pose set earlier in the tick is lost. The flames of his head blow back meanwhile, or they would cover his face. The skull's jaw is not the joint that the hooded face has under that number, so the face goes with the head as it was modelled and the jaw is turned by us. Onaga's roar and a scream of Scorpion's own were tried; João wants him silent, with only the fire heard. `src/boneman.c` cuts its skin where two bones meet and lets each fall, knock and lie by itself.
  - Blood in Deadly Alliance's own fatalities: both games ask for blood by a number, but the numbers differ. Deadly Alliance's 1, 2, 4, 8 and 16 are Deception's 1, 8, 16, 2 and 32. Some had been taken over as they were, and Deception's 4 is a pour that never ends by itself, so Nitara, Kano and Drahmin went on bleeding while they posed. All are translated now, checked against the original's program, and the two pours last as long as there (10 and 70 ticks).
  - Shouts have the same trap: from the fourth group on the two games number them differently (Deadly Alliance's 16, the death scream, is a taunt in Deception). Deadly Alliance has cries for light, middling and hard blows, to the head (2, 3, 4) and to the body (5, 6, 7); Deception has one group for the first two and one for the hard ones (head 2 and 3, body 4 and 5). Until this was seen, its fighters gave their longest cries at a light blow to the body and a grunt at a hard one. Code that follows Deadly Alliance's program goes through `their_shout`, `shout` or `he_shouts`. Hit sounds are numbered alike. In Kano's own fatality the victim also cries at the later grips, which the original leaves silent.
  - **Cries in death traps.** Deception has shouts made for its arenas' traps (numbers 82 to 91: long falls, the landing, the presses, the portal), and Deadly Alliance has none, so its fighters were silent there. `trapped` in `src/deadly.c` gives each the nearest of that voice's own: the long death scream for every fall and for the prisoners' grip, a short cry for landings, bites and the prison's press, a groan for the foundry's press and for whoever still moves afterwards. Falls over an edge had a one-second cry and have the long scream now. Cyrax is silent wherever the others scream, so he gives his longest cry, as over the worm. None of this applies during a finishing move. Online play does not notice it: the fight and its random numbers stay the same.
  - Kung Lao's lent one uses his hat instead of Nightwolf's axe (`p_brim` in `src/lent_fatal.c`): he takes it off as in his own fatality, cuts with the brim in Nightwolf's leap, and at the end it leaves his hand and comes back to his head or his back in rings of light, as in Mortal Kombat: Shaolin Monks (`src/hat_home.h`, drawn by `src/hat_rings.c`). His hat throw in a fight ends the same way; in Deadly Alliance the hat is suddenly back there. It is his again on the same tick as before and only seen a third of a second later, so nothing changes in the fight. In the air the hat is tilted and bursts into light where it hits, as measured on the PS2; it used to fly flat here. Putting it back by hand was tried and dropped: his arm bent wrong. His sword stays hidden, the camera stands a little further off (`lent_camera_off`), and Nightwolf's cry is replaced by his own. At the hit, 50 sparks a tick fly out in rings for three ticks; those that come down stay where they touch the floor and glow on as a line, and the hat keeps its trail as it flies off. The numbers are those of Deadly Alliance's own program.
  - Shang Tsung borrows only the way in. João wanted him to burst his victim from inside, as in Mortal Kombat 2, and not to use the body as Liu Kang does: `src/from_inside.h` takes over once the victim has risen. Bones have a scale of their own, which makes the body swell; Shang Tsung's limbs are shrunk instead of cut off, so that he can return. He enters in silence, because the line tried there did not fit; his laugh at the end comes from Konquest's recordings.
  - **Cloth on swollen bodies.** Cloth is pushed out of planes that hang on bones. Where a bone is swollen, as in Kitana's kiss, its axes are longer than one, and the cloth was pushed out by the square of that, up to the edges of the screen. `update_cloth_of_swollen` in `cloth.c` gives such bones their usual size while the cloth moves. It then hangs straight, as on the PS2.
  - Frost's goes on differently from Sub-Zero's: João wanted something after his ice grenade in Mortal Kombat 2. When her victim is frozen, she draws the cold into one ball of ice, throws it, and he bursts (`src/ice_grenade.h`). The ball and the pieces are Deception's.
  - One movement, not pieces: all of Deception's fatalities were measured (`MKD_MOTION`, `tools/motion.py`). There a throw is a single take: a slow windup, a short fast part (the hand's fastest movement lasts 11 to 22 ticks in half of the moves), a long settling. They do hold still in view, but typically for 35 ticks at a time and 7% of the time; the first sketch did for 62% (`tools/moves/originals.py`). So Frost throws with the whole of Nightwolf's axe throw, and the one join, after the freeze, keeps the pose and the speed of every joint and lets them wear off (`src/carry.h`). It joins where both animations have nearly the same stance, and the feet stay planted meanwhile, so no step of the old movement is left and nothing slides. The camera does not cut from there to the end: a cut on top of the join broke the action in two, so it travels from where the freeze has it. The ball is ours too (`src/iceball.c`): the discs only have Sub-Zero's flying freeze, a smooth capsule open at the back, which looks like snow when it is held up close. Ours is João's idea: small, perfectly round and full of energy, after the white-hot ball with a short pointed tail in Mortal Kombat 2 and the spinning strands of the Rasengan. A lump of cut ice was tried first and was less like it. Further stitched moves should use both.
  - The lender's script goes into a slot of its own, his effects and things into another, and both run as if they were the fighter's. So nothing of a scene had to be written again.
  - The lender's own sounds are in a bank that only a match with that fighter loads. `deadly_borrows_sounds` in `src/lent_fatal.c` loads it when a scene asks for one of them.
  - Kano walks to his victim as Sub-Zero does in his second, because Kira's walk did not suit him. The foot he stands on carries him, so neither slides.
- **Johnny Cage's and Reptile's second fatalities** are the ones they had in Mortal Kombat 4. Unlike Quan Chi's, nothing of them is in the repository: `tools/mk4.py` reads the movement from the player's own disc into `data/mk4.moves` and the sounds into `data/sound/mk4.bank`. Without those two files the two have one fatality, and the moves list, Fatality training and the computer know it.
  - `src/older_fatal.h` plays them, with the tools of `src/leg_beat.h`. Hands go to where the neck and shoulders of this opponent are, whatever the size, and Reptile's head stays as far from the other head as it was there. In that game Cage's victim becomes two bodies when he tears it apart, legs and upper body, each with its own movement. Ours does too: the legs are a second model of the opponent. That game's bodies hardly move while they hold each other, which looks frozen at this size. So we add to its movement: Cage pulls in heaves and trembles, his victim claws at the arm (João did not like him twisting and kicking), and he lifts the torso clear of his face and shows it twice. Both end with their own winning pose from Deadly Alliance. Reptile's camera stays on one side of the two while he feeds: it used to jump to the other side and back. Kano's lent one goes from the roar straight into the last part of his own winning pose, as Kira's stance did not suit him; Jax keeps the whole of Darrius's (João's choice).
  - The times of everything, how long Reptile chews (three times round the same movement) and which sound comes when were taken from the running original. The cameras follow its views loosely, and the blood is Deception's.
  - Online, who has the file can play who has not. Both are told at the start, and unless both have the same file the two fatalities are left out.
- **Every fatality from both sides.** All 51 of the ported fighters were won from the left and from the right and compared (`tools/moves/both.py` measures the joints and the camera, `tools/moves/sides.sh` puts the pictures side by side). The right one has to be the left one's mirror image.
  - Mortal Kombat 4 never turned its movement over, so whoever won from the right was suddenly seen on the left. `src/leg_beat.h` works everything out for the left side and turns both bodies and the camera over at the end of each tick.
  - A stain of blood could hang in the air. That was in Deception's own particle code: drops that reach the ground and drops just born shared memory for a tick, and a stain could take the place of a drop in the air. Fixed for all effects (`pfx_run`).
  - Not mirrored on purpose: Drahmin's two (his club), and Jax's and Mavado's own, because Deadly Alliance's program turns those two the same way from either side.
- **The winner's pose does not depend on the style.** Every style has its own winning pose, and `get_animation` gives the one of the style that is on. Five of our fatalities ended with whatever that was: Scorpion's burning skull, for both versions of him, and the second ones of Johnny Cage, Reptile and Shang Tsung. In Fatality training they looked right, because it starts in the first style. `winning_pose` in `src/deadly_fatal.c` now names the style: the first one, or the weapon for Kano, whose move brings his out.
  - `tools/moves/styles.py` wins each of our fatalities in all three styles and compares the clips and joints. It needs `MKD_STYLE=0`, `1` or `2`, the style a test wins in. The original game's fatalities are not touched.
- **Li Mei's own fatality, against the original.** Three mistakes: the victim is turned round for the first kick and has to be turned back before the last one, or it throws him to the wrong side; `shake_hit_voice` takes the ticks, then the strength (the camera shook a hundred times too hard and showed only the floor); and her kicks tear off Deadly Alliance's own pieces, whose pictures are now in `data/fatalities.ssf`.
  - **Bo' Rai Cho's three.** In his own one he came down a metre above the victim, since Deadly Alliance counts an object's place from the hips and Deception from the ground; now he lands on them, and forearms and shins come off, with the original's shards and ring of dust. For the fire breath Deception hides its gourd by material number, and in Deadly Alliance's clothes those numbers are his shirt. There he takes the barrel off his own back instead (`barrel_taken` in `src/boneman.c`): a copy of his model shows only the barrel, in his hand, another only the strap, and the stopper goes. After the third one his mouth goes with how loud his line is (`p_lips` in `src/lent_fatal.c`), because the face that Deception has for it is a shout on this head.
- **Changed on purpose, for a fair fight.** These are not as in Deadly Alliance:
  - One fault of the original is mended because João asked for it: the last blow of Johnny Cage's square, square, triangle, away and triangle with the nunchaku never hit in Deadly Alliance, because it was played as its mirror image and he struck with the empty hand. Now it hits, as in Liu Kang's same combo in Deception (`deadly_same_hand` in `src/deadly.c`).
  - While a weapon is in the opponent, a combo ends in the second style and does not lead back to the first, or it would never end.
  - Onaga cannot be impaled.
  - When Hsu Hao flings somebody who is stopped by a wall, he slides back by the distance the other one did not fly. Otherwise he could throw again at once, without end.
  - Drahmin's second is Shao Kahn's first, up to the uppercut that sends the victim off. The grab for the hammer is left out, and the blow with both hands is replaced by one of his own club style (PG_PUNCH_2), timed so that it hits as the victim comes down; then he goes over to what Shao Kahn does afterwards, but lifts only the club, while the other arm keeps hanging with the joints it had just before (bent down out of the lifted pose, it was twisted at the shoulder), and goes back to his own stance instead of bowing his head (João; `src/home_run.h`). Keeping Shao Kahn's blow and posing only the free arm, stretched out or hanging loose, looked awkward (João): the whole body has to belong to a blow with one arm. When Drahmin stands on the right, the two trade places in the camera's cut instead of being mirrored, or the arm without the club would strike. Shao Kahn's second, the hammer blow to the ground, was tried first and dropped (João).
  - Two Drahmins share one sound of flies.
- **Drahmin's flies:** each beats its wings in its own time, from the four pictures that game has for them. A thrown swarm leaves at the height of his head and bursts into 500 flies, as there.
- **Drahmin's club** is on his right arm only, so he is never mirrored. Deception mirrors a fighter who changes sides, and then the bare arm struck.
- **Their portraits** are cut so that each head is centered and as large as Deception's own. When Select turns one over, the new picture pushes the old one out in half a second, to the left for Deadly Alliance's and back to the right.
- **The announcer** says the winner's name half a second after it is on the screen. After a fatality the name comes at once, and "Fatality" waits until it has been said: the names of Deadly Alliance's fighters take longer than Deception's. When the winner is named goes by the moment the victim is done for, as with Deception's own fatalities; a lent one takes the time of its lender. The scene plays on behind the words.

Their blows treat somebody who ducks as in Deadly Alliance, whoever it is. In Deception every ordinary high blow misses a ducking opponent by rule. There the rule does not exist: a blow reaches him or passes over him by its height, so most kicks and low punches hit him from close up, also when he blocks there (`ani_to_frame_x_col`). Their blows of kind 4 can be blocked standing or ducking, in Deception only standing (`reaction_xfer_him`). And whoever blocks them ducking is not pushed back. We compared 64 attacks of Scorpion, Shang Tsung, Jax and Li Mei with the PS2 game, and all do the same. Deception's own fighters keep Deception's rules.

A boss cannot be thrown into the air. Deception has a list that turns every reaction into one of five for its boss, and the reactions we added for Deadly Alliance's blows were not in it, so an uppercut launched Onaga, again and again. Each has its place now (`deadly_boss_hit`). Onaga reacts to all fighters as he does to Deception's. Moloch already had his own. And bosses cannot seize each other, as nobody else can seize them: the grabs of Onaga and Moloch miss a boss (`boss_meets_boss`).

#### Another fighter from Deadly Alliance, step by step

1. In `tools/deadly_fighters.py`, make a `Fighter` with the three styles (the row in `fstyle_table`, and a style of Deception's to take the shape from) and the special moves (`moves`).
2. What the program did for that fighter goes to `src/deadly_moves.c`, with the buttons of the special moves in `deadly_scan` of `src/deadly.c`. The fatality goes to `src/deadly_fatal_cast.h`.
3. **The computer's special moves.** Give the fighter's number in Deadly Alliance's program in `NUMBERS`; `specials` then writes the lists. A move that is in the program and not in a script needs a number in `BY_CALL` and a call for it in `deadly_call`. Check it with a few computer fights at different difficulties: every special move and the throw should come up, about as often as with Deception's own fighters.
4. Names, voices, victory pose, fatality, both outfits with their cloth, and wounds.
5. On the board, set the last value of the fighter's row in `heads` (`src/deadlypage.c`) to 1.
6. Rewind check (`MKD_AGREE=1`, with and without `MKD_BACK=7`) against several fighters, and a higher `VERSION` in `src/online.c`.

#### What is still missing, by fighter

For polishing one by one later.

- **All of them:** the wounds that Deadly Alliance shows on faces and bodies during a fight, apart from the blood that Deception adds. What a fighter carries on the body, such as Kung Lao's hat, is hidden while a finishing move is done to them, as Deception does with everybody's.
- **Kung Lao:** the wound under the hat in his own fatality has no lump of flesh in it. The rest of that fatality was set beside the PS2 and follows it.
- **Johnny Cage:** the brain he tears out always looks human. In Deadly Alliance it has its own colours for Reptile and Cyrax.
- **Sonya:** the pool of blood at the end of her fatality is larger than there.
- **Kitana:** the pieces when he bursts, and the blood before, are Deception's own. The head sinks into the swollen body, which was not compared side by side with the original.
- **Frost:** the ice on the ground reaches a little further to the sides than there, because Deception's fighters stand wider. The upper body in her fatality breaks into Deception's own pieces of ice.
- **Nitara:** nothing else known.
- **Quan Chi, Johnny Cage and Reptile:** in the fatalities from Mortal Kombat 4 the blood is Deception's and the cameras are not exactly that game's. Quan Chi's sounds are Deception's.
- **Drahmin:** the pieces and the burst of blood when the head goes are Deception's own.
- **Kano:** the handfuls that he tears out are Deception's own pieces, and the blood that runs from them is Deception's too.
- **Mavado:** the pieces that stick to the hooks on his boots in the fatality are Deception's own, and so is the blood.
- **Reptile:** his blood is green as there, but the flesh that flies when a finishing move tears him apart is red. The values of his acid in the fatality come from that game's program. On the chess board and the tower his tail is softer than in a fight and curls to one side, because it would stand straight out behind him there.
- **Cyrax:** the computer is not warned that one of his bombs is about to go off, as it is in Deadly Alliance, so it does not step away. The blood and the pieces in the fatality are Deception's own.
- **Scorpion, Sub-Zero, Raiden, Kenshi, Li Mei and Bo' Rai Cho** (their Deadly Alliance versions): the blood and pieces of their fatalities are Deception's own, as in the third fatality below. How fast the smoke, dust, ice and sparks of their special moves fade was set from that game's program and not compared side by side with the running game.
- **Kenshi:** the computer uses his slam seldom, because that game allows it at one distance only.
- **Hsu Hao:** the light that runs round in his chest and back is drawn at full strength, although its picture is marked as nearly see-through, because the PS2 does the same. It is missing on the chess board, where only its red frame shows. The blood of the fatality is Deception's own.

### Moloch

Deadly Alliance's boss is there for the player too, although nobody can choose him in that game. He needs both of its discs, like the fighters; without them his place is not shown. The rules for bosses are in `src/bosses.c`: no finishing move is done to him, and he is not in Chess Kombat, online or in fatality training. The game never picks him by chance.

- **Where he comes from.** Model, movements, voice and effects are the PS2 disc's. His script and the numbers of his attacks come from the GameCube program, which still has the names of everything (`tools/deadly_moloch.py`). What his program does by itself is written anew in `src/deadly_moves_boss.h`: the breath, the ground pound, his footsteps and chain, what blows do to him, his two deaths and the cameras of his intro and victory.
- **The computer's Moloch** is the original's: he takes 0.9 of each blow at every difficulty, goes on into his combos by himself, and blows do not throw him down.
- **A player's Moloch** has the same attacks. A combo goes on only with another press, some buttons that do nothing there have the attack of the plain button, and the throw is on the throw button. That game has no moves list for him, so the names in it are ours.
- **His breath** ends as in the original: whoever it pulls to him is thrown onto his back with the fall that the rising ball gives. That fall is number 48 in Deadly Alliance's list, and the port ran Deception's 48, a jolt of the head, after which the other landed on his feet. It also catches somebody who jumps, as in the original (0x10 in the list of reactions); before, he only fell out of the air.
- **Ducking and blocks** follow the rules of all of Deadly Alliance's fighters (see there): the swinging ball, the crushing ball and the leap reach whoever ducks, the backhand and the throw pass over. His rising ball and his breath can be blocked standing or ducking. Only the throw and the ground pound's shaking ground cannot be blocked.
- **His strength** in a player's hands. A blow takes from him what it takes from anybody else (`moloch_takes`), and further hits of a combo take less. It used to be 1.15 times as much, because the game counts a boss as holding a weapon. With random buttons on both sides against the same four opponents (Scorpion, Sub-Zero, Kenshi and Jade), he wins 72 of 90 rounds, and before that he won 66 of 95. Goro wins 64 of 99 and Sub-Zero 39 of 89. `MKD_TAKES` tries another number: 1 is how it was.
- **He is never mirrored** (`deadly_one_armed`, as for Drahmin). Deception turns fighters into their mirror image on the right side and after some moves, which would put his ball on the other arm. The original keeps the ball on his left arm on both sides.
- **His footsteps** are as heavy when a player moves him as when the computer does. They come at two frames of each walk (`moloch_walks`).
- **The camera** is the original's, with the distance that game sets for him, except that it stays at least 3.4 m away instead of 2.6 (`moloch_room`). In the original his head leaves the picture when he rises to his full height close to the other fighter.
- **His jump backwards** is a low leap (`moloch_leaps_back`), not the somersault that all fighters share. It goes as far as theirs, and he comes down feet first with dust and a heavy step. After any jump he goes straight into his stance, because the common landing rises from a crouch and he cannot crouch.
- **His throw** lifts the other fighter to about 4 m, which stays under the ceilings where people fight.
- **His pictures** on the character select and the eyes under the life bar are taken from his model at the end of a build (`tools/stage_pictures.py`), as neither disc has any.
- **His own tunes** after winning and losing play where the stages' music does (`fighters_tune`), so the next tune ends them and the music's volume counts.
- **One style.** Moloch leaves two of the three places for styles empty. The original clears them between fights, the port did not, so the style button changed to a style of whoever was played before, and the moves list looked for ever for a move in it. Loading a fighter now empties the places he does not use (`load_player_style_scripts`), and the list gives up after one round (`movelist_change_style`).
- **Falling Cliffs.** No boss falls, and the ground breaks away there, so he stayed in the air. A boss leaps back onto what is left (`boss_stays_up`).
- **He has no ending**, as in the original.

### A third fatality

Raiden, Scorpion, Sub-Zero, Li Mei, Kenshi and Bo' Rai Cho also have the fatality they had in Deadly Alliance, as their third.

- **Animations, models, cameras and sounds** come from the disc (`tools/deadly_fatalities.py` writes `data/fatalities.ssf`). When what happens is in that game's code, not in a script, so `src/deadly_fatal.c` has the same order of events by the same frames of the animation. Its cameras are lists of simple orders, which `follow_camera_words` in `cam.c` follows.
- **Blood and pieces** are Deception's own, so that the third does not look like a guest next to the other two.
- **The same buttons** as in Deadly Alliance, and none of them clashes with a finishing move of Deception's. The moves list shows them, and the computer uses the third too.
- **On a lower floor** that lies aside, both stand near the middle of that floor, which the arena's script gives (`fatality_middle` and `stay_inside` in `src/deadly_fatal.c`). Until 2027-01-02 the added fatalities measured from the upper floor's middle, and carried both out of the Sky Temple's lower floor to a house. They may be 10 m from the middle, or as far as the script allows: on the Lost Warriors' lower floor it gives the upper floor's middle and 30 m.
- **Not locked**, and it works in every arena and with every outfit. Without the disc the six have two fatalities, as before.
- **Where:** in every mode with that character select, also online, where both players' games have to be made from the same discs anyway. Puzzle and Chess Kombat keep their own.

### Konquest

It is the game's own code, with the scripts, people and realms of whichever disc you have.

- **What was tested.** `src/tour.c` plays the story by itself, for tests. It puts Shujinko at the green beam, talks to people, uses doors and chests, and answers every question. It has reached the ending with both discs' files. It counts lessons as passed. With `MKD_FIGHT=3` it really fights the fights with random buttons, loses most of them and tries again.
- **Not harder to unlock.** Fighters and arenas that Konquest unlocks on the consoles stay open from the start here.
- **Shujinko's special moves** are open everywhere else, but in Konquest he starts without them and gets them from the Krypt, as in the original. One of them, Liu Kang's bicycle kick, has another number in the PS2's script than in the GameCube's. We compared the numbers of every fighter's moves, and it is the only one that differs.
- **Walking.** The stick's dead zone and range are the PS2's: walking when it is tilted a little, full speed only at the edge. The GameCube's program, made for another stick, reached full speed at half tilt. Speeds, turning and the camera are the same in both programs; the camera falls behind a running Shujinko in the original too.
- **Lessons** have the trainer's voice and music. The scripts ask for sounds by the disc's own numbers (`disc_snd_req`).
- **"Press X to skip"** stands in the upper black bar in conversations as in story scenes, where the GameCube's program puts it. The PS2's height for it was meant for its 448 lines.
- **Houses.** All houses of a realm stand in the same place, each with its own chests and items. The game lists only those of the house you are in, and the port draws them only from then on; before, it drew those of every house at once.
- **People out of sight.** The game takes away whoever leaves its 4:3 view and keeps the figure for the next person who needs it. The port draws a wider picture, so it takes people away 3 units beyond the picture's edges instead, and allows 24 people at once instead of 15. It also draws only the figures that the game counts as shown; before, some stood frozen where they had been taken away. People who come into view more than 40 units away fade in, where the original shows them at once. For tests, `MKD_PEOPLE=1` reports anyone who comes or goes at a blow, and `MKD_TOUR=w` walks about.
- **Talking to someone who is not there yet.** Somebody without a figure can be spoken to for a moment. The original then waited for the end of a text that never came, and the game froze. The port lets it go, and you can speak to them once they show. Only the talk itself is let go. Many scripts have somebody walk off after it, and that goes on out of sight, as in the original (`walks_off` in `konquest_npc.c`). Until 1.0.2 it was cut off too: the runner in the first village stopped listening for good once Shujinko was far enough ahead in their race. In the original he also forgets a race when he goes home at night, but the koin stays taken, so whoever had not told him by then could never finish the quest. With the koin in hand it can now be finished on any day (`player_has_item`).
- **Shadows and camera** follow the PS2's program where the two consoles differ.
- **Painted colours.** Each corner of a realm's scenery has a colour painted on it. The PS2 counts 128 as full strength on the ground and 255 on houses, trees, water, flames and portals. The GameCube's files hold the same colours at half strength, so we double them. After that every part has the PS2's values with either disc.
- **The green beam** goes away when you stand in it, as on the PS2, which leaves out triangles that reach far outside the picture.
- **Leaves** of trees are drawn without blending, as on the PS2. We leave out their faint rim, which would show as a black outline at today's resolutions.
- **Wide windows** show more of the world at the sides. The ending is played in the same world, so it fills the window too, unlike the fighters' endings.
- **Profile.** The original forgets the profile after Konquest and after two-player modes, and asks for its kode again. The port goes on with player one's; see the next points.
- **No kodes.** A kode kept a profile on a shared memory card from others, which a computer has no need for. The original already shows a list when several profiles have the same kode, so the port treats every kode as fitting (`plyrprofile.c`) and shows that list at once. One free profile is loaded without a list. In the main menu, L1 or U opens the list also with a profile loaded, and so does a click or a tap on the profile at the bottom; leaving it keeps the profile that was there. On the screens where fighters are chosen L1 and U do the same, as in the original, which says nothing about it there. The stored kodes stay as they are, and new profiles get the first button six times, so an older version still opens them.
- **Default profile.** View Profile has a button that makes the shown profile the default, which is loaded when the game starts. The first profile made on a device becomes it. It is a setting of the device and does not sync: it is kept in four bytes after the game's settings that the console leaves unused (`src/profiles.c`).
- **First start.** The console began by showing what is on its two memory cards. That screen returns only while there are no profiles, and offers to create one or go on without. It waits, and shows profiles that arrive from the player's other devices in the meantime. Creating a profile asks for a name and an icon; the kode, its confirmation and the choice of a memory card are gone. A profile's number is random on every device, because syncing tells profiles apart by it.
- **Leaving the list.** The program is the GameCube's and the menus the PS2's. The triangle closed the list on the screen while the program went on waiting for the GameCube's button, and the next choice went wrong. It now listens to the button that the screen uses.
- **Saving.** SAVE in Konquest's pause menu saves and lets you play on; the original only had "Save and quit". Both are off inside houses and in a few moments of the story, as the original decides (`konquest_is_save_allowed`). The game also saves when you go to another realm. With Konquest in it, the file of profiles grows from 12 KB to about 76 KB.
  - Each of these saves also leaves a copy for the realm, `profiles.mkd.netherrealm-saved` or, on getting there, `profiles.mkd.netherrealm-arrived`, next to the profiles. They stay on the device. `tools/realm_saves.py` takes them off it, for testing any place of the story: a copy named `profiles.mkd` in a folder for `MKD_SAVES` is a save like any other.
- **Waypoints and fast travel** are ours (`src/waypoints.c`). 38 teleporters stand in the realms, five to seven in each. Stand on or beside one and press the button that talks to unlock it. Each gives 100 koins once.
  - They are Chaosrealm's own teleporters at under half their size, read from the disc, with their lights in one colour for each realm. They are dark until unlocked; then they glow and sparks rise from them. The light is the green beam's model in that colour.
  - An unlocked one opens the map, and so does the usual button. Choose a waypoint with the directions and confirm, or click or touch it. The realm's clock does not move.
  - The map also shows the other realms you have been to, if you unlocked a waypoint there and could leave through the portal at that moment. The Earthrealm of Shujinko's youth is not among them; the way there is its gate, see below.
  - You cannot travel from inside houses, nor from Orderrealm's jail while the story keeps you there.
  - Which ones are unlocked is kept in the story's save, in five bytes that the original leaves unused, so it syncs like the rest.
  - They are on by default. Waypoints in Game Options, Konquest turns them off; what you unlocked stays saved.
- **The quest list** is ours too (`src/quests.c`). It is a page with the side quests of each realm, active ones first and finished ones below, opened by QUESTS in Konquest's pause menu or by a button on the map, which starts at the realm the map shows.
  - The game itself already keeps, for each of its "mini missions", whether it was started and whether it was completed, and has a line of text for almost all of them. The page only reads both, so it also knows what an older save has done. `src/quests.inc` says which mission belongs to which realm; three have no text on the disc and got our own words.
  - Only quests somebody has given you are shown. For the rest there is just the count, such as "4 of 9 found".
  - Quests of Shujinko's youth stand apart while he is elsewhere: he has to go back to his village for them.
  - Under each quest stands who asked for it (`src/givers.inc`). Choosing one marks it, and the map then shows that person with the game's medallion: where they are at that moment, or their usual place when they are away or indoors. One quest is marked at a time. Its number is in the last byte of the save's marks for finished quests, which the scripts do not use.
- **Treasure** (`src/marks.c`, `src/treasure.inc`). The map shows the chests and krypt keys he has found as koins, and how many of how many there are. What is not found is never shown. The quest list has hints for those that are only there at some hour, on some day or after the story. 195 count. Those that the disc has but nobody can reach do not, such as a chest underneath the hill behind the village's houses, outside the scenery and 43 m from the nearest spot he can walk to. And where a chest of the village has a replacement later, the two count as one. One of the village is in the locked house of Adam, the boy in the park. As in the original it is only there while Shujinko has the key that the boy lost. The list has a hint for it, and once the key is given back without it, it no longer counts: 14 instead of 15.
- **The village gate** (`src/marks.c`). In the original, Shujinko leaves the village of his youth through its big gate and never comes back. Now the button that talks opens it from both sides, once he has been out. His quests and treasure there can still be finished. Bo' Rai Cho and his scenes at the gate are gone by then, and so is Apep's trick in the park, which would hide Kung Lao later. With the setting off the gate stays shut from outside, but still lets him out.
- **Quests that can be missed.** These close when the story moves on. That is the original's way, and nothing is changed so far:
  - White Lotus: Master Shen asks only until Shujinko has trained with Baraka in Outworld. Wen then ends it only until Shujinko has trained with Nightwolf. The quest about the Tarkatan and the one from Kung Lao to find Kai come only after it.
  - The suspicious neighbor and the hut in the south, near Bo' Rai Cho: also until the training with Baraka.
  - Darrius and the key for the prisoner, and the evidence for or against Hotaru, in Orderrealm: until Hotaru's trial in Outworld.
  - All those of the village, without the gate.
  - Main story steps and the parts of a longer quest are left out. The Chaosrealm cleric's quest counts as completed the moment it is given, so there the chest decides. Mavado's trade of koins is never completed and stays active.
  - For tests, `MKD_QUESTS=1` prints each page and `2` makes up a state for every quest. `MKD_STAND=x,z,angle` puts Shujinko somewhere, for instance in the way of who gives a quest.
- **Playable Shujinko** (`src/standins.c`). The boy and the old man are drawn with the model they have in fights. The discs have no such model for his three ages in between; those get the rounder shapes below.
  - The small figure stays what the game moves, and is only not drawn. The full model takes over its joints each tick, and the turn of its head when he looks around, so walking, talking and story scenes are unchanged. Its clothes and hair move by themselves.
  - Meditating speeds up the game's clock. The clothes stay at normal speed then, or hair and robe would fly up.
- **Playable Fighters** (`src/standins.c`). The realms show 43 small models of fighters that exist in full, from this game or from Deadly Alliance. The nearest four within 40 metres are drawn in full, two on the Apple TV and the iPhone, because each takes about 80 MB. Whoever is in both games is this game's version.
  - The table `fighters` says who takes the place of which small model and in what outfit: the one that looks like the small model. Smoke is the robot, Noob is masked, and Raiden from before Onaga wears his Deadly Alliance clothes. Reptile was a masked ninja in the small model; the full one is the lizard he is in Deadly Alliance.
  - Each is scaled so that shoulders and feet are where the small figure has them. The joint of the head is no measure: it sits lower in a full head.
  - Only Shujinko and Bo' Rai Cho have mouth shapes for speech. For the others each sound has a small shape of our own (jaw, corners, lips), scaled to the width of the mouth, opened further on faces that show it less, and added to the fighter's own face. Shujinko's poses fit only his face: on others an "ah" became a shout and an "oo" showed teeth through the cheeks. Only the blink is still read from his. Havik, who has no lips, moves his jaw; masks hide the rest.
  - Liu Kang's ghost is so thin in fights that he could hardly be found here, so his pictures are twice as dense. Baraka's blades are always out, as on the small model. Reptile's head is made looking up, so it is lowered by half a radian.
  - Without a full model and still small: Blaze, Mokap, Moloch, Fujin, Jarek, Kai, Kid Goro, Kintaro, Meat, Motaro, Rain, Reiko, Sareena, Sektor, Shinnok, Stryker and the Tarkatans and soldiers.
- **Fights against the old fighters** (`native_konquest_opponent`). The PS2 scripts number Jax, Raiden, Quan Chi, Kung Lao, Cage, Sonya and Shang Tsung right after Onaga. Our list is the GameCube's, with Goro, Shao Kahn and "random" in between, so Jax was Goro and Shang Tsung was Cage. The numbers are now moved, and the ported fighters are used in place of the unfinished ones on Deception's disc. Raiden is this game's, in his Deadly Alliance clothes.
- **Detailed people** (`src/smooth.c`, `src/people.c`). Two things for everybody who walks about in Konquest, animals included.
  - Rounder shapes: each triangle becomes nine that follow a curve through the same corners (curved PN triangles), made when a figure is first drawn. Pictures, joints and corners stay. Corners at the same place share one direction, so no gaps open.
  - A new point hangs on the bones of all its corners, and a plain mix of them left the triangle as soon as a joint bent: elbows became hoses, and shoulders sank in. Each new point therefore also keeps where every bone's share of the corners lies, and stays on the triangle in every pose (`posed()` in the shaders). It needs no more memory, because it uses fields that people leave empty. There is room for three bones; where corners hang on more, about one place in fifty, the edge stays straight.
  - Spears, swords and shields stay as they are. The curve made loaves of them.
  - A mouth is often a separate layer just above the face, and a robe just above a chest. A curve stops halfway to the next layer, and does not sink at all where one lies close below; otherwise lips vanished and shirts came through.
  - The models carry clothes and heads for many people, most of them hidden. Only what shows is made rounder, which is made anew when a figure becomes somebody else. It takes a few milliseconds.
  - People turn their heads to Shujinko within 4.5 m and let go beyond 6 m, as far as a neck goes. This is only in the picture; the game does not know of it. Whoever is talking to him, was hit, or plays a part in a story scene does not: some gestures turn the whole body away, and the two together twisted the neck.
  - On a Mac this showed no difference in speed in the village, and about 30 MB more memory. It is not measured on a phone or an Apple TV.
  - We left out real shadows for them: they already have the original's flat ones.
  - Faces and clothes of the rounder people get a fine relief in the shader, made from their own painted pictures. It fades with distance and ends where a picture ends. It is weak on purpose: stronger, it made women, scarves and masks look wrinkled.
  - The mouths of townspeople go over from one picture to the next in 5 ticks. On the disc some men's mouths lack the mark that says they are see-through, which showed a square around them, or a mouth through a mask; every picture named `kon_mouth…` now has it.
  - Shujinko's fighter model speaks: his face takes the pose that belongs to the mouth picture the game gives the small model. He blinks while he is silent.
  - For tests, `MKD_HERO`, `MKD_PEOPLE_DETAIL` and `MKD_LOOK_AT` set to `0` or `1` turn each part off or on, and `2` switches it every 200 ticks. `MKD_SEE=turn,away,half height,height` points the camera at Shujinko, and with a fifth number at that one of the people around. `MKD_BESIDE=distance,degrees` puts him beside them. `MKD_SMOOTH_SAY=1` and `MKD_LOOK_SAY=1` print what happens. Heads turn only in ticks that are drawn.
  - `MKD_PARADE=90` puts everybody in the realm before Shujinko, one after the other, `MKD_PARADE_ONE=name` only one, and `MKD_PARADE_TALK=1` lets him talk to them. With `MKD_SMOOTH_CHECK=1` it prints how far the new points are from the original triangles, for each picture; more than 0.03 is a fault.
- **Warm lamps** (`lantern_kinds` in `src/arena.c`, `lanterns()` in the shaders). On the discs, Earthrealm's lanterns, Edenia's street lamps, Chaosrealm's lit huts and all torches and fires are bright pictures that light nothing.
  - Where a model carries one of these pictures, there is now a light, with a colour and a reach for each kind. Lanterns and lamps are lit at dusk and go out in the morning. Fires always burn and flicker a little.
  - They light the scenery for each dot, because the ground is made of large triangles, and people for each corner. Each piece gets the six nearest to the camera that reach it.
  - They cost 0.6 ms a frame in Earthrealm's village and 1.5 ms in Chaosrealm, which has the most, at 1920 by 1080 on a MacBook Air with other work going on. An Apple TV was not measured.
  - For tests, `MKD_LANTERNS=0` turns them off, `MKD_HOUR=20` sets the clock, and `MKD_LAMPS=1` prints where they are. `MKD_STAND_AGAIN=900` puts Shujinko at the place of `MKD_STAND` once more after a scene of the story.
- **Lived-in homes** (`src/homes.c`, `src/homes.inc`, `src/houses.inc`). The houses of the first village were bare rooms. They now have tables, rugs, jars, sacks and a lantern, all models from the disc, in a few arrangements that keep the way to chests and koins free. He walks around all of it; what stands right beside a koin does not block him.
  - In the evening the villagers whose day ends there are at home and can be spoken to, with their own words. By day most of them are outside, as before.
  - What one sees through the open door gets dark at night. The original showed a bright day at any hour.
- **A sign for doors worth opening.** A dragon koin hangs above them, still, on a wooden board against the wall (the head of one of the village's kegs), and the map shows a koin of the same colour with a line in its legend: platinum for the koin trader, red for the dojo, green for Test Your Might. Gold stays treasure. The same signs can serve every realm.
- **The koin trader** (`src/trader.c`) sits in a house of the first village that was locked and empty. He gives 80 koins of one colour for 100 of another, and changes one colour a day without the fee.
- **Door challenges** (`src/challenge.c`), a trial so far, both in the first village.
  - The dojo is behind a door that was always locked. The fight takes place in the indoor hall that the disc has as part of Earthrealm's arena. The master changes daily. Three levels give 50, 120 or 250 koins. After a defeat one can try again or go back to the door.
  - The fight runs on the rules of the village's last lesson, but does not count as that lesson. The scripts read how often it was won, and the closing scene with Bo' Rai Cho waits for it. For tests, `MKD_STORY=1` prints what the story remembers.
  - The hall's windows get dark in the evening, by the hour at which he went in.
  - Test Your Might uses the port's own version of it, with Shujinko, in up to three rounds from an easy, middle or hard start. Its pause menu has RETURN TO MAP like a fight there, and neither PLAYER SELECT nor MAIN MENU: choosing a fighter from there ended in a black screen. It needs Deadly Alliance's file, like the one in the main menu; without it the sign and the door's prompt are not there.
- For tests, `MKD_HOUSES=ticks` goes from house to house, `MKD_TRADER=1` prints his koins, and `MKD_DUEL=mission,who,flags,arena` starts a fight.
- **Somebody beside a door** (`angle_to_door` in `konquest.c`). In the original one press of the button did two things when a villager stood beside a door: it spoke to the villager and it marked the door. The door then opened by itself once the talk was over, and a second press in that moment began another talk on the way in. When that one ended, the game put back the camera and the compass of the open world while he stood in the room, and one saw the side that has no wall. Now the button does the one that he faces more directly. Nobody outdoors comes up to him while he goes in, and a talk that ends in a room gives back the room's own view (`interior_view_back`). `MKD_HOUSE_BESIDE` and `MKD_HOUSE_WHO` put a villager beside a door for tests.
- **Lit windows** (`window_kinds` in `src/arena.c`, `at_home` in `src/renderer.c`). Many houses are painted with paper or glass windows that turned grey-blue at night. Now the bright parts of those pictures shine warmly from within in the evening, and the wood in front of them stays dark.
  - Each house goes by a clock of its own: it is lit between 17:15 and 18:50 and goes dark between 22:00 and 1:30. One in eight stays lit until morning. Windows the original already painted as lit stay as they were, for instance in Outworld and Chaosrealm.
  - The windows light nothing around them. `MKD_WINDOWS=0` turns them off for tests.
  - The number that holds our settings was full. The next ones are in the upper bits of the original's setting for red, which nothing could change (`MORE_…` in `game/settings.h`).
- **Leaves and embers** (`src/air.c`). Leaves fall from the trees of Earthrealm, Edenia and Orderrealm in the colour of their branches. Fireflies glow around trees and bushes in Earthrealm and Edenia at night, but not in rain or snow. A few embers rise over warm fires, and everywhere in Netherrealm.
  - They are few and small on purpose. They hide behind what is in front of them, and there are none inside houses or while the game is paused.
  - Where each one is follows from the time alone, so nothing is kept and the game's own chance is not touched. Their two pictures are made by the program.
  - Drawing them and the lit windows made no measurable difference at 1920 by 1080 on a MacBook Air. An Apple TV was not measured. `MKD_AIR=0` turns them off for tests, and `MKD_AIR_SAY=1` prints the trees and fires around.
- **Soft shadows** (`marks_fragment` and `floor_fragment`). The original's shadows are sharp and equally dark all over. They keep their shape and place, but blur and fade a little the farther they are from the feet, up to 16 cm at 2 m. `MKD_SHADOWS=0` turns this off for tests. Fights keep the shadows they had. The hero's shadow is blurred once in a picture of 256 by 256 (`far_fragment`), and the townspeople's are laid only on the squares of ground that they fall on (`shadow_falls`). Before that, every dot of the ground around a figure was asked twenty times, which took longer than drawing all the people.
- **Grass** (`src/grass.c`). On the discs a lawn is a flat picture. Small tufts now stand on the lawns and meadows of Earthrealm and Edenia, within 21 m of the camera and lower towards the edge. Orderrealm's lawns stay trimmed.
  - A place grows the same tuft every time. It takes the ground's colour there, and the hour, lamps and haze reach it as they reach the ground, so from afar it melts into the picture.
  - None stand where the picture is not green, or where a path, a stone or a floor lies on the ground.
  - They are worked out anew when the camera has moved 60 cm, in about 2 ms on a MacBook Air. `MKD_GRASS=0` turns them off for tests.
- **Waypoint light** (`waypoints_light` in `src/waypoints.c`). An unlocked waypoint sheds its realm's colour on ground, walls and people within 7.5 m, weakly by day. It flares for a moment when it is unlocked. It uses the same lights as the lamps, but does not depend on Warm Lamps. `MKD_WAYLIGHT=0` turns it off for tests.
- **Glowing chests** (`src/chests.c`). The chests on the discs are plain. A closed one now has light in the seam below its lid, golden in a golden chest and silver in a common one, with a faint light on the ground and a few rising specks.
  - The light comes out while the lid opens and then dies down. An open chest was emptied already, so it is dark, and what is left to find shows from afar.
  - The angle of the lid is all it goes by, so nothing is kept or saved for it. `MKD_CHESTS=0` turns it off for tests. `MKD_CHEST_SAY=1` prints where chests are drawn.
  - In a house they shine as they do at night, at any hour, because no daylight reaches them there. Until 2027-01-02 the seam and the specks were missing in houses by mistake, and only the faint light on the floor was there.
- **Wet ground** (`src/rain.c`, `soaked` in `src/shaders/shaders.glsl`). On the discs the rain changes nothing but the sky and the drops. Now the ground gets darker within half a minute and dries within two after the rain, by the clock of the game: meditating dries it in seconds. Puddles stand in the low places, with rings where drops fall; bare ground has more of them than grass, and the stones of a road stand out of the water.
  - The ground of every realm lies at height 0. So the world is drawn once more from below, at half the size, and the puddles show that picture; rough ground shows a blurred one. It is drawn only while the ground is wet, and costs about 1.5 ms a frame on a MacBook Air.
  - Indoors nothing is wet: a room has its floor at height 0 too, so the ground counts as dry while a room is there to be seen (`native_in_a_room`), and outside it stays as wet as it was. The snow round the Lin Kuei's temple comes from the place and not from the weather, which is all the game stops at a door; it is hidden in rooms as well.
- **Smoke** (`src/air.c`). The smith's chimney smokes while he works. Two in three of the round huts in Earthrealm and Edenia smoke through the top of their thatch when people cook: in the morning, at noon and in the evening. Open fires have a thin column, and coals steam a little. Torches do not smoke.
- **Lava** (`src/lava.c`). Rocks, walls and people beside the lava of Netherrealm and Outworld take on its glow, and the air over it shimmers. When a realm loads, the port draws a map of its lava from above once, in about 20 ms; the light and the shimmering both read that map. The shimmering moves the finished picture by a dot or two, before the clock and the compass are drawn, and leaves Shujinko still. Moving a whole 4K picture took a quarter of the graphics chip's time, so the port first finds, on a coarse grid, which parts of the picture can show hot air, and moves only those (`lava_seen`).
- **Birds and crickets** (`src/birds.c`). The original already has a bed of insects and random calls in the distance, by day and by night, and those are left alone. Ours are few. About one in three squares of 30 metres has three to six birds in the grass of Earthrealm and Edenia, by day and when it is dry. They peck and hop, and fly off when Shujinko comes within five metres; the square then stays empty for four minutes. Their wings are the disc's softest footsteps, played high and quick. At night one cricket at a time sings somewhere close by, a second or two of the disc's own night sound, and falls silent when he walks up to it.
- **Footprints** (`src/steps.c`). Shujinko leaves faint prints in earth, sand and mud, which fade within 24 seconds, or 12 in the rain. Walking raises a little dust there. On wet ground a step throws a few drops and a small ring instead, and the original's puff under a running foot stays away; under a roof the ground is dry. Grass and stone take no prints. The sounds of his steps are the original's.
- **Soft Picture.** The PS2 sent 448 lines, and a television mixed each with its neighbours. The setting does the same in the last step, so the texts get softer as well. `MKD_SOFT=1` turns it on for tests.
- **The two discs' files.** The GameCube counts the bits of a word from the other end, so people's flags in its scripts are turned round (`NPC_FLAGS`).

### Deadly Alliance's training

Deadly Alliance's own Konquest is a training with ten lessons for each fighter. Those fighters now stand in Deception's realms and give their lessons there, as Deception's own fighters do. All 21 of them do (`teachers` in `src/lessons.c`).

- **Where they are.** Eleven train you as the thanks for a quest: Nitara, Frost, Reptile, Scorpion, Kitana, Hsu Hao, Mavado, Drahmin, Quan Chi, Kung Lao and Bo' Rai Cho. The other ten simply stand somewhere, each in a realm that suits him.
  - The game never marks Mavado's trade for red koins as done, because it can be repeated. So his training comes with Hsu Hao's quest, after which the two stand together.
  - The woman with the orb is drawn as an ordinary woman of Outworld. Nitara herself trains you, elsewhere in that realm, once that quest is done.
  - Nobody plays Quan Chi in the Netherrealm once the story has passed him, so he gets a place there after the amulet and that part of the story.
- **Nothing that they say is lost.** Whoever is in the realm anyway asks first whether you want to train, as Bo' Rai Cho does in Earthrealm. After a no he says what he always said. Only if the story has taken him away does a copy stand in his place.
- **The lessons are that game's own.** `tools/deadly_training.py` reads the texts, the moves asked for, the opponents, the time and the koins from your Deadly Alliance disc into `data/da_training.bin`. Deception's lessons are a later version of the same thing, so its code (`konquest_missions.c`) judges them, and `lessons_run` does what the scripts say.
- **The room is that game's too** (`training` in `src/stages.c`). It is one room, with another wall around it and other pictures on its floor for each of its regions. It cannot be chosen for other fights.
- **The music is that game's training music**, nine tunes from your Deadly Alliance disc. That game takes the next one after each lesson that is passed. Here every lesson has a fixed one, in the same order, and it plays on through all parts of the lesson.
- **Each part begins like a new round.** That game puts both fighters back where they began, and so does `reset_fight` here. Both keep the style they were in. In that game four lessons (Mavado's second, Nitara's third and eighth, Drahmin's ninth) go on where the fighters stood. Here they start over too.
- **The end of a lesson.** In that game no teacher says a word there. The announcer praises instead, in four ways that take turns, and so it is here (`lessons_passed`). Deception's own teachers do speak, which is why the others seem silent beside them.
- **He keeps looking at Shujinko.** While Shujinko changes back, Deception puts the fighter he was far away, always at the same place, and an opponent who follows him with his eyes turns towards it. In these lessons that place is straight behind Shujinko. Deception's own lessons are as they were.
- **The last words.** The tenth lesson of each fighter says something after its fight is won, when the controllers are already off. They are on while such a window waits for a button (`WORDS` in `lessons_run`).
- **"..." in a command** is that game's own sign for a juggle: hit him again before he lands.
- **Shujinko turns into the fighter first**, as in Deception's lessons.
- **Choosing.** That game went from one lesson to the next on its map. Here the fighter shows a list of all ten, with the next one chosen, and then what the map said about it. After a lesson that was passed the list opens again.
- **Which move was made.** That game's scripts say it by numbers of its own. Ours go by the name of the script, which is the same in both. What a fighter does in code, like Jax's gun, says it there.
- **What is a combo.** In Deception a blow that he could have blocked starts a new count. In that game it counted until he stood again, and its lessons ask for such combos. So during a lesson that game's rule holds (`deadly_hit`, `reaction_xfer_him`). Other fights keep Deception's.
- **The walls hold.** Kenshi can throw somebody over himself, and at the wall that ended outside the room. `stay_inside` keeps both within it.
- **What the lessons found in the fighters**, and is now right in all fights: Johnny Cage's uppercut on away and the special button did nothing (`deadly_own_button`), and where a script holds the opponent in the middle of a combo it named the reaction by that game's number (`deadly_holds`), which here was another one.
- **Koins** come once at the end of a lesson, as in that game. Deception's own code would also pay after each round.
- **Pints of blood** count every wound, as in that game. Deception only counts a weapon stuck in somebody.
- **The story does not notice.** Lessons passed are kept in 42 places of the profile that the game leaves empty (`trained_characters` from 400 on), and Deception's counts and difficulty do not include them.
- **For tests:**
  - `MKD_LESSON=304` starts the fourth lesson of the teacher with number 3 as soon as Shujinko can walk. `MKD_LESSON_AT=3` puts him before that teacher.
  - `MKD_LESSON_QUESTS=1` counts the quests as done.
  - `MKD_LESSON_PLAY=1` plays the lessons by itself, one after the other. With `MKD_LESSON_ONCE=1` it ends once it is back in the realm after the first that it passes, with `MKD_LESSON_HANDS=1` it presses nothing after a lesson is passed, so that `--made-keys` or `--made-pad` has to, and `MKD_LESSON_TIME=10` gives it ten times as long.
  - `MKD_TRAINING=1` prints what is asked for and what was done, `MKD_LESSON_STATES=1` what the two are doing.
  - `MKD_TIGHT=30-50` says how many ticks it waits after a blow that sends the opponent up, `MKD_TIGHT=146-156,30-60` for the first and the second such wait. `MKD_QUICK=6` keeps the pauses inside a combo below 6 ticks, and `MKD_LESSON_MIDDLE=1` puts the two back into the middle of the room before each try.
  - It has passed all 210. The last six needed these waits: Kenshi's 4 (`45-70`, quick 14, middle), Cyrax's 5 (`0-60`), 8 (`0-70`) and 9 (`35-65`), Drahmin's 6 (`56-66`) and 7 (`146-156,30-60`), all with ten times as long.
- **Commanded special moves.** Some lessons have the opponent throw something over and over. That game presses the buttons for him, so nothing happens while he is busy. Here the move is started directly, and only once he is free and has finished the last one. Started anew all the time, it froze him, and whoever was thrown in Kenshi's seventh lesson rose into the air for good.
- **Two faults that these lessons brought to light**, in every fight with Deadly Alliance's fighters:
  - *The rest of a swing.* Some blows of Drahmin's Propeller Clock are looked for in two pieces of his animation, one after the other. Deception's function gave up on the second piece when the first had missed, so of three blows two hit. Now they come as on the PS2, tick for tick. No other move there is built like this.
  - *The fall after a third blow.* The victim of a row of three falls on his front, and that game's script lets him fall as high as it says itself. Deception's pulls him to the floor at once, so the last blow of Cyrax's long Sambo combo always went over him (`deadly_tumble`).

### Saving

Profiles and options are saved when the original saves them, with one change: after every arcade fight you win and every versus match, not every fifth. The original spared a slow memory card, and closing the window could have lost the last koins. It also saves when a koffin is opened, when you quit to the menu, after an ending, and when you confirm options or a controller layout.

- The game still thinks it writes to a memory card with room for eight profiles, as on the PS2. Behind it is one file of about 12 KB, `profiles.mkd`, in the folder the system gives programs for this: `~/Library/Application Support/Mortal Kombat Deception Definitive Edition` on a Mac, `%APPDATA%` on Windows. With either disc the file is the same.
- Each save writes a new file first and keeps the one before as `profiles.mkd.old`. A damaged file is put aside and the older one is used.
- An Apple TV gives apps no lasting files, so there the same data goes into the app's settings, which may hold 500 KB. Konquest's places in the file are mostly empty, but with eight profiles they would take all of that, so anything over 32 KB is compressed there.
- We skip the screen that lists what was found on the memory cards at the start, because there is only one place to look.

### Sharing saves

A build made with `MKD_ICLOUD=1` shares profiles between a Mac and an Apple TV. It is off unless you ask for it, and other builds stay as they were.

- **Where.** iCloud's key-value store: 1 MB for each app, kept by the system, there without a connection. Two apps share it if they have the same `MKD_APP_ID` and team. Apple documents it for App Store apps.
- **No device overwrites another's data.** That store keeps only the last thing written under a name, so each device writes under its own name and joins what it finds under the others' (`src/savesync.c`). Joining gives the same result in any order.
- **What is joined how.** Wins and koins are counted for each device separately and added up. Koffins and unlocked things are open if they are open on any device. Icon, buttons and other choices are taken from the latest change.
- **Konquest** is one story and cannot be added up. If one device had seen the other's story, the newer one stays. If both went on without knowing of each other, the later one stays and the other becomes a second profile, with everything that profile had then.
- **Koins spent twice.** If two devices without a connection spend the same koins, the balance stops at zero and there is no debt.
- **The first time** all devices' profiles are put together. Two with the same name are both kept, and one is shown with a number. With more than eight, the rest wait until a place is free. Each device keeps its file as it was before, as `profiles.mkd.alone`.
- **Deleting** a profile deletes it on the other devices too, unless one of them has played with it in the meantime. Only deleting in the game counts: a lost or damaged file brings the profiles back from the others.
- **When.** Other devices' changes come in at the start, in the main menu, and on the profile screens while nobody uses a profile. To the game it looks as if a memory card was put in again. Changes made here go out with every save.
- **Options** stay on each device, because a television and a computer need different ones.
- **Tested** between a Mac and an Apple TV through the real iCloud, in both directions and with koins won on both at once. `tools/savesync_test.c` plays random games on up to four made-up devices. `MKD_SYNC=folder` uses a folder in place of iCloud, together with `MKD_SAVES`. `MKD_ICLOUD_TEST=1` with `MKD_SAVES` uses the real iCloud under other names, apart from the player's profiles, and `MKD_ICLOUD_TEST=clear` removes those again.

### Videos

The logos, the opening, the trailer and the small moving pictures in the menus are the disc's own files, played by our own decoder (`src/movie_file.c`): MPEG-1 and MPEG-2 pictures with ADX sound at 48 or 32 kHz. Decoding a picture takes about a millisecond on a Mac, so nothing is converted during setup.

- From the PS2 disc we use the wide versions, whatever the window's shape. The GameCube disc has only 4:3 ones.
- The pictures follow the sound when the two come apart.
- **Motor Kombat's** video in the main menu, among the clouds as Deception's four are, is four scenes of the trailer in Armageddon's own Krypt (`V_MOTORK.SFD`): the start, two views of Johnny Cage's car, and a duel that ends in the lava. `film` in `tools/armageddon.py` cuts them out of the player's disc without converting anything (`data/movies/MOTOR.SFD`, 16 MB). The other four carry their soft edges in the lower half of the picture; for this one `clouds` in `src/movies.c` makes them. It has to know how long each scene is, so `scenes` there and `SCENES` in the tool go together. Without the file, on a disc that lacks the trailer or a game set up before, the sky stays empty at that line. QUIT GAME, also a line of ours, used to leave the last line's video running too.
- The GameCube's full-screen videos are MPEG-1 with finer base colours than that format allows. A note inside each file says so. Decoders that do not know it show coarse, glaring blocks.

## Onaga as a fighter

Onaga stands in the middle of the character select's bottom row (`src/onaga.c`, `src/bosses.c`). Everything that is seen and heard is from Deception's own disc. Armageddon, where he can be played, was only looked at: the layout of his buttons and the names of his moves follow it.

- **Rules for bosses** (`bosses.h`), for Moloch too: nobody finishes them, the game never picks them by itself, and they cannot be chosen in Chess Kombat, online or in fatality training. Online asks `flow_together`: the original's `online_game` is never set here.
- **Attacks.** On the disc he has eight single attacks, all strong, for the computer. In a player's hands he has thirteen attacks and combos and five special moves, from the same animations, in one style. The throw button is his flight with the slam, which has to be blocked low. The computer's Onaga is as he was.
- **Strength.** His blows take about three quarters of what the disc's take. What hits him takes what it takes from anybody else, single or in a combo (`boss_takes` and `boss_wears` in `src/bosses.c`). It used to be 1.67 times as much and up to 2.3 times in combos, by mistake: on top of the 1.45 we had chosen, the game gives everybody it counts as armed, bosses included, 1.15 times the damage, and the fading of a combo's later blows was missing for bosses. João found him too weak on the ladder. With moves of a fighter's own list pressed at random, he now wins 20 rounds and loses 13 against four opponents at the hardest; Goro 4 to 33 and Scorpion 1 to 33. If that is too strong, weaker blows (the table in `src/onaga.c`) are the way. `MKD_ONAGA_TAKES` tries another share.
- **As in the original** he is never knocked down, thrown or knocked into a death trap. Others break his combos as usual.
- **The throw** goes 12 m high with the other over his head, as on the disc. There he does it only in his own temple, which is 30 m high. Elsewhere he and the camera went through the roof. Now he rises that far wherever there is room, and under a lower roof only as far as it lets him, at least half a metre (`src/onaga.c`; `arena_ceiling` in `src/arena.c` looks for the roof when the throw begins). The camera then watches from the ground, and one above never rises through a roof. The damage is the same everywhere. The disc's cameras also took the floor to be at height 0, which it is not in Dark Prison, Hell's Foundry, Lost Warriors and the Netherbelly, so they looked from under the floor. All this goes for the computer's Onaga too. `MKD_CEILING=1` prints how high the roof is over every part of an arena.
- **His steps** are heavy and shake the camera a little also when a player moves him; the original had that in the computer's way of walking only (`onaga_walks`).
- **One style,** as Moloch has: see there, also for Falling Cliffs.
- **On the tower** he would meet himself at the top. Shujinko, who ends him in the story, stands there instead, in the same temple.
- **His finishing moves** are ours: the original has none for a boss (`src/onaga_fatal.h`). Only a player's Onaga has them; the computer's stays as it was. All his movements are his own from Deception's disc.
  - **Burned to the bones:** he roars, his breath from `dragon_king_fire_blast` burns the other until only the skeleton stands, and the stomp he has in fights brings it down. The burning is shared with Scorpion's second one (`src/mask_off.h`), whose times are now in `burn`. The skeleton is Deadly Alliance's; without that disc nothing is left but smoke.
  - **The temple's spears:** he flies up with the other as in his throw, the screen goes black, and the flight goes on in his temple, where he throws the other onto the spears around the arena. The temple comes from `dka.ssf` into the place of the arena they fought in (`arena_goes_there` in `src/arena.c`), only to be seen: its walls, traps and script stay out. Of the arena they leave, the walls no longer hold anybody, and its weather, embers and lightning are not seen until the next match. What its script sets for how it is drawn is repeated in `temple_loads`, and so is where the kamidogu go: they are read from the script's own table, or they would lie in the middle of the floor. The temple's own death trap leaves the victim standing with the hips at a spear's tip, so nothing is seen going through. João found that too weak, so here the spear, the same one, goes in at the back and comes out of the chest: the body is held on the line of its shaft every tick (`spit_poses`, at the breastbone, not at the upper joint of the back, which on the smaller fighters is as high as the throat), slides down it in three steps, grips it, and then hangs limp. The shaft turns red where the body was (`arena_stains`). As in the trap, blood, clothes and the victim's shadow have no floor there. Under a low roof it goes black sooner.
  - **Torn apart in the sky:** he flies up 9 metres, or as far as the roof lets him, turns the other on the back between his hands and pulls until there are two halves, holds them out and drops them. Then he lands between them. The flight is that of his throw; what the hands do, the two halves and how they fall are worked out in `rip_moves` for a victim of any size. In the Dark Prison and the Nether Belly he only gets off the ground, since nothing is drawn above their walls.
  - The game turns two fighters to each other all the time, and a clip that is over does not write its pose anew. Whoever poses a fighter by hand has to hold the heading and take off what was added last time (`rip_plain`), or he spins and folds up.
- **His ending** is on the disc without being used: a speech, and two pictures in the Krypt whose captions have its words. They are read from there when it plays. One sentence is only spoken and is written in `src/endings.c`.
- **The announcer** has no line with only his name. The select plays "Onaga wins" and fades it out after the name.

## Controls

Moves and their timing are the original's. A fatality has to be entered within 50 ticks, or 0.83 seconds. We tested all four fatalities with scripted button presses. Making the timing easier would be a change to the game, so it could only be an option.

### Controllers, keyboard and button pictures

- **Our own page.** The original's controller setup is replaced by `src/controls.c`. It is reached from the same place in the options, and from the pause menu's options, but not during an online match.
- **The game never learns of it.** `src/input.c` turns what is pressed into the buttons of the original controller. The game's own switch maps stay at their defaults, also those in a profile. So online play sends the same buttons as before, and two players can have different choices.
- **Menus ignore the choices.** They always use the usual buttons, so no choice can lock anybody out.
- **Character select goes back like every other screen.** On the PS2's disc, that one screen and its arena picker went back with L2, and triangle opened the handicap; Puzzle and Chess Kombat's select screens already used triangle. `usual_back` in `src/screens.cpp` swaps the two when the screen is read. The GameCube's disc needs no change. Online play got a new version number for it, because both computers must read the buttons alike.
- **Sticks and triggers** press at a set point and let go only clearly below it, so a thumb resting at the edge does not press twice, which would be a dash. The stick's point is the original's, 48 of 127. That makes all eight directions equally wide.
- **The input list in practice** is in the letters of the disc's own font. The PS2's font has the button letters in another order than the GameCube's, so `practice_font_offset_tbl` in `io.c` has one list for each.
- **A button that is already in use** trades places with the one it replaces, so every action always has a button.
- **Select in practice** starts the match again at once (`src/practice.c`); C does on the keyboard. The original did nothing with that button in a fight. As for a
  rematch, the whole state goes back (`src/snapshot.c`): places, health, weapons, blood, and the arena with everything broken and the level the
  fight was on. The state is remembered when the fighters can first move, and given up on the next screen. Only what changed is sent to the
  graphics chip again, and the music goes on. It takes 4 to 14 ms. The options stay as they were set, and so does time played. It does nothing in the pause menu, or
  if the player has given the button another meaning in fights. A phone's touch buttons do not have it.
- **Fatality Training** (KOMBAT, below Practice) is practice in which the opponent is dizzy from the start and stays so. A finishing move can be tried again and again without a fight first. `src/practice.c`:
  - The list below the life bar shows one move at a time: its buttons for the side the player stands on, and the distance, in gold once the fighters stand like that.
  - The throw button goes to the next move. For the hara-kiri it is the player's own fighter who has lost, so the state goes back to the start of the match and the other one becomes dizzy.
  - The inventory button lets the game do the move itself, after a step to the middle of the working distance. This starts the same function as the buttons do, so what is seen is the real move.
  - After a move, or a hit that ends the match, all goes back to the dizzy opponent by itself. Select does so at once. This is the same snapshot as above, with a second one for this moment (`SNAPSHOT_FINISH`).
  - The style button keeps its meaning: it turns to the fatality stance, in which the buttons do not strike.
  - Without blood there are no fatalities, so with Blood Level at None the menu says that blood is turned off.
  - Its mode number in the menu is 32 (30 is Motor Kombat). For tests, `--mode fatality` goes there through character select, and `--fatality` with `--fight` starts at once, but without the list's words, whose font comes with the menus.
- **Another window in front.** Controllers go on playing (SDL's `SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS`), so that a player can take notes beside the game. The keyboard and the mouse do not, also when the mouse passes over the game's window. Nothing pauses or goes silent. A window that is covered or minimized gets no pictures, and the game keeps its speed without them.
- **The controller's light** (DualSense and DualShock 4) goes with what is on the screen. `src/padlight.c` has the colours, and `input_lights` in `src/input.c` fades to them in a third of a second:
  - In a fight and in Motor Kombat it has the colour of the fighter its player has, and on character select that of the one pointed at. Two controllers show two fighters. The dark Raiden's is red, like his lightning.
  - In Konquest it has the realm's colour, the same as the waypoints' lights with less white in it, as pale colours just look white on a controller.
  - Everywhere else it has the green of the main menu's sky.
  - LIGHT on the controls page turns it off for that controller, and is only there if the controller has such a light. CONTROLLER LIGHT in the Konquest options turns the realms' colours off. The light then goes to the console's usual blue for player one and red for player two.
  - SDL sets the light through Apple's Game Controller framework on the iPhone and Apple TV, and otherwise talks to the controller itself. The game never reads it back, so online play is not affected.
  - For tests, `MKD_LIGHT=1` prints the colours a made-up PlayStation controller gets (`--made-pad`, `MKD_MADE_PADS=ps5`).
- **Haptics on a DualSense.** The original turns both motors on at full strength for a quarter, half or three quarters of a second, however hard the hit was, and only for the player who is hit or blocks. A DualSense can do better, so there each event has a pattern of its own: a short tap, and a body that dies away within the time the original rumbles. Every other controller rumbles as before.
  - `src/felt.c` sees what happens, `src/haptics.c` has the patterns in one table, and `input_felt` in `src/input.c` knows whose controller it is. The strongest thing of a tick is played, once.
  - How hard a hit was is told by the life it took: light below 6% of the bar, medium below 10%, heavy above, and always heavy if it is the last. Without that, as in practice, the strength of the game's own camera shake says it.
  - Being hit is stronger than hitting, a block is dull and short, blades are sharper, and falls, throws and finishing moves are deeper and longer. What a finishing move cuts off or bursts is felt by both players.
  - In Konquest a portal builds up while Shujinko fades and lets go on the other side, also with fast travel and the Chaosrealm's teleporters. What builds up needs a word from the game in every tick, so it stops by itself if the way is cut short. Punches given and taken are felt too. Fights that start there are ordinary fights. The original has no rumble in its open world, so other controllers have none there either.
  - HAPTICS on the controls page chooses between DUALSENSE and ORIGINAL for that controller, and is only there with a DualSense that can. VIBRATION turns off both. CONTROLLER HAPTICS in the Konquest options is only about the open world.
  - On the Apple TV, iPhone, iPad and Mac the patterns go to Apple's Core Haptics (`src/haptics_apple.m`), on a queue of its own, so that no picture waits. What comes more than a tenth of a second late is left out. After three failures in a row the ordinary rumble takes over. SDL does not say which of Apple's controllers one of its own is: with several, it is the one on which the same buttons are held.
  - On Windows a DualSense on a cable is also a sound card with four channels, and the last two move its actuators. The game plays the patterns there as sound. Through Bluetooth, or with two DualSense controllers, where nobody can tell the sound cards apart, the ordinary rumble follows the shape of the patterns.
  - Nothing of it reaches the game's state, and online a tick that is played again is not felt again.
  - For tests, `MKD_HAPTICS=1` prints what a made-up DualSense would play, `none` gives it the ordinary rumble, `shaped` the rumble that follows the patterns and, on Windows, `sound` plays them through the first sound card there is. `MKD_FELT=1` prints what the game reports. `MKD_HERO_DOES=850:h,1150:p` has Shujinko hit in tick 850 and go through a portal in tick 1150 (`t` teleports, `a` arrives).
  - Not yet felt in a hand: all of this was tested with made-up controllers only.
- **The choices belong to the device**, in `profiles.mkd.controls`, and are not shared through iCloud: another device has other controllers.
- **No device belongs to a player beforehand.** `places_step` in `src/input.c` gives the places, and `flow_owned` in `src/flow.c` says where there are any:
  - In the menus everything works and belongs to nobody. The device that chose a match for more than one is player one's; the next that presses Start is player two's, and in Motor Kombat three's and four's. What has not joined does nothing but that. The main menu clears it all.
  - Practice, Konquest, the Krypt and online have only one person at the device, so everything connected works there.
  - The mouse goes with the keyboard, and touch is a device of its own. The Apple TV's remote gives its place to the first gamepad that is used, except in Puzzle Kombat, which it can play.
  - A lost gamepad keeps its player's place. The match pauses, and a line says whose it was. The same gamepad takes the place again by itself, and Start on any free device takes it over.
  - Two players on one keyboard are not supported: they would be cramped, and many keyboards miss keys when several are held.
- **Buttons for each gamepad.** A gamepad that gives a serial number gets a set of its own once something is changed for it; 16 are kept, and then the one changed longest ago goes. All others share one set, because two of a kind cannot be told apart. Only a number made from the serial and the model is saved, and it stays on the device. The older file with a set for each player is taken over: player one's becomes the shared one.
- **Lists on the select screens** (`src/selectlist.c`) say what each player's buttons do at that moment, asked from the screen itself, with the pictures of what that player holds. On narrow screens they are a line at the bottom. By touch there are buttons to touch instead.
- **Waiting for a new button** ends after ten seconds, with CANCEL or with a click beside the window, so nobody is caught there without the right device. By touch the page has a BACK button at the top left.
- **The other side in practice.** YOU CONTROL in the pause menu's options gives the controller to the opponent, and the own fighter then stands still as the opponent did. The match keeps the choice when Select starts it again. It ends with the fight, and Fatality Training does not have it.
- **The keyboard starts with Mortal Kombat 9's PC keys**: W A S D, T, U, G and J to attack, Space, Left Shift and Left Ctrl. Its Tag key, Tab, picks up weapons. Pressing Shift five times makes Windows ask about Sticky Keys, so that question is off while the game has the keyboard, and put back afterwards. If the game is killed in between, the next start puts it back, from a note beside the saves.
- **Letters with accents.** On Windows, a Brazilian layout now and then names the keys A and C with an accent, for which there is no picture. Then the key's plain letter is shown.
- **Which pictures.** SDL tells PlayStation, Xbox and Nintendo controllers apart. Unknown ones get Xbox pictures. On Nintendo controllers the places of the buttons count in play, and in menus A chooses and B goes back, as Nintendo's own games do it.
- **The pictures are our own**, drawn by `src/buttons.c`, so they are the same with either disc. `src/sprites.c` puts them where the discs' pictures would be: in the menus by the picture's name, in texts by the letter of the font. The Krypt's and Konquest's pictures hold a word and a button together; there the word stays and only the button is replaced.

### Mouse and remote in the menus

The original has nothing like them. Both only press the buttons a controller has, so a controller and the keyboard work as before. Neither can be used to fight.

- **Pointing.** The menus do not know what is where on the screen. Each line only knows which line is above, below and beside it. So the port notes where each line is drawn, and follows those steps from the selected line to find every line that can be reached. The one under the mouse is then entered by its last step, which gives one sound and the menu's own animation, not one for every line on the way.
- **Clicking** is the main button, and only counts on the selected line. A click beside a list does nothing. The signs at the bottom, such as Done and Cancel, press their own button. On an option, the arrows turn it back or on, and a click between them turns it on; at the last value it goes back one, so On and Off take turns. A volume goes to where you click, and can be dragged.
- **The pointer** is Scorpion's spear. When the game starts, `src/cursor.c` draws it from the model on your own disc, sharp for ordinary and fine screens, and hands it to the system. The system then moves it, so it does not lag behind the hand, and it costs nothing while playing. It disappears when the mouse rests, and in fights. `MKD_CURSOR=name` with `--shot` saves its pictures. If the model cannot be read, the system's own pointer stays.
- **On the Apple TV, fights, Chess and Konquest need a gamepad**; the remote has too few buttons for them. Without one, the main menu stays and its PROFILE REQUIRED bar says GAMEPAD REQUIRED. The Krypt and Puzzle Kombat can be played with the remote alone. With a gamepad connected, the remote keeps working everywhere. One function, `native_menu_refuses`, decides this for everything that leaves the main menu for a mode.
- **Going back** is a different button on different screens, and on the two discs. A right click, or Back on the remote, looks up which one it is.
- **The Krypt.** The middle of the picture opens the stone ahead. The sides, the top and the bottom walk that way. When it asks whether to pay, only Yes and No can be clicked.
- **Chess Kombat.** The cursor jumps straight to the piece or square under the mouse, if the rules let it go there. While traps are set, a click sets one, and Finished has to be clicked as well.
- **The remote.** The choice follows the finger as in Apple's own menus: about five lines for a stroke across the whole surface, stopping at both ends of a list. Pressing a side of the ring is one step. After a click the finger is ignored for a moment, because pressing makes it slip. Sideways, a volume moves by a tenth.
- **The remote in Puzzle Kombat.** During a match, only presses on the ring move the pieces, because a finger resting on the surface moved them by accident. A click turns them, Back is the super move and Play/Pause pauses. Menus, the pause menu too, follow the finger as everywhere. In every mode, a press that opens or closes the pause menu does nothing else until it is let go. The first Siri Remote has no ring, so there the finger still steers.

## Languages

- The GameCube disc holds most of the game's text in Spanish, German, French and Italian as well: Konquest, the Krypt, biographies, endings, chess and the tutorials. `tools/words.py` reads them from the player's own disc during setup and writes `data/words.bin`. Nothing of it is in the repository. The PS2 disc has most of these texts too, but not the Krypt's, so the GameCube's are used with both.
- The menus are only in English on both discs, and our own settings were never on a disc. Those translations are ours, in `languages/`, one file per language. Where the original's text is long, the file names it by a number worked out from its wording, so that the text itself is not repeated there.
- A language is offered in Options, General only if it has a file in `languages/`. Changing it takes effect at once.
- Portuguese (Brazil) was never on a disc, so all of it is ours, the original's texts included: about 6,300. In `languages/portuguese.txt` those stand behind the number of their wording only. As in the English game, words with a hard C are written with a K where that reads well.
- Texts are looked up by their English wording at the moment they are drawn. The game itself goes on working with the English ones, so two players with different languages can play each other online.
- Names of fighters, realms, arenas, styles and moves stay as they are, as on the disc. Voices are only in English: no disc has others.
- Some of the original's fonts lack accented letters. Those are put together from the plain letter and the font's own punctuation (`src/words_game.c`).
- Biographies that are longer than the English ones get smaller letters, or they would run over the buttons and off the screen.
- Words on the touch buttons may need to be shorter there than in the menus. `TOUCH:WORD` in a language file is for the button alone, and a word that is still too wide gets smaller letters.
- Deadly Alliance's endings and lessons stay in English: its disc has no other language.
- Some words are pictures: the weekdays, messages and buttons of Konquest and the Krypt, a few in Chess Kombat, and LOADING. The French ones are the GameCube disc's own. For Portuguese, `tools/word_pictures.py` puts them together during setup from the letters in the disc's own Spanish, German, French and Italian pictures, and writes `data/word_pictures.bin`. The repository only says which letter comes from where. Words that the disc leaves in English in every language, such as FINAL MATCH, stay as they are.
- EXIT and PURCHASE in Deadly Alliance's Krypt are pictures too, and that disc has no other language. The same tool puts SAIR and COMPRAR, QUITTER and ACHETER together from that game's own letters. The question before one buys or leaves is made the same way, with the gold letters from the koffins. ARE YOU SURE in that box is left in English, because PURCHASE or EXIT always covers it.

## Playing online

The GameCube version never went online. Its code has a few traces of the PS2's online mode, but the parts that talk to the network are empty, and the PS2's server is long gone. So this is our own. The GameCube disc's main menu does have the line MK ONLINE, but hides it and closes the gap; we show it, so online play needs only that disc.

- **No server.** The two computers talk directly over UDP, and nobody else is involved. The host's invite holds up to three addresses to try (the home's address on the internet, a Tailscale address if there is one, and the one on the local network) and a key.
- **Only buttons travel.** Both computers run the whole game. In a fight, the game does not wait for the other player's buttons but goes on as if they still held the last ones (rollback). If that was wrong, it goes back up to 7 ticks and plays them again before the next picture. Each press takes effect 2 ticks later on both sides, which hides most corrections. In menus and on the chess board it waits instead.
- **The same fight on every computer.** The C library's sine, cosine and powers differ between systems by a hair, and so did combined multiply-and-add instructions. The game now uses its own (`src/maths.c`), and all 22 arenas give the same numbers on a Mac and on Windows (`tools/same.sh`). A decimal number too large for a whole one becomes the largest there is on ARM and on the consoles, and 0 on Intel and AMD. In the Nether Belly this made falling rocks disappear at once on Windows, so a match against a Mac could end there. `build.sh` now asks for the largest one everywhere (`-fno-strict-float-cast-overflow`). During a match the two games compare theirs every 8 ticks. If they ever differ, the match ends.
- **What a tick needs, the tick notes.** Snow and rain stay in a box round the camera. The console told each effect where the camera is while drawing it, and so did ours. A device that left out a picture got other snow, which took other random numbers, and on the Frozen Katakombs online fights ended because the two games no longer matched. Now the tick itself tells them (`pfx_sees_camera`). `tools/drawn.sh` plays a recorded match with every picture, with none, and going back all the time, on any stage. `tools/same.sh` starts right in the fight, where that snow is missing, and never found this.
- **A record when two games differ.** Each then writes `profiles.mkd.mismatch.txt` next to its saves (`src/diary.c`): what is needed to play the match again, and where everything was in the last 256 ticks. No names or addresses are in it. `MKD_REPLAY=file` plays it again, and with `MKD_TELL=1` it prints every tick.
- **Going back.** `src/rewind.c` notes which 4 KB pieces of the game's memory changed, by comparing all 50 MB with a copy. On a Mac that takes 5 ms, far more than the tick itself with a fifth of a millisecond. Noting each tick, and again each tick that was played again, cost up to 30 ms at once and made the game stutter. So it notes only before a guess, at most every eighth tick, and when it has to go back it plays a few known ticks more from there. Up to four processor cores share the comparing. Sounds that were already playing go on, and only pictures and models that changed are sent to the graphics chip again.
- **One picture for both.** In Chess and in Puzzle's fatalities the game's own code asks how wide the picture is, and waits until something has left it. So during a match both players get the same 16:9 picture, with bars if their window has another shape.
- **Only ticks move things.** Whatever changes the game has to happen in a tick, never while a picture is drawn, since pictures come at different times on every computer. The pieces of a broken arena used to break this rule (`arena_tick` in `src/arena.c`).
- **Clicks and taps.** In a menu, a click or a tap turns into the buttons that lead to what it is on, so the other computer sees nothing but buttons. On the chess board the number of the square travels in their place.
- **Finding a host over Tailscale.** The built-in Tailscale (`mkdnet`) knows which devices of the player's Tailscale network are on. While somebody hosts, it announces the match to them on port 26004, and whoever looks for a match asks them. The host has to speak first because an iPhone with Tailscale's own app cannot see who else is there. So one of the two needs the built-in one. Devices with Linux are left out, and at most 64 are told.
- **TRY WITHOUT ROUTER.** If the host's router does not open the port, both games can send to each other at the same moment, and each router takes the other's packets for answers. For this the host has to know the guest's address. So the invite asks for a reply: the guest's game makes a code of 16 letters with its address, and the host pastes it. No server of ours is involved. Both learn their own address from two public STUN servers; if these see different ports, the game says that it may not work. This is usual on mobile networks. A reply fits one invite only, and the guest still needs that invite's key.
- **Answering from the address that was asked.** A computer can be on a network twice, such as by cable and by Wi-Fi. The system would answer from either address, and the other computer's firewall drops an answer from one it did not ask. So the game answers from the address a packet was sent to (`src/udp.c`).
- **Finding a host on an iPhone.** Apple lets an iPhone app neither send to a whole network nor always hear what is sent that way. So the game also asks each neighbour by itself every 5 seconds, and whoever has answered twice a second.
- **Names.** The life bars show the two players' profile names instead of the fighters', and PLAYER 1 or PLAYER 2 for someone without a profile. The other player's name comes from their program, so only letters, digits, spaces, dots and hyphens get through, and no more than ten of them.
- **Pausing stops nobody.** In fights and in Puzzle, the pause menu opens only for the player who presses Start. The game goes on behind it, and their fighter stands there undefended, as in the PS2 version, whose code still has parts of this. Both computers run the menu, so rollback works as always, but only one shows it (`menu_apart` in `src/fight.c`). One of the two at a time can have it open. If the match ends meanwhile, the menu closes. Chess has no hurry, so there the menu still stops both. Player Select and Main Menu lead both players there.
- **Leaving takes two presses.** On the select screens, the button that goes back used to end the match for both players at once, so a stray tap was enough. The first press now asks, and a second one within three seconds leaves. The pause menu asked already.
- **Saying what happens.** A box beside the lines of MK ONLINE says that the invite was copied, how far the connecting is, and why it failed or why a match ended, with the name of whoever left (`src/notice.c`). It stays until something is chosen. Before, all this was in the small text below, where nobody saw it.
- **Both pick the stage.** After the fighters comes a page where both players mark a stage at the same time, for 20 seconds at most. When the time is up, what is marked counts, and Random is marked at first. One of the two picks is then drawn. After a match, both are back at the character select, and whoever lost picks the next stage alone. Leaving a match through the pause menu changes nothing about who picks. Only Deception's 22 arenas are there, since the other player may not have Deadly Alliance's. Both computers run the page (`src/stagepick.c`), and it takes the place of the arena window. Puzzle keeps that window.
- **A draw nobody can steer.** If one computer drew, a changed program could draw what it likes. So each first sends the fingerprint (BLAKE2b) of a secret number, and the number itself only once it has the other's fingerprint. The result comes from both numbers. A program that sends none, or another number than it announced, loses the draw.
- **Death traps.** They are on unless one of the two says no on the stage page. Each player's answer stays for the next match. Without blood there are none, as always.
- **Rounds without a hit.** The original gives up a match in which nobody was hit and shows its title. Online, chance gives that round to one of the two, as in the PS2 version's own online mode.
- **Whose rules.** The host's: rounds, time, damage, blood, Skip Loading and Dark Fatalities. Volume and picture options stay your own, and so does your button configuration. Every fighter, outfit and arena is open to both. Nothing is saved, and no profile is used.

### Motor Kombat for up to eight

*Armageddon* had races for eight online, and so do we. A race has its own way of going online (`src/motornet.c`), because the one for fights has each computer wait for the slowest of the others, and goes back over the whole game.

- **Only the race goes back.** It is a single block of 31 KB, and a step of it takes about 0.005 ms on a Mac. So every tick each computer takes the race from where everything is known and plays it on to now, guessing that the others hold what they held. That costs next to nothing, also with eight players and a slow line.
- **The host is the referee.** The others talk only to the host, who keeps one list of what each kart was driven with. That list is the race, so all come to the same result. The host never waits: a press that comes more than 18 ticks (0.3 seconds) late no longer counts. One player's bad line hurts only that player.
- **Your own kart answers at once.** The others' karts are a guess for the time of the way there and back. When a guess was wrong the kart slides to its right place. With 100 ms there and back that was 0.002 units off on average and 0.7 at most, where a kart is 2 long.
- **What was told stays true.** A lap, a death and the finish are shown only once they are certain. Other sounds are not repeated when the race goes back.
- **The same race on every computer.** How long a speed up lasts hangs on the camera that follows the kart, and online everybody has a different one. So there all players' karts count as followed by the camera of a whole screen (`together` in `src/motor.h`).
- **Coming and going.** Who joins during a race waits for the next one. The computer takes over the kart of whoever leaves or falls silent for 10 seconds. The pause menu does not stop the race. When the host leaves, the room closes for all.
- **Whose rules.** The host picks the track and starts the race, and can send somebody away. Computer drivers fill the places that are left. Koins that you take go to your profile once it is certain that you took them. They are saved when the race ends for you, also when the connection breaks. That happens between ticks, where no process runs, so the console's save with its message cannot do it (up to 1.0.2 the game crashed there), and `saves_between_ticks` in `src/saves.c` writes them without one.
- The host sends about 1.2 Mbit/s with seven others.
- Two computers with different tracks on their disks, or without *Armageddon*'s, are told so and do not race.

`tools/race.sh` has up to eight copies of the game race each other on one computer, also over a bad line.

### Built-in Tailscale

Many routers do not open a port, and some providers put many homes behind one address, where no setting helps. [Tailscale](https://tailscale.com) gets through both, and it is built in, so nobody has to install it.

- It is a program of its own next to the game, `mkdnet` (`tailnet/main.go`, in Go), made with Tailscale's own library. It adds no network to the computer. The other machines on the player's Tailscale network reach one UDP port of it, and what arrives there goes only to the game, still encrypted by the game as well.
- It runs only while the MK ONLINE page or a match is up, and ends with the game.
- Signing in happens in the player's browser, on Tailscale's page. The game never sees a password. The system may say that it opened the page although no browser appears, so choosing TAILSCALE SIGN IN again copies the address too. The address is never shown or logged, because players record their screens and send their logs. The computer's key for the network is kept in the `tailscale` folder next to the saves, and TAILSCALE SIGN OUT deletes it.
- If you also have the Tailscale app, the game uses the built-in one once you are signed in there.
- `tailnet/test.sh` and `tools/pair_tailnet.sh` test it on a made-up Tailscale network, without an account.
- The Apple TV does not let an app start another program, so it is not there yet.

### Game Center

A build made with `MKD_GAMECENTER=1` has a line GAME CENTER on the MK ONLINE page, for the Mac, iPhone, iPad and Apple TV. The player picks a friend in Apple's own list, the friend accepts a notification, and Apple connects the two. Without that switch the line is not there, and nothing of it is in the program.

- **Apple only carries the packets.** `src/center_apple.m` hands them over, and everything else is as on the local network: the same encryption, rollback and version check. The game opens no port for it. Only friends can be invited, and strangers are never matched.
- **An accepted invitation** takes the game to the MK ONLINE page from wherever it is, and Konquest is saved first. The two are connected only once the page is there.
- **The game signs in by itself** at the start only if Game Center has worked on this device before, so that an invitation can start the game.
- **It works only between builds that Apple takes for the same game.** That takes one app registered in App Store Connect, with Game Center ticked for each platform's version and Multiplayer Compatibility set between the platforms. So public builds leave it out, and whoever builds the game with it needs a registration of their own.
- For tests, `MKD_CENTER=host` and `MKD_CENTER=guest` make two copies on one computer meet as if Apple had connected them.
- Not tried yet with Apple's servers.

### Safety

The code is public, so attackers can read it too. What we did about it:

- Without the invite there is nothing to talk to: packets that were not made with its key are dropped without an answer. Only the local network, and the player's own Tailscale network, are told that someone hosts, with the profile's name. The key is new each time, and each match gets keys of its own, so recordings cannot be opened later. The cryptography is Monocypher's.
- Packets have a few fixed sizes and hold nothing but numbers, which are checked before use. No file, text or code is ever sent, except a short name of plain letters.
- `tools/attack/run.sh` throws broken, copied and made-up packets at this code with the compiler's memory checks on, and lets a cheating player with the right keys loose on it.
- In a race the others can send nothing but a stick, buttons, a driver and a name, and each of them is checked. `tools/attack/room.c` has made-up rooms of up to eight, with a guest or a host who sends whatever they like: nothing worse may happen than that they are thrown out, or that the race ends.
- In a race only the host learns the others' internet addresses.
- On Windows the program again starts at a different address each time, which makes such holes harder to use.
- The router's port is only open while someone hosts or plays, for an hour at a time.

None of this stops somebody from cheating with their own buttons, and the other player learns your internet address. There is no anti-cheat, on purpose: play with people you trust.

If the router does not open the port, or a reply code is wanted, the game asks a public STUN server (Google's, or Cloudflare's) for the home's internet address, so that the invite is right for players who open the port by hand. The built-in Tailscale talks to Tailscale's servers, but only after you chose to sign in, and its reports to them (telemetry logs) are off. Nothing else ever contacts a third party.

## What is missing

- **Windows:** `setup.py` and `build.sh` run on Windows and make the same game files as on a Mac. With Vulkan, about 1 in 40 test pictures was saved empty while six to eight games ran at once on a card with 4 GB, and a second try gave the right one. With fourteen at once, about a fifth of the Vulkan runs stopped inside NVIDIA's driver, and none of those with Direct3D 12. One game takes about 0.6 GB of the card's memory, and 138 runs one at a time had no fault, so we think the card was full. Vulkan may therefore cope worse than Direct3D 12 with a card that is nearly full.
- **Online:** played on one network, between computers and from an iPhone, and tested with a line made worse on purpose. Over the real internet, a Mac and an iPhone on mobile data have played over Tailscale, and the Mac's match appeared in the iPhone's list by itself. TRY WITHOUT ROUTER and opening the router's port were only tried on made-up routers. Not tried yet on an Apple TV. Both players need files from the same discs. Races online were driven by made-up players on Macs and Windows; no person has raced another yet.
- **Konquest:** compared with the PS2 version side by side in one or two spots of each realm, by day. Nights, the insides of houses and the rest of the realms were not.
- **iPad:** tested only in Apple's simulator. On the iPhone, frame rate, heat and HDR have not been measured.
- **Options:** screen brightness can be changed but does nothing.
- **Sky Temple:** the wet floor does not reflect the fighters or their weapons yet.
- **Compared with the PS2 version:** the PS2's 24 fighters in their first outfit, eight drawn weapons, all 22 arenas from the starting view, the falling cliff's timing, and sound. Music, the announcer and the effects we could find in both recordings are within half a decibel. Not compared yet: second outfits, and arenas from other angles.

## Working on it

- On an Apple TV, `xcrun devicectl device process launch --console` starts the app with the same options. Pictures from `--shot` go to the app's `tmp` folder. `--window-test` opens a real window there and says how many pictures came late.
- After changing a file in `game/`, run `tools/save_patches.sh` to write the change back to `patches/`. New files belong in `src/`.
- `./check.sh` builds and runs a version with memory checks.
- `--screen 5` starts a chess match for two players, `6` one against the computer, `7` the game's demonstration, and `8` lets the computer play itself to the end. `MKD_WIN=0` or `1` decides every fight for that side and ends the match after three turns. `MKD_TEAMS=` and ten fighter numbers with commas choose both teams, `MKD_PIECES=0` or `1` the small or the full models, and `MKD_NO_DEADLY=1` acts as if Deadly Alliance's disc were missing. `--screen 21` starts in Deadly Alliance's Krypt.
- `--every 100` with `--shot` saves a picture every 100 ticks, and `--draw-from` skips drawing before that tick.
- `tools/pair.sh` and `tools/pair_menu.sh` start two muted copies that play each other, with made-up delay and loss. `MKD_ROUTER=none` keeps a test away from the router, and `MKD_CLIPBOARD=file` from the clipboard. `tools/router.py` is a made-up router.
- Tests can run without a window or sound:

  ```sh
  SDL_AUDIODRIVER=dummy ./scorpion --arena data/beetlelair.ssf --fight SCORPION SUB-ZERO --run 600 --input "20:r,60:-,70:1" --shot picture.png
  ```

  `--input` presses buttons at given ticks: `u d l r`, `1 2 3 4`, `b` block, `s` style, `t` throw, `i` pick up, `-` nothing. `any7` presses random buttons that are the same every time. Without `--shot`, a window opens.
- `--screen N` starts at one of the game's screens: 0 its own beginning, 1 the main menu, 2 and 3 character select for one or two players, 4 the credits, 9 and 10 Puzzle Kombat's character select for one or two players, 11 the Krypt, 14 and 15 Test Your Might for one or two players, 16 and 17 Test Your Sight. For those four, `MKD_WHO=9,16` says which fighters, `MKD_MIGHT` or `MKD_SIGHT=0` to `7` which level, and `MKD_MIGHT_CAMERA` or `MKD_SIGHT_CAMERA=0` to `4` which flight. `MKD_SIGHT_PICK=10` lets player one choose right and player two wrong.
- `--mode chess` starts like that shortcut of the Apple TV; also `arcade`, `versus`, `konquest`, `puzzle`, `krypt` and `might`. `MKD_MODE_AT=600:krypt` chooses one in tick 600.
- `MKD_SIMULATOR=1 apple-tv/build.sh` puts the app on the running Apple TV simulator. The shortcuts show there, but the game cannot draw: SDL's GPU interface does not support that simulator.
- `--made-mouse 170:60:404:l,300:80:200` moves a made-up mouse: tick, place on the game's 640 by 480, and `l` click, `r` right click, `h` hold, `u` and `d` the wheel. `--made-remote 200:0:-50,240:0:80,250:0:0:c` moves a finger on a made-up Apple TV remote, in hundredths; `c` clicks, `b` is Back, `s` Play/Pause, and `u` `d` `l` `r` press the ring; `MKD_NO_RING=1` is a remote without one. The game has to draw during these tests, so use `--draw-from 1`. `MKD_POINTER=1` prints what can be pointed at. `MKD_GAMEPAD_AT=300` is a television where a gamepad is connected at tick 300.
- `--made-pad 200:3,205:_` plays a made-up controller through SDL, `--made-pad2` a second one and `--made-keys` the keyboard. The letters are those of `--input`, and `p` is Start. `MKD_MADE_PADS=ps5,xbox` says what they are (also `nintendo`). `MKD_SIGNS=keys` (or `playstation`, `xbox`, `nintendo`, `remote`, `touch`) only changes the pictures. `MKD_INPUT=1` prints who pressed what. `MKD_MADE_STICK=200:40:0,230:0:0` pushes the first one's left stick: tick, right and down in hundredths. `MKD_PAD_IDS=1,2` lets made-up controllers say which one they are.
- Tests save nothing. `MKD_SAVES=folder` lets them, in a folder of their own. `MKD_WAV=file.wav` keeps the sound a test would have made.
- `MKD_PROFILE=0` to `7` makes that saved profile player one's from the start. The main menu lets go of it again, as in the original.
- `MKD_WIN=0` or `1` lets that side win every round, which is the quick way up the tower, also Puzzle Kombat's. `MKD_PUZZLE=place,super` picks one of its six places (-1 for any) and gives the first player that super move.
- `MKD_BETWEEN=5` starts as if so many fights were over, and prints when a minigame comes between two fights and what koins there are.
- `MKD_LADDER=list,beaten` starts the arcade tower with that one of its 14 lists of opponents and so many of them already beaten. List -1 is a random tower, and `MKD_TOWER="fighter,outfit,arena ..."` puts those on it from the bottom up.
- `MKD_FINISH=who,kind` ends a test fight quickly with a finishing move: fighter 0 or 1, then 1 or 2 for a fatality and 3 for a hara-kiri. 4 is the third fatality of those who have one, and 5 the second of a fighter from Deadly Alliance. 11 to 15 do the same by pressing the buttons; give the winner to a person then, with `--input`, as a computer would press others.
- `MKD_CLOSE=1` keeps the loser of such a fight within reach, and `MKD_PICK=1` keeps the first fighter beside the arena's weapon until someone picks it up. With `--shot`, `MKD_SHOTS=60` saves a picture every 60 ticks from then on.
- `MKD_AT=x,z` keeps the second fighter at that place with the first beside them, until the arena takes over; `x,z,a,b` puts the first on the side a,b. After a space, a second place is for a lower level. `MKD_TRAP=n,obstacle` then sets off function n of the arena's script as if they had touched that obstacle. `MKD_AFTER=tick` leaves both alone until then. The piranhas of Yin Yang Island in the dark are `MKD_AT=-14,0`. The statue in Golden Desert is `MKD_AT="20.3,23 26,-4.5,0,1" MKD_TRAP=231,76`.
- `--texture-filter 0` or `1` starts without or with the filter, whatever the settings say. `MKD_TURN=60` switches it every 60 ticks.
- `--draw-from N` draws every tick from N on, as in play. Use it for anything that changes over time: a test that draws only its last picture missed a fog colour that was never sent to the shader.
- `MKD_SCRIPT=1`, `MKD_STATE=1`, `MKD_VERBOSE=1` and `MKD_SOUNDS=1` list script calls, arena parts, materials and sounds. The last one also names the sound files as they are read, and every sound that is asked for and not there.

## The builder

- The builder brings its own compiler (LLVM) and linker, so players install nothing. Apple's kit for programmers may not be passed on, so the files of ours that need it are compiled beforehand, on GitHub, and only the game itself is compiled on the player's computer, against a few small headers of our own (`builder/include`) and lists of names of the system's functions.
- It does not contain the decompiled game or anything from a disc. The player's computer fetches the decompiled source at the exact version we tested, and reads the discs.
- It downloads that source with `curl`, or by itself where there is none or it fails. Windows 10 and 11 have one, Wine and Proton do not, and there the builder stopped with "The discs could not be read". When setup stops, the window now says at which step and why. Under Wine its log opens in Notepad, as their Explorer cannot point at a file.
- It closes every disc before it deletes the image it unpacked, because Windows deletes no file that is open. If another program such as a virus scanner has the image open, it tries again for 20 seconds and then goes on; `tools/leftovers.py` deletes at the next build what stayed (over 4 GB for a PS2 disc). On Windows the Stop button ends what the build started too, which went on before.
- For Windows it brings all of llvm-mingw's compiler, because MinGW's headers and lists of Windows' functions may be passed on. Its own small programs and the window are made on a Mac too, so one machine at GitHub makes both builders. The finished folder shares its files with the builder's own copy when both are on the same drive, so the game takes its room only once.
- GitHub makes the builders only when somebody starts it by hand or pushes a tag (`try-1` for a test, `v1.0` for a release), never on every change.
- `builder/kit.py` puts these parts together, `builder/build.py` does the work at the player's, `builder/window.c` is the window and `builder/pack.py` makes the app. `builder/check.py` looks through the result for game files, signatures, certificates and paths of someone's home, and stops the build if it finds any.
- With the same discs the game it makes draws a scripted fight exactly like one made with `build.sh`.
- The iPhone and Apple TV apps it makes have no iCloud saves, and the Apple TV app has a plain icon, because only Xcode can make one from the disc's picture.
- **Android apps** are made on a Mac or a PC without Google's tools, which may not be passed on. What needs them is made beforehand: the app's settings and Java part, and our own files. The player's computer compiles the game, links it with LLVM's linker against empty libraries that only hold the names of Android's functions, and packs and signs the app (`tools/apk.py`, in plain Python). The key is made at the first build and kept in the builder's work folder, so a later build installs over the earlier one and keeps the profiles.
- **What was chosen the last time.** The window writes the folder, the kinds of app and the discs to `choices.txt` in the builder's work folder when a build starts, and shows them at its next start. That folder is the same for every version of the builder, so an update is opening the new one and pressing Build. Whoever comes from 1.0.3 or before finds the discs too, taken from `read.json`. A disc that is not there any more stays on its row in red, and Build waits: leaving it out without a word would make a poorer game. Files named on the command line take the place of all remembered ones.
- **Other files in the game's folder.** On Windows a build used to replace the whole folder, and a player's own script in it was gone. Now the builder replaces only what it puts there itself (`OURS` in `builder/build.py`) and moves everything else into the new folder. The `data` folder is all the game's and is still replaced as a whole.
- An app of the same name that the builder did not make is left alone: the new one is then called "MK Deception (built)".
