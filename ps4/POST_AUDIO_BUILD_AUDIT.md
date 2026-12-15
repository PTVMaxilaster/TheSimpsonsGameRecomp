# PS4 port — post-audio build audit

Date: 2026-12-15
Branch: ps4-port
Validated commit: e5c7c0422c8679a9f17428b0c6c1ec6c96989f24

## Newly validated CI milestone

GitHub Actions run 69 completed successfully:
https://github.com/PTVMaxilaster/TheSimpsonsGameRecomp/actions/runs/49587351849

All build steps passed, including:
- OpenOrbis 0.5.4 SDK setup and SHA-256 verification.
- LLVM 22.1.8 libc++ and libc++abi static runtime build.
- C++23 Orbis smoke executable link and eboot conversion.
- ReXGlue compile-only targets rexcore, rexinput, and rexaudio_orbis.

The audio target includes the native sceAudioOut implementation and XMA decoder sources. This proves compilation only; no audio device, controller, game boot, or firmware 14.02 hardware test has occurred. The uploaded artifact is a C++23 smoke eboot plus libc++. It is not a Simpsons executable or installable PKG.

## Next integration blockers found by source audit

### 1. UI/window platform selection is not Orbis-ready

tools/rexglue-sdk/src/ui/CMakeLists.txt currently selects:
- Android-specific sources for ANDROID.
- Windows-specific sources for WIN32.
- GTK/GNU/Linux sources in the generic else branch.

Orbis is not Android or Windows, so the generic branch would select GTK window and app-context sources and Linux desktop dependencies. A PS4-specific platform source set and window/presentation strategy are required before building the complete UI/app.

### 2. Vulkan presentation is not yet PS4-ready

The graphics CMake source list has the Vulkan GPU backend, but the UI Vulkan source list uses the generic Vulkan presenter. There is no Orbis-specific VideoOut presenter selected in this tree yet. The PS4 application needs a native sceVideoOut swapchain/surface integration (or a validated headless/offscreen route if the renderer supports it).

### 3. Full application target is not covered by current CI

The current workflow deliberately compiles only rexcore, rexinput, and rexaudio_orbis. It does not compile rexui, rexgraphics, rexruntime, the Simpsons application target, or the full recompiled game translation units. The current successful run therefore must not be described as a full PS4 game build.

### 4. Game target platform selection remains incomplete

simpsons/CMakeLists.txt currently has explicit Android and Windows branches, then a generic executable fallback. That fallback is not sufficient by itself: the generated ReXGlue target setup, runtime linkage, app entry point, filesystem roots, and packaging still need an Orbis-specific configuration.

## Recommended next engineering sequence

1. Add an isolated Orbis UI/window build gate that prevents GTK/Linux sources and dependencies from being selected. Do not claim a usable PS4 window until a native VideoOut path exists.
2. Audit and implement the Orbis VideoOut presenter using OpenOrbis sceVideoOut APIs, with a minimal compile-only target.
3. Build the Vulkan graphics backend against the PS4 Vulkan/Mesa RADV/orbis-ports stack.
4. Only then expand CI to rexui, rexgraphics, rexruntime, and the Simpsons app. Keep the Windows/Penryn workflow and main branch untouched.

## Safety of claims

- Validated: C++23 toolchain smoke, libc++/libc++abi, rexcore, rexinput, rexaudio_orbis compile.
- Not validated: controller behavior on hardware, audio playback, Vulkan rendering, VideoOut, full game build, game execution, PKG creation, GoldHEN installation, or firmware 14.02 runtime compatibility.
