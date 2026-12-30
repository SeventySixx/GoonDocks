include(FetchContent)
FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.4.12
    GIT_SHALLOW TRUE
    SYSTEM)
set(DOCTEST_NO_INSTALL ON) # Nothing of the tests goes into the package.
FetchContent_MakeAvailable(doctest)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

add_executable(gd_tests
    unit/test_main.cpp
    unit/fixed_timestep_test.cpp
    unit/viewport_test.cpp unit/colors_test.cpp
    unit/command_line_test.cpp
    unit/input_mapping_test.cpp
    unit/asset_pack_test.cpp
    unit/asset_location_test.cpp
    unit/importer_test.cpp unit/archive_test.cpp
    unit/level_test.cpp
    unit/player_test.cpp unit/damage_test.cpp unit/save_test.cpp
    unit/yoyo_test.cpp unit/objects_test.cpp
    unit/play_test.cpp
    unit/program_test.cpp
    unit/weapons_test.cpp
    unit/world_test.cpp
    unit/state_test.cpp
    unit/rooms_test.cpp
    unit/pause_test.cpp
    unit/password_test.cpp
    unit/audio_test.cpp
    unit/room_viewer_test.cpp
    unit/menu_test.cpp
    unit/app_test.cpp
    ${PROJECT_SOURCE_DIR}/src/app/rewind.cpp
    ${PROJECT_SOURCE_DIR}/src/app/watch.cpp
    ${PROJECT_SOURCE_DIR}/src/app/save_slots.cpp
    ${PROJECT_SOURCE_DIR}/src/app/menu.cpp
    ${PROJECT_SOURCE_DIR}/src/app/room_viewer.cpp
    ${PROJECT_SOURCE_DIR}/src/app/play_session.cpp
    ${PROJECT_SOURCE_DIR}/src/app/program.cpp)
target_compile_definitions(gd_tests PRIVATE GD_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data"
    GD_LIBARCHIVE_TESTS="${libarchive_SOURCE_DIR}/libarchive/test")
target_link_libraries(gd_tests PRIVATE gd_config gd_input gd_import gd_render gd_audio gd_save
    gd_libarchive rewindfx doctest::doctest)
gd_copy_runtime_dlls(gd_tests)
add_test(NAME unit COMMAND gd_tests)

# Compares the player movement with traces of the original (see docs/TESTING.md).
add_executable(gd_replay replay/player_replay.cpp)
target_link_libraries(gd_replay PRIVATE gd_game)

# Draws recorded player states, to compare with screenshots (tools/analysis/compare_player.py).
add_executable(gd_render_state replay/render_state.cpp)
target_link_libraries(gd_render_state PRIVATE gd_render)
gd_copy_runtime_dlls(gd_render_state)

# Draws every first-person room (tools/analysis/compare_interiors.py).
add_executable(gd_render_interior replay/render_interior.cpp)
target_link_libraries(gd_render_interior PRIVATE gd_render)
gd_copy_runtime_dlls(gd_render_interior)

# Writes and reads the passwords recorded from the original (tools/analysis/compare_passwords.py).
add_executable(gd_password replay/password_check.cpp)
target_link_libraries(gd_password PRIVATE gd_game)

# Logs what the sound driver writes to the chip (tools/analysis/compare_sounds.py).
add_executable(gd_demo replay/demo_check.cpp)
target_link_libraries(gd_demo PRIVATE gd_game)
# Plays a traced game's buttons beside its trace, rooms and menus too (tools/emu/explore.py).
add_executable(gd_lockstep replay/lockstep.cpp ${PROJECT_SOURCE_DIR}/src/app/play_session.cpp)
target_link_libraries(gd_lockstep PRIVATE gd_render gd_save)
gd_copy_runtime_dlls(gd_lockstep)
add_executable(gd_sound replay/sound_log.cpp)
target_link_libraries(gd_sound PRIVATE gd_audio)

# Draws the screens with a typed page (tools/analysis/compare_story.py).
add_executable(gd_render_story replay/render_story.cpp)
target_link_libraries(gd_render_story PRIVATE gd_render)
gd_copy_runtime_dlls(gd_render_story)

# Starts the real executable without a display and renders a few frames.
add_test(NAME smoke
    COMMAND goondocks --frames 3 --screenshot ${CMAKE_CURRENT_BINARY_DIR}/smoke.bmp)
set_tests_properties(smoke PROPERTIES
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software"
    TIMEOUT 30)

# Draws the setup screen without a display.
add_test(NAME smoke_setup
    COMMAND goondocks-setup --output ${CMAKE_CURRENT_BINARY_DIR}/setup --frames 3
        --screenshot ${CMAKE_CURRENT_BINARY_DIR}/setup.bmp)
set_tests_properties(smoke_setup PROPERTIES
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software"
    TIMEOUT 30)

# Draws the game with the F1 menu over it.
add_test(NAME smoke_menu
    COMMAND goondocks --menu 1 --frames 3 --screenshot ${CMAKE_CURRENT_BINARY_DIR}/menu.bmp)
set_tests_properties(smoke_menu PROPERTIES
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software"
    TIMEOUT 30)

# Filters asked for where there is no GPU: the game draws as without them.
add_test(NAME smoke_filters
    COMMAND goondocks --filters "crt:1;scanlines:1" --frames 3
        --screenshot ${CMAKE_CURRENT_BINARY_DIR}/filters.bmp)
set_tests_properties(smoke_filters PROPERTIES
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software"
    TIMEOUT 30)

# A file that is not the ROM, as RecompLauncher would hear of it.
add_test(NAME import_refused
    COMMAND goondocks-import ${PROJECT_SOURCE_DIR}/LICENSE --output ${CMAKE_CURRENT_BINARY_DIR}/refused)
set_tests_properties(import_refused PROPERTIES
    ENVIRONMENT "RECOMPLAUNCHER=1"
    PASS_REGULAR_EXPRESSION "wrong-input game "
    TIMEOUT 30)

# Imports the user's own ROM. Only registered where one is available.
set(GD_TEST_ROM "${PROJECT_SOURCE_DIR}/../resources/Goonies II, The (USA).nes"
    CACHE FILEPATH "ROM used by the import test")
if(EXISTS "${GD_TEST_ROM}")
    add_test(NAME import_rom
        COMMAND goondocks-import ${GD_TEST_ROM} --output ${CMAKE_CURRENT_BINARY_DIR}/imported)
    set_tests_properties(import_rom PROPERTIES TIMEOUT 30 FIXTURES_SETUP imported_assets)

    # Draws an imported room with the real executable.
    add_test(NAME smoke_room
        COMMAND goondocks --assets ${CMAKE_CURRENT_BINARY_DIR}/imported --area 0:2 --screen 0
            --frames 3 --screenshot ${CMAKE_CURRENT_BINARY_DIR}/room.bmp)
    set_tests_properties(smoke_room PROPERTIES
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software"
        FIXTURES_REQUIRED imported_assets
        TIMEOUT 30)

    # Traces are derived from the game, so they exist only where someone has recorded them.
    file(GLOB GD_TRACES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/local/traces/*/player.csv")
    if(GD_TRACES)
        add_test(NAME replay
            COMMAND gd_replay ${CMAKE_CURRENT_BINARY_DIR}/imported/goondocks.assets ${GD_TRACES})
        set_tests_properties(replay PROPERTIES FIXTURES_REQUIRED imported_assets TIMEOUT 900)
    else()
        message(STATUS "No traces in local/traces: the replay test is not registered")
    endif()

    if(EXISTS "${PROJECT_SOURCE_DIR}/local/demo/player.csv")
        foreach(demo RANGE 2)
            add_test(NAME demo_${demo}
                COMMAND gd_demo ${CMAKE_CURRENT_BINARY_DIR}/imported/goondocks.assets ${demo}
                    "${PROJECT_SOURCE_DIR}/local/demo/player.csv")
            set_tests_properties(demo_${demo} PROPERTIES FIXTURES_REQUIRED imported_assets)
        endforeach()
    endif()
else()
    message(STATUS "GD_TEST_ROM not found: the ROM import test is not registered")
endif()
