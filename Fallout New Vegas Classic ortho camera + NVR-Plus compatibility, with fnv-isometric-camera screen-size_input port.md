# Goal
Make the parallel (ortho) top-down view in `fallout3-classic` (NV build, `isometric_nv.dll`) render correctly under NVR-Plus (New Vegas Reloaded). Also port the window/client-size cursor mapping and input changes from `fnv-isometric-camera`. Work touches two repos: fallout3-classic and NVR-Plus.
# Current state (key findings)
## fallout3-classic (camera mod)
* Ortho is enabled by setting the world `NiCamera` frustum to l/r = ±orthoWidth/2 and setting the ortho flag `camera+0xF4 = 1`. This happens in two places: `CameraNodeUpdateHook` (`plugin/src/main.cpp (1204-1354)`, which writes it every frame) and `SetViewFrustumHook` (`plugin/src/main.cpp (1361-1394)`, a replacement for `NiCamera::SetViewFrustum` at NV `0x00A6FAF0`). Talking heads switch back to perspective (`TalkFrustum`).
* The frustum aspect comes from `GetClientRect(g_hwnd)` in the per-frame path, but from the engine's own ratio in `SetViewFrustumHook`, so the two can disagree. About 20 call sites read `GetClientRect` directly (main.cpp, hud.cpp, combat.cpp, talk.cpp).
* `SyncMenuCursor` (`main.cpp (1423-1446)`) maps the Windows cursor into the interface manager by hand, using a 960-unit-high menu space and the manager's pixel size (`0x0118947C/0x01189480`).
* It patches the D3D9 device vtable taken from `renderer+0x288` (Draw*, Present, StretchRect, SetRenderTarget, SetVertexShader; `main.cpp (2268-2301)`). With NVR installed, that pointer is NVR's `TESRDirect3DDevice9` wrapper.
* Focus-loss blocking (`g_keepActive`) is only a debug command. The mouse wheel is read from `OSInputGlobals+0x1B2C` because the game holds the mouse in exclusive mode.
## NVR-Plus (graphics mod)
* `RenderManager::SetupSceneCamera` (`TESReloaded/Core/RenderManager.cpp (114-253)`) always builds a perspective projection (`_34 = 1, _44 = 0`) from the frustum width. Under ortho, the frustum holds world units, so `TESR_ProjectionTransform`, `InvProjMatrix`, `ViewProj`, `DepthConstants`, `CameraData` and `FOVData` all come out wrong. The view matrix uses `Pointers::Generic::CameraLocation`, not the camera's world translation.
* Every effect shader repeats its own perspective depth math (`readDepth`, `toWorld`, `reconstructPosition`): AmbientOcclusion, DepthOfField, GodRays, Rain, Snow, SnowAccumulation, ShadowsExteriors/Interiors, Specular, Underwater, VolumetricFog, WetWorld, WATER004/008/025 (`Extra/Shaders/NewVegasReloaded`). There is no shared include for it.
* Shadow cascades (`ShadowManager::GetCascadeViewProj`, `TESReloaded/Core/ShadowManager.cpp (437-521)`) fit a perspective FOV frustum that starts at the camera. In the top-down view the camera sits about 1500 units back, so the near cascade covers empty air.
* Only `GetScreenSpaceBoundSize` already checks `Frustum.Ortho`.
* Overlap: NVR patches the game's WinProc pause-on-alt-tab (`SafeWrite16(0x0086A170, 0x9090)`). fnv-isometric-camera's `DisablePauseOnFocusLoss` scans the same WinProc. NVR's experimental `CameraManager::SetSceneGraph` forces the FOV.
## fnv-isometric-camera (source of the port)
* `src/input_hook.cpp`: IAT hooks on ClipCursor (always unclip), SetCursorPos (blocked in free-cursor mode) and GetCursorPos (clamped to the client rect). `GetWindowClientSize` and `SetGameCursorPos`, which call the game's `InterfaceManager::SetCursorPos` at `0x7151B0` with normalized coordinates. A WndProc focus-loss filter, `bAlwaysActive` (`0x011DEED8`), and an optional resizable window (`MakeWindowBorderless`).
* `src/dinput8_wrapper.cpp`: the mouse switched to `DISCL_NONEXCLUSIVE | DISCL_FOREGROUND`, plus a button hold (`m_holdUntil`) so that clicks shorter than one poll are not lost.
* Not ported: the ShowCursor hiding and EndScene cursor drawing (fallout3-classic draws its own Windows cursor), the ghost player/clone, and the WASD remap (fallout3-classic already has screen-relative WASD).
# Approach
NVR detects ortho on its own from `WorldSceneGraph->camera->Frustum.Ortho`, every frame. The camera mod does not have to tell it anything for the basic case, and the talking-head switch to perspective just works. Using the user's choice of "changes in both", the camera mod also sends a small NVSE message carrying the focus point, which NVR uses to centre its shadow cascades. Each phase below is built and tested in game before the next one starts.
# Phase 1 – NVR: correct matrices under ortho
In `RenderManager::SetupSceneCamera`, branch on `Frustum->Ortho`:
* Build a D3D left-handed off-centre ortho projection: `_11 = 2/W`, `_22 = 2/H`, `_33 = 1/(far-near)`, `_43 = -near/(far-near)`, `_34 = 0`, `_44 = 1`. Then derive `InvProjMatrix`, `ViewProj` and `InvViewProj` from it, as the code already does.
* When ortho is on, use the camera world translation for `Loc`.
* Add a new shader constant `TESR_ProjectionData`, registered in `ShaderManager.cpp` next to `TESR_CameraData`: x = ortho flag, y = half width, z = half height, w = camera-to-focus distance. In ortho, `FOVData` and `CameraData.w` are set to 0. `DepthConstants` become linear (near, far, unused).
* Guard `CameraManager::SetSceneGraph`'s FOV forcing (`EXPERIMENTAL_FEATURE`) so it does nothing in ortho.
* Test: NVR on with every effect off, ortho view. Geometry, water and the HUD look right, and the NVR log shows no errors.
# Phase 2 – NVR: ortho-aware shader depth
* Add `Shaders/NewVegasReloaded/Includes/Depth.hlsl` with `readDepth`, `readDepth01`, `toWorld` and `reconstructPosition`. Each one branches on `TESR_ProjectionData.x`: linear depth in ortho, and in ortho `toWorld` returns a parallel ray offset by the pixel's right/up position. Check that NVR's effect compiler resolves `#include` for `.fx.hlsl` (SMAA already does).
* Move the effects onto the include one at a time, in this order, testing each: ShadowsExteriors → AmbientOcclusion → Specular → VolumetricFog → DepthOfField → GodRays → WetWorld/Rain/Snow/SnowAccumulation → Underwater → WATER004/008/025.
* Range-based fades (AO start/end fade, fog distance, DoF focus) are measured from the camera. In ortho, subtract `TESR_ProjectionData.w` so they are measured from the player's plane.
# Phase 3 – NVR: shadow cascades in ortho
* In `GetCascadeViewProj`, when ortho is on, fit each cascade to the ortho box corners (±halfW, ±halfH) over a depth slice centred on the focus point. Do this instead of using the FOV frustum.
* Focus point: use the position from the camera mod's NVSE message when one has arrived, otherwise the player's position.
* Shader cascade selection (`GetLightAmount`): in ortho, measure distance from the focus point instead of from the camera.
# Phase 4 – Camera mod ↔ NVR handshake and hook coexistence
* fallout3-classic: after `kMessage_PostLoad`, if `NewVegasReloaded.dll` is loaded, send a per-frame or on-change NVSE message (`Dispatch` to "NewVegasReloaded") with the focus point, ortho width and camera distance. NVR registers a listener in `NewVegasReloaded/Main.cpp`.
* Check how the device vtable patch behaves under NVR's `TESRDirect3DDevice9` wrapper. Confirm the sanity check in `InstallRendererHook` passes. Confirm that the particle scale (c14), ceiling-cut clip planes and ghost depth-write changes still affect the game's draws and do not leak into NVR's post-process passes. If they do leak, have NVR skip `LiftCut`/`ParticleScale` while it renders effects (it can expose a flag through the same message channel).
* Confirm that NVR's `SafeWriteCall(0x00875B86/0x00875B9D, 0x00710AB0)` (which resets the world FOV after first-person rendering) still goes through `SetViewFrustumHook`, so ortho is not overwritten partway through the frame.
# Phase 5 – Port screen-size handling into fallout3-classic
* Add `plugin/src/screen.h/.cpp` with `GetWindowClientSize(int& OutWidth, int& OutHeight)`, `GetCursorClientPos`, and a `ClientToRender` scale for the case where the backbuffer size (taken from the D3D device viewport, which is what NVR renders at) differs from the client size.
* Replace the scattered `GetClientRect(g_hwnd, …)` calls with these helpers. Use one aspect source for both `CameraNodeUpdateHook` and `SetViewFrustumHook`.
* Rewrite `SyncMenuCursor` to call the game's `InterfaceManager::SetCursorPos` (`0x7151B0`, normalized coordinates) as fnv-isometric-camera's `SetGameCursorPos` does. Keep the writes to +0x38/+0x40 and +0x4AC/+0x4B0 that the world map needs.
* Windowed by default at 800x600: at plugin load (before the renderer creates the device), override the game's display settings `bFull Screen=0`, `iSize W=800`, `iSize H=600` in memory, so FalloutPrefs.ini is left untouched. New `[Display]` section in `plugin/isometric.ini`: `Windowed=1`, `WindowWidth=800`, `WindowHeight=600` (defaults; the user can change them).
* After the window exists, apply `MakeWindowBorderless`'s style (movable, resizable window with a title bar) so the client size can change. All aspect, cursor and frustum math goes through the screen helpers, so a resize is picked up on the next frame. Validate NVR's render targets after a resize (device Reset path in `TESRDirect3DDevice9::Reset`).
# Phase 6 – Port input changes into fallout3-classic
* All input changes below are installed at plugin load and active by default. They are not behind opt-in settings.
* IAT hooks (NV build): ClipCursor → unclip, SetCursorPos → blocked, GetCursorPos → clamped to the client rect. Check that first person (F) mouse-look still works, since it reads DirectInput deltas and not the Windows cursor.
* DirectInput: switch the game's existing mouse device (reached through `OSInputGlobals`) to non-exclusive by patching the device vtable in-process (SetCooperativeLevel, GetDeviceState, GetDeviceData), with the `m_holdUntil` click hold. If that cannot work because the device already exists when the plugin loads, fall back to shipping fnv-isometric-camera's `dinput8.dll` proxy and talking to it through its shared memory (`Local\\IsoCamFreeCursorState`). With non-exclusive mode, `WM_MOUSEWHEEL` arrives, and the `OSInputGlobals+0x1B2C` workaround is kept only as a fallback.
* Turn `g_keepActive` on by default (ini `KeepActive=1`), using fnv-isometric-camera's fuller WndProc filter (adds WM_SETFOCUS, WM_NCACTIVATE, WM_MOUSEACTIVATE and WM_CAPTURECHANGED), plus `bAlwaysActive`. Skip the WinProc pause patch when NVR's `0x0086A170` patch bytes are already in place.
* Add the new settings to `plugin/isometric.ini` (`[Input]`).
# Validation per phase
* Build fallout3-classic with `cmake -S plugin -B plugin/build -A Win32` and `cmake --build plugin/build --config Release` (this runs `turns_test` and `nav_test`). Build NVR with `build.bat`.
* In-game checks: Goodsprings outdoors and an interior, at the default 800x600 window, then after dragging the window to a 16:9 and an ultrawide size, and with `Windowed=0`. Toggle F8 (ortho ↔ normal) and F (first person), open a talking head, the flat Pip-Boy and the world map.
* After code edits, run `graphify update .` in each repo (personal rule).
# Conventions
Follow the user rules: early returns, no `auto`, `In`/`Out` parameter prefixes, and no comments on self-explanatory code. One phase at a time; stop and ask if a step looks like it needs simplifying.
# Notes
* New graphs: `C:\Repositories\NVR-Plus\graphify-out` (19.7k nodes; 46 files had parse errors and `.hlsl` is not indexed) and `C:\Repositories\fallout3-classic\graphify-out` (704 nodes). Both are untracked; add `graphify-out/` to each repo's `.gitignore` if wanted.
