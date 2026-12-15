# chess for windows

a native chess application for windows and linux, written in c++20.

## features

- native windows desktop interface using the win32 api
- native linux desktop interface using sdl2 and sdl2_ttf
- click-to-move chessboard with legal-move highlighting
- legal move validation and check detection
- checkmate and stalemate detection
- castling on both sides
- en passant captures
- automatic queen promotion
- computer opponent with minimax search
- local two-player mode
- restart the game and switch between computer and local play

Both platform versions support the same chess rules and game modes.

## requirements

### windows

- windows 10 or newer
- cmake 3.20 or newer
- a c++20 compiler such as visual studio 2022

### linux

- a desktop environment supported by sdl2
- cmake 3.20 or newer
- a c++20 compiler
- sdl2 and sdl2_ttf development packages
- DejaVu Sans for interface text
- Noto Sans Symbols 2 for chess pieces

on debian or ubuntu:

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libsdl2-dev libsdl2-ttf-dev fonts-dejavu-core fonts-noto-core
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
- use the top-right button to start a new game
- use the top-right mode button to switch between the computer opponent and local two-player mode
- press escape to quit

## releases

creating and pushing a version tag beginning with `v` builds both platforms and attaches their archives to the matching GitHub Release. Linux releases are distributed as `.tar.gz` archives and Windows releases as `.zip` archives.

## license

see [LICENSE](LICENSE).
