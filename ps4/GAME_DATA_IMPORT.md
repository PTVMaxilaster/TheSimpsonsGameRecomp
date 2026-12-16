# PS4 game-data import

The PS4 build does not include copyrighted game data. Use your own Xbox 360 copy of *The Simpsons Game*.

## 1. Extract the Xbox 360 disc image on Windows

Download the portable `extract-xiso.exe` from the GitHub Actions artifact named `ps4-xiso-extractor-windows-x64`. It is a standalone x64 executable; no installer or runtime is required.

In PowerShell, run:

```powershell
& ".\extract-xiso.exe" "D:\Games\The Simpsons Game.iso" -d "D:\Games\The Simpsons Game Extracted"
```

Use the actual paths to your ISO and destination folder. After extraction, locate the folder whose top level contains `default.xex`. Keep every other extracted file and folder alongside it.

## 2. Copy the extracted files to the PS4

The current Orbis application configuration uses this game-data directory:

```text
/data/simpsons/game/
```

Using the PS4 FTP service and FileZilla, copy the **contents** of the extracted game folder into that directory. Do not copy the ISO itself, and do not leave an extra enclosing folder between `game/` and `default.xex`.

The resulting layout must look like:

```text
/data/simpsons/game/default.xex
/data/simpsons/game/<the other original game files and folders>
```

Preserve the original directory structure and filenames. The executable checks for `default.xex` at the game-data root and then loads the companion game data through ReXGlue's virtual filesystem.

## 3. Launch

Install the PS4 PKG when it is available, then launch it from the PS4 home screen. The game-data directory is separate from the installed application, so transferring the game files does not require rebuilding the PKG.

No game data is uploaded to this repository or included in the extractor artifact.
