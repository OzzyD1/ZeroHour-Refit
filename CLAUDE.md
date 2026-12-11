# ZeroHour-Refit: notes for Claude

Fork of TheSuperHackers/GeneralsGameCode. Owner: Ozzy (GitHub OzzyD1). Goal: Zero Hour runs out of the box on modern Windows, especially laptops with hybrid graphics (iGPU plus dGPU), renders in native DX9 and looks right at 2560x1600. Full plan: `docs/PLAN.md`. Read it before starting a phase.

## Scope

- Zero Hour only (`GeneralsMD/`, shared `Core/`). Don't touch `Generals/` unless a shared change requires it.
- Out of scope: multiplayer compatibility with retail or upstream builds, multithreading, gameplay or balance changes, bundling any EA asset.
- 32-bit stays until the DX9 port is done.

## Vision

See "Vision" in `docs/PLAN.md`. A new modern platform: retail compatibility is given up and future multiplayer is fork-to-fork (copies of our own exe). Data formats (INI, W3D, BIG, maps, scripts) stay compatible so existing mods keep working. Thin layer on upstream for now. Multiplayer and new modding features wait until the foundation listed there is done. Gameplay or balance changes only with Ozzy's approval of each one.

## Rules

- Never break game logic. Engine and client changes only. Our own baseline replays, recorded with our `win32` build, must still play back identically (local replay check, see Testing in `docs/PLAN.md`; the CI replay check can't run on the fork). This is also what keeps future multiplayer in sync.
- Keep changes small and isolated, ideally behind a config flag or `#define`, so weekly upstream merges stay clean.
- Never remove upstream or EA copyright or GPL headers.
- Don't edit the root `README.md` (upstream's). The fork's README is `.github/README.md`.
- **Upstream AI policy (`AI_POLICY.md`):** autonomous AI agents may not open PRs, issues or comments on TheSuperHackers repos. Never do that. Upstream contributions are written, understood and submitted by Ozzy himself, with AI use disclosed.
- Explain non-trivial changes in plain terms in the commit message; Ozzy is learning C++ and must understand what ships.

## Branches

- `main`: mirror of upstream, no own commits.
- `modern`: integration branch for this fork.
- `feat/<name>`: one per piece of work, merged into `modern`.

## Building

- Quick compile check on Linux: `cmake --preset mingw-w64-i686` with Zero Hour only, target `z_generals`. The MinGW exe imports `d3dx8d.dll`, so it's not for playtesting until D3DX is removed.
- Playtest builds: the `GeneralsMD-win32+t+e` artifact from the GenCI workflow (modern MSVC). Decision 11 Dec 2026: the fork uses a modern compiler; matching VC6 / retail maths is not a goal, determinism between copies of our own exe is. VC6 builds may keep running in CI but are not required to pass for our own code.

## Key locations

- GPU exports: `GeneralsMD/Code/Main/WinMain.cpp`
- Registry access: `GeneralsMD/Code/GameEngine/Source/Common/System/registry.cpp`; install path lookup in `Core/GameEngine/Source/Common/System/BIGFileSystem.cpp`
- Renderer: `Core/Libraries/Source/WWVegas/WW3D2/dx8wrapper.cpp`, plus device users in `Core/GameEngineDevice/Source/W3DDevice/GameClient/`
- UI scaling: `Core/GameEngine/Source/GameClient/GUI/GameWindowManagerScript.cpp` (CREATIONRESOLUTION), `ControlBar/ControlBarResizer.cpp`
- Hotkeys: `Core/GameEngine/Source/GameClient/MessageStream/MetaEvent.cpp`, `GeneralsMD/.../Menus/KeyboardOptionsMenu.cpp`
