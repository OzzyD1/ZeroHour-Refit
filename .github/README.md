# ZeroHour-Refit

Zero Hour, refitted for modern PCs. Download, extract, play: no GenPatcher, no GenTool, no wrapper DLLs.

Built especially for modern laptops with hybrid graphics (an integrated GPU plus a dedicated NVIDIA or AMD GPU) and high-resolution 16:10 screens, where the original game often won't start, runs on the wrong GPU or looks stretched.

> **Based on [TheSuperHackers/GeneralsGameCode](https://github.com/TheSuperHackers/GeneralsGameCode).** All engine modernisation, bug fixing and the build system come from their work. This fork adds a narrow layer on top, focused on running out of the box on a modern Windows PC. Their original README is kept at [`/README.md`](../README.md).

## Status

**Planning and early development. No release yet.** Until there is one, use [TheSuperHackers' releases](https://github.com/TheSuperHackers/GeneralsGameCode/releases).

## How this differs from upstream

| | TheSuperHackers | ZeroHour-Refit |
| --- | --- | --- |
| Goal | Modernise and fix the engine for everyone | Make Zero Hour run out of the box on modern PCs |
| Multiplayer | Kept compatible with retail 1.04 | Not a goal (single player and skirmish) |
| Install setup | Wiki steps, GenPatcher commonly used | No patching: finds your game files itself |
| Renderer | DirectX 8 | Native DirectX 9 (planned) |
| Laptops | Default GPU | Dedicated GPU selected automatically |
| Widescreen UI | Stretched from 800x600 | Uniform scaling with edge anchoring (planned) |

## Planned features

- [ ] Dedicated GPU on hybrid laptops (NVIDIA Optimus, AMD switchable graphics)
- [x] Finds EA app and Steam installs without registry entries (tested on the EA app)
- [ ] Borderless fullscreen by default, working alt-tab, cursor locked for edge scrolling
- [ ] No DirectX 8.1 warning, Large Address Aware, native resolution by default
- [ ] Native DirectX 9 renderer with no D3DX dependency
- [ ] UI scaling option, no stretching at 16:10 and 16:9
- [ ] In-game key rebinding
- [ ] Smooth unit movement above 30 FPS (render interpolation, game logic unchanged)

Full technical plan: [`docs/PLAN.md`](../docs/PLAN.md)

## Requirements

- Windows 10 or 11
- Your own copy of *Command & Conquer Generals* and *Zero Hour*, from *The Ultimate Collection* on the EA app or [Steam](https://store.steampowered.com/bundle/39394)

This project contains no game assets. Nothing from EA's game files is included or redistributed.

## Finding your game files

Put the exe in your Zero Hour folder. Zero Hour also needs the base *Generals* data, and the game finds it without registry entries. It looks in this order and uses the first folder that contains `INI.big`:

1. `-generalsPath "<folder>"` on the command line
2. `GeneralsPath` in `zh.ini`
3. Folders next to or around the Zero Hour folder (EA app, Steam and Origin layouts)
4. Your Steam libraries
5. `EA Games` and `Origin Games` under Program Files
6. The original registry key, if it exists (read only)
7. A folder picker; your choice is saved to `zh.ini`

`zh.ini` is read from next to the exe first, then from `%LOCALAPPDATA%\ZeroHour-Refit\zh.ini`. Any value set there replaces the registry value of the same name:

```ini
[ZeroHour]
GeneralsPath = D:\Games\Command and Conquer Generals
Language = english
UserDataLeafName = Command and Conquer Generals Zero Hour Data
```

Without a `Language` entry or registry value, the language is taken from the `<Language>ZH.big` file in the game folder. None of this writes to the registry.

## Display and frame rate

These go in `Options.ini` in your Zero Hour user data folder (`Documents\Command and Conquer Generals Zero Hour Data`). They aren't in the in-game Options menu yet.

```ini
DisplayMode = Borderless     ; Borderless (default), Fullscreen or Windowed
MaxRenderFPS = auto          ; auto (default, your monitor's refresh rate), a number, or uncapped
```

- With no `Resolution` saved yet, the game starts at your desktop resolution.
- `-borderless`, `-fullscreen` and `-win` on the command line override `DisplayMode`.
- `MaxRenderFPS` only changes how many pictures are drawn, never the game speed: that stays at 30 logic steps per second by default, or whatever the skirmish speed slider is set to. The camera, cursor, menus and effects get smoother; units still move in 30 steps per second until smooth movement (render interpolation) is added. `MaxRenderFPS = 30` gives the original behaviour.
- Exclusive fullscreen runs at your monitor's refresh rate instead of the driver default.

## Building

Builds use upstream's CMake presets and GitHub Actions workflows; see [Building the Game Yourself](../README.md#building-the-game-yourself) in the upstream README.

## AI disclosure

This fork is developed primarily with AI assistance (Anthropic's Claude): most code, documentation and commit messages are AI-generated, then reviewed, built and playtested by the maintainer. Commits made with Claude carry a `Co-Authored-By: Claude` line.

It's a personal project, built to make Zero Hour play the way I want on modern hardware. Use it at your own risk.

## Relationship to upstream

This fork tracks upstream and pulls in their updates regularly. Because of the AI use above, changes here are not submitted to TheSuperHackers by default; see their [AI policy](../AI_POLICY.md). If they ever want a change from this fork, it's GPL and theirs to take.

## Licence

GPL v3, same as upstream. See [`LICENSE.md`](../LICENSE.md). Original copyright notices are kept in every file.

*Command & Conquer, Generals and Zero Hour are trademarks of Electronic Arts. This is an unofficial fan project, not affiliated with or endorsed by Electronic Arts or TheSuperHackers.*
