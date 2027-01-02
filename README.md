# MkKit

The shared tool kit of the MealKit Engine suite: the look, widgets, language and window shell that MkQA, MkAudio, MkUI, MkRender, MkFx, MkManager
and the engine editor use, so they behave as one product. The rules it implements are the engine's `docs/TOOL_DESIGN.md`.

## What's in it

| Header (`include/mkkit/`) | Contents |
|---|---|
| `Tokens.h`, `Style.h` | colors of the dark, light and high contrast themes, shape and type ramp; `applyStyle` for work and occasional screens. Draw with `mkkit::gray(n)`, `accent()`, `warning()` ..., never with the numbers: they follow the theme |
| `Appearance.h`, `Settings.h` | the user's theme, size of everything and of text, kept for the whole suite and followed while a program is open; `sharedSettings` (their rows) and the Settings window (Ctrl+,) every `Shell` has, with room for the app's own pages |
| `AssetPicker.h`, `Thumbnails.h` | a project's assets with folders, search and pictures or a table: as a panel (`draw`), a popup, or `assetField` with a pick button; pictures are read on another thread |
| `AssetDrag.h` | an asset dragged from one program of the suite to another arrives there as a dropped file |
| `Table.h` | `BigTable`, `BigTree`: sorting, selection and only the rows in sight drawn, for 100,000 rows |
| `FileDialog.h` | the system's file and folder dialogs, the answer in the next frame (`mkkit`) |
| `Fonts.h` | one list of system fonts per OS, Korean and icon font merged, regular and semibold |
| `Controls.h` | `checkbox`, `radioButton`, `iconButton` and `nameTooltip` (name, the command's shortcut, what it does or why it is off), `actionButton`, `searchField`, `emptyState`, `panelTitle`, the language icon, dialog keys |
| `Form.h`, `ColorPicker.h` | form rows (controls at most 340 px wide, below their name in a narrow panel), sections that fold (`foldSection`), text and button rows that fit a narrow panel (`fitText`, `sameLineIfFits`), filled sliders, pills; color field with OKLab/OKLCH rows (`mktool::`) |
| `Strings.h`, `Language.h`, `StringsTest.h` | `tr()`/`trf()` over the language files beside the program, the suite language setting (the system's language at the first start), the missing-line test |
| `Commands.h`, `Palette.h`, `Shell.h` | the command table behind menus, shortcuts, the command palette (Ctrl+P) and the shortcuts list (F1); `Shell` is all of it for a tool, with saved layouts (`viewItems`) and the Help menu, which opens the manual at the panel in use (`help`) |
| `Dock.h` | `DockArea` (`Shell::dock`): the dock space, with any panel maximized by its tab, Shift+Space or the menu; panels the user can close and open again (`panel`, `show`, `Shell::panelItems`) |
| `List.h` | `listRow`: the picture, name, second line and state row of every list; `rowText` for a row that draws itself |
| `Projects.h`, `ProjectIcons.h` | `ProjectPicker`: the start screen, the project menu in the menu bar and "Open in"; the icons as SDL_Renderer textures (`mkkit_sdl_app`) |
| `Launch.h` | `launch`: starts another program (`mkkit`) |
| `Jobs.h` | background jobs (`mkkit_jobs`, no window): `runProgram` (with a time limit) and `Jobs` with progress in bytes, stopping, a queue and the last finished jobs with their output; what a program that runs as a job prints and watches (`MKJOB`, `MKKIT_JOB`) |
| `StatusBar.h`, `Dialogs.h` | the bottom line of a work screen (unsaved, problems, what is selected); the one "Save the changes?" question, and "Recover the changes?" after a crash |
| `AssetRename.h` | `AssetRename`: the window that lists where an asset is used and renames it in all these places (mkcontract `References.h`) |
| `Recovery.h` | `Recovery`: keeps unsaved documents in the user's folder every 10 s and finds what a crashed session left (no window) |
| `Crash.h`, `CrashNotice.h` | a crash report of the tool itself: what was open, the log and the stack, kept on this computer; the next start says so and MkQA opens it (`mkkit_sdl_app` sets it up, a tool with its own window loop calls `installCrashReports`) |
| `HistoryPanel.h`, `TextChange.h` | the undo history as a panel, a click goes to that step; `describeTextChange` names a step from the text before and after it |
| `Curve.h`, `Gradient.h`, `KeyPoints.h` | `curveEditor` (points, one or two lines, a shape per part) and `gradientBar`: keys are added, dragged and removed the same way in both |
| `Timeline.h` | `TimeArea`: ruler, playhead, snapping and the grips of a timeline whose rows the tool draws; `keyMark` |
| `PropertyGrid.h` | `propertyRow`: one value of one or several objects, shows where they differ and goes back to the default |
| `GraphView.h`, `GraphLayout.h` | a graph to read and wire up, without another library: boxes with rows of text, zoom, a small map, lines pulled from dots, a glow for what runs, an automatic layout |
| `NodeCanvas.h` | a node graph on imnodes: pins, links, adding from a search, minimap, positions (`mkkit_nodes`) |
| `GraphLayout.h` | `layoutGraph`: places the boxes of a graph in columns from left to right, cycles allowed (no window) |
| `Status.h`, `UndoStack.h` | notices (a toast on work screens, a strip on occasional ones), the turning arc of a job, its progress and [Stop]; snapshot undo with a name per step |
| `FuzzyMatch.h`, `KitText.h` | the palette's matching (gaps, Korean initial consonants); the kit's own text (`strings/`) |
| `IdleLoop.h` | the window rests: 10 frames a second once nothing changes (`SdlAppHooks::still` says when an app allows it), 30 at most without the focus, back at once on input |
| `AppFrame.h`, `SdlApp.h`, `Caption.h` | `--frames --capture --size <w>x<h> --ui-scale <percent> --theme <name> --text-size <percent> --lang --select --command --palette`, `--click x,y` and `--press <key>` for screen checks of menus and dialogs (`AppFrame.h`), the ImGui context, the SDL_Renderer window loop with the user's theme and sizes on each monitor (`updateLook`), a title bar to match, app icon on the window (`SdlAppDesc::iconPng`, `setWindowIcon`; embed the PNG with `mkkit_embed_file`) |

## Using it

Copy a tag into the consumer and add it after the targets it needs:

```bash
pwsh -NoProfile -File tools/vendor.ps1 -To ../MkQA/third_party/mkkit -Ref v0.12.0
```

```cmake
set(MKKIT_IMGUI_TARGET mytool_imgui)   # the host's Dear ImGui library; leave unset for mkkit_strings only
set(MKKIT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mkkit" CACHE PATH "MkKit sources (a checkout while working on both)")
add_subdirectory(${MKKIT_DIR} ${CMAKE_CURRENT_BINARY_DIR}/mkkit)
```

Link `mkkit` (and `mkkit_sdl_app` when the app draws with SDL_Renderer; `mytool_imgui` then holds
`imgui_impl_sdlrenderer3.cpp`), `mkkit_core` in a host without SDL (the engine editor, with `MKKIT_LIBRARY_TYPE OBJECT`),
or only `mkkit_strings` in data libraries and tests. `mkkit_jobs` is on its own: link it where programs are run.
`mkkit_nodes` exists only when the host sets `MKKIT_IMNODES_DIR` to its imnodes folder.

## Pictures of a tool's window

```cmake
mkkit_golden_test(mkfx_window MkFx tests/window/dark.png ARGS --project ../data/demo --frames 40 --size 1200x760)
```

runs the tool without a screen and compares its window with the approved picture (`cmake/Golden.cmake`). After a change that is meant to show:
`MKKIT_GOLDEN_UPDATE=1 ctest --test-dir build/linux -R window`, look at the pictures, commit them. Add one for each screen worth keeping, in more than
one theme. A tool on `runSdlApp` needs nothing else; what changes by itself is held still while `mkkit::goldenRun()` is true.

## Languages

English is in the code; every other language is a file `strings/<code>.txt` of the app and one of the kit (`strings/` here), read at start:

```
#name = 한국어
Save = 저장
%d files = 파일 %d개
```

```cmake
mkkit_app_strings(MkFoo strings)   # copies the app's and the kit's files beside the program and installs them
```

To add a language, copy both `ko.txt` files to the new code (`ja.txt`, `pt-BR.txt`) and translate the right side; no code names
the languages. The strings test (`StringsTest.h`) lists missing lines and lines with other printf formats. A language pack
MkManager installed (`<user folder>/languages/<code>.txt`, the same format) adds its language to the editor and every tool, and
fills lines an app's own file lacks. Only `ko.txt` has to have every line: the other languages are machine translations that
may lag (a missing line shows in English), listed by the engine's `tools/translation_status.ps1`. Fonts cover Latin and
Hangul; Japanese and Chinese come from the system's fonts (`Fonts.cpp`), the language's own forms first.

## Commands

An app's actions are one table (`mkkit::Command`: English name for `tr()`, shortcut, enabled, run). Menus call
`commands.menuItem(name)`, the palette and the shortcuts list read the same table, and the user's own keys are kept in
`shortcuts.txt`. App code never calls `ImGui::IsKeyPressed` for a shortcut; dialog keys are `confirmPressed()`,
`cancelPressed()` and `digitPressed()`. The suite's shortcuts are in `mkkit::keys`.

The copy carries `MANIFEST.txt`; the host's `ctest` runs `mkkit_vendor_test`, which fails if a file in it was edited,
added or removed.

## All consumers at once

```bash
pwsh -NoProfile -File tools/bump_mkkit.ps1 -Ref v0.12.0 -Capture /tmp/mkkit-screens
```

Copies the tag into every sibling consumer (the engine through its `tools/update_mkkit.ps1`), builds and tests each, and
says which first screens changed. It commits nothing.

## A new tool

```bash
pwsh -NoProfile -File tools/new_tool.ps1 -Name MkAnim -To ../MkAnim
```

Makes a buildable tool from `template/` that already follows the checklist of `docs/TOOL_DESIGN.md` section 6.

Its app icon comes from the engine's `tools/make_suite_icons.py` (add a color and a symbol there, TOOL_DESIGN section 5), which writes
`tool/res/<Name>.ico` and `.png`. Then add the `.rc` for Windows, `mkkit_embed_file(<Name> tool/res/<Name>.png kAppIconPng)` and
`.iconPng = kAppIconPng, .iconPngSize = sizeof(kAppIconPng)` in `runSdlApp`, as MkFx does.

While changing the kit and a tool together, configure the tool with `-DMKKIT_DIR=<checkout>`. Don't edit a vendored copy.

## Versions the host provides

MkKit brings no third-party code to a tool (its own tests have theirs in `tests/third_party`, so a checkout of MkKit and MealKit-Contract builds them). The host's copies must be at these versions (all consumers move together):

| Library | Version |
|---|---|
| SDL | 3.4.18 |
| Dear ImGui (docking) | 1.92.9b |
| mkcontract | 0.13.0 or later (`Project.h`); 0.19.0 for `AssetRename.h` |
