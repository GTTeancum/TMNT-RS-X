# TMNT-RS-X

A work-in-progress port of **Teenage Mutant Ninja Turtles: Shredder’s Revenge** to the original Xbox.

TMNT-RS-X builds on [LiamTrader43’s TMN3DS reimplementation](https://github.com/LiamTrader43/TMN3DS). It keeps the upstream gameplay, menus, and stage logic and adapts rendering, audio, input, and storage for Xbox. This repository is for the Xbox port; Nintendo 3DS support lives upstream.

![Original Xbox box art: full back, spine, and front sleeve](docs/screenshots/xbox-full-sleeve.jpg)

## Current status

- Tested in xemu with 64 MiB of guest RAM: the original title menu, tutorial, character selection, Story intro, and several authored encounters in Episode 1, with game audio.
- Episode 2 gameplay, the full campaign, and performance on a physical Xbox are not yet verified.
- There is no playable Xbox release or installation package yet.

## Build and data preparation

See the [Xbox build and data instructions](xbox/README.md) for the source build, host checks, and Xbox data packer.

## Game data

No commercial game assets are included. You need your own Windows copy of Shredder’s Revenge (Steam or Epic Games Store). The upstream [TMN3DS Data Builder](https://github.com/LiamTrader43/TMN3DS) is part of the development pipeline; its 3DS output and installation instructions are not an Xbox release. Do not commit or redistribute extracted game data, Xbox firmware, or game disc images.

## Credits and license

- LiamTrader43 and the TMN3DS contributors, for the engine and data tools.
- Tribute Games and Dotemu, for the original game.
- [nxdk](https://github.com/XboxDev/nxdk) and [xemu](https://github.com/xemu-project/xemu), for Xbox development and testing.

The source is licensed under [GPLv3](LICENSE). This is an unofficial fan project and is not endorsed by the game’s publishers or rights holders.
