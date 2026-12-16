## Overall project progress (revised 2026-12-16)

**Estimated completion: approximately 45%** (milestone estimate, not a measured CI metric).

The major engineering milestone is now complete: GitHub Actions run [#182](https://github.com/PTVMaxilaster/TheSimpsonsGameRecomp/actions/runs/49784581440) built the integrated Simpsons target, linked Mesa RADV/VideoOut WSI, converted the game executable to Orbis FSELF, and published the integrated artifact.

The downloaded artifact was inspected rather than relying only on the upload result. It contains:
- `eboot.bin` (88,604,328 bytes), with an Orbis/FreeBSD ELF header and Orbis program-header layout.
- `librexruntime.so` (22,855,088 bytes), still a normal ELF shared object in that artifact.
- `simpsons-modkit.json` (66,894 bytes).

That inspection exposed a packaging issue: the executable's embedded Orbis import table requests `librexruntime.prx`, so the raw `.so` is not yet the correctly converted runtime library for the PS4 loader. The workflow now converts the runtime with OpenOrbis `create-fself -lib`; this correction is committed and awaits CI validation in run [#186](https://github.com/PTVMaxilaster/TheSimpsonsGameRecomp/actions/runs/49791869305).

The PS4 application path setup has also been corrected in source: imported game data defaults to `/data/simpsons/game`, the config file is placed in writable `/data/simpsons/simpsons.toml`, and the missing-`default.xex` diagnostic now explains the PS4 file-copy requirement. These source changes are included in run #186 and are not yet claimed as compile-validated.

Still outstanding:
- Validate the runtime PRX conversion and final payload layout.
- Generate valid GP4/PKG metadata and a PS4-installable package.
- Import the user's own Xbox 360 game data; no game content is included in this repository or current artifact.
- Perform the first actual launch on the user's PS4 Pro, then validate HDMI presentation, controller input, audio, storage, and gameplay.

A successful CI build or FSELF conversion is not proof of a successful console boot. No physical PS4 launch or gameplay test has occurred.

The estimate is intentionally milestone-based and may move as integration work is completed; it is not a measured percentage of source files or a claim of bootability.

# PS4 port — technical status and implementation plan

## Historical baseline (2026-12-15; superseded by the current snapshot above)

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


## Native PS4 CI probe milestone — SUCCESS (2026-12-15)

The isolated native probe now builds successfully in GitHub Actions.

- Successful run: [Actions run #7](https://github.com/PTVMaxilaster/TheSimpsonsGameRecomp/actions/runs/49564410491).
- Commit: `fd5b27e20432e1f13a147063486638f28027ce90`.
- All steps passed: install LLVM/SDK, compile and link the Orbis ELF, convert it with `create-fself`, and upload the artifact.
- Artifact: `ps4-native-eboot-probe` (artifact ID `16892197806`).
- The downloaded artifact ZIP contains `eboot.bin`; its size is 87,816 bytes (non-empty).
- The workflow uses host Clang/LLD 18 with the OpenOrbis 0.5.4 SDK headers, linker script, libraries and `create-fself`. It is a minimal C probe only; it does not compile ReXGlue, C++23, SDL, Vulkan, or Simpsons game code.

The earlier statements in this document that no artifact was produced or that the probe remained unverified are superseded by this successful milestone. This confirms the CI can produce a native-format PS4 `eboot.bin`; it does **not** yet prove that it launches on the user's console, and it is not a PKG or a game build.

## Next engineering stage — modern C++23 toolchain bootstrap

The next gate is not to compile all 82k+ generated game functions immediately. First establish a repeatable CI environment capable of compiling and linking a tiny C++23 program against the PS4 runtime libraries.

The Skate 3 reference's modern toolchain configuration shows why the C probe is insufficient:

- OpenOrbis' bundled libc++ 11 is too old for this ReXGlue C++20/23 codebase.
- The reference builds a static LLVM 22 libc++/libc++abi against the OpenOrbis musl environment, while retaining the SDK's libunwind.
- Its PS4 build uses the Jaguar target (`-march=btver2`), PS4 platform defines, and a header compatibility overlay (`ps4-fixinc`); these are distinct from the current generic Clang 18 probe.
- The reference toolchain files assume a particular local workspace layout, so CI paths and dependency downloads must be adapted rather than copied verbatim.

Implementation sequence:
1. Pin and bootstrap the required LLVM 22 toolchain and OpenOrbis/orbis-ports dependencies in an isolated workflow.
2. Build or obtain the matching static libc++/libc++abi and validate a C++23 executable using a small PS4-only test target.
3. Only then introduce a separate PS4 CMake configuration for ReXGlue and begin selective runtime adaptation (input, audio, presentation, threading, memory and filesystem).
4. Keep Windows/Penryn and `main` untouched throughout.

The probe's current workflow remains a permanent low-level smoke test; it should not be mistaken for the future full-game build.


## C++23 toolchain bootstrap — first CI implementation (2026-12-15)

Added an isolated workflow and inputs under `ps4/toolchain/`:

- LLVM libc++/libc++abi Orbis compatibility patch and PS4 header overlay (`ps4-fixinc`), aligned to the public Skate 3 reference implementation.
- `ps4/probe/cxx23.cpp`: small C++23 smoke program using `std::expected`, `std::string`, and `std::vector`.
- `.github/workflows/ps4-cxx23-toolchain.yml`: downloads the pinned OpenOrbis 0.5.4 SDK, checks its SHA-256, fetches LLVM 22.1.8 source, builds static libc++/libc++abi for the Orbis musl environment, then links and converts the C++23 smoke test to a native `eboot.bin`. It publishes the runtime library and smoke eboot as an artifact.

This is an initial CI implementation, not yet a verified C++23 build. Its first Actions run will determine whether the LLVM runtime configuration and SDK integration need adjustment. It is deliberately separate from the successful C probe and all Windows workflows.

## C++23 runtime bootstrap — current CI diagnosis (2026-12-15)

The fourth C++23 workflow run (`49566877904`, commit `e104d0341b5d7e3e07d557d000dd0d1b5233de89`) completed the static `libc++` and `libc++abi` build successfully. The next step, compiling `ps4/probe/cxx23.cpp`, failed because LLVM libc++ selected its Linux locale support but the OpenOrbis headers did not expose GNU locale extensions used by that support layer. The diagnostic included missing `locale_t`, `uselocale`, `vasprintf`, and locale mask constants.

Correction committed as `fe3e5d3e2ed538cf5af1599fdd785994533bb71a`: define `_GNU_SOURCE` (alongside `_BSD_SOURCE`) consistently for the libc++ build and the C++23 smoke compilation. This should expose the musl locale declarations expected by libc++'s Orbis/Linux locale compatibility path; it is a targeted hypothesis to be confirmed by the next CI run, not yet a verified fix.

Run #5: https://github.com/PTVMaxilaster/TheSimpsonsGameRecomp/actions/runs/49567640622. At the time of this update it has started but has not yet reached the compile step.

The C++23 runtime is therefore **partially validated**: static libc++/libc++abi build succeeds for the Orbis target, but the C++23 smoke executable and its `eboot.bin` are not yet verified. No Simpsons game binary or PKG exists at this milestone.
### C++23 smoke run #5 — result and correction

Run #5 (`49567640622`, commit `fe3e5d3e2ed538cf5af1599fdd785994533bb71a`) successfully rebuilt and installed LLVM 22.1.8 static `libc++` and `libc++abi` for the Orbis target. The C++23 source compilation also succeeded. The step then failed when invoking OpenOrbis `create-fself`, which requires the environment variable `OO_PS4_TOOLCHAIN` to point at the toolchain root. The workflow had only exported the internal `OO_SDK` variable.

Correction committed as `e4982284051abd7bc5a1acf84a4cec9e898e80d5`: export `OO_PS4_TOOLCHAIN` to the same discovered SDK root in the workflow environment. Run #6 is automatically triggered: https://github.com/PTVMaxilaster/TheSimpsonsGameRecomp/actions/runs/49568229199.

At this stage the C++23 object file is confirmed to compile, and the static runtime is confirmed to build. The final link and FSELF conversion still need successful completion before the native C++23 `eboot.bin` milestone can be marked complete.
### ReXGlue platform build audit — next implementation boundaries

Inspection of the current CMake graph confirms that Orbis support must be explicit and must not fall through the generic UNIX/Linux branches.

- Root `tools/rexglue-sdk/CMakeLists.txt` currently labels every non-Apple UNIX target as Linux. Add an explicit Orbis branch before generic UNIX detection and define a distinct `REX_PLATFORM`/platform macro.
- `src/core/CMakeLists.txt` selects POSIX sources for all UNIX targets and links `pthread rt dl`; these must be checked against OpenOrbis rather than assumed compatible.
- `src/input/CMakeLists.txt` unconditionally selects SDL input except Windows XInput; PS4 needs an `scePad` implementation and conditional SDL exclusion.
- `src/audio/CMakeLists.txt` compiles SDL audio and links SDL3 plus FFmpeg. A PS4 `sceAudioOut` backend and XMA/FFmpeg compatibility are required.
- `src/ui/CMakeLists.txt` selects GTK3/X11 for the generic non-Windows/non-Android path. Orbis needs a platform surface/window/presenter path based on PS4 video output.
- `src/system/CMakeLists.txt` builds `rexruntime` as `SHARED`; confirm OpenOrbis dynamic-library loading and required packaging before deciding whether PS4 should use a static/object runtime.
- `simpsons/CMakeLists.txt` currently makes a generic executable outside Windows/Android and always adds modkit; a PS4 executable target and platform-specific packaging must be introduced without affecting Windows.
- `simpsons/generated/rexglue.cmake` creates `simpsons_codegen` on every non-Android platform; this needs explicit Orbis consideration once a PS4 preset/toolchain exists.

Implementation sequence: (1) finish and verify the standalone C++23 Orbis smoke eboot; (2) add isolated Orbis platform identity/toolchain/preset; (3) build the smallest compatible ReXGlue core subset to expose actual API gaps; (4) add native pad/audio/video backends; (5) integrate game and content packaging. No Windows/main build files are part of this work.

## C++23 Orbis smoke — verified CI milestone (2026-12-15)

Run #6 completed successfully: https://github.com/PTVMaxilaster/TheSimpsonsGameRecomp/actions/runs/49568229199

The workflow successfully:
- built static LLVM 22.1.8 `libc++` and `libc++abi` for the Orbis target;
- compiled the C++23 smoke source using `std::expected`, `std::string`, and `std::vector`;
- linked the native ELF and converted it to an Orbis `eboot.bin`;
- uploaded artifact `ps4-cxx23-runtime-smoke` (artifact ID `16893344057`).

The artifact archive was downloaded and its contents inspected: `out/eboot.bin` (704,000 bytes) and `work/libcxx-ps4/lib/libc++.a` (3,246,594 bytes) are present. This verifies the CI compile/link/FSELF pipeline for a small C++23 program. It does not establish that the binary boots on hardware, and it is not the Simpsons executable or a PKG.

## First ReXGlue Orbis platform identity change

Commit `d83fc9456a6d3df977ece53dd6fd45f0e35b1e56` adds an explicit `REXGLUE_PLATFORM_ORBIS` CMake option, enabled by default when `CMAKE_SYSTEM_NAME=Orbis`. The platform-selection logic now recognizes Orbis before the generic UNIX/Linux branch, validates x86_64, assigns `REX_PLATFORM=orbis-amd64`, and defines `REX_PLATFORM_ORBIS=1`.

This is only platform identity plumbing. It has not yet been validated by configuring the complete ReXGlue project for Orbis, and it does not imply that the POSIX core, SDL3, graphics, audio, UI, or game targets are PS4-compatible. Next: add a dedicated Orbis toolchain/preset and a CI configure/build probe that isolates the smallest core target, then resolve the first concrete compile/link incompatibility. Windows `main` and the Penryn workflow remain untouched.


## Orbis CMake toolchain and first ReXGlue core gate (2026-12-15)

Added `ps4/toolchain/orbis-llvm22.cmake`. It uses the validated LLVM 22 compiler, the OpenOrbis SDK, the freshly built static libc++ and the PS4 header overlay supplied by CI. It sets the compiler target to `x86_64-pc-freebsd12-elf` and keeps CMake's FreeBSD/POSIX behavior while requiring the explicit `REXGLUE_PLATFORM_ORBIS=ON` project option. This distinction matters: the ABI is FreeBSD-derived, but the target must not be labeled Linux.

Extended `.github/workflows/ps4-cxx23-toolchain.yml` to configure the ReXGlue SDK using that toolchain and build only the `rexcore` object target, with Tracy, perf counters and tests disabled for this first isolation pass. This is the first real attempt to compile a ReXGlue production component for Orbis; it is intentionally not the whole runtime or game.

The new gate has not yet been validated. Its result will expose concrete compiler/header/API incompatibilities in the POSIX core. Do not interpret successful C++23 smoke compilation as proof that ReXGlue core or the game builds. Windows `main` and the Penryn workflow remain untouched.


### First ReXGlue configure failure and isolation fix (2026-12-15)

Run #8 completed the OpenOrbis SDK bootstrap, LLVM 22/libc++ build, and C++23 native smoke compile/link. The ReXGlue configure then stopped in `src/ui/CMakeLists.txt` because the generic FreeBSD/POSIX UI branch requires desktop GTK3 (`gtk+-3.0`), which is not part of the Orbis SDK. This is an expected platform-selection gap, not a compiler or libc++ failure.

Added the opt-in `REXGLUE_BUILD_CORE_ONLY` configure mode to the SDK root CMake file. It keeps the real `rexcore` target and vendored dependency setup, but skips filesystem/UI/input/audio/graphics/system/kernel/codegen/game modules for this first core gate. CI now passes `-DREXGLUE_BUILD_CORE_ONLY=ON`. This does not disable those components in normal builds; the default remains OFF. The next CI run will test whether the core itself configures and compiles for Orbis.


### Orbis core platform macro discovery (2026-12-15)

While the core-only CI gate is being prepared, source inspection found that `include/rex/platform.h` still rejected all operating systems other than Windows, macOS, Android, and GNU/Linux. The CMake platform option alone was therefore insufficient: compilation of the real core would stop at the central platform header. Added explicit `__ORBIS__` / `__PS4__` detection and a default-zero `REX_PLATFORM_ORBIS` macro. The CI path filter now includes ReXGlue platform headers so future changes there rerun the gate.

The POSIX source files are currently guarded for Linux/macOS in several places (notably fibers and signal-based exception handling). They are not being falsely treated as proven Orbis implementations. Once the first compile gate reports its results, these platform-specific facilities will be addressed individually with Orbis-compatible implementations or deliberate feature boundaries.


### POSIX core gate: allow Orbis-specific compilation (2026-12-15)

Source inspection found that `threading_posix.cpp` and `seh_posix.cpp` contained compile-time assertions that accepted only Linux/macOS, even though the selected Orbis toolchain is FreeBSD/POSIX-derived. Updated those guards to admit the explicit `REX_PLATFORM_ORBIS` target. This is only permission to compile the POSIX-compatible implementation; it does not certify every pthread, signal, or FreeBSD API call as compatible.

The PS4 fiber path is now selected separately through `fiber_ps4.cpp`; the generic POSIX fiber implementation remains excluded by its Linux/macOS platform guard. Signal-context exception handling remains a separate unresolved issue: FreeBSD's `ucontext_t` layout differs from Linux's `gregs` layout, so the Linux signal handler must not be enabled for Orbis by simply aliasing Orbis to Linux.

CI run #14 (fiber backend selection) and run #15 (fiber implementation) were still active during this work. The new POSIX guard change triggered run #16: https://github.com/PTVMaxilaster/TheSimpsonsGameRecomp/actions/runs/49571116948 . Next step is to use its actual compiler diagnostics to resolve the next core-only blocker. No full runtime, game executable, or PKG has been produced.

### ReXGlue core gate — CMake workflow correction (2026-12-15)

The first core-only configure attempt did not actually receive `REXGLUE_BUILD_CORE_ONLY=ON`: a missing shell line-continuation character after `-DREXGLUE_ENABLE_TESTS=OFF` caused the option to be executed as a separate shell command. CMake therefore entered the desktop UI module and failed on the unavailable `gtk+-3.0` dependency. This was a workflow syntax error, not an Orbis compiler incompatibility.

Corrected the command continuation in commit `b44500c1d04fd840a6784ac7de82b0aef0be3fd9`. The C++23 runtime build and native smoke `eboot.bin` had passed in the failed run; the corrected run must now validate the actual `rexcore` configure/build.

Source audit also identified Linux-specific assumptions that may surface in the next compile: `threading_posix.cpp` unconditionally includes `sys/eventfd.h` and calls `syscall(SYS_gettid)`, neither of which should be presumed available in Orbis. These will be addressed only against concrete Orbis SDK/compiler diagnostics. The POSIX signal/SEH path remains experimental and is not considered runtime-safe merely because its compile-time platform guard now admits Orbis.

### Orbis threading and core link cleanup (2026-12-15)

A source audit found two Linux-only headers included unconditionally by `threading_posix.cpp` (`sys/eventfd.h` and `sys/syscall.h`) and a Linux-only `SYS_gettid` call in `current_thread_system_id()`. Updated the includes to remain Linux-only and selected Orbis' `pthread_getthreadid_np()` for the current thread ID, following the specific API adaptation present in the Skate 3 ReXGlue patch rather than importing that patch wholesale.

The core target also inherited `pthread rt dl` link libraries from generic UNIX. Added an Orbis-specific branch to rely on the OpenOrbis toolchain's libc/libkernel instead of requesting Linux `rt` and `dl` libraries.

Commits: `b132e081f972789d4f2381ff2f29fe4234f7f7c7` (thread ID) and `5cd77573730deddeeee40564139f2ac982cc2922` (Orbis link libraries). These are source-level compatibility adjustments, not yet compiler-verified; the active run 18 checked out the earlier workflow-fix commit, so it does not include these latest source changes. A subsequent CI run on the updated branch is required before claiming validation.

### Orbis fiber backend selection correction (2026-12-15)

The core CMake source list previously added `fiber_ps4.cpp` in addition to the generic UNIX list, which also contained `fiber_posix.cpp`. Since Orbis is UNIX-like for CMake detection but cannot use the POSIX `ucontext` fiber implementation, this could compile incompatible code and/or duplicate fiber symbols. The source selection now adds exactly one backend: `fiber_ps4.cpp` for Orbis, `fiber_posix.cpp` for other UNIX targets, and the existing Android fiber implementation for Android. Windows remains unchanged.

Commit: `bc08dc6250c71a30189ab29f279defa88f307956`. This fix is awaiting CI compilation; it does not yet validate the experimental PS4 assembly context switch at runtime.


## Orbis core portability pass (December 2026)

The experimental `ps4-port` branch now contains additional source-level adaptations for the ReXGlue POSIX core:

- POSIX source guards in atomic, clock, dynamic-library, socket, string, threading, and SEH files accept the Orbis platform where the implementation is intended to be shared.
- File positioning/truncation in `filesystem_posix.cpp` uses the standard `fseeko`, `ftello`, and `ftruncate` interfaces; mapped-memory and memory file operations use `ftruncate` rather than Linux-specific `ftruncate64`.
- `clock_posix.cpp` selects `CLOCK_MONOTONIC` for Orbis and `CLOCK_MONOTONIC_RAW` for Linux/macOS.
- The C++23 workflow now cancels superseded runs to avoid spending runner time on obsolete commits.

These are compile-compatibility adaptations, not proof that all POSIX behavior is equivalent on Orbis. The Linux-specific `/proc` diagnostics/path discovery still need an Orbis implementation or a safe fallback. The POSIX exception-context handler remains deliberately excluded on Orbis because its Linux `ucontext_t::gregs` assumptions are not valid evidence for FreeBSD-derived Orbis. The core build must pass before any claim of a working ReXGlue runtime; no Simpsons game executable or installable PKG exists yet.


## Progress dashboard (2026-12-15, estimate)

This dashboard separates verified milestones from source changes that are still awaiting CI or hardware validation. Percentages are approximate project-stage estimates, not measured code coverage.

| Stage | Estimated completion | Evidence / remaining gate |
|---|---:|---|
| CI toolchain and native C probe | 100% | OpenOrbis CI produced a native-format probe `eboot.bin`; console launch not tested. |
| Modern C++23 runtime bootstrap | 100% | LLVM 22 libc++/libc++abi and a C++23 smoke `eboot.bin` built and artifact inspected. Hardware launch not tested. |
| ReXGlue Orbis core | 100% (compile gate) | Run #44 built all 38 `rexcore` objects successfully; runtime behavior and full runtime modules remain unvalidated. |
| PS4 runtime backends (pad, audio, video/Vulkan, system) | 0% | Dedicated implementations and integration remain. |
| Simpsons game integration | 0% | No native Simpsons game target or game executable built. |
| PKG packaging and console validation | 0% | No Simpsons PKG; no firmware 14.02 launch/playability test. |

**Overall project estimate: approximately 20% complete / 80% remaining.** This is a conservative stage-weighted estimate: the CI foundations are real and verified, but the core runtime, game, package, and console test are still outstanding. The minimal probe and C++23 smoke are engineering tests, not playable-game milestones.

### Latest active validation

- Latest branch commit: `09c7b8f69b73d13304cd89c8978fa55568481ecc` (Orbis executable and writable-data paths).
- Latest C++23/ReXGlue core workflow: [run #39](https://github.com/PTVMaxilaster/TheSimpsonsGameRecomp/actions/runs/49576153399).
- At the latest status check, run #39 was still installing host build tools; it had not yet configured or compiled `rexcore`.
- The previous run for commit `ae9fe8e` was cancelled by the workflow concurrency rule when the newer branch update arrived. No new successful core build is claimed.

The `rexcore` compile gate has now passed in run #44. Next, implement and compile the PS4-specific input/audio/video/system backends before integrating the Simpsons application.


### Core build diagnostic update (2026-12-15)

Run #39 reached the actual ReXGlue core compilation after successfully rebuilding the Orbis C++23 runtime, compiling the C++23 smoke executable, and configuring ReXGlue as `orbis-amd64`. The core target compiled 28 translation units before stopping in `seh_posix.cpp` because the OpenOrbis signal header's `sigaction` layout does not expose the expected `sa_sigaction` member.

- Confirmed compiled before the failure: `atomic_posix.cpp`, `clock_posix.cpp`, `dynlib_posix.cpp`, `exception_handler_posix.cpp`, `mapped_memory_posix.cpp`, `filesystem_posix.cpp`, `memory_posix.cpp`, and other common core units.
- Corrective commit: `fc7d0470884013b94cd20e0658909c146d8b6ac6`. For Orbis only, it avoids installing the incompatible POSIX signal handler; normal Linux/macOS behavior remains unchanged. This is a build-compatibility fallback, not full PS4 structured-exception support.
- Validation for that correction is run [#40](https://github.com/PTVMaxilaster/TheSimpsonsGameRecomp/actions/runs/49577059302), currently running at the time this note was written.
- The project-wide estimate remains 15% until a complete `rexcore` build is confirmed. The 28 successfully compiled objects are intermediate evidence, not a completed core milestone.


### ReXGlue Orbis core — first complete compile success (2026-12-15)

Run #44 succeeded: https://github.com/PTVMaxilaster/TheSimpsonsGameRecomp/actions/runs/49579272448

- Commit: `7cfa52717b54ce02add6b741881528fa94dbbfa7`.
- LLVM 22.1.8 static `libc++` and `libc++abi` built successfully for Orbis.
- The C++23 smoke executable compiled, linked, and converted to native `eboot.bin`.
- CMake configured ReXGlue as `orbis-amd64`.
- All 38 `rexcore` object compilation steps completed, including `fiber_ps4.cpp` and `threading_posix.cpp`.
- Artifact `ps4-cxx23-runtime-smoke` (ID `16897844171`) was downloaded and inspected. It contains `out/eboot.bin` (704,000 bytes) and `work/libcxx-ps4/lib/libc++.a` (3,246,594 bytes).

This is the first successful complete compile of the isolated ReXGlue core target for Orbis. It does not link the full ReXGlue runtime, does not compile Simpsons game code, and does not establish runtime correctness or console boot. Warnings remain for unused parameters/functions and a redundant lambda capture; no compiler errors blocked the target.

**Next engineering gate:** add PS4-native input (`scePad`) and system/runtime integration, then tackle audio (`sceAudioOut`) and video/Vulkan presentation. The generic desktop UI/SDL path must not be enabled on Orbis. Keep each backend isolated and compile-checked.


### Next backend audit — PS4 controller input (2026-12-15)

The first runtime backend selected for implementation is the native DualShock 4 input path through `scePad`, using the Skate 3 port only as a reference.

Current Simpsons/ReXGlue input architecture findings:

- `src/input/CMakeLists.txt` currently compiles SDL input on every non-Windows target and links SDL3 unconditionally. This must become an explicit Orbis branch; Orbis must not compile or link the desktop SDL driver.
- `input_system.cpp` includes the SDL driver unconditionally and creates it when the `input_backend` cvar is `sdl`. It also adds the keyboard/mouse driver on non-Android targets. The Orbis path needs to instantiate the native PS4 driver and avoid desktop keyboard/mouse setup unless a real PS4 UI/input path is provided.
- The existing `InputDriver` interface in this ReXGlue revision has no `GetStateUi` virtual method. The Skate 3 reference driver declares that method as an override, so its input files cannot be copied verbatim; they must be adapted to this branch's exact interface.
- The reference driver maps Cross/Circle/Square/Triangle to Xbox A/B/X/Y, OPTIONS to Start, touchpad click to Back, analog axes/triggers, and vibration. It uses `sceUserServiceGetInitialUser`, `scePadInit`, `scePadOpen`, `scePadReadState`, `scePadSetVibration`, and `scePadClose`.
- The reference's compact local pad-data struct and manually declared SDK functions need to be checked against the exact OpenOrbis 0.5.4 headers before reuse; matching function names alone is not enough to establish ABI/layout correctness.

Implementation boundary: add the PS4 driver and its conditional CMake/source selection without changing Windows or Linux behavior; adapt the input-system factory to select it on Orbis; compile that target in a dedicated CI gate. Do not begin audio or Vulkan presentation until this controller path compiles cleanly.


### Native Orbis controller backend implementation (2026-12-15)

Implemented in the experimental branch (compile validation pending):

- Added `rex/input/ps4/ps4_input_driver.h` and `src/input/ps4/ps4_input_driver.cpp`.
- Uses the SDK's actual `<orbis/Pad.h>` and `<orbis/UserService.h>` declarations and `OrbisPadData` / `OrbisPadVibeParam` layouts from OpenOrbis 0.5.4.
- Opens the initial user's standard controller with `scePadOpen`; reads buttons, both analog sticks and L2/R2; maps Cross/Circle/Square/Triangle to Xbox A/B/X/Y; maps OPTIONS to Start and touchpad click to Back; sends vibration with `scePadSetVibration`.
- Registers one stable `DualShock 4` device (`ps4:0`) so the existing ReXGlue player-routing system can discover and assign it. Packet numbers change only when the reported gamepad state changes.
- `src/input/CMakeLists.txt` now selects the native Orbis source and excludes SDL3, XInput and desktop keyboard/mouse sources on Orbis. Non-Orbis source selection remains unchanged.
- `input_system.cpp` selects the PS4 backend on Orbis and retains the existing desktop/Android factory branches.
- Added `REXGLUE_BUILD_INPUT_ONLY`, an isolated CMake gate that builds `rexcore` plus `rexinput` without requiring the unfinished PS4 UI/audio/graphics modules.
- CI workflow updated to build both `rexcore` and `rexinput`.

The first CI attempts were cancelled during host-tool installation while the workflow's shell continuation was corrected. No input-backend compile result has been recorded yet. The implementation is not hardware-tested; input behavior, controller reconnection, vibration and menu keystroke behavior remain to be validated.


### UserService lifecycle correction for native input (2026-12-15)

A direct comparison against the OpenOrbis 0.5.4 SDK headers and UserService documentation found a required lifecycle step missing from the first PS4 input implementation: sceUserServiceInitialize() must run before sceUserServiceGetInitialUser(). The SDK declares sceUserServiceInitialize(void*), the already-initialized result as ORBIS_USER_SERVICE_ERROR_ALREADY_INITIALIZED, and sceUserServiceTerminate().

Corrected PS4InputDriver::Setup() to initialize UserService first, accept the documented already-initialized result, obtain and validate the initial user, then initialize Pad and open that user's standard controller. The driver records whether it owns the UserService initialization and only calls sceUserServiceTerminate() when it acquired that ownership; failure paths release the service when appropriate. The destructor closes the Pad handle before terminating an owned UserService instance.

SDK layout verification: OrbisPadData, OrbisPadVibeParam, ORBIS_PAD_PORT_TYPE_STANDARD, and the button masks used by the driver are present in OpenOrbis 0.5.4's orbis/_types/pad.h; scePadReadState, scePadOpen, scePadSetVibration, and scePadClose declarations match the driver calls. sceUserServiceGetInitialUser and sceUserServiceInitialize signatures also match the SDK headers.

Commits: d8cc6136a714d15aff5b939e945babf01804d421 and 546735b392e244bead3e047aeddb73ba64db02c1.

The compile gate has been triggered for commit 546735b (run #53, currently pending at the time of this note). This is still source/compile validation only; no DualShock 4 behavior, vibration, reconnection, or console execution has been tested on hardware.


### Native PS4 audio backend — architecture audit (2026-12-15)

The input compile gate passed in workflow run #53 (commit 546735b392e244bead3e047aeddb73ba64db02c1). The next backend audit examined the current ReXGlue audio pipeline and the PS4 audio implementation in the Skate 3 reference patch.

Current Simpsons/ReXGlue audio contract:

- The guest submits frames containing 6 channels x 256 samples of float audio at 48 kHz (5.1 layout).
- `AudioSystem` owns the XMA decoder and worker thread; concrete audio systems implement `CreateDriver` / `DestroyDriver`.
- `AudioDriver::SubmitFrame` receives a guest-memory frame pointer. The SDL driver copies the frame, queues it, converts 5.1 to stereo or 6-channel output, and returns one semaphore credit when a frame has been consumed.
- The common `audio_system.cpp` still contains SDL3 headers and calls for thread priority, error reporting, delay/timing and Linux/Android helpers. Therefore replacing only the output driver is insufficient: Orbis must compile this common source without pulling SDL3 headers/symbols into its path.
- `src/audio/CMakeLists.txt` currently compiles both SDL system/driver sources and links SDL3 unconditionally. This must be changed to select the PS4 backend on `REXGLUE_PLATFORM_ORBIS OR CMAKE_SYSTEM_NAME STREQUAL "Orbis"`, not a generic `PS4` variable (the current project CMake does not define that variable).

Reference findings from Skate 3's `patches/rexglue-sdk.patch`:

- It adds a `sceAudioOut` driver and an `AudioSystem` wrapper, with a dedicated output thread.
- It requests 48 kHz stereo float output and converts the guest's 5.1 frames using the existing `sequential_6_BE_to_interleaved_2_LE` conversion helper.
- It uses one semaphore release per consumed guest frame to preserve the existing queue-credit contract.
- The reference patch manually declares `sceAudioOut` functions and hardcodes several SDK enum values. These declarations/constants must be checked against the exact OpenOrbis 0.5.4 headers before reuse; the patch is a design reference, not verified drop-in code.
- The reference CMake hunk tests `PS4`, which is not the platform variable used by this branch and must not be copied as-is.

Required implementation sequence:

1. Add an Orbis-specific audio driver/system and select it through the exact Orbis CMake condition; keep SDL3 unchanged for Windows/Linux/Android.
2. Isolate SDL-only calls in `audio_system.cpp` behind platform guards or a platform-neutral helper, preserving existing behavior on desktop.
3. Verify `sceAudioOutInit/Open/Output/Close` signatures, user ID, port type, sample format, buffer length/alignment and error handling against OpenOrbis 0.5.4 headers.
4. Extend the existing Orbis CI compile gate to build the audio object target. Resolve FFmpeg/XMA dependency availability separately; do not disable XMA decoding or claim game audio works merely to get a backend object to compile.
5. Hardware playback, timing, channel mapping, mute and shutdown/drain behavior remain unverified until tested on a PS4.

No audio implementation has been committed yet. The current verified scope remains the Orbis `rexcore` and `rexinput` object compile gate. No full runtime, Simpsons executable, PKG or hardware playback has been produced.


## Audio backend: pre-implementation audit (2026-12-15)

- The Orbis compile gate now passes for `rexcore`, `rexinput`, and `rexaudio_worker` (Actions run #57, commit `bb3141f`). This validates the SDL-independent common audio worker only; it does not yet compile or run a native audio output driver.
- ReXGlue's guest mixer submits 256 samples per frame at 48 kHz, six planar big-endian float channels (5.1). The existing conversion helper `conversion::sequential_6_BE_to_interleaved_2_LE` performs byte swapping and the established stereo fold-down.
- OpenOrbis 0.5.4 declares `sceAudioOutInit`, `sceAudioOutOpen`, `sceAudioOutOutput`, and `sceAudioOutClose` in `<orbis/AudioOut.h>`. The system user ID is `0xFF`, main port type is `0`, float stereo format is `4`; use these SDK declarations/constants instead of Skate 3's hand-written prototypes.
- The PS4 audio output pattern is synchronous/blocking: submit one interleaved buffer; the call blocks until the buffer is accepted/previous queued audio is drained when passed null. A dedicated output thread can therefore pace 256-sample blocks (~5.33 ms at 48 kHz), but the exact OpenOrbis call result and error paths still need handling.
- Skate 3's reference driver is useful for channel conversion and basic port setup, but must not be copied verbatim: it hand-declares SDK APIs, ignores init errors, polls an empty queue without sleeping, ignores output errors, and has incomplete multi-client/lifecycle handling.
- Next implementation should add a PS4 audio driver/system, link the Orbis audio library, select the PS4 factory only on Orbis, retain FFmpeg/XMA, and add a real compile gate for the full audio target. Add bounded queue/condition-variable backpressure, validate every sceAudioOut return, release one semaphore credit per consumed guest frame, and drain/close cleanly.
- No audio hardware test has been performed; no audible output is claimed.


## Audio backend: application factory integration point (2026-12-15)

The concrete backend-selection point has now been located. `Runtime` does not construct SDL directly: `RuntimeConfig::audio_factory` is injected by `rex::ReXApp`. In `tools/rexglue-sdk/src/ui/rex_app.cpp`, `ReXApp::SetupPresentation()` currently assigns:

```cpp
config_.audio_factory = REX_AUDIO_BACKEND(rex::audio::sdl::SDLAudioSystem);
```

It then calls the virtual `OnPreSetup(config_)`. The Simpsons application already derives from `rex::ReXApp` in `simpsons/src/simpsons_app.h`, and exposes the intended override point (currently only shown in its commented customization examples). Therefore the game-specific factory can be selected by implementing `SimpsonsApp::OnPreSetup(rex::RuntimeConfig& config)` and replacing `config.audio_factory` only under `REX_PLATFORM_ORBIS`. This avoids changing the default Windows/Linux/Android factory behavior.

Important build dependency: `rex_app.cpp` currently includes both `<rex/audio/sdl/sdl_audio_system.h>` and the SDL-backed input/graphics headers, and unconditionally names `SDLAudioSystem` before the virtual hook runs. A PS4 build cannot rely solely on the Simpsons override while these SDL headers/symbols remain required by the shared ReXApp translation unit. The eventual Orbis integration must guard the SDL audio include and default factory assignment (or provide an Orbis default factory there), while preserving the desktop branch exactly. The override in Simpsons should remain platform-conditional and should not affect the Windows build.

The actual audio system contract was inspected in `audio_system.h`, `audio_driver.h`, `audio_system.cpp`, and the SDL implementations:

- `AudioSystem::CreateDriver(index, semaphore, out_driver)` creates one output driver per registered guest audio client.
- `AudioDriver::SubmitFrame(uint32_t samples_ptr)` receives the guest physical-memory address; `TranslatePhysical()` is the supported helper for accessing it.
- The system pre-releases `queued_frames_` credits when registering a client. The backend must release exactly one credit after consuming each submitted frame; it must not release a credit merely when enqueueing a frame.
- `AudioSystem::Shutdown()` stops the worker and then destroys each client driver before destroying the semaphores. The native driver's shutdown must unblock/join its output thread and release all queued frame ownership safely.
- The existing conversion helper already implements the established 5.1 planar big-endian float to interleaved stereo little-endian float downmix, including the dialogue/surround gains and soft limiter. Reuse it rather than creating a second channel-mapping implementation.

This resolves the factory-injection question. It does not yet implement or compile a native output driver, and no PS4 audio playback is claimed.


OpenOrbis link-library verification: the official OpenOrbis v0.5.4 SDL2 sample Makefile explicitly links `-lSceAudioOut` (alongside `-lkernel`, `-lSceUserService`, and `-lScePad`). The native backend's link dependency is therefore `SceAudioOut`; do not leave it as an assumed library name. Source: `OpenOrbis/OpenOrbis-PS4-Toolchain`, tag `v0.5.4`, `samples/SDL2/Makefile`. This verifies the SDK sample's linker spelling, not that the current Simpsons CMake target has been linked or that the audio call succeeds on hardware.


## FSELF conversion artifact audit (2026-12-15)

The existing Orbis game ELF from run 49646139183 was passed through OpenOrbis `create-fself` in run 49652135555. The conversion command completed with exit status 0, and the resulting `eboot.bin` was uploaded as artifact 16934515183 (64,397,688 bytes).

Independent inspection of the downloaded artifact confirms:
- ELF64, x86-64, FreeBSD OSABI (9), and Orbis executable type `0xfe10`.
- The output contains Orbis-specific program-header types and dynamic tags; it is not merely the original ELF header with its type byte changed.
- The conversion step resolved the build-time `librexruntime.so` dependency and emitted the FSELF artifact.

This is a successful **FSELF conversion/tooling milestone**, not proof that the executable is a complete or bootable PS4 game. The current repository README explicitly states that game content is not included; the manifest points to an external `extracted/default.xex` game root. The current PS4 porting audit also identifies missing/unfinished PS4-specific ReXGlue integration (including native input, audio, presentation, and OS services). Therefore, do not proceed directly to a purported full-game PKG or claim console compatibility.

Next gate: audit and implement the missing PS4 runtime/application integration, then build a minimal, genuinely native homebrew boot package as a separate hardware-validation step. A full-game PKG must wait until the user supplies their own legally obtained game content and the runtime dependencies/launch path are validated. No PS4 hardware boot test has been performed.

## ReXApp backend wiring audit (2026-12-15)

A follow-up source audit confirms that the previously separate Orbis backend compile gates are connected to the application startup path:

- `src/ui/rex_app.cpp` selects `rex::audio::ps4::PS4AudioSystem` under `REX_PLATFORM_ORBIS`; the SDL audio system remains selected on non-Orbis platforms.
- The same application setup assigns `rex::input::CreateDefaultInputSystem`. In `src/input/input_system.cpp`, the Orbis branch creates `PS4InputDriver` and does not compile/select SDL or desktop keyboard/mouse drivers.
- `src/audio/CMakeLists.txt` defines `rexaudio_orbis` with the native `sceAudioOut` driver and the existing XMA decoder sources; the Orbis target links `SceAudioOut`.
- `src/input/CMakeLists.txt` selects the native PS4 input source and excludes SDL3 from the Orbis input target.
- The Orbis UI source selection avoids GTK/X11/XI, uses the PS4 surface/window/UI-loop sources, and the Vulkan presenter creates `VK_EXT_headless_surface`. The Vulkan instance requests and loads that extension when available.

This closes the source-level factory-selection question for audio and input; it does not prove that either device works on console hardware. The isolated CI gates validate compilation of the core/input/audio objects and the UI/entry-point sources, not a complete linked Vulkan application or successful display presentation.

### Current remaining gates

1. Reproducibly provision and link the PS4 Mesa/RADV + Vulkan loader stack that provides the Orbis WSI implementation. The ReXGlue headless-surface path depends on that WSI to submit frames to VideoOut.
2. Build the complete application against that graphics stack, including the full runtime and generated Simpsons code, then inspect the final ELF/FSELF dependencies.
3. Create a separate minimal hardware-validation package only from a real test executable and valid package metadata; do not label it as the full game.
4. Validate launch, controller input, audio output, and visible presentation on the PS4. None of those hardware behaviors is currently confirmed.
5. Package the full game only after the user's legally obtained game data is supplied and the runtime launch path is validated.

The FSELF artifact from run #5 remains a successful conversion milestone. No additional FSELF conversion is needed until the executable or its dependencies materially change.

### Vulkan integration audit update (2026-12-15)

The current CI UI gate is intentionally isolated: it configures `REXGLUE_BUILD_UI_ONLY=ON` and builds `rexui` plus the PS4 entry-point check. It does **not** configure or compile `src/graphics` and therefore does not validate the actual guest Vulkan GPU backend (`rexgraphics`). The separate core/input/audio gate also omits graphics.

The source tree vendors Volk, Vulkan headers, Vulkan Memory Allocator, SPIRV-Tools, and glslang, and the ReXGlue UI/graphics CMake targets link those dependencies. The current Orbis toolchain workflow does not provision a PS4 Vulkan loader/driver or Mesa/RADV build, and there is no Mesa/RADV provisioning or package script in the repository tree. Therefore the remaining graphics work is larger than simply enabling a CMake option: first establish a compatible Orbis Vulkan loader + RADV/WSI runtime and its deployment layout, then add a compile/link gate for `rexgraphics` and a complete title link against it. Do not claim Vulkan display support is complete based only on the UI surface compile.


### PS4 Vulkan presentation clarification (2026-12-15)

The PS4 presenter maps `VK_EXT_headless_surface` to the PS4 display surface. This is not sufficient with a generic Vulkan implementation: the Vulkan specification defines headless presentation as a no-op with no externally visible result. However, the Orbis-specific Mesa/RADV fork supplies a custom headless WSI that intercepts those presents and submits the resulting buffers through `sceVideoOut`. The Skate 3 PS4 reference documents this exact arrangement. Therefore the existing surface mapping is intentional and has been restored; it is valid only when the application links/loads the Orbis Mesa RADV + WSI implementation, not with a generic headless-surface driver.

The remaining blocker is provisioning and integrating that exact Orbis Mesa/RADV build and its static Vulkan loader/shim into this repository's CI and final application link. The current toolchain workflow still does not provision those components. A successful `rexgraphics` compile validates source/toolchain compatibility only; it cannot validate the driver, WSI, or HDMI output.


### Reusable PS4 Vulkan stack identified (2026-12-15)

A newer shared PS4 porting base, `iHaiDeeZ/ps4-kit`, was inspected at pinned source commit `9c4db0d987978a6f8220df19c1b2b7f4ca25ffb1`. It provides the missing pieces as explicit source/build components:
- Mesa 26.0.8 with the PS4 RADV/GNM patch series in `gpu/mesa-patches/`, built as static libraries by `gpu/build-mesa.sh`.
- A separate VideoOut WSI shim in `gpu/ps4_vk_wsi.cpp` and `gpu/ps4_vk_wsi.h`. It adds `VK_EXT_headless_surface` and `VK_KHR_swapchain` to the statically linked RADV, registers host-visible swapchain images with VideoOut, and queues flips through `sceVideoOut`.
- `ps4_kit_link_mesa(target)` links the RADV static archives, the WSI shim, zlib, `SceVideoOut`, and `SceSystemService`.

This confirms the headless-surface approach is viable only as a custom Orbis WSI integration; the ordinary Vulkan headless behavior remains a no-op. The current ReXGlue Vulkan presenter creates the headless surface but still expects a normal Vulkan loader library. The ps4-kit model instead exposes a statically linked RADV entry point through `ps4kit::vk_get_instance_proc_addr()`. Integration therefore requires (1) pinning/importing ps4-kit source, (2) reproducibly building its Mesa static archives in CI, (3) changing the Orbis Vulkan loader initialization to use the static entry point, and (4) linking the WSI shim and required Orbis libraries into the final title. The kit currently documents Clang/libc++ 21 while this project uses LLVM/libc++ 22, so toolchain compatibility must be proven rather than assumed. No Mesa/RADV runtime or visible output is yet integrated in this repository.
