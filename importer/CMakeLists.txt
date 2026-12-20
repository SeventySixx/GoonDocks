# The importer is separate from the game: only it knows the ROM format.
add_library(gd_import STATIC sha1.cpp rom.cpp convert.cpp)
target_include_directories(gd_import PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gd_import PUBLIC gd_assets)

add_executable(goondocks-import main.cpp)
target_link_libraries(goondocks-import PRIVATE gd_import gd_config SDL3::SDL3)
gd_copy_runtime_dlls(goondocks-import)
