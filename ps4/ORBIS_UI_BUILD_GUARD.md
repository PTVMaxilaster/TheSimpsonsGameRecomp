# Orbis UI build guard

The full ReXGlue UI layer is not yet ported. Its platform selection previously used an `else()` branch for Linux GTK/X11. Because the PS4 toolchain is passed through the explicit `REXGLUE_PLATFORM_ORBIS` option (rather than a conventional Linux desktop target), a full Orbis configure could incorrectly select GTK and fail later with misleading missing-dependency errors.

The UI CMake platform selection now explicitly rejects Orbis with a clear diagnostic until the native PS4 window, app context, and Vulkan headless-surface integration are implemented. This does not affect the isolated current CI gates: they build core, input, and audio without adding `src/ui`.

Reference architecture from Skate 3:
- PS4 window and UI loop are separate platform sources.
- Surface type is `PS4Display`.
- Vulkan instance requests `VK_EXT_headless_surface`.
- Vulkan presenter creates the headless surface.
- Mesa RADV's PS4 WSI performs the actual `sceVideoOut` buffer registration and flips.

No placeholder PS4 window or presenter is added. The UI must not be treated as supported until those sources and the Mesa/RADV runtime dependency are integrated and compiled.
