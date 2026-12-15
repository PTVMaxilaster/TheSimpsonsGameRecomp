# PS4 video output — architecture and ABI probe

Date: 2026-12-15
Branch: ps4-port

## Correct presentation architecture

The Skate 3 PS4 reference does not implement the full Vulkan swapchain presentation by calling sceVideoOut directly from ReXGlue. Its ReXGlue integration uses:

1. A PS4 fullscreen window/surface abstraction.
2. Vulkan `VK_EXT_headless_surface` as the surface exposed to the Vulkan presenter.
3. The PS4 Mesa/RADV WSI implementation (`wsi_orbis`) to translate swapchain presentation into `sceVideoOutRegisterBuffers` and `sceVideoOutSubmitFlip`.

This is the architecture to investigate for Simpsons. A standalone direct VideoOut presenter would duplicate responsibility already owned by the Mesa WSI layer and would not automatically integrate with ReXGlue's Vulkan swapchain.

Reference evidence:
- Skate 3 ReXGlue patch adds `PS4DisplaySurface`, `VK_EXT_headless_surface`, and a fullscreen PS4 window.
- The patch's comments explicitly assign scanout flips to mesa-ps4 WSI.
- orbis-ports documentation describes the presentation path as `vkQueuePresentKHR -> VK_EXT_headless_surface -> wsi_orbis -> flip`.

## OpenOrbis VideoOut ABI probe

Added:
- `ps4/probe/videoout.c`
- A workflow step in `.github/workflows/ps4-cxx23-toolchain.yml` that compiles and links it against `-lSceVideoOut`, then converts it to a separate native `eboot.bin` artifact.

The probe references the OpenOrbis declarations for:
- `sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ...)`
- `sceVideoOutGetResolutionStatus(...)`
- `sceVideoOutClose(...)`

It is a compile/link ABI check only. It does not execute those functions, initialize a real display, create buffers, or prove HDMI presentation.

## Remaining video dependencies

The latest public Mesa PS4 source audit changes the status of one item: `orbis-ports/mesa-ps4` branch `orbis` already contains `src/vulkan/wsi/wsi_orbis.c`, and its README states that the WSI arm is landed and built into the driver. The implementation calls `sceVideoOutRegisterBuffers` and `sceVideoOutSubmitFlip` on console builds. Therefore the WSI itself is not a missing feature to write from scratch; the missing work in this project is reproducibly obtaining/building/linking the correct Mesa/RADV + Vulkan loader stack and integrating ReXGlue with its headless-surface extension.

The standalone OpenOrbis 0.5.4 workflow still does not import that graphics stack. Also, the old `orbis-porting-kit` repository is now archived and its README says it is superseded by `orbsdk`; the old `orbis-sdk-v1` bundle should not be treated as the only current route. The exact current bundle/action and its pinned versions must be inspected before adopting it in CI.

Remaining:
- Integrate a pinned, reproducible PS4 Mesa/RADV + Vulkan loader bundle in CI.
- Add the ReXGlue PS4 surface/window/context and `VK_EXT_headless_surface` support, following the audited Skate 3 patch without copying game-specific code.
- Build the UI/graphics/runtime and Simpsons target after platform sources exist.
- Validate actual display output on hardware.
- Full application and game targets remain outside the currently validated compile gate.

## Validation boundary

Previously validated by Actions run 69:
- C++23 Orbis smoke executable.
- Static libc++/libc++abi.
- ReXGlue `rexcore`, `rexinput`, and `rexaudio_orbis` compile.

Not yet validated:
- The new VideoOut ABI probe (run #70 was cancelled before reaching that step; a later run must complete it).
- Building/linking the current Mesa/RADV + Vulkan loader stack in this repository's CI.
- ReXGlue Vulkan headless-surface/swapchain creation on PS4.
- VideoOut scanout on hardware.
- Full ReXGlue UI/graphics/runtime or Simpsons build.
- Runtime compatibility on firmware 14.02.
