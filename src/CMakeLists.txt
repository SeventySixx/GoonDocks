# Dependencies point one way only: app -> {render, input, config} -> game -> {assets, core}.

add_library(gd_core STATIC core/fixed_timestep.cpp core/viewport.cpp core/colors.cpp)
target_link_libraries(gd_core PUBLIC gd_options)

add_library(gd_assets STATIC assets/asset_pack.cpp)
target_link_libraries(gd_assets PUBLIC gd_options)

add_library(gd_config STATIC config/command_line.cpp config/asset_location.cpp config/settings.cpp)
target_link_libraries(gd_config PUBLIC gd_core retrofx_chain)

add_library(gd_input STATIC input/input_mapping.cpp)
target_link_libraries(gd_input PUBLIC gd_config gd_core SDL3::SDL3)

add_library(gd_game STATIC game/level.cpp game/collision.cpp game/player.cpp
    game/world.cpp game/animation.cpp game/damage.cpp game/enemies.cpp game/yoyo.cpp game/door.cpp game/demo.cpp game/weapons.cpp game/objects.cpp
    game/state.cpp game/death.cpp game/rooms.cpp game/pause.cpp
    game/password.cpp game/typewriter.cpp game/game_over.cpp game/finale.cpp game/ending.cpp)
target_link_libraries(gd_game PUBLIC gd_assets gd_core)

add_library(gd_save STATIC save/save_state.cpp)
target_link_libraries(gd_save PUBLIC gd_game)

add_library(gd_audio STATIC audio/sound_driver.cpp audio/apu.cpp)
target_link_libraries(gd_audio PUBLIC gd_assets)

add_library(gd_render STATIC render/renderer.cpp render/room_image.cpp
    render/play_image.cpp
    render/status_bar.cpp
    render/interior_image.cpp render/pause_image.cpp
    render/picture_image.cpp render/ending_image.cpp
    render/sprite_image.cpp)
target_link_libraries(gd_render PUBLIC gd_game retrofx SDL3::SDL3)

# The look shared by the setup window and the game's menu.
add_library(gd_ui STATIC ui/art.cpp)
target_link_libraries(gd_ui PUBLIC gd_options SDL3::SDL3)

add_executable(goondocks app/main.cpp app/menu.cpp app/menu_view.cpp app/asset_loader.cpp app/room_viewer.cpp
    app/play_session.cpp
    app/program.cpp app/audio_output.cpp app/rewind.cpp app/watch.cpp app/save_slots.cpp)
target_link_libraries(goondocks PRIVATE gd_config gd_input gd_render gd_audio gd_ui gd_save rewindfx)

gd_copy_runtime_dlls(goondocks)
foreach(picture logo.png)
    add_custom_command(TARGET goondocks POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PROJECT_SOURCE_DIR}/images/${picture}
            $<TARGET_FILE_DIR:goondocks>)
endforeach()
