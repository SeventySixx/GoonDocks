# The importer is separate from the game: only it knows the ROM format.
add_library(gd_import STATIC sha1.cpp rom.cpp convert.cpp install.cpp archive.cpp)
target_include_directories(gd_import PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gd_import PUBLIC gd_assets PRIVATE gd_libarchive)

add_executable(goondocks-import main.cpp)
target_link_libraries(goondocks-import PRIVATE gd_import gd_config SDL3::SDL3)
gd_copy_runtime_dlls(goondocks-import)

# The same import with a window, for the player.
add_executable(goondocks-setup setup/main.cpp)
target_link_libraries(goondocks-setup PRIVATE gd_import gd_config gd_ui)
set_target_properties(goondocks-setup PROPERTIES WIN32_EXECUTABLE ON)
foreach(picture logo.png icon.png)
    add_custom_command(TARGET goondocks-setup POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/images/${picture}
            $<TARGET_FILE_DIR:goondocks-setup>)
endforeach()
gd_copy_runtime_dlls(goondocks-setup)
