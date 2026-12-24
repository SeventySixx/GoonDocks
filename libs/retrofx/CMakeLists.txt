# retrofx: screen filters for SDL3 games. It depends on nothing but SDL 3.4: copy the folder,
# add_subdirectory() it and link retrofx (and, where only the list of filters is wanted,
# retrofx_chain, which needs no SDL).
cmake_minimum_required(VERSION 3.25)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(retrofx LANGUAGES CXX)
    find_package(SDL3 3.4 REQUIRED CONFIG)
endif()

add_library(retrofx_chain STATIC src/chain.cpp)
target_include_directories(retrofx_chain PUBLIC include)
target_compile_features(retrofx_chain PUBLIC cxx_std_20)

add_library(retrofx STATIC src/filters.cpp)
target_include_directories(retrofx PRIVATE generated)
target_link_libraries(retrofx PUBLIC retrofx_chain SDL3::SDL3)
