# Parts that can be taken to another project

Each is a folder under `libs/` that knows nothing of this game, has its own `CMakeLists.txt`,
licence (MIT) and README with the way to use it. To take one, copy the folder, `add_subdirectory()`
it and link it. They are meant to stay so: nothing of the game goes into them.

| Folder | What | Needs | Read |
|---|---|---|---|
| `libs/retrofx` | Screen filters (shaders): CRT and its masks, scanlines, LCD, composite, phosphor persistence, curved screen and others, a chain the player orders, settings as one line of text; effects a game starts by itself (`vhs`). | SDL 3.4; C++20. The list of filters alone (`retrofx_chain`) needs no SDL. | [README](../../libs/retrofx/README.md) |
| `libs/rewindfx` | Hold to rewind: history of states, sound played backwards. | C++20 only. The VHS picture is retrofx's. | [README](../../libs/rewindfx/README.md) |

## Taking the rewind with its picture
Copy `libs/rewindfx` and `libs/retrofx`, then follow `libs/rewindfx/README.md`. For the picture
alone, `libs/retrofx` is enough.

## To check after copying
- The licence files travel with the folders.
- `retrofx` keeps its compiled shaders in `generated/shaders.hpp`: no shader compiler is needed
  unless a shader changes (`tools/compile_shaders.py`, with Microsoft's DXC).
- Filters and effects need the renderer made with SDL's `gpu` driver.
- `rewindfx` has its tests in this repository, in `tests/unit/app_test.cpp` (the tape, and the
  history through `gd::Rewind`): take the cases along.
