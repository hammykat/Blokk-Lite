cmake_minimum_required(VERSION 3.21)
project(BlokkLite LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

# ---------------------------------------------------------------------------------------------------------------
# Dependencies
# ---------------------------------------------------------------------------------------------------------------

# SDL3: window, input, audio device and 2D rendering. SDL_SHARED/STATIC let you pick how it's linked; static
# is usually simplest for a game you ship, and is required on Android (SDL's Java side loads one .so).
set(SDL_SHARED ${ANDROID} CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(vendor/SDL)

add_subdirectory(vendor/xsimd)

set(SPDLOG_BUILD_EXAMPLE OFF CACHE BOOL "" FORCE)
set(SPDLOG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(vendor/spdlog)

# stb_image: header-only, so no subdirectory needed. src/StbImpl.cpp provides STB_IMAGE_IMPLEMENTATION.
add_library(stb_image INTERFACE)
target_include_directories(stb_image INTERFACE vendor/stb)

# ---------------------------------------------------------------------------------------------------------------
# SIMD kernels, compiled once per instruction set
# ---------------------------------------------------------------------------------------------------------------
# Each target in this list gets its own translation unit (src/Simd/SimdKernelsImpl.cpp, recompiled once per entry)
# built with that instruction set's flags. The engine picks the best one still supported by the running CPU at
# startup (see src/Simd/SimdDispatch.cpp), so one binary runs on old and new CPUs alike.
# ARM64 (Android arm64-v8a, Apple Silicon, Raspberry Pi) always has NEON, so "neon64" covers it with no flags needed.
if (CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
    set(BLOKK_SIMD_TARGETS_DEFAULT "neon64")
elseif (CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|i.86)$")
    set(BLOKK_SIMD_TARGETS_DEFAULT "sse2;sse4_1;avx;avx2")
else()
    set(BLOKK_SIMD_TARGETS_DEFAULT "")
endif()
set(BLOKK_SIMD_TARGETS "${BLOKK_SIMD_TARGETS_DEFAULT}" CACHE STRING "Instruction sets to compile SIMD kernels for")

function(blokk_simd_flags out_var name)
    if (MSVC)
        if (name STREQUAL "avx") 
            set(flags /arch:AVX)
        elseif (name STREQUAL "avx2") 
            set(flags /arch:AVX2)
        elseif (name STREQUAL "avx512f") 
            set(flags /arch:AVX512)
        else() 
            set(flags "") # SSE2 is the MSVC x64 baseline; sse4_1 needs no extra flag either
        endif()
    else()
        if (name STREQUAL "neon64") 
            set(flags -march=armv8-a+simd)
        else() 
            set(flags -m${name})
        endif()
    endif()
    set(${out_var} "${flags}" PARENT_SCOPE)
endfunction()

add_library(blokk_simd_kernels OBJECT src/Simd/SimdDispatch.cpp)
foreach (simd_target ${BLOKK_SIMD_TARGETS})
    string(TOUPPER "${simd_target}" simd_upper)
    set(simd_src "${CMAKE_CURRENT_BINARY_DIR}/simd/SimdKernels_${simd_target}.cpp")

    set(extra_defines "")
    if (MSVC AND simd_target STREQUAL "sse4_1")
        set(extra_defines "#define XSIMD_WITH_SSE4_1 1\n")
    endif()

    file(WRITE "${simd_src}" "${extra_defines}#define BLOKK_SIMD_NS ${simd_target}\n#define BLOKK_SIMD_ARCH ${simd_target}\n#include \"${CMAKE_CURRENT_SOURCE_DIR}/src/Simd/SimdKernelsImpl.cpp\"\n")
    target_sources(blokk_simd_kernels PRIVATE "${simd_src}")
    target_compile_definitions(blokk_simd_kernels PRIVATE BLOKK_HAS_SIMD_${simd_upper})
    blokk_simd_flags(simd_flags "${simd_target}")
    if (simd_flags)
        set_source_files_properties("${simd_src}" PROPERTIES COMPILE_OPTIONS "${simd_flags}")
    endif()
endforeach()

target_link_libraries(blokk_simd_kernels PRIVATE xsimd)
target_include_directories(blokk_simd_kernels PRIVATE vendor/tsl)

# ---------------------------------------------------------------------------------------------------------------
# BlokkLite
# ---------------------------------------------------------------------------------------------------------------

file(GLOB_RECURSE BLOKK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
list(FILTER BLOKK_SOURCES EXCLUDE REGEX "src/Simd/")
list(APPEND BLOKK_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/Simd/SimdDispatch.cpp")
list(REMOVE_DUPLICATES BLOKK_SOURCES)

if (ANDROID)
    add_library(BlokkLite SHARED ${BLOKK_SOURCES}) # SDL's Android template loads one shared library
else()
    add_library(BlokkLite STATIC ${BLOKK_SOURCES})
endif()

target_include_directories(BlokkLite PUBLIC 
    include 
    src 
    vendor/miniaudio 
    vendor/tsl
    vendor/stb
)
target_compile_definitions(BlokkLite PUBLIC IMGUI_DEFINE_MATH_OPERATORS) # harmless if the editor isn't built
target_link_libraries(BlokkLite PUBLIC 
    SDL3::SDL3 
    xsimd 
    spdlog::spdlog 
    stb_image 
    blokk_simd_kernels
)
if (ANDROID)
    target_link_libraries(BlokkLite PUBLIC SDL3::SDL3main log)
endif()
if (UNIX AND NOT APPLE AND NOT ANDROID)
    target_link_libraries(BlokkLite PUBLIC pthread dl m)
endif()

# ---------------------------------------------------------------------------------------------------------------
# Optional pieces
# ---------------------------------------------------------------------------------------------------------------

option(BLOKK_BUILD_TESTS "Build the engine's test suite (tests/)" OFF)
if (BLOKK_BUILD_TESTS AND NOT ANDROID)
    enable_testing()
    add_subdirectory(tests)
endif()

option(BLOKK_BUILD_EXAMPLES "Build the example games (examples/)" OFF)
if (BLOKK_BUILD_EXAMPLES AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/examples/CMakeLists.txt")
    add_subdirectory(examples)
endif()

# Visual editor (Dear ImGui). Off by default so the library and games never pull in editor dependencies.
option(BLOKK_BUILD_EDITOR "Build BlokkEditor, the visual scene editor" OFF)
if (BLOKK_BUILD_EDITOR AND NOT ANDROID)
    add_subdirectory(editor)
endif()

option(BLOKK_ENABLE_DIAGNOSTICS "Blokk's performance diagnostics at runtime (timing, statistics, FetchContent)" OFF)
if(BLOKK_ENABLE_DIAGNOSTICS)
    # Code checks if defined, not it's value
    target_compile_definitions(BlokkLite PUBLIC BLOKK_DIAGNOSTICS)
endif()
