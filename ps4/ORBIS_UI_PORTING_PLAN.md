# ReXGlue Orbis UI porting plan

Date: 2026-12-15
Branch: ps4-port

## Current project state

`src/ui/CMakeLists.txt` deliberately stops configuration for Orbis with a clear fatal error. This is safer than allowing the generic `else()` branch to pull in GTK3/X11. The Windows source selection remains `surface_win.cpp`, `window_win.cpp`, and `windowed_app_context_win.cpp`.

The UI port is therefore not implemented yet. This document records the narrowly scoped reference architecture and the files that need a deliberate port.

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

## Porting constraints before implementation

1. The Skate 3 patch is a reference, not a patch to apply wholesale. It includes unrelated engine, build, and game-specific changes.
2. Compare every hunk against the current ReXGlue source before transplanting it; the patch was authored against a different source revision.
3. Keep the Orbis UI branch separate from Windows and Android. Do not alter their source lists or dependencies.
4. Keep GTK3, X11-XCB, and XI package discovery out of the Orbis configure path.
5. Use the platform macro actually defined by the selected toolchain and this repository's CMake configuration; do not assume the reference's `PS4` test is interchangeable without verifying compile definitions.
6. Require the Vulkan loader/Mesa stack and `VK_EXT_headless_surface` availability before enabling the Vulkan presenter. A header declaration alone does not prove the extension exists at runtime.
7. Compile the UI target in CI, then separately test swapchain creation and visible HDMI output on the PS4. A successful compile/link is not a hardware presentation test.

## Validation status

- The current Orbis UI guard is in place.
- The Skate 3 reference patch has been audited for the specific UI/Vulkan files above.
- No PS4 UI source files have been transplanted yet.
- The active C++23 workflow run must complete its VideoOut ABI probe before that probe can be marked validated.
- No UI, Vulkan swapchain, HDMI output, or full Simpsons target has been validated on hardware.
