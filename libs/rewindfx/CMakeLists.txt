# rewindfx: the parts of a rewind that know nothing of a game. No dependencies: copy the folder,
# add_subdirectory() it and link rewindfx. The picture's effect is retrofx's "vhs" (see README.md).
cmake_minimum_required(VERSION 3.25)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(rewindfx LANGUAGES CXX)
endif()

add_library(rewindfx STATIC src/tape.cpp)
target_include_directories(rewindfx PUBLIC include)
target_compile_features(rewindfx PUBLIC cxx_std_20)
