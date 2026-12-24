# The test binary links the engine's source files directly (not the BlokkLite library) so headless/dummy-driver
# engines used in tests are built with the exact same translation units, flags and SIMD dispatch as the real build.
add_executable(BlokkTests
    TestFramework.hpp
    main.cpp
    test_simd.cpp
    test_physics.cpp
    test_animation.cpp
    test_json.cpp
    test_tilemap.cpp
    ${BLOKK_SOURCES}
    ${CMAKE_CURRENT_SOURCE_DIR}/../common/Serialization.cpp
)
target_include_directories(BlokkTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/.. ${CMAKE_CURRENT_SOURCE_DIR}/../common)
target_link_libraries(BlokkTests PRIVATE SDL2::SDL2 xsimd spdlog::spdlog stb_image blokk_simd_kernels)
if (UNIX AND NOT APPLE)
    target_link_libraries(BlokkTests PRIVATE pthread dl m)
endif()

add_test(NAME BlokkTests COMMAND BlokkTests)
set_tests_properties(BlokkTests PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
