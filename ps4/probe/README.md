# PS4 native probe

This directory contains a deliberately tiny native PS4 executable used to validate the OpenOrbis
build environment independently of ReXGlue and the game.

- `main.c`: minimal Orbis entry point using `sceKernelUsleep`.
- Workflow: `.github/workflows/ps4-toolchain-probe.yml`.
- Output: GitHub Actions artifact `ps4-native-eboot-probe` containing `eboot.bin`.

This is **not** The Simpsons Game, not a PKG, and not evidence of runtime/game compatibility.
It only establishes whether GitHub Actions can compile and convert a minimal native PS4 ELF
using OpenOrbis 0.5.4. A real installable PKG and a console boot test are later milestones.
