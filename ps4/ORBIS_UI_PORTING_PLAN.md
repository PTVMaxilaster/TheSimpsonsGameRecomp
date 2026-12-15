# ReXGlue Orbis UI porting plan

Date: 2026-12-15
Branch: ps4-port

## Current project state

`src/ui/CMakeLists.txt` deliberately stops configuration for Orbis with a clear fatal error. This is safer than allowing the generic `else()` branch to pull in GTK3/X11. The Windows source selection remains `surface_win.cpp`, `window_win.cpp`, and `windowed_app_context_win.cpp`.

The first native UI layer is now present: a fixed PS4 display surface, an always-fullscreen window abstraction, a condition-variable UI loop, and an Orbis-specific CMake source/dependency branch. Vulkan headless-surface plumbing and executable entry-point integration remain pending.

## Reference architecture verified in Skate 3 patch

The reference patch is `OnlyMoisties/skate3-ps4:patches/rexglue-sdk.patch`. Its PS4 UI-related files are:

### Public UI abstractions
- `include/rex/ui/surface.h`: adds a PS4 display surface type and type flag.
- `include/rex/ui/surface_ps4.h`: fixed-size `PS4DisplaySurface`; it is not a native window handle.
- `include/rex/ui/window_ps4.h`: always-fullscreen PS4 window abstraction.
- `include/rex/ui/windowed_app_context_ps4.h`: console UI-loop context.

### Vulkan headless-surface plumbing
- `include/rex/ui/vulkan/functions/instance_ext_headless_surface.inc`: declares `vkCreateHeadlessSurfaceEXT` in ReXGlue's function table.
- `include/rex/ui/vulkan/instance.h` and `src/ui/vulkan/vulkan_instance.cpp`: track/request/load `VK_EXT_headless_surface`.
- `src/ui/vulkan/vulkan_presenter.cpp`: advertises the PS4 surface type and creates the headless Vulkan surface.

### Platform implementation and selection
- `src/ui/surface_ps4.cpp`
- `src/ui/window_ps4.cpp`
- `src/ui/windowed_app_context_ps4.cpp`
- `src/ui/windowed_app_main_ps4.cpp`
- `src/ui/CMakeLists.txt`: selects the three PS4 UI sources and avoids desktop GTK/X11 dependencies.
- `src/ui/imgui_drawer.cpp` and `src/ui/presenter.cpp`: additional PS4-specific integration hunks in the reference patch.
- `src/ui/rex_app.cpp`: platform application wiring; must be reconciled with this branch's already-added PS4 input/audio factories rather than copied wholesale.

## Presentation ownership

Do not add a second direct `sceVideoOut` presenter to ReXGlue. The PS4 Mesa/RADV WSI owns scanout: ReXGlue should create `VK_EXT_headless_surface` and use its ordinary Vulkan swapchain; Mesa's `wsi_orbis` translates presentation into VideoOut flips. The PS4 display abstraction only represents the console's single display.

## SDK/toolchain migration audit

The archived `orbis-porting-kit` README says it has been superseded by `orbsdk`, a consolidated PS4 SDK/sysroot. However, the publicly accessible `orbis-ports/OpenGothic` branch named `orbsdk` is not sufficient evidence of a completed migration: its current `.github/workflows/ps4.yml` still invokes `orbis-ports/orbis-porting-kit/.github/actions/setup-orbis@v1` and pins OpenOrbis SDK `v0.5.4`. Do not infer the new SDK's build contract from the branch name alone.

The GitHub API lookup for `orbis-ports/orbsdk` returned 404, and the org's public repository listing did not expose a repository by that name. Until an authoritative public repository/release and its exact setup interface are identified, retain the proven OpenOrbis 0.5.4 path for the current compile probes. Do not silently switch toolchains or mix sysroots.

## Porting constraints before implementation

1. The Skate 3 patch is a reference, not a patch to apply wholesale. It includes unrelated engine, build, and game-specific changes.
2. Compare every hunk against the current ReXGlue source before transplanting it; the patch was authored against a different source revision.
3. Keep the Orbis UI branch separate from Windows and Android. Do not alter their source lists or dependencies.
4. Keep GTK3, X11-XCB, and XI package discovery out of the Orbis configure path.
5. Use `__ORBIS__` for new platform-specific C/C++ code once the SDK contract is confirmed; verify CMake's platform variable separately.
6. Require the Vulkan loader/Mesa stack and `VK_EXT_headless_surface` availability before enabling the Vulkan presenter. A header declaration alone does not prove the extension exists at runtime.
7. Compile the UI target in CI, then separately test swapchain creation and visible HDMI output on the PS4. A successful compile/link is not a hardware presentation test.

## Validation status

- Run `49589160094` completed successfully.
- The workflow built static `libc++`/`libc++abi`, compiled and linked the C++23 smoke executable, and compiled and linked the OpenOrbis VideoOut ABI probe.
- ReXGlue `rexcore`, `rexinput`, and `rexaudio_orbis` all compiled successfully in the same run.
- Artifact: `ps4-cxx23-runtime-smoke`, artifact ID `16903177503`.
- Warnings remain for unused parameters/captures and an ignored pragma; no build errors occurred.
- The current Orbis UI guard is in place.
- The Skate 3 reference patch has been audited for the specific UI/Vulkan files above.
- Added `surface_ps4.h/.cpp`, `window_ps4.h/.cpp`, and `windowed_app_context_ps4.h/.cpp` on `ps4-port`.
- Added PS4 surface type/flag to the shared `Surface` abstraction.
- Replaced the Orbis UI fatal guard with PS4-specific source selection and explicitly skipped GTK/X11/XI dependencies.
- This is scaffolding only: Vulkan headless surface creation and the PS4 `main()`/app-loop entry point are not wired yet.
- Added an isolated `REXGLUE_BUILD_UI_ONLY` CMake gate and CI configure/build steps for `rexui`, without pulling in unrelated runtime modules.
- Added `VK_EXT_headless_surface` declaration, extension request/function loading, and the PS4 display case in `VulkanPresenter`; this routes presentation through Mesa's Orbis WSI rather than a second VideoOut implementation.
- Added a minimal PS4 `main()` entry point and wired `rexglue_configure_target()` to select it for Orbis.
- Excluded Orbis from the helper's GTK/huge-page Linux host setup path.
- CI run `49591349041` (run #88) reached the isolated `rexui` compile and failed because the bundled RenderDoc header rejected `__ORBIS__` as an unknown platform. The failure was traced to `thirdparty/renderdoc/renderdoc_app.h`.
- Updated that header on `ps4-port` to accept `__ORBIS__`/`PS4` and use the default x86-64 calling convention. This fix is committed as `ce3bba2323a3b05fc58e4b2f64a5c5f783fcfc8a`; it still requires a fresh CI compile.
- Compile/link validation and hardware presentation validation are still pending.
- No UI, Vulkan swapchain, HDMI output, or full Simpsons target has been validated on hardware.

## Audit update — PS4 title lifecycle and CI path filter

- Added `tools/rexglue-sdk/thirdparty/renderdoc/**` to the PS4 C++23 workflow path filter so RenderDoc platform-header changes are eligible to trigger the UI compile workflow.
- The GitHub connection committed this workflow change, but no Actions run is currently associated with that commit. The workflow metadata reports the workflow as active; the compile fix is therefore still unvalidated by a fresh CI run.
- The PS4 windowed-app entry point now includes the OpenOrbis libkernel header and idles with `sceKernelUsleep` after orderly app/logging shutdown instead of returning from `main()`. The Orbis reference documents that returning from a title's `main()` is reported as CE-34878-0; this lifecycle correction is source-audited but not yet compiled or hardware-tested.
- `VK_EXT_headless_surface` remains the intended surface creation API only because the PS4 Mesa Orbis WSI overrides headless presentation and forwards frames to VideoOut. A generic headless implementation would discard frames and is not sufficient.
