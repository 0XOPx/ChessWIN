# chess for windows

a native chess application for windows, written in c++20 with cmake and the win32 api.

## features

- native windows desktop interface
- click-to-move chessboard
- legal move validation
- check and checkmate detection
- castling and en passant
- automatic queen promotion
- play against a simple minimax computer opponent
- restart the game at any time
- no external gui dependencies

## requirements

- windows 10 or newer
- cmake 3.20 or newer
- a c++20 compiler such as visual studio 2022

## build

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

the executable is created in `build/Release/chess for windows.exe`.

## controls

- click one of your pieces to select it
- click a highlighted square to move
- click another friendly piece to change selection
- use the new game button to restart

you play as white. the computer plays as black.

## license

see [LICENSE](LICENSE).
