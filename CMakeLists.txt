cmake_minimum_required(VERSION 3.25)
project(GoonDocks VERSION 0.4.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(GD_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(GD_BUILD_TESTS "Build unit tests" ON)

find_package(SDL3 3.4 REQUIRED CONFIG) # 3.4 reads PNG.

# Shared compile settings for all first-party targets.
add_library(gd_options INTERFACE)
target_include_directories(gd_options INTERFACE ${PROJECT_SOURCE_DIR}/src)
if(MSVC)
    target_compile_options(gd_options INTERFACE /W4 /permissive-
        $<$<BOOL:${GD_WARNINGS_AS_ERRORS}>:/WX>)
else()
    target_compile_options(gd_options INTERFACE -Wall -Wextra -Wpedantic -Wconversion -Wshadow
        $<$<BOOL:${GD_WARNINGS_AS_ERRORS}>:-Werror>)
    # GCC before 13 warns wrongly about the insides of std::optional and std::string when
    # optimising: there a warning does not stop the build.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 13)
        target_compile_options(gd_options INTERFACE -Wno-error)
    endif()
endif()

# MinGW: link the C++ runtime statically so the executables run without toolchain DLLs.
if(MINGW)
    add_link_options(-static)
endif()

# Places SDL3.dll next to an executable on Windows.
function(gd_copy_runtime_dlls target)
    if(WIN32)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:${target}> $<TARGET_FILE_DIR:${target}>
            COMMAND_EXPAND_LISTS)
    endif()
endfunction()

# The game and the importer sit side by side, as in a release, so the game finds the assets.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)

add_subdirectory(libs/retrofx) # Screen filters, usable by other games.
add_subdirectory(libs/rewindfx) # The history and the sound of a rewind, likewise.
add_subdirectory(src)
include(cmake/archive.cmake) # For the importers only.
add_subdirectory(importer)
include(packaging/packaging.cmake)

if(GD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
