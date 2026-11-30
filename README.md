# MkKit

The shared tool kit of the MealKit suite: the look, widgets, language and window shell that MkQA, MkAudio, MkUI, MkRender, MealKit Manager
(and later the editor) use, so they behave as one product. The rules it implements are the engine's `docs/TOOL_DESIGN.md`.

## Using it

Copy a tag into the consumer and add it after the targets it needs:

```bash
pwsh -NoProfile -File tools/vendor.ps1 -To ../MkQA/third_party/mkkit -Ref v0.1.0
```

```cmake
set(MKKIT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mkkit" CACHE PATH "MkKit sources (a checkout while working on both)")
add_subdirectory(${MKKIT_DIR} ${CMAKE_CURRENT_BINARY_DIR}/mkkit)
```

While changing the kit and a tool together, configure the tool with `-DMKKIT_DIR=<checkout>`. Don't edit a vendored copy.

## Versions the host provides

MkKit brings no third-party code. The host's copies must be at these versions (all consumers move together):

| Library | Version |
|---|---|
| SDL | 3.4.18 |
| Dear ImGui (docking) | 1.92.9b |
| mkcontract | 0.5.0 or later |
