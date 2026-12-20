include(FetchContent)
FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.4.12
    GIT_SHALLOW TRUE
    SYSTEM)
FetchContent_MakeAvailable(doctest)

add_executable(gd_tests
    unit/test_main.cpp
    unit/fixed_timestep_test.cpp
    unit/viewport_test.cpp
    unit/command_line_test.cpp
    unit/input_mapping_test.cpp)
target_link_libraries(gd_tests PRIVATE gd_config gd_input doctest::doctest)
if(WIN32)
    add_custom_command(TARGET gd_tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:gd_tests> $<TARGET_FILE_DIR:gd_tests>
        COMMAND_EXPAND_LISTS)
endif()
add_test(NAME unit COMMAND gd_tests)

# Starts the real executable without a display and renders a few frames.
add_test(NAME smoke
    COMMAND goondocks --frames 3 --screenshot ${CMAKE_CURRENT_BINARY_DIR}/smoke.bmp)
set_tests_properties(smoke PROPERTIES
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software"
    TIMEOUT 30)
