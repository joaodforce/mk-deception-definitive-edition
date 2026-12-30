# Android

You need a phone or tablet with a 64-bit ARM chip, Android 10 or later and Vulkan, about 4 GB of free space on it, and the GameCube disc of *Deception*. It has been tried on a Galaxy S10e only. Not tried yet: how the sound, steering by tilting in *Motor Kombat* and a real controller feel in the hand.

## Install

1. In the [builder](../README.md#setup), on a Mac or a PC, choose Android and press Build. It makes one file, `MK Deception for Android.apk`, of 1.4 GB with the GameCube disc alone and about 3 GB with all discs.
2. Copy the file to the phone, by cable for example, and open it there. Android asks whether the app you opened it with may install apps. Allow it.

The app contains files from your discs, so do not share it.

The builder signs the app with a key it makes on your computer, and the last page shows where that file is. Keep it. Android only takes an update signed with the same key, and removing the app removes your profiles.

## Controls

Without a controller, the screen shows the same buttons as on an iPhone. [How they work](APPLE-DEVICES.md#touch-controls). The system's back button or gesture pauses a fight and goes back in the menus. Controllers connect through Android's Bluetooth settings.

## If it is slow or stops

The game lowers the picture's size a step at a time where a device cannot keep up. If the game stops, the file `Android/data/local.mkdeception/files/log.txt` on the phone says why. You can [open an issue](https://github.com/joaodforce/mk-deception-definitive-edition/issues) with it.

## Building from source

This needs a Mac. Do the setup in [Building from source](BUILDING.md) first, then install Google's tools and Java. If you have Android Studio, you already have most of them.

```sh
brew install openjdk
brew install --cask android-commandlinetools
sdkmanager --sdk_root=$HOME/Library/Android/sdk "platform-tools" "build-tools;36.0.0" "platforms;android-36" "ndk;28.2.13676358"
```

Turn on USB debugging in the phone's developer options, connect the phone and allow the computer. Then:

```sh
android/build.sh install
```

This makes `android/out/MKDeception.apk` and copies it to the phone. It is signed with its own key, `android/own.keystore`, and is a separate app from the builder's, with its own profiles.
