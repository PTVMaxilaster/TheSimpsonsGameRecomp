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

## Initial source-level findings (2026-12-15)

The bundled ReXGlue SDK has no PS4-specific backend in its current CMake source selection:

- Input currently compiles the SDL3 input driver on non-Windows desktop builds; Windows additionally has XInput. A PS4 implementation must supply a `scePad` driver or a compatible SDL3 PS4 backend.
- Audio currently compiles SDL3 audio drivers plus the NOP backend. A PS4 implementation must provide a working audio output path (for example, a dedicated `sceAudioOut` driver) and confirm FFmpeg/XMA compatibility.
- Graphics has a Vulkan backend, but no PS4-specific presenter is declared here. The Skate 3 reference's Vulkan-to-VideoOut integration is therefore not automatically present.
- The runtime is built as a shared library and links SDL3, while the host target also relies on ReXGlue's platform setup. The PS4 port must confirm shared-library loading/linking and replace or adapt the window/presentation layer, not just switch the compiler target.
- The runtime source set includes OS-dependent threading, memory mapping, signals, filesystem, sockets, and timing code. These need a compatibility audit against OpenOrbis/musl and the PS4 process environment.

**Immediate next engineering task:** compare the Skate 3 `rexglue-sdk.patch` against this fork's exact bundled ReXGlue source revision and identify which hunks apply cleanly, which conflict, and which are Skate-3-specific. Only after that audit should any runtime patch be applied.

## Skate 3 patch compatibility audit (2026-12-15)

The reference repository's `patches/rexglue-sdk.patch` contains 62 file changes: 37 modifications and 25 new PS4-specific files. Compared against this fork's `tools/rexglue-sdk` tree:

- All 37 modified-file paths exist in the bundled SDK.
- Only 8 of those 37 files have a Git blob hash matching the patch's expected pre-patch base.
- The other 29 modified files have different base hashes, so the patch was produced against a different ReXGlue revision. It must **not** be applied wholesale; clean application is not established and manual conflict resolution would be required.
- The 25 PS4-specific files in the patch are additions and do not yet exist in this repository.
- The Skate 3 patch is not a self-contained drop-in port. Its README says it was developed against the separate `mchughalex/skate3recomp` project, and describes a full PS4 layer (memory/fault handling, fibers, threading, UI/video output, audio, pad input, Vulkan headless surface, and PS4-specific build/runtime support).

This is a useful implementation reference, not a compatible patch set. The safe path is to port the 25 new PS4 files and the relevant logic from the 29 changed files selectively, adapting each to the current ReXGlue 0.8.0 source. The first code changes should be small, reviewable commits in this branch, with a dedicated CI build that does not alter Windows workflows.

## Hardware / compatibility implications

- The PS4 target must be compiled for the PS4 Jaguar CPU (the reference uses `-march=btver2`), not for the user's Q9550 PC.
- The reference's reported real-console testing is on GoldHEN firmware 9.00; the user's firmware 14.02 is not validated by that report.
- The reference toolchain includes OpenOrbis 0.5.4, an orbis-ports bundle with Mesa RADV/Vulkan, and a separately built LLVM 22 libc++/libc++abi. It is not merely an OpenOrbis SDK compile flag.
- The Simpsons port will need its own native boot validation and then full runtime integration. No existing Skate 3 performance figures or firmware claims are transferable to Simpsons.

## Build toolchain and game-layer separation

The reference toolchain confirms additional prerequisites for a real PS4 build:

- OpenOrbis 0.5.4 / orbis-ports SDK bundle, including the PS4 Vulkan/Mesa RADV stack and compatibility headers.
- LLVM/Clang 22 and a separately built static libc++/libc++abi 22; the OpenOrbis bundle's older libc++ is insufficient for this C++23 runtime.
- Ninja, CMake, Python, and the PS4 packaging utilities (`create-gp4`, PkgTool, and a compatible `orbis-pub-cmd`).
- A dedicated PS4 toolchain file must select the PS4 Jaguar target and the modern C++ library. The reference's CMake toolchain files assume a local workspace layout and cannot be copied unchanged into GitHub Actions.

The separate `skate3recomp.patch` changes seven Skate-3-specific files (`skate3_app_common.cpp`, ISO/title-update installers, native renderer/scene, VP6 video, and its CMake target). Those files do not exist in Simpsons and are not applicable. Only the ReXGlue runtime patch is a useful shared reference; Simpsons still needs its own application startup, asset mounting, configuration, and game-specific integration.

## Current decision

Do not apply either Skate 3 patch wholesale and do not add a workflow that merely emits a placeholder executable. The next safe implementation unit is a PS4 toolchain/dependency bootstrap plus the smallest PS4-specific ReXGlue changes, validated by a native "hello/boot" homebrew package before attempting the full game.


## Native PS4 CI probe milestone (2026-12-15)

Added an isolated first-stage probe on `ps4-port`:

- `ps4/probe/main.c`: minimal native Orbis entry point calling `sceKernelUsleep`; it intentionally does not link ReXGlue or contain game code.
- `.github/workflows/ps4-toolchain-probe.yml`: independent workflow using OpenOrbis toolchain-action v0.5.4 to compile, link and convert the probe into `eboot.bin`, then upload it as `ps4-native-eboot-probe`.
- `ps4/probe/README.md`: documents the exact scope and limitations.

The workflow was triggered by the branch commits, but both attempts failed at the GitHub Actions **Set up job** step before checkout or any build command ran. Therefore this is an infrastructure/runner-startup failure, not a compiler diagnostic; no `eboot.bin` artifact was produced and no PS4 build success is claimed. The workflow's link order was corrected in the second commit, but the runner still failed before executing it.

Next: resolve the GitHub Actions runner startup/availability issue, then run the probe to completion. Only after a successful native `eboot.bin` build should we move to PKG packaging and the ReXGlue PS4 runtime port.


## PS4 probe workflow correction (2026-12-15)

The initial Actions failure was diagnosed from the job log: GitHub could not resolve the referenced action `OpenOrbis/toolchain-action` ("Unable to resolve action ... not found"). The runner itself provisioned successfully; the previous note describing this as a runner startup/availability issue was inaccurate.

The workflow now avoids that missing action and instead:
- downloads the official OpenOrbis v0.5.4 release asset `toolchain-llvm-18.tar.gz`;
- checks the published SHA-256 digest;
- extracts the toolchain and locates `link.x`;
- compiles and links the minimal Orbis probe;
- converts the ELF to `eboot.bin` and uploads it as an artifact.

Commit: `a7cf40bd91362b4a2bc06c8b526e7adcd1d205be`.

The corrected workflow has been committed, but a new run has not yet appeared in the Actions run list at the time of this update. Therefore compilation remains unverified. The probe remains intentionally separate from the game and does not claim to be a Simpsons build or installable PKG.
