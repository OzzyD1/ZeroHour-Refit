# Zero Hour modernisation: technical plan

Dec 10, 2026 · @Ozzy Domarkas

## Scope

Goal: a Zero Hour exe that runs out of the box on a modern Windows laptop with hybrid graphics (integrated GPU plus dedicated GPU), on the dedicated GPU, rendering natively in DX9 and looking right at 2560x1600 (16:10), with no GenPatcher, GenTool or wrapper DLLs.

| Item | Decision |
| --- | --- |
| Base code | Fork of [TheSuperHackers/GeneralsGameCode](https://github.com/TheSuperHackers/GeneralsGameCode), checked at commit `da86afa` (9 Dec 2026) |
| Game data | Player's own EA app or Steam install, read in place, never redistributed |
| Target | Zero Hour only (`GeneralsMD/`); Generals (`Generals/`) not in scope |
| Architecture | 32-bit (x86); 64-bit deferred until after DX9 |
| Compiler | Modern MSVC (`win32` preset). Not VC6: matching retail maths is not a goal, but the simulation must stay deterministic so our own replays, and multiplayer between copies of our exe if ever wanted, keep working |
| Out of scope | Multiplayer compatibility with retail or upstream builds, multithreading, gameplay or balance changes. Multiplayer between copies of our own exe stays possible later because the simulation stays deterministic |
| Licence | GPL v3: fork stays public, every release ships with source |

Dropping multiplayer frees us from matching the retail exe's behaviour. Replay determinism still matters as a free regression test (see Testing).

## Vision

ZeroHour-Refit is a new, modern platform for Zero Hour. First a solid foundation, then multiplayer and modding built on top of it.

**Decisions (11 Dec 2026):**

1. **Retail compatibility is given up for good.** Multiplayer, when it comes, is fork-to-fork: every player runs a ZeroHour-Refit build. LAN first; online needs a server service, decided later.
2. **Data formats stay compatible.** INI, W3D, BIG, maps and scripts keep loading as they do today, so existing mods keep working. New features may add data, never change what existing data means.
3. **Thin layer on upstream by default.** Changes stay small and separate from TheSuperHackers' code, so weekly merges keep bringing in their fixes. Deeper divergence is accepted only where a phase needs it (the renderer in Phase 3). Re-evaluated after Phase 3, once the real merge cost is known.

**The foundation is done when all of these ship:**

- [ ] Runs out of the box on a hybrid laptop (Phase 2)
- [ ] DX9 without D3DX, which also puts the game on the dedicated GPU with the existing exports (Phase 3, completes Phase 1)
- [ ] UI scaling, key rebinding, smooth movement (Phases 5, 4, 6)
- [ ] 64-bit, with replays proving the logic is unchanged
- [ ] GameSpy removed

Anything not on this list waits until the foundation is done.

**Why game logic stays untouched:** multiplayer is lockstep. Every PC simulates the same game from the same orders, and players stay in sync only if every build calculates exactly the same result. Replays are the same mechanism, so a passing replay check on our own baseline replays proves a change (DX9, 64-bit, a compiler update) left the logic alone and copies of our exe can still play together.

## Build and branch workflow

All builds run in the cloud: GitHub Actions on the fork, plus Claude's Linux workspace for quick compile checks. Nothing gets installed on the laptop.

1. Fork `TheSuperHackers/GeneralsGameCode`, enable Actions on the fork.
2. Branches: `main` mirrors upstream untouched; `modern` holds our work; one feature branch per phase (`feat/gpu-select`, `feat/no-registry`, `feat/dx9`, ...), merged into `modern`.
3. Two builds per push:
   - MinGW i686 cross-compile (`cmake --preset mingw-w64-i686`, target `z_generals`). Already proven in Claude's workspace: Zero Hour compiled cleanly with the GPU patch.
   - The MSVC builds on GitHub's Windows runners. Playtest the `GeneralsMD-win32+t+e` GenCI artifact (modern MSVC). Upstream's weekly releases use VC6 for retail compatibility, which this fork doesn't need.
4. Each successful `modern` build uploads a zip artifact: `generalszh.exe` plus any DLLs it needs, which the player extracts next to the game.
5. Weekly: merge upstream `main` into `modern`. Keep every change small, isolated and behind a `#define` or config flag where practical, so merges stay clean.
6. Changes upstream would accept (crash fixes, display fixes) are offered back as PRs, so we stop maintaining them.

Known blocker: the MinGW build imports `d3dx8d.dll` (debug D3DX8, not on stock Windows). Use MSVC builds for playtesting until Phase 3 removes D3DX entirely.

## Phase 1: dedicated GPU selection

Export two symbols from the exe so the NVIDIA Optimus and AMD switchable-graphics drivers launch the game on the dGPU. Built and kept, but on the reference laptop it only takes effect once the game renders through D3D9 (see the probe result below), so this phase is completed by Phase 3.

Upstream status: issue #880 ("Game selects the default GPU") is open; PR #2923 added this export and was closed unmerged. Read the maintainers' reasoning before re-proposing.

**Change** (`GeneralsMD/Code/Main/WinMain.cpp`, file scope):

```cpp
extern "C"
{
	__declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
	__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
```

**How it is meant to work:** on hybrid laptops D3D only sees one adapter (the iGPU, which drives the panel). The Optimus driver reads the export table at process start and routes rendering through the dGPU. NVIDIA control panel profiles often fail to catch `generalszh.exe` / `game.dat`, which is why manual overrides didn't stick. In practice the driver ignores the exports for a D3D8 process on the reference laptop; see the probe result.

**Verify:**

- [x] `objdump -p generalszh.exe` lists both exports (confirmed on MinGW build)
- [x] VC6 GenCI build (`GeneralsMD-vc6+t+e`) also lists both exports
- [ ] In game, the NVIDIA GPU activity tray icon lists `generalszh.exe` (RTX 5070). Blocked until Phase 3: fails under D3D8.
- [ ] Works in Legion Toolkit Hybrid mode without changing to dGPU-only

**Playtest 1 (11 Dec 2026): failed.** The exports are present, but the game still ran on the iGPU (AMD Radeon 610M, Legion Hybrid mode). Setting `generalszh.exe` to "High performance" in Windows Graphics settings did not move it either. The game itself ran well, alt-tabbed and reached the menu, unlike retail `game.dat`. Next: find out why the driver ignores the exports (iGPU model, driver version, whether the Windows per-app GPU preference works). A fallback that needs no registry: in Phase 3, create the D3D9 device through D3D9On12 on a D3D12 device made on the high-performance adapter (`IDXGIFactory6::EnumAdapterByGpuPreference`).

**GPU probe result (11 Dec 2026).** `scripts/gpu-probe/` builds three small stand-alone test programs (32-bit, MinGW). Checked with the NVIDIA GPU activity tray icon on the reference laptop (Legion, RTX 5070 plus AMD Radeon 610M, Hybrid mode):

| Probe | Setup | Ran on |
| --- | --- | --- |
| `gpu_probe_d3d8.exe` | D3D8, with the exports (the game today) | AMD iGPU |
| `gpu_probe_d3d9.exe` | D3D9, with the exports | NVIDIA dGPU |
| `gpu_probe_d3d9on12.exe` | D3D9On12 on a D3D12 device made on the high-performance adapter | NVIDIA dGPU |

Conclusion: the GPU problem is D3D8 itself; nothing in code moves a D3D8 game to the dGPU on this laptop. Plain D3D9 with the existing exports is enough, so Phase 3 needs no D3D9On12 layer (which would add a translation layer, overhead and its own rendering bugs). D3D9On12 stays documented as a fallback if a later laptop or driver ignores the exports under D3D9 too. Not tested: a D3D9 probe *without* the exports, so it is unknown whether the exports or the driver's default handling of D3D9 made the difference; the exports stay either way.

**Follow-up (optional):** an `Options.ini` key `PreferredGPU = auto | high | low` that sets these from config instead of hard-coding. That needs a tiny launcher stub, since exports are read before `main`. Low priority.

## Phase 2: GenPatcher and GenTool fixes inside the exe

GenPatcher fixes the install from outside (registry, loose files, DX8 check) and GenTool injects a fake `d3d8.dll` for widescreen and stability. With source access, each fix moves into the engine at its root cause.

### 2a. Find the game data without the registry

**Status (11 Dec 2026): done** on `feat/no-registry`. Playtested on the EA app install with the `win32+t+e` build: launches and plays with all EA registry keys removed (`scripts/registry-test/`), and EA's `game.dat` still works after restoring them. Not tested: Steam install, the folder picker.

The main registry dependency: `BIGFileSystem.cpp:94` calls `GetStringFromGeneralsRegistry("", "InstallPath", ...)` to locate the **base Generals** `.big` archives that Zero Hour loads alongside its own. Missing or wrong keys after an EA app or Steam install are the classic "won't launch" bug.

All registry reads go through 5 functions in `GeneralsMD/Code/GameEngine/Source/Common/System/registry.cpp` (`GetStringFromGeneralsRegistry`, `GetStringFromRegistry`, `GetUnsignedIntFromRegistry`, `GetRegistryLanguage`, `GetRegistryGameName`). Replace their bodies with a resolver, so no call sites change:

1. Command line: `-generalsPath "<dir>"`
2. `zh.ini` next to the exe (written on first successful launch)
3. Exe-relative probe: `..\Command and Conquer Generals\` (EA app layout), `..\..\` (the nested EA folder) and Steam's sibling layout
4. Steam: parse `libraryfolders.vdf`, check each library's `steamapps\common\...`
5. Original registry keys (`SOFTWARE\Electronic Arts\EA Games\Generals` and `...\Command and Conquer Generals Zero Hour`), read only
6. Nothing found: Windows folder picker, result saved to `zh.ini`

Also served from `zh.ini` with sane defaults: `Language` (default English), `UserDataLeafName` (read in `GlobalData.cpp:1383`), version and map-pack values. The exe never **writes** the registry.

## Phase 2.5: out of the box

Branch `feat/out-of-box`. Everything else a fresh EA app or Steam install needs to start and look right, without GenPatcher or GenTool. Audited against the code and the PCGamingWiki Generals / Zero Hour pages on 11 Dec 2026.

### Already fixed upstream (nothing to do)

| Problem | Upstream fix |
| --- | --- |
| Only 4:3 resolutions listed in Options | Filter removed (`W3DDisplay.cpp`); any mode at least 800 wide with 24-bit colour is listed. Check once that 2560x1600 shows up |
| Alt-tab crash at non-standard resolutions | Device reset moved to `WM_ACTIVATEAPP` (`WinMain.cpp`) |
| Old EA `dbghelp.dll` in the game folder crashes D3D init ("DirectX 8.1" error) | `DbgHelpGuard` loads the system copy before D3D starts (`dx8wrapper.cpp`, June 2025) |
| A saved resolution the display can't do fails device creation | Falls back to a supported mode (`W3DDisplay.cpp`, June 2025) |
| Frame limiter accuracy | High-resolution timer and `timeBeginPeriod(1)` (`FramePacer`, `FrameRateLimit`) |
| Frame rate tied to game speed | Logic time scale in `FramePacer` (Aug 2025), but **off by default**: see step 6 |
| MSAA, anisotropic filtering | In the options |

### Steps, in order

1. **Large Address Aware.** Link flag for MSVC (`/LARGEADDRESSAWARE`) and MinGW (`-Wl,--large-address-aware`): the 32-bit exe may use 4 GB instead of 2 GB. Replaces the "4GB patch". Check: `objdump -p` shows the flag.
2. **Native resolution on first launch.** With no `Resolution` in `Options.ini`, use the desktop resolution instead of 800x600 (fallback in `OptionPreferences::getResolution`). `DEFAULT_DISPLAY_WIDTH` stays 800 because UI scaling uses it as the base. Done in `GlobalData::parseGameDataDefinition`, behind `RTS_NATIVE_RESOLUTION_DEFAULT`; `-xres`/`-yres` still win.
3. **Missing or broken `Options.ini`.** The wiki reports "Technical Difficulties"; the code appears to fall back to defaults already. Playtest by renaming `Options.ini`; change code only if it fails.
4. **Exclusive fullscreen refresh rate.** Today it asks for `D3DPRESENT_RATE_DEFAULT` (`dx8wrapper.cpp`), often 60 Hz. Use the desktop rate when the resolution matches, otherwise the highest rate the mode supports.
5. **Display modes.** `Options.ini` key `DisplayMode = Borderless | Fullscreen | Windowed`, default **Borderless** at desktop resolution: no mode switch, so no device reset, no alt-tab crash, no black screen. `-win`, `-fullscreen` and the new `-borderless` override it.
   - How: Borderless is a windowed D3D device (`m_windowed`) plus `m_borderless`. The app window is created before `Options.ini` is read, so `W3DDisplay::init` restyles it (no frame, not topmost) before the device sizes it; `DX8Wrapper::Resize_And_Position_Window` then places a monitor-sized window at the monitor's corner. A smaller resolution gives a smaller frameless window, centred.
   - Exclusive fullscreen stays an option; upstream issue #3049 (broken for about 45 s after startup) is fixed here or picked up from upstream.
   - Edge scrolling: upstream's cursor capture (`Mouse::CursorCaptureMode`) treats Borderless as windowed, so by default the cursor is held in the window during a match and free in menus. Playtest; no code added.
   - DPI: `app.manifest` declares PerMonitorV2. Confirm the window is a true 2560x1600 at 150% Windows scaling.
6. **Render rate separate from game speed, by default.** See below.

Idea for after the foundation (not decided): a key to skip in-mission cinematics by running the logic flat out without drawing until the cinematic ends, the same mechanism as the time multiplier, so the result stays identical.

Parked: stray loose files in the game folder (the wiki names no specific files; not guessing). Out of scope (decided 11 Dec 2026): skipping the intro movies by default.

**Later: in-game menu entries** for `DisplayMode` and `MaxRenderFPS`. This needs a changed Options window layout, shipped as our own override file (see the data-file rule), so it waits until there is a second reason to touch the menu, such as Phase 4 or 5.

### Step 6 in detail: render rate and game speed

**The problem.** The main loop does one logic step (1/30 s of game time: movement, weapons, AI) and draws one picture, then repeats. By default it does exactly one logic step per picture, so the 30 FPS render cap (`FramesPerSecondLimit = 30` in EA's `GameData.ini`) is the only thing that keeps the game at normal speed. Raise the cap to 60 and the whole game runs twice as fast. In skirmish, the "game speed" slider is really that render cap. Upstream added a mode where logic follows the real clock (an accumulator in `GameEngine::canUpdateRegularGameLogic`) while pictures are drawn faster, but it is off unless the player presses the logic time scale hotkey (`FramePacer.cpp`, `m_enableLogicTimeScale = FALSE`). In network games the network sets the logic rate, so that path is already separate.

**The change.**

- New `Options.ini` key `MaxRenderFPS = auto | <number> | uncapped`, default `auto` = refresh rate of the monitor the game is on (`EnumDisplaySettings`), falling back to 60 if Windows can't report it. `30` gives today's behaviour.
- "Game speed" is set in four places, all of which used the render cap: engine start (`GameEngine.cpp`, the 30 from `GameData.ini`), a new game or replay (`MSG_NEW_GAME`, `GameLogicDispatch.cpp`, carrying the skirmish slider value), `ScriptEngine::reset` and the map script action `SET_FPS_LIMIT`. They now call `FramePacer::setGameSpeedFps`, which sets the logic time scale and turns it on. The render cap is set once at engine start from `MaxRenderFPS`, and the Ctrl +/- hotkeys still change it.
- Two things speed time up by lifting the fps limit so logic runs flat out: the map script action `SET_VISUAL_SPEED_MULTIPLIER` (view time multiplier, used in scripted scenes) and fast mode in EA's developer script debugger (`DebugWindow.dll`, `-scriptDebug`). With the logic time scale on, `FramePacer::getActualLogicTimeScaleFps` returns uncapped in those cases, so they keep working. Neither is cutscene skipping.
- The headless replay check is unaffected: `ReplaySimulation` calls the logic update directly.
- Untouched: `GlobalData::m_framesPerSecondLimit` and `GameData.ini`. That value also limits logic speed in network games (`ConnectionManager.cpp`), and `GameData.ini` is in the INI CRC.
- Behind `RTS_RENDER_RATE_DECOUPLED` (`FramePacer.h`, on for Zero Hour only, so the Generals build keeps today's behaviour).

**Why it is safe for determinism.** The simulation counts logic steps, not seconds. This changes when a step runs, never what it calculates. Replays record the same game-speed value, and the headless replay check runs at full speed anyway.

**What the player sees.** Camera, cursor, UI and particles run at the render rate (up to 240 on the reference laptop). Units still move in 30 steps per second, which can look like judder against a smooth camera until Phase 6 adds interpolation. Why not uncapped by default: frames above the refresh rate are never shown in Borderless, and on a laptop they only cost heat, fan noise, battery and possibly coil whine. A PC that can't reach the cap simply runs slower pictures at normal game speed. Below 30 FPS the game slows down as retail always did, since the engine does at most one logic step per picture; unchanged here.

**Checks.** Client code that still advances per picture instead of per unit of time runs too fast at high FPS; upstream converted many places (particles, sway, window animations, camera), grep and playtest for the rest. Frame limiter accuracy at 240 Hz (about 4 ms per frame).

**Why it matters for later.** Phase 6 draws units between their last two logic states using `alpha` = time since the last logic step / step length. That only has an effect when there are several pictures per logic step, which this step provides, so Phase 6 then adds only the blending.

### Data files: what we may ship

1. **EA's files, or edited copies, in our zip: never.** The GPL covers EA's source code, not the game data.
2. **Editing the player's installed files in place: no.** Legal (GenPatcher does it), but "verify files" in Steam or the EA app undoes it, and it can't be cleanly uninstalled.
3. **Our own small override files, loaded on top of EA's: allowed.** Our own text, only the values we change, deleting them restores retail. The engine already loads `Data\INI\Default\X` then `Data\INI\X`, and extra `CommandMap` folders (`GameEngine.cpp`).

The real limit is the INI CRC: `GameEngine.cpp` feeds every logic INI (objects, weapons, AI, `GameData`) into `xferCRC`, so changing those can change game logic. Client-only data has no CRC: key bindings (`CommandMap`), window layouts, fonts. Override files go there; anything in a CRC'd INI is done in client code instead.

### GenTool features worth absorbing

Extended camera zoom-out (single player), widescreen-correct camera (Phase 5), crash dumps (`MiniDumper` already in the tree). Online, anti-cheat and observer features are out of scope.

## Phase 3: native DX9 renderer

Port the WW3D2 renderer from Direct3D 8 to Direct3D 9 in place, and remove D3DX at the same time. This also completes Phase 1: the GPU probe showed the game only moves to the dedicated GPU once it renders through D3D9. The game then depends only on `d3d9.dll`, which ships with every Windows install, so there are no wrapper or extra DLLs. That also removes the MinGW `d3dx8d.dll` blocker.

### Footprint (measured at `da86afa`)

| Area | Size |
| --- | --- |
| Files including `d3d8.h` / `d3dx8` | 29 |
| Direct references to `IDirect3DDevice8` / `Texture8` / `Surface8` | 145 |
| Core wrapper `WW3D2/dx8wrapper.cpp` | 4,397 lines |
| Files calling the D3D device directly outside WW3D2 (game client) | 14: HeightMap, BaseHeightMap, W3DWater, W3DShroud, W3DScene, W3DSmudge, W3DSnow, W3DTreeBuffer, W3DMouse, W3DDisplay, W3DShaderManager, W3DVolumetricShadow, W3DProjectedShadow, W3DProfilerFrameCapture |
| Files with hand-written vertex/pixel shaders | 3: W3DShaderManager, W3DWater, W3DProfilerFrameCapture |
| Most-used D3DX calls | `D3DXVECTOR4` (41), `D3DXMatrixInverse` (19), `D3DXMatrixScaling` (12), `D3DXMatrixTranslation` (10), `D3DXFilterTexture` (6), `D3DXCreateTexture` (4), `D3DXLoadSurfaceFromSurface` (3) |

### Step 1: type layer

Add `d3dtypes_compat.h` with engine-owned aliases (for example `RTS_D3DDevice` for the device interface, `RTS_D3DTexture` for textures), switched from D3D8 to D3D9 types in one place. Replace direct `IDirect3D*8` names with these. Keep the `DX8Wrapper` class name to minimise churn and upstream merge conflicts.

### Step 2: API differences to fix

| D3D8 | D3D9 |
| --- | --- |
| `Direct3DCreate8`, `CreateDevice` | `Direct3DCreate9(D3D_SDK_VERSION)`; `D3DPRESENT_PARAMETERS.FullScreen_PresentationInterval` becomes `PresentationInterval` |
| `SetTextureStageState(ADDRESSU/V, MIN/MAG/MIPFILTER, MAXANISOTROPY)` | Moved to `SetSamplerState` |
| `SetVertexShader(FVF)` | `SetFVF`; programmable shaders use `IDirect3DVertexDeclaration9` + `SetVertexShader` |
| DX8 vertex shader declaration token arrays | `D3DVERTEXELEMENT9` arrays |
| `SetIndices(ib, BaseVertexIndex)` | `SetIndices(ib)`; base index moves to `DrawIndexedPrimitive` |
| `SetStreamSource(n, vb, stride)` | Adds an offset argument |
| `SetRenderTarget(rt, depth)` | `SetRenderTarget(0, rt)` + `SetDepthStencilSurface` |
| `CopyRects`, `CreateImageSurface` | `UpdateSurface` / `StretchRect` / `GetRenderTargetData`; `CreateOffscreenPlainSurface` |
| `GetBackBuffer(i, type, &s)` | Adds swap chain index |
| `D3DRS_ZBIAS` (int) | `D3DRS_DEPTHBIAS` + `D3DRS_SLOPESCALEDEPTHBIAS` (float), retune decal and shadow bias |
| `D3DRS_SOFTWAREVERTEXPROCESSING` | `SetSoftwareVertexProcessing` |
| `D3DCAPS8` fields | `D3DCAPS9`; review `dx8caps.cpp` hardware checks, most become always-true |

### Step 3: remove D3DX

- Math (vectors, matrices): small header-only replacement, or reuse WWMath types already in the engine.
- `D3DXFilterTexture`: own box-filter mip generation on lock, or `D3DUSAGE_AUTOGENMIPMAP`.
- `D3DXCreateTexture` / `D3DXLoadSurfaceFromSurface`: plain `CreateTexture` + lock-and-copy with format conversion.
- Shaders: assemble the existing `vs_1_1` / `ps_1_x` shaders **offline** at build time and embed the bytecode as `const DWORD[]` arrays. No `D3DXAssembleShader` and no compiler DLL at runtime.

### Floating-point state (determinism trap)

The CPU's floating-point settings (precision and rounding) are global per thread, and Direct3D changes them: `CreateDevice` without `D3DCREATE_FPU_PRESERVE` switches the x87 unit to single precision, and drivers can change it too. The game doesn't pass that flag (only with `-preserveFPU`); instead `setFPMode()` (`GameLogic.cpp`) resets precision and rounding at the start of every logic update and around code that calls Direct3D during loading. D3D9 behaves the same way as D3D8 here, so the port must:

- keep `setFPMode()` at every place it is called today, including after any new D3D9 calls made from loading or logic code (device reset, resource recreation);
- not add `D3DCREATE_FPU_PRESERVE` or change device-creation flags without a replay check;
- with the modern compiler, float code runs on SSE2, which ignores the x87 settings and uses its own (MXCSR: rounding, flush-to-zero). Extend `setFPMode()` to also pin MXCSR to round-to-nearest with flush-to-zero and denormals-are-zero off, so a driver changing it can't change logic results.

### Step 4: device lifetime

Plain `IDirect3D9` first, since the engine leans on `D3DPOOL_MANAGED` (`dx8texman`, vertex buffers), which D3D9 keeps. Handle `D3DERR_DEVICELOST` / `DEVICENOTRESET` by releasing and recreating `D3DPOOL_DEFAULT` resources (render targets, dynamic buffers) around `Reset`. Later option: `IDirect3D9Ex`, which avoids device loss and allows flip-model presentation, but bans the managed pool. That's a big refactor, so it gets evaluated after the port.

### Step 5: things DX9 unlocks (after parity)

MSAA (`D3DMULTISAMPLE_*` in present params), 16x anisotropic filtering, higher-resolution shadow maps, `ps_2_0` post-processing (FXAA, bloom, colour grading) as optional toggles.

### Exit criteria

- [ ] Local replay check passes (see Testing), run before the first DX9 change and after each step
- [ ] Pixel parity with DX8 on screenshot set (menus, terrain, water, shroud, shadows, particles, smudge or heat haze, snow)
- [ ] Exe imports `d3d9.dll` and no `d3dx*`
- [ ] Alt-tab, Win+L and resolution change survive 20 cycles without corruption
- [ ] Frame time equal to or better than DX8 build on a fixed replay

## Phase 4: key rebinding

The game has two separate hotkey systems; both need an in-game editor and a user override file.

| System | Covers | Source | Code |
| --- | --- | --- | --- |
| Meta keys | Camera, selection, control groups, scroll, menus, chat, screenshots | `Data\INI\CommandMap.ini` | `Core/GameEngine/Source/GameClient/MessageStream/MetaEvent.cpp`, `MetaEvent.h` |
| Command buttons | Build, unit abilities, upgrades, general powers | The `&` before a letter in each button's label in `generals.csf` (for example `&Barracks`) | Control bar label parsing (`GameClient/GUI/ControlBar`) |

### Plan

1. **Revive the cut keyboard menu.** `KeyboardOptionsMenu.cpp` (1,161 lines, 2002) still compiles in `GeneralsMD/Code/GameEngine`, and `OptionsMenu.cpp:1547` already looks up `OptionsMenu.wnd:ButtonKeyboardOptions`. Missing piece: its `.wnd` layout, probably cut from retail data (verify). Write `KeyboardOptionsMenu.wnd` in the text `.wnd` format (or with the GUIEdit tool in the repo) and ship it as a loose file in our zip. It's our own file, so legal to distribute.
2. **User override for meta keys.** Load retail `CommandMap.ini` first, then `<UserData>\CommandMap.ini` with entries that replace by meta-event name. The menu writes only changed entries.
3. **Command button overrides.** New `<UserData>\Hotkeys.ini`: `CommandButtonName = Key`. Hook where the control bar extracts the `&` hotkey from the label; check the override table first. That leaves the label text untouched, so no CSF editing (which is how GenPatcher's hotkey presets work today).
4. **Editor features:** list by category; press-to-bind capture; conflict detection within the same context (one key on two buttons of the same unit's control bar); reset one or all; presets (Classic, Grid layout QWER/ASDF/ZXCV) shipped as small `Hotkeys.ini` files.
5. **Modifiers:** support Ctrl, Shift and Alt combos for meta keys; command buttons stay single-key to match how the control bar dispatches.

### Exit criteria

- [ ] Rebinding a camera key and a build hotkey works in skirmish, survives restart and is removable by deleting the user file
- [ ] Conflicts are flagged in the menu, never silently overwritten
- [ ] No change to retail data files

## Phase 5: UI scaling and a natural look at 2560x1600

The UI was authored for 800x600 (`GameDefines.h`: `DEFAULT_DISPLAY_WIDTH 800`, `DEFAULT_DISPLAY_HEIGHT 600`). Every `.wnd` window stores `CREATIONRESOLUTION: 800 600`, and `GameWindowManagerScript.cpp` scales each window's rect by `current / creation` **separately on each axis**.

At 2560x1600 that's 3.2x horizontally and 2.67x vertically, so every panel, button and minimap is stretched 20% wide. That stretch is the "unnatural" look.

### Target

| Element | Behaviour at 2560x1600 |
| --- | --- |
| HUD and menus | Uniform scale `s = min(xres/800, yres/600)` = 2.67, no stretch |
| HUD placement | Anchored to screen edges: control bar bottom-centre, minimap bottom-left, power and money top, messages top-left |
| Menus and dialogs | Centred 2133x1600 region; side areas filled by the 3D shell map or an extended background |
| 3D battlefield | Hor+ : vertical FOV fixed, horizontal view widens (16:10 shows about 20% more ground than 4:3) |
| Text | Rasterised at final pixel size, sharp, not upscaled |
| Cursor | Scaled with UI (ANI cursors are 32 px, tiny at 1600p) |
| Videos | Letterboxed or pillarboxed at correct aspect |

### Implementation

1. **Uniform scale + anchors.** In `GameWindowManagerScript.cpp` (the `CREATIONRESOLUTION` parse around line 553), compute one scale `s` instead of `sx`/`sy`. Add an anchor per top-level window (left, centre, right × top, centre, bottom) from a small table keyed by `.wnd` name (ControlBar, the minimap, in-game chat, ...), not by editing EA's files. Child windows inherit the parent's transform. Extend `ControlBarResizer.cpp` rather than duplicating it.
2. **UI scale option.** `Options.ini`: `UIScale = Auto | 75 ... 150` (percent), applied as a multiplier on `s`. Auto = 100%, roughly the physical size the UI has at 1080p on a 16" panel. Exposed as a slider in Options.
3. **Hor+ camera.** `W3DView.cpp:208/229` already sets aspect from width/height, and line 2111 notes upstream decoupled aspect from vertical scroll speed. Verify FOV is held vertically; clamp the widest allowed aspect (21:9) so map edges and the shroud border don't show.
4. **Fonts.** `GlobalLanguage.cpp` already offers `ResolutionFontSizeMethod` (`CLASSIC`, `CLASSIC_NO_CEILING`, `STRICT`, `BALANCED`). Default to `BALANCED` and multiply by `UIScale` so text and panels scale together.
5. **UI textures.** The 2003 UI art is low resolution, so 2.67x needs bilinear filtering with clamp-to-edge on UI quads (avoids seams between control bar pieces). Sharp HD UI art is an art job and out of scope; third-party HD control bars need their licence checked before bundling.
6. **Camera zoom.** Optional `MaxCameraHeight` slider for single player, replacing GenTool's extended zoom.

### Exit criteria

- [ ] Screenshot at 2560x1600: circles in UI art stay circles (no stretch); control bar centred; minimap square
- [ ] Text readable at 100% UIScale on a 16" panel, no blurry fonts
- [ ] Same layout correct at 1920x1080, 1920x1200, 3840x2160 and 1280x800
- [ ] Menus, score screen, load screens and briefing videos checked at 16:10

## Phase 6: smooth movement through render interpolation

Game logic runs at a fixed 30 steps per second (`LOGICFRAMES_PER_SECOND`). Raising the render FPS makes the camera, cursor and UI smoother, but units still move in 30 steps per second. Running the logic at 60 is not an option: every INI timing, script, AI timer, replay and savegame counts in 30 Hz logic frames, and changing it would change gameplay.

Instead the client draws each object between its last two logic states:

1. Each `Drawable` keeps its previous and current logic transform (position, rotation, turret angles).
2. Each render frame computes `alpha` = time since the last logic step / logic step length (0 to 1), from `FramePacer`.
3. Drawing uses the blend: position lerp, rotation slerp. Objects that teleport, spawn or die this step snap instead of blending.
4. Also covered: projectiles, particles that follow objects, W3D animation frames, the camera follow target.

Game logic is never touched, so replays still pass. Cost: up to one logic step (33 ms) of extra visual delay. Gated behind an `Options.ini` key, `SmoothMovement = yes | no`.

Upstream has started (found 11 Dec 2026): `FramePacer::getLogicFramePhase()` gives the `alpha` above, and since Sep 2026 it is used for vehicle tilt and bounce (`Drawable::applyPhysicsXform`) and particles. Positions and rotations of units are not interpolated yet. Build on their phase value and follow their PRs before writing our own.

Prerequisite: Phase 2.5 step 6 (render rate separate from game speed by default); without it there is only one picture per logic step and nothing to blend.

Before starting: check whether upstream has or plans this, so it isn't built twice.

### Exit criteria

- [ ] At 120 FPS, a unit crossing the screen moves smoothly, with no stutter or rubber-banding
- [ ] Replays still match (CI or the local replay check)
- [ ] No visual glitches on teleport, garrison enter or exit, transport load, building placement or death

## Order of work, testing and risks

### Order

1. **Phase 1, GPU.** Exports built and kept; they take effect with Phase 3 (D3D8 is ignored by the driver on the reference laptop).
2. **Phase 2 and 2.5, out of the box.** Phase 2 (no registry) is done. Phase 2.5 gives a playable, improved exe early, and its display-mode work is a prerequisite for testing DX9 device resets.
3. **Phase 3, DX9.** Largest piece. Done after Phase 2 so there's always a working build to fall back on.
4. **Phase 5, UI scaling.** Independent of the renderer, mostly GUI layer code.
5. **Phase 4, rebinding.** Independent; can slot in whenever.
6. **Phase 6, interpolation.** After DX9, since both touch how the client draws each frame.

Each phase ends with a tagged release zip on the fork.

### Testing

- **Replays as regression tests.** Engine changes must not alter game logic, so recorded skirmish replays must play back identically. **The fork's CI cannot run upstream's replay check:** it downloads an encrypted copy of the game data using upstream's R2 secrets, which the fork doesn't have, so `Replay Check` jobs always fail here (seen on `feat/gpu-select` and `feat/no-registry`). Instead, set up a local replay check on the laptop **before Phase 3 starts** (it's the main safety net for the DX9 port):
  - **Our own replays, not upstream's.** Upstream's replays were recorded with the retail exe and only match VC6 builds. With a modern compiler, record a set of skirmish replays (several maps, all factions, long games) with the `win32+t+e` build of `modern` and keep them as the baseline.
  - Put them in `Documents\Command and Conquer Generals Zero Hour Data\Replays\<subfolder>` and run from a `.bat` next to the exe: `START /B /W generalszh.exe -jobs 4 -headless -replay <subfolder>/*.rep > replay_check.log`, then `echo %errorlevel%` (0 = all replays match). See `TESTING.md`.
  - Run after each Phase 3 step. A mismatch means game logic changed, or the compiler did: GitHub's runners update MSVC from time to time, which can change float code. On a mismatch, first replay the same files with the baseline exe; if needed, pin the MSVC toolset version in CI.
  - Optional while our code still builds on VC6: also run upstream's replays on the `vc6+t+e` build as a retail check.
- **Screenshot set.** Fixed camera positions on 3 maps (menus, desert, snow, water, night), captured before and after each renderer change, compared by eye and by pixel diff.
- **Laptop test matrix:**

| Variable | Values |
| --- | --- |
| GPU mode (Legion Toolkit) | Hybrid, dGPU-only |
| Display mode | Borderless, Fullscreen, Windowed |
| Resolution | 2560x1600 (native), 1920x1200, 1280x800 |
| Windows scaling | 100%, 150% |
| Install | EA app (current), Steam (if bought) |
| Events | Alt-tab, Win+L, sleep and resume, display unplug |

### Risks

| Risk | Impact | Mitigation |
| --- | --- | --- |
| Upstream refactors the same files (renderer, GUI) | Painful merges | Merge weekly; small commits; offer generic fixes upstream; watch their PRs touching WW3D2 |
| Shader 1.x differences or bias changes in DX9 | Visual glitches in water, shadows, decals | Screenshot set; retune `DEPTHBIAS`; port shaders one by one |
| Managed-pool and device-loss bugs | Crashes on alt-tab or sleep | Borderless default; 20-cycle reset test in exit criteria |
| Cut keyboard menu code has rotted | More work in Phase 4 | Treat it as reference; rewrite the callback if needed |
| UI anchor table misses a window | Odd-looking screen | Default unknown windows to centred uniform scale |
| Upstream rejects GPU export again | Fork carries a permanent patch | Harmless: two lines, no conflicts expected |
| GPL obligations | Legal | Public fork, source link in every release, no EA assets in zips |

### Open questions

- Why was PR #2923 closed? Read the thread before Phase 1 is proposed upstream.
- Is `KeyboardOptionsMenu.wnd` present anywhere in retail `.big` data?
- Does the upstream MSVC release workflow run unmodified on a fork?
