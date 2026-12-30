cmake_minimum_required(VERSION 3.15)
project(BlokkMario LANGUAGES CXX)

# A small Mario-style platformer built entirely on the public BlokkLite API (no engine internals touched), proving
# the engine is enough on its own to build a real game: a player with run/jump, patrolling enemies you can stomp,
# coins, a goal flag, scrolling parallax, tile-based level geometry and sound.
add_executable(BlokkMario src/main.cpp)
target_compile_features(BlokkMario PRIVATE cxx_std_20)

add_subdirectory(../.. Blokk-Lite)
target_link_libraries(BlokkMario PRIVATE BlokkLite)

# Copies the example's assets next to the built executable so it runs from the build directory without extra setup.
add_custom_command(TARGET BlokkMario POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:BlokkMario>/assets
)
