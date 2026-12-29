# Treasure Planet PS2 Recompiled

A native PC version of Disney's Treasure Planet for the PlayStation 2 (USA, SCUS-97146), made with
[ps2-native-recomp](https://github.com/exoteric33/ps2-native-recomp). The game's code is translated to C++ from your
own disc on your own PC. Nothing of the game is in this repository or in the download: you need your own copy.

This is not the PlayStation 1 game. For that one there is
[Treasure Planet Recompiled](https://github.com/kingTaven/TreasurePlanetRecomp).

## How to play

1. You need a disc image of the American PlayStation 2 disc, as `.iso` or `.chd`, made from your own disc, and a PC with
   Windows 10 or 11 (64-bit) and a graphics card with Direct3D 12 or Vulkan.
2. Download the zip from the [newest release](https://github.com/kingTaven/TreasurePlanetPS2Recomp/releases/latest),
   unpack it into a folder of its own and start `TreasurePlanetPS2.exe`. Windows may stop the first start
   ("Windows protected your PC"): More info, then Run anyway.
3. Choose your disc image. The first time, the build tools and three libraries are downloaded from their makers'
   pages (about 360 MB) and the game is built from your disc. That takes a few minutes, once. You need about 2 GB of free room
   (5 GB with a `.chd`, which has to be unpacked).
4. Play.

The game reads your disc image while you play, so leave the file where it is.

## What's added

- **A sharper picture**: the 3D is drawn at two times the console's size, and up to eight times if you like.
- **Widescreen (16:9)** that shows more of the world left and right. The PS2 game has this mode too, but it stretches
  the health display, the menus and the texts. Here they keep their shape and sit at the edges of the picture.
- **Skip the logos**: straight to the title screen.
- **Level Select**: the developers' own menu with every level, boss and test place.
- **Every level open** on the map.
- **Texture packs** made for PCSX2: put the pack's files into `data/textures`. F1 switches them on and off.
- **Quick saves**: F5 saves, F8 goes back to it. The game's own saves work too.
- **Keyboard, mouse or a controller**, and every key can be changed.
- **F1** opens a menu in the game for the picture, the sound and the keys. F11 is the whole screen.

All of it is off or as on the console until you change it, except for the sharper picture. How the options work is in
[docs/OPTIONS.md](docs/OPTIONS.md).

## Good to know

- It's early. All 20 levels start and run, but nobody has played it through from start to end yet.
- **Saving**: the first time, the game asks if it should make a save, and then if it should format the memory card. Both
  times "No" is picked, as on the console. Choose "Yes" twice, or nothing is saved.
- The timing is not exactly the console's.
- Your saves are in `data/saves`, the quick saves in `data/states`, the options in `data/options.ini` and
  `data/keys.ini`, the logs in `data/logs`. A memory card from PCSX2 works: put it there as `data/saves/memory-card.ps2`.
- **Something looks wrong?** Press F9 in the game. That puts a report into `data/reports`. Please send its `info.txt`,
  `log.txt` and `picture.png` to the [issues page](https://github.com/kingTaven/TreasurePlanetPS2Recomp/issues), but not
  the big `.state` files: they hold the game's memory, so they aren't ours to pass on.

## Building it yourself

Players don't need this, the download has everything. On Windows, with Git and Python, in Git Bash:

```sh
bash tools/get_sources.sh                   # the engine and the start window's library, each at its commit in framework.txt, with our patches
bash build.sh                               # build/TreasurePlanetPS2.exe; the first time it fetches the build tools (300 MB)
python tools/make_package.py engine dist    # the download, in dist
```

## Thanks

- exoteric33 and everyone behind [ps2-native-recomp](https://github.com/exoteric33/ps2-native-recomp), which does the
  hard part, and Samir Nuri for [ps2-web-recomp](https://github.com/snuri00/ps2-web-recomp), where it began.
- The [PCSX2](https://github.com/PCSX2/pcsx2) team, whose graphics code draws the picture.
- Matthew Stanley for [recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui), the start window.

This project is made with the help of AI (Claude).

## License

GPL-3.0-or-later, see [LICENSE](LICENSE) and [NOTICE.txt](NOTICE.txt). The source is in the download too: the engine in
`engine`, everything else in `source`.
Treasure Planet belongs to Disney and the PlayStation 2 to Sony. Neither has anything to do with this project.
