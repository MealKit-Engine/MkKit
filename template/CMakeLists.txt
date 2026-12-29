# __Name__: a MealKit suite tool on MkKit (SDL3 + SDL_Renderer + Dear ImGui).
#   build.bat                 (Windows: vcvars64 + Ninja, build\windows\bin\__Name__.exe, including tests)
#   cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build/linux && ctest --test-dir build/linux   (build/<os>: windows, linux, macos)
#   cmake --install build --prefix "%LOCALAPPDATA%\MealKit\tools\__name__"   (the editor's [Tools] menu finds it there)
cmake_minimum_required(VERSION 3.25)
project(__name__ VERSION 0.1.0 LANGUAGES C CXX)

# Tool contract (MealKit-Contract, copied into third_party/mkcontract with that repo's tools/vendor.ps1)
set(MKCONTRACT_BUILD_TESTS OFF)
add_subdirectory(third_party/mkcontract)

# SDL3 (static, without tests/examples)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/SDL EXCLUDE_FROM_ALL)

set(imgui_dir ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui)
add_library(__name___imgui STATIC
    ${imgui_dir}/imgui.cpp ${imgui_dir}/imgui_draw.cpp ${imgui_dir}/imgui_tables.cpp ${imgui_dir}/imgui_widgets.cpp
    ${imgui_dir}/backends/imgui_impl_sdl3.cpp ${imgui_dir}/backends/imgui_impl_sdlrenderer3.cpp)
target_include_directories(__name___imgui PUBLIC ${imgui_dir} ${imgui_dir}/backends)
target_link_libraries(__name___imgui PUBLIC SDL3::SDL3-static)
if(MSVC)
    target_compile_options(__name___imgui PRIVATE /utf-8)
endif()

# Tool kit (MkKit, copied into third_party/mkkit with that repo's tools/vendor.ps1): look, widgets, commands, window shell
set(MKKIT_IMGUI_TARGET __name___imgui)
set(MKKIT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mkkit" CACHE PATH "MkKit sources (a checkout while working on both)")
add_subdirectory(${MKKIT_DIR} ${CMAKE_CURRENT_BINARY_DIR}/mkkit)

add_executable(__Name__ WIN32 tool/main.cpp tool/App.h tool/App.cpp tool/Strings.h)
target_link_libraries(__Name__ PRIVATE __name___imgui mkkit_sdl_app SDL3::SDL3-static)
target_compile_definitions(__Name__ PRIVATE __NAME___VERSION="${PROJECT_VERSION}")
set_target_properties(__Name__ PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
foreach(config Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER ${config} upper)
    set_target_properties(__Name__ PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${upper} ${CMAKE_BINARY_DIR}/bin)
endforeach()

# Manifest next to the program (MealKit tool contract). exe is written without an extension, .exe is appended on Windows
set(__NAME___VERSION ${PROJECT_VERSION})
configure_file(tool/mealkit-tool.txt ${CMAKE_BINARY_DIR}/bin/mealkit-tool.txt @ONLY)
if(WIN32)
    file(READ ${CMAKE_BINARY_DIR}/bin/mealkit-tool.txt manifest)
    string(REPLACE "exe __Name__\n" "exe __Name__.exe\n" manifest "${manifest}")
    file(WRITE ${CMAKE_BINARY_DIR}/bin/mealkit-tool.txt "${manifest}")
endif()
install(TARGETS __Name__ RUNTIME DESTINATION .)
# Icon font (engine docs/TOOL_DESIGN.md section 2): read from beside the executable, so it is copied there and installed with it
add_custom_command(TARGET __Name__ POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fluent-icons/FluentSystemIcons-Regular.ttf $<TARGET_FILE_DIR:__Name__>)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fluent-icons/FluentSystemIcons-Regular.ttf DESTINATION .)
# UI font (Pretendard), read from beside the icon font
add_custom_command(TARGET __Name__ POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/pretendard/Pretendard-Regular.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/pretendard/Pretendard-SemiBold.ttf $<TARGET_FILE_DIR:__Name__>)
install(FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/pretendard/Pretendard-Regular.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/pretendard/Pretendard-SemiBold.ttf DESTINATION .)
install(FILES ${CMAKE_BINARY_DIR}/bin/mealkit-tool.txt DESTINATION .)
# Language files (strings/<code>.txt), read from beside the executable
mkkit_app_strings(__Name__ strings)

# Every tr() text of the app has its line in every language file (engine docs/TOOL_DESIGN.md section 4)
enable_testing()
add_executable(__name___strings_test tests/StringsTest.cpp)
target_link_libraries(__name___strings_test PRIVATE mkkit_strings)
target_compile_definitions(__name___strings_test PRIVATE TOOL_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tool" STRINGS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/strings")
add_test(NAME __name___strings_test COMMAND __name___strings_test)
# The window as approved in tests/window (MkKit README "Pictures of a tool's window"). Make the first: MKKIT_GOLDEN_UPDATE=1 ctest -R window
# mkkit_golden_test(__name___window __Name__ tests/window/dark.png ARGS --frames 30 --size 1000x700)

foreach(target __Name__ __name___strings_test)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus)
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endforeach()
