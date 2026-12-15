# chess for windows

a native chess application for windows and linux, written in c++20.

## features

- native windows desktop interface using the win32 api
- native linux desktop interface using sdl2
- click-to-move chessboard
- legal move validation
- check and checkmate detection
- automatic queen promotion
- local two-player mode on Linux
- restart the game

The Windows version additionally includes castling, en passant, and a computer opponent. The Linux client currently supports standard piece movement and local two-player games.

## requirements

### windows
- windows 10 or newer
- cmake 3.20 or newer
- a c++20 compiler such as visual studio 2022

### linux
- a desktop environment supported by sdl2
- cmake 3.20 or newer
- a c++20 compiler
- sdl2 development package

on debian or ubuntu:

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libsdl2-dev libsdl2-ttf-dev fonts-dejavu-core
```

## build

### windows

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

the executable is created in `build/Release/chess for windows.exe`.

### linux

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/chess-for-linux
```

## controls

- click one of your pieces to select it
- click a highlighted square to move
- click another friendly piece to change selection
- click the new game area at the top-right to restart
- press escape to quit

## releases

creating and pushing a version tag beginning with `v` builds both platforms and attaches their archives to the matching GitHub Release.

## license

see [LICENSE](LICENSE).
