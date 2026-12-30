# Saves and settings

Your profiles, koins, unlocks, Konquest and Game Options are all in one file, `profiles.mkd`. There is no separate file for the settings.

## Where they are

| System | Folder |
|---|---|
| Windows | `%APPDATA%\Mortal Kombat Deception Definitive Edition` |
| Mac | `~/Library/Application Support/Mortal Kombat Deception Definitive Edition` |
| Steam Deck, through Proton | `~/.local/share/Steam/steamapps/compatdata/NUMBER/pfx/drive_c/users/steamuser/AppData/Roaming/Mortal Kombat Deception Definitive Edition` |
| iPhone, iPad, Apple TV and Android | Inside the app, where you cannot open them |

- **Windows:** paste the folder into the address bar of File Explorer.
- **Mac:** in Finder, choose Go > Go to Folder and paste it there.
- **Steam Deck:** Steam gives each program you add a number and a folder of its own. If you add the game again, it starts without your profiles until you copy them over. This folder has not been checked on a real Steam Deck.
- **iPhone, iPad, Apple TV and Android:** removing the app removes your profiles.

## Backup

Close the game and copy the whole folder. To go back to it, close the game and put the files back.

Building the game again or moving it does not touch this folder, so your profiles stay.

If there is a file called `tailscale` in the folder, do not give it to anyone. It belongs to your sign-in for [playing online](ONLINE.md).

## What the files are

| File | What is in it |
|---|---|
| `profiles.mkd` | Profiles and Game Options |
| `profiles.mkd.old` | The save before it. The game takes it by itself if the first one is damaged |
| `profiles.mkd.controls` | The choices on the controls page |
| `profiles.mkd.outfits` | The outfits you last chose |
| `profiles.mkd.window` | Whether the game fills the screen |
| `profiles.mkd.graphics` | Direct3D 12 or Vulkan, only on Windows |
| `profiles.mkd.netherrealm-saved` and others with a realm's name | Copies from Konquest, one for each realm. To go back to one, put it in the place of `profiles.mkd`. This takes everything back, not only Konquest |

## iCloud

Apps from the builder do not use iCloud. If you [build the game yourself with shared saves](APPLE-DEVICES.md#sharing-saves-through-icloud), each device still keeps its own files in the same place, and iCloud passes the profiles on. They do not show in iCloud Drive.

## The log

If the game crashes on Windows, `log.txt` is in the game's own folder, next to the program. `log-before.txt` is from the start before that. On Android it is [in another place](ANDROID.md#if-it-is-slow-or-stops).
