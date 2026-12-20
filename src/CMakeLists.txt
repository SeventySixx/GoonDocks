# Dependencies point one way only: app -> {render, input, config} -> core.

add_library(gd_core STATIC core/fixed_timestep.cpp core/viewport.cpp)
target_link_libraries(gd_core PUBLIC gd_options)

add_library(gd_config STATIC config/command_line.cpp)
target_link_libraries(gd_config PUBLIC gd_core)

add_library(gd_input STATIC input/input_mapping.cpp)
target_link_libraries(gd_input PUBLIC gd_core SDL3::SDL3)

add_library(gd_render STATIC render/renderer.cpp)
target_link_libraries(gd_render PUBLIC gd_core SDL3::SDL3)

add_executable(goondocks app/main.cpp)
target_link_libraries(goondocks PRIVATE gd_config gd_input gd_render)

if(WIN32)
    add_custom_command(TARGET goondocks POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:goondocks> $<TARGET_FILE_DIR:goondocks>
        COMMAND_EXPAND_LISTS)
endif()
