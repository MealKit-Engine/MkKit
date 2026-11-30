# MkKit

The shared tool kit of the MealKit suite: the look, widgets, language and window shell that MkQA, MkAudio, MkUI, MkRender, MealKit Manager
(and later the editor) use, so they behave as one product. The rules it implements are the engine's `docs/TOOL_DESIGN.md`.

## What's in it

| Header (`include/mkkit/`) | Contents |
|---|---|
| `Tokens.h`, `Style.h` | colors, shape and type ramp; `applyStyle` for work and occasional screens |
| `Fonts.h` | one list of system fonts per OS, Korean and icon font merged, regular and semibold |
| `Controls.h` | `checkbox`, `radioButton`, `iconButton`, `panelTitle`, the language icon |
| `Form.h`, `ColorPicker.h` | form rows, filled sliders, pills; color field with OKLab/OKLCH rows (`mktool::`) |
| `Strings.h`, `Language.h`, `StringsTest.h` | `tr()`/`trf()` over an app's Korean table, the suite language setting, the missing-line test |
| `AppFrame.h`, `SdlApp.h`, `Caption.h` | `--frames --capture --lang --select`, the ImGui context, the SDL_Renderer window loop, dark title bar |

## Using it

Copy a tag into the consumer and add it after the targets it needs:

```bash
pwsh -NoProfile -File tools/vendor.ps1 -To ../MkQA/third_party/mkkit -Ref v0.2.0
```

```cmake
set(MKKIT_IMGUI_TARGET mytool_imgui)   # the host's Dear ImGui library; leave unset for mkkit_strings only
set(MKKIT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mkkit" CACHE PATH "MkKit sources (a checkout while working on both)")
add_subdirectory(${MKKIT_DIR} ${CMAKE_CURRENT_BINARY_DIR}/mkkit)
```

Link `mkkit` (and `mkkit_sdl_app` when the app draws with SDL_Renderer; `mytool_imgui` then holds
`imgui_impl_sdlrenderer3.cpp`), or only `mkkit_strings` in data libraries and tests.

While changing the kit and a tool together, configure the tool with `-DMKKIT_DIR=<checkout>`. Don't edit a vendored copy.

## Versions the host provides

MkKit brings no third-party code. The host's copies must be at these versions (all consumers move together):

| Library | Version |
|---|---|
| SDL | 3.4.18 |
| Dear ImGui (docking) | 1.92.9b |
| mkcontract | 0.5.0 or later |
