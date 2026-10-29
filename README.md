# M.A.X. Port

![Build Workflow](https://github.com/klei1984/max/workflows/Build%20Workflow/badge.svg)
[![Discord](https://img.shields.io/discord/1085572457466974248?label=discord&logo=discord&logoColor=ffffff)](https://discord.gg/TCn8DpeBaY)
[![YouTube Channel Views](https://img.shields.io/youtube/channel/views/UCDnKVYEpcgZZz8okGIC4vkA)](https://www.youtube.com/channel/UCDnKVYEpcgZZz8okGIC4vkA)
![Downloads](https://img.shields.io/github/downloads/klei1984/max/total)

![max](https://user-images.githubusercontent.com/53688147/218547807-5738f04f-e64f-4d59-9790-b3e248faed9b.jpg)

M.A.X. Port is an [SDL library](https://wiki.libsdl.org/) based runtime executable for the 1996 DOS game M.A.X.: Mechanized Assault & Exploration developed and published by Interplay Productions. Portions of this software are copyright © 2023 The FreeType Project (www.freetype.org). All rights reserved.

Official home page: [https://klei1984.github.io/max/](https://klei1984.github.io/max/)

The goal of the project is to fix the game breaking [defects](https://klei1984.github.io/max/defects/) present in the original game executable and to create a runtime that natively runs on modern operating systems.

M.A.X. Port requires the original game data. The port only provides a modernized executable.

M.A.X. COPYRIGHT (C) 1996 INTERPLAY PRODUCTIONS.  ALL RIGHTS RESERVED.
INTERPLAY PRODUCTIONS IS THE EXCLUSIVE LICENSEE AND DISTRIBUTOR.

### How to play M.A.X. Port

Visit the [Installation Guideline](https://klei1984.github.io/max/install/) article found on the home page.

### Custom maps

Extra maps can be played without replacing the original planets. Copy the map files (`*.WRL`) into a folder named
`maps` next to `settings.json`, next to the game executable or inside the original game data folder. The game creates
the first of these folders on start-up, and the Custom Maps screen shows its location when it finds no maps.

A JSON file with the same name as the map (`MYMAP.WRL` and `MYMAP.json`) can describe it:

```json
{
	"title": "My Map",
	"description": "Two continents separated by a narrow sea.",
	"world_type": "green"
}
```

`world_type` is `snow`, `crater`, `green` or `desert` and selects the music, the message box colors and the planet
picture. Without it the game picks the world type whose palette matches the map best. `title` and `description` may
also be objects with one text per language, e.g. `{"en-US": "Dune Sea", "de-DE": "Dünenmeer"}`.

Choose a custom map with the Custom button on the Planet Select Menu. Saved games remember the map by its file name
and a hash of its contents, so they load as long as the map is installed. Custom maps are not available in network
games yet.

### Loadouts

In custom and hot seat games the Purchase Menu has Save and Load buttons for loadouts. Save keeps the units bought,
their cargo, the extra cargo of the free units and the upgrades bought as a JSON file in a `loadouts` folder next to
`settings.json`. Load replaces the current purchase with a saved loadout. It is rejected when it costs more than the
credits of the game, or when it contains units or upgrades the game does not offer.
