# bzip2 has no CMake build of its own: just its library.
cmake_minimum_required(VERSION 3.25)
project(bzip2 C)
set(source "${BZIP2_SOURCE}")
add_library(bz2 STATIC ${source}/blocksort.c ${source}/huffman.c ${source}/crctable.c
    ${source}/randtable.c ${source}/compress.c ${source}/decompress.c ${source}/bzlib.c)
install(TARGETS bz2 ARCHIVE DESTINATION lib)
install(FILES ${source}/bzlib.h DESTINATION include)
