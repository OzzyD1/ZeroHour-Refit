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
- [ ] Finds EA app and Steam installs without registry entries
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
