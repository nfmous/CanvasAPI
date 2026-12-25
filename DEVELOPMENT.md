# Developing CanvasAPI

Not part of any download. Three documents are for readers on GitHub: README.md (why, and how to start), AGENTS.md (how to add it to a mod) and docs/DETAILS.md (everything else). CHANGELOG.md says what each version changed. `install/readme.txt` goes in the zip. Say each thing in one of them. Keep anything about tests and builds here.

## Two builds

| | Public | Development |
|---|---|---|
| Command | `build.cmd` | `build.cmd dev` |
| Goes to | `dist` | `.build\dev` |
| Version in `vise.log` | `1.0.1` | `1.0.1-dev` |
| Warnings and "ready" in the log | yes | yes |
| A line for everything that moves, and why | no | yes |
| Its own cost, measured, once a minute | no | yes |
| `full look`: every 10 seconds, whether the quick look at the interface misses anything a full one sees | no | yes |

Everything else is the same code. `build.cmd test` makes both, and the tests' programs.

- In C++, put development features behind `if constexpr (Dev)` (`src/version.h`). They are then not in the public file at all.
- The version is in `src/version.h`, and in the first line of README.md.

## Giving it away

`package.cmd` makes both builds, runs the tests on the **public** one, and writes one file to `release`:

`CanvasAPI-<version>.zip`: the `plugins` and `scripts` folders as they go into `bin`, `readme.txt` on installing, and `License.txt` with the notices the licences ask for. Mod authors use the project itself.

Files go in by a fixed list in `package.ps1`; a new file is left out until it is added there. It stops when a test fails, when README.md is for another version, or when a packed file has a trace of development in it, such as the development log lines or a path of this computer.

## Tests

| | |
|---|---|
| `test\test.ps1` | Everything outside the game: `test\stand_in.hpp` plays VISE, with the real `vise-luau.asi`; `test\parts.cpp` has a function for each part. The development build |
| `test\test.ps1 -Public` | The same for the public build |
| `-Only a,b` / `-NoBuild` | Some parts / without building first |
| `build.cmd layout` | Only the tests of the layout and of the look at the interface. The latter (`test\ui_test.cpp`) compares it with the full look used until 0.3.1 (`test\ui_reference.hpp`) on 20000 random changes, and times both |

Copy `vise-luau.asi` from a VISE installation to `.build\bin\plugins`, or give the folder above `plugins` as `-Bin`. With a menu hub (`!!OneBind.asi`) beside it, the parts ending in `+hub` run too (`+oldhub` with its earlier name, `!ModHub.asi`).

**Covered outside the game:** new things not drawn at a taken place for even one frame, both ways of stacking, growing and shrinking, second column, hiding, messages, mods that load before and after the host, a host file with another name, mods with the two lines and no file with and without CanvasAPI, a script reloaded and removed, notices against a copy of the game's data layout, two mods in the corner of the button prompts, recognising mods with and without a menu hub, menus and moving things left alone, making way for open settings panels, the price of a look after a long session with freed memory, large backgrounds not chasing their own element, hitches and ticks that stand still, an open menu at 5 frames a second, unusual keys and settings, hundreds of messages with a new key each, the menu, saving while messages keep coming, drawing and ticks on two threads, 3000 random screens without overlap.

**Seen in the game, up to 0.3.2:** the quick look at the interface missing nothing in 12 comparisons, stacking, messages, making way for notices without bouncing, arranging a panel that knows nothing of CanvasAPI, a plugin asking for its place, and saving while messages keep coming.

**The phone** fills the middle of the screen, so nothing makes way for it. The script that was meant to report its place never worked and was removed in 0.3.1.

**Learnt from the game:** up to 0.4.0 a look at the interface went from 0.13 ms to 15 ms in one session, because containers the game had freed were remembered and read again. Watch `per look at the game` in `vise.log` over a long run.

**Not yet in the game:** that fix, making way for open panels, the pause menu, a changed order or corner after a restart, the controller in the menu, whether every recognised mod looks right when moved, screens that are not 16:9.

## Files

| | |
|---|---|
| `src/layout.hpp` | Decides the places. No Windows or VISE in it |
| `src/host.cpp` | `!!!CanvasAPI.asi`: settings, events, direct calls |
| `src/capture.hpp` | Mods that do not ask |
| `src/ui.hpp` | Reads the game's interface |
| `src/menu.cpp` | `CanvasAPI.asi`: the menu, and `canvasapi_place` for mods without a header |
| `client/` | What mod authors use |
| `install/` | The text that goes in the zip |
| `demo/` | The examples, also used by the tests. `HudShowcase.luau` is for taking screenshots |
| `docs/images/` | The pictures of the README |

Building needs Visual Studio's C++ tools and the VISE SDK headers (`vise.h`), in `.build\sdk` or the folder named by `VISE_SDK`.

C++ is formatted by `.clang-format`, except `src/bridge.h`, which stays as VISE has it.
