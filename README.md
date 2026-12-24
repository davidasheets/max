# M.A.X. Port

This is davidasheets' version of [M.A.X. Port](https://github.com/klei1984/max) by klei1984, with more options, more
automation and stronger computer players. klei1984's updates are merged in regularly.

![max](https://user-images.githubusercontent.com/53688147/218547807-5738f04f-e64f-4d59-9790-b3e248faed9b.jpg)

M.A.X. Port is an [SDL library](https://wiki.libsdl.org/) based runtime executable for the 1996 DOS game M.A.X.: Mechanized Assault & Exploration developed and published by Interplay Productions. Portions of this software are copyright © 2023 The FreeType Project (www.freetype.org). All rights reserved.

Official home page: [https://klei1984.github.io/max/](https://klei1984.github.io/max/)

The goal of the project is to fix the game breaking [defects](https://klei1984.github.io/max/defects/) present in the original game executable and to create a runtime that natively runs on modern operating systems.

M.A.X. Port requires the original game data. The port only provides a modernized executable.

M.A.X. COPYRIGHT (C) 1996 INTERPLAY PRODUCTIONS.  ALL RIGHTS RESERVED.
INTERPLAY PRODUCTIONS IS THE EXCLUSIVE LICENSEE AND DISTRIBUTOR.

[![Discord](https://img.shields.io/discord/1085572457466974248?label=discord&logo=discord&logoColor=ffffff)](https://discord.gg/TCn8DpeBaY)
Questions and ideas about this version are welcome on the M.A.X. Port Discord.

### What this version adds

- **Bigger games:** up to 8 teams, custom and random maps, and a map editor.
- **Units that work by themselves:** surveyors, bulldozers, repair units, supply trucks and scouts can run on Auto, stay in
  an area you draw and keep out of enemy fire.
- **Faster building:** lines and blocks of buildings, building sets, build hotkeys and rally points for factories.
- **Better overview:** map markers, range circles, control groups, a task list before the end of the turn, and reports
  with charts.
- **Stronger computer players:** they plan their economy better, choose a strategy that fits the map, and have adjustable
  economy, research and difficulty. They do not cheat.
- **Safer games:** backups of autosaves, repair of damaged saves, bug reports with one key, and many fixed crashes.

The Original game check box in More Preferences turns all the new rules off at once.

| Read more | |
|---|---|
| [What's new](docs/WHATS-NEW.md) | a short tour for players, screen by screen |
| [Manual](docs/MANUAL.md) | every feature and its settings |
| [Changes](changes.md) | the full list of changes and bug fixes against klei1984's version 0.7.2 |
| [Computer player presets](docs/ai-presets.md) | how the Vanguard, Apex, Sovereign and Builder strategies differ |
| [Test games](tools/aitest/README.md) | the tools that play computer players against each other |

### How to play M.A.X. Port

The [Installation Guideline](https://klei1984.github.io/max/install/) on klei1984's home page explains how to set up the
game with the original game data. Its downloads are his version. The ones of this version are on its
[releases page](https://github.com/davidasheets/max/releases); while there are none, build it from source.

### How to build this version

You need Git, CMake, Ninja, FontForge, gettext and a C++ compiler; CMake downloads the libraries. On Windows use the UCRT64 shell of
[MSYS2](https://www.msys2.org/):

```sh
git clone https://github.com/davidasheets/max.git
cd max
git checkout max-updates
cmake --preset msys2-ucrt64-release
cmake --build --preset msys2-ucrt64-release
```

On Linux use the preset `linux-x64-release`. The other presets (macOS, Windows XP, SteamOS, debug builds) are in
`CMakePresets.json`, and [build.yml](.github/workflows/build.yml) shows the packages each system needs.

When `cmake --install` finds a settings.json in the game folder, it keeps the values there and only adds the new
settings. Set the `MAX_INSTALL_SETTINGS` cache variable or environment variable to `OVERWRITE` to replace the file
instead. An unreadable settings.json is replaced and kept as settings.json.bak.

### Branches

| Branch | Content |
|---|---|
| `max-updates` | this version |
| `master` | a copy of klei1984's version, without changes |

### License

The source code is under the [MIT license](LICENSE), like klei1984's.
