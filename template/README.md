# __Name__

A MealKit suite tool (C++20, SDL3 + SDL_Renderer + Dear ImGui) made from MkKit's template: it looks and behaves like the editor
(engine `docs/TOOL_DESIGN.md`).

## Build

```sh
cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release   # Windows: build.bat
cmake --build build/linux && ctest --test-dir build/linux
build/linux/bin/__Name__
```

Every action is in one command table: Ctrl+P opens the command palette, F1 lists the shortcuts (click one to change it; kept
in `shortcuts.txt` in the app's folder), and `--command <name>` / `--palette <text>` drive them from the command line.
`--frames N --capture shot.png` (`--lang en`) takes a screenshot.

## Third-party

SDL3 (zlib), Dear ImGui (MIT), Fluent UI System Icons (MIT), Pretendard (OFL-1.1), mkcontract (MIT) and MkKit (MIT) in `third_party/`. Change MkKit
in its own repository, tag, and copy the tag in with its `tools/vendor.ps1 -To third_party/mkkit`; don't edit the copy.
