# HHPort RNGD · Command & Conquer: Renegade for Android

[Česky](README.cs.md) · [Installation](#installation) · [Releases](https://github.com/BootHollyUp/HHPort-RNGD/releases) · [Report a bug](https://github.com/BootHollyUp/HHPort-RNGD/issues/new/choose)

### Public Beta — Help us improve HHPort RNGD

Thank you for trying HHPort RNGD! This is an early public beta. You may encounter crashes, graphical glitches or issues with the controls.

We’d be grateful if you’d help us test the port on your Android device. If something goes wrong, please open a GitHub issue and tell us what happened, what you expected and how we can reproduce it. Please include your device model, Android version and HHPort RNGD version. Even a short report helps.

Please don’t upload game files or personal information. Thank you for helping us make HHPort RNGD better for everyone!

— The HollyHopCore team

HHPort RNGD is an unofficial native Android port of the **Command & Conquer: Renegade** engine. You need your own legally acquired PC game. No game files are included.

**The game ran on a Samsung Galaxy S26 (Android 17). We recommend a gamepad. Our team successfully tested a GXTrust controller. Other models may behave differently.**

## Installation

1. Use a 64-bit ARM Android device with Android 8 or later and OpenGL ES 3.0. These are minimum build requirements. Leave at least 1 GB free for the import in addition to the files you copy.
2. Get the signed APK and SHA-256 file from [Releases](https://github.com/BootHollyUp/HHPort-RNGD/releases). Compare its hash with the published value. Open the APK, allow installation from that source if prompted, install and revoke that permission afterwards.
3. On your PC open the game’s local files in Steam. Copy a folder containing **54251___.TTF**, **ARI_____.TTF** and the **Data** subfolder to a new folder on your phone, for example Download/RNGD. Keep the filenames and directory structure. Movies are optional. The importer checks 23 files against Steam 1.037. Other editions and modified files may fail verification.
4. Open **HHPort RNGD**. Tap **English** if the launcher is in Czech. Tap **Choose game folder**, select the folder directly above Data and allow access. If a file fails, verify the Steam installation and copy it again.
5. Wait for **Ready to play**, then select **Play → Single Player → Campaign** and a difficulty. For practice choose **Tutorial**. The language switch changes the launcher and help. In-game content comes from your PC files.

## Controls and saves

Use the left stick to move and the right side to look. Tap the crosshair to fire, USE to interact and ESC to pause. Tap menu items directly.

### Gamepad controls

| Control | In-game action |
| --- | --- |
| Left stick | Move |
| Right stick | Look around. Tilt farther to turn faster. |
| RT | Fire |
| LT | Alternate fire |
| A | Jump |
| B | Crouch |
| X | Reload |
| Y | Use or interact |
| LB | Previous weapon |
| RB | Next weapon |
| D-pad ↑ / ↓ (hold) | Zoom in / out while using the sniper scope |
| D-pad ← | Open the map |
| D-pad → or Select | Open EVA mission objectives |
| Start | Open the pause menu (Esc) |
| Hold the left stick button (L3) | Walk |
| Press the right stick (R3) | Switch between first-person and third-person view |

### Saving and loading

Use ESC → Save Game and give the slot a name. Load it through Load Game. Keep multiple slots. For updates install the newer signed beta over the old one. Import again preserves saves. Saves are private to the app and there is no supported backup export yet. **Clearing storage or uninstalling via Android Settings → Apps deletes saves and imported data.** Keep your PC originals.

## Testing and limitations

The project owner confirmed playability and the controller test. Device checks on the S26 included folder import, menus and the opening of M01. Touch movement, aiming, shooting and saving/loading were also checked during development. On the S26, a development build passed three consecutive mission transitions using a test command to trigger mission success. The full campaign remains unverified. Please report missing textures, especially near water in M03, mission transitions, crashes and controller issues. Bink video playback is unavailable. Multiplayer is unsupported. No network permission or automatic log upload.

## Credits & Acknowledgements

Thank you to netanelgilad and the Open Commando contributors for bringing the engine to the browser and making it easier to adapt to other platforms.
https://github.com/netanelgilad/open-commando

Thank you to winterheart and the Rebel contributors for modernizing the original code and build system that Open Commando builds on.
https://github.com/winterheart/CnC_Rebel

Thank you to Westwood Studios for creating the game, to Electronic Arts for releasing the source code, and to everyone testing HHPort RNGD and reporting bugs.

The Android controller layout follows Q3E by glKarin and contributors. See [component credits](licenses/CREDITS.txt).

## AI-Assisted Development

The project owner directed development and tested gameplay. Claude Code and Codex assisted with Android integration, debugging, testing and documentation.

## Licenses

[GPLv3 and EA additional terms](LICENSE.md) · [Notices](NOTICE.md) · [Third-party licenses](licenses) · [Changes](CHANGES.md). Distributed without warranty.

## How to Build

Use the [source at the release tag](https://github.com/BootHollyUp/HHPort-RNGD/tree/v0.1.0-beta.2) and the [build and relinking guide](BUILD.md).

### Legal Disclaimer

HHPort RNGD is an independent, unofficial, community-developed Android engine port compatible with Command & Conquer: Renegade.

This project is not affiliated with, endorsed by, sponsored by, or associated with Electronic Arts Inc. or its affiliates.

All trademarks and copyrights belong to their respective owners.

No original game assets are included or distributed. Users must provide their own legally acquired copy of the original game.

This project is based on modified open-source engine code released under the GNU GPL v3, including the applicable additional terms provided by Electronic Arts.
