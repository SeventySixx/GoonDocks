# Dependencies point one way only: app -> {render, input, config} -> {assets, core}.

add_library(gd_core STATIC core/fixed_timestep.cpp core/viewport.cpp)
target_link_libraries(gd_core PUBLIC gd_options)

add_library(gd_assets STATIC assets/asset_pack.cpp)
target_link_libraries(gd_assets PUBLIC gd_options)

add_library(gd_config STATIC config/command_line.cpp config/asset_location.cpp)
target_link_libraries(gd_config PUBLIC gd_core)

add_library(gd_input STATIC input/input_mapping.cpp)
target_link_libraries(gd_input PUBLIC gd_core SDL3::SDL3)

add_library(gd_render STATIC render/renderer.cpp)
target_link_libraries(gd_render PUBLIC gd_core SDL3::SDL3)

add_executable(goondocks app/main.cpp)
target_link_libraries(goondocks PRIVATE gd_config gd_input gd_render)

gd_copy_runtime_dlls(goondocks)
