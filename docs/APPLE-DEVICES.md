# iPhone, iPad and Apple TV

You need a Mac with Xcode, an Apple developer account and the GameCube disc of *Deception*. The Apple TV has to be an Apple TV 4K.

The [builder](../README.md#setup) makes these apps without a signature, and you sign them yourself. The commands below build, sign and install them in one go. Do the setup in [Building from source](BUILDING.md) first, then install one more tool:

```sh
brew install xcodegen
```

In the commands, use your own team's ten letters and digits and your device's name. `MKD_REGISTER=1` lets Xcode register the app and your device with your developer account. Leave it out after the first time. With a paid account the app runs for a year. Then run the command again.

The apps contain files from your discs, so do not share them.

## Install on an iPhone or iPad

Connect the device to the Mac, unlock it and trust the Mac.

```sh
MKD_REGISTER=1 MKD_TEAM=ABCDE12345 ios/build.sh "Name of the iPhone"
```

The iPad version has only been tried in Apple's simulator.

## Install on an Apple TV

Pair the Apple TV in Xcode first (Window > Devices and Simulators).

```sh
MKD_REGISTER=1 MKD_TEAM=ABCDE12345 apple-tv/build.sh "Living Room"
```

## Touch controls

Without a controller, an iPhone or iPad shows buttons on the screen. They go away while a controller is connected.

- **Menus:** tap what you want. Swipe up or down to go through a list. To change the profile, tap it at the bottom of the main menu.
- **Select screen:** tap a portrait, change the outfit with OUTFIT if you like, and tap SELECT.
- **Konquest:** drag in the middle of the screen to look round. RUN starts and stops running. Tap the compass for the map and the calendar to meditate.
- **Motor Kombat:** the kart drives by itself, and you steer with the left thumb. Motor Kombat in Game Options has a GAS button instead, and steering by tilting the device.

[How the buttons work](DECISIONS.md#iphone-and-ipad).

## Apple TV remote

You need a game controller to fight. The remote works in the menus and in Puzzle Kombat.

- **Menus:** move a finger on it to go through the options, click to choose, and press Back to go back.
- **Puzzle Kombat:** the sides of the ring move and drop the pieces, a click turns them, Back uses the super move and Play/Pause pauses.

If the game is in the top row of the home screen, move up from its icon to open Arcade, Versus, Konquest, Chess, Puzzle Kombat or the Krypt. Konquest asks which profile to use if none is loaded. Top Shelf in Game Options, General turns these shortcuts off.

## Sharing saves through iCloud

With a paid Apple developer account, the Mac, Apple TV, iPhone and iPad can share player profiles, with their koins, unlocks and Konquest. All of them must use the same Apple account. Options stay separate on each device.

```sh
MKD_TEAM=ABCDE12345 mac-app/build.sh
MKD_ICLOUD=1 MKD_TEAM=ABCDE12345 apple-tv/build.sh "Living Room"
MKD_ICLOUD=1 MKD_TEAM=ABCDE12345 ios/build.sh "Name of the iPhone"
```

The first command puts a signed app into the Applications folder in your home. On the Mac, play with that app from then on.

[How profiles are joined](DECISIONS.md#sharing-saves).
