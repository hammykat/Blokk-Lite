# BlokkEditor: Dear ImGui (docking) + its official SDL2 / SDL_Renderer backends.
# Dear ImGui is fetched at configure time (needs internet once). rlImGui is gone along with raylib; the editor now
# shares the engine's own SDL_Renderer, so Play mode and the Scene/Game views use the exact same GPU context.
include(FetchContent)

set(BLOKK_IMGUI_TAG "docking" CACHE STRING "Dear ImGui git tag/branch (must be a docking build)")

FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        ${BLOKK_IMGUI_TAG}
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(imgui)

find_package(ZLIB REQUIRED) # the editor writes sample-project PNGs directly with zlib (no stb_image_write needed)

add_library(blokk_imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl2.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer2.cpp)
target_include_directories(blokk_imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/misc/cpp ${imgui_SOURCE_DIR}/backends)
target_link_libraries(blokk_imgui PUBLIC SDL2::SDL2)

file(GLOB_RECURSE BLOKK_EDITOR_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_executable(BlokkEditor ${BLOKK_EDITOR_SOURCES})
target_include_directories(BlokkEditor PRIVATE src)
target_compile_features(BlokkEditor PRIVATE cxx_std_20)
target_compile_definitions(BlokkEditor PRIVATE IMGUI_DEFINE_MATH_OPERATORS)
target_link_libraries(BlokkEditor PRIVATE BlokkLite blokk_imgui ZLIB::ZLIB)
if (MSVC)
    target_compile_options(BlokkEditor PRIVATE /utf-8 /W3)
endif()
