# BlokkEditor: Dear ImGui (docking) + rlImGui front-end for the engine.
# Fetched at configure time (needs internet once). Pin the tags below if a newer ImGui breaks rlImGui.
include(FetchContent)

set(BLOKK_IMGUI_TAG   "docking" CACHE STRING "Dear ImGui git tag/branch (must be a docking build)")
set(BLOKK_RLIMGUI_TAG "main"    CACHE STRING "rlImGui git tag/branch")

FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        ${BLOKK_IMGUI_TAG}
    GIT_SHALLOW    TRUE)
FetchContent_Declare(rlimgui
    GIT_REPOSITORY https://github.com/raylib-extras/rlImGui.git
    GIT_TAG        ${BLOKK_RLIMGUI_TAG}
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  _no_cmake_) # only download; we compile rlImGui.cpp ourselves
FetchContent_MakeAvailable(imgui rlimgui)

add_library(blokk_imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp)
target_include_directories(blokk_imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/misc/cpp)

add_library(blokk_rlimgui STATIC ${rlimgui_SOURCE_DIR}/rlImGui.cpp)
target_include_directories(blokk_rlimgui PUBLIC ${rlimgui_SOURCE_DIR})
target_compile_definitions(blokk_rlimgui PUBLIC NO_FONT_AWESOME) # the editor draws its own icons
target_link_libraries(blokk_rlimgui PUBLIC blokk_imgui raylib)

file(GLOB_RECURSE BLOKK_EDITOR_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_executable(BlokkEditor ${BLOKK_EDITOR_SOURCES})
target_include_directories(BlokkEditor PRIVATE src)
target_compile_features(BlokkEditor PRIVATE cxx_std_20)
target_compile_definitions(BlokkEditor PRIVATE IMGUI_DEFINE_MATH_OPERATORS NO_FONT_AWESOME)
target_link_libraries(BlokkEditor PRIVATE BlokkLite blokk_rlimgui blokk_imgui)
if (MSVC)
    target_compile_options(BlokkEditor PRIVATE /utf-8 /W3)
endif()
