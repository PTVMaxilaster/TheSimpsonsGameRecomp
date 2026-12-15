# PS4 port — technical status and implementation plan

## Current state

- This branch is `ps4-port`, created from the current `main` commit.
- The Windows Penryn workflow remains on `main` and is not modified.
- The game target is C++23 and is configured through `simpsons/CMakeLists.txt` and `simpsons/generated/rexglue.cmake`.
- The project currently selects Windows, Android, or the generic non-Windows executable path; there is no PS4 platform target or PS4 toolchain configuration in this repository.
- The runtime is ReXGlue 0.8.0 and requires Clang 18+, x86-64/ARM64, and C++23.
- The PS4 Skate 3 reference uses OpenOrbis/orbis-ports, a PS4-specific ReXGlue platform layer, Vulkan/Mesa RADV, PS4 system APIs, and a separately built libc++ 22. Its README describes patches to its own base project and runtime, not a drop-in PS4 SDK for this Simpsons repository.

## Goal

Produce a native PS4 homebrew executable (`eboot.bin`) and then a GoldHEN-installable PKG. The console will run the game directly; no Linux installation or USB keyboard is part of the target setup. Controller support must use the PS4 pad APIs.

## Work stages

1. **Platform feasibility:** map the exact ReXGlue revision and Simpsons host APIs against the Skate 3 PS4 patches. Identify every platform dependency before changing game code.
2. **PS4 build environment:** define a reproducible CI toolchain using OpenOrbis/orbis-ports and the required modern C++ standard library. Keep this workflow separate from Windows builds.
3. **Minimal native boot test:** build and package a minimal PS4 executable, then establish whether it launches on the user's GoldHEN / firmware 14.02 console.
4. **ReXGlue platform port:** implement the PS4 runtime services required by this game (memory, threads/fibers, signals/exceptions, files, timing, audio, controller input, Vulkan presentation).
5. **Game integration:** adapt Simpsons-specific startup, configuration, save paths, and input/display handling.
6. **PKG packaging and testing:** produce a normal homebrew PKG first; only consider bundling game data after the executable and runtime work.

## Constraints and cautions

- Do not alter `main` or the existing Windows/Penryn workflows.
- Do not copy Skate 3 patches blindly: they target a different ReXGlue-based project and may rely on a different SDK/runtime revision.
- The Skate 3 reference reports testing on firmware 9.00; compatibility with firmware 14.02 is not established.
- A successful cross-compile is not proof that the executable will launch or that the full game will be playable.
- Game content is not stored in this repository; the user must supply their own legally obtained game files for a complete package.
- No PS4 code or build workflow is implemented yet. This document records the verified starting point and gates.
