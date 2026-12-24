# The package a player downloads: the programs side by side with what they need, in one folder.
# `cmake --build <release tree> --target package` makes it.
if(WIN32)
    enable_language(RC)
    foreach(program goondocks goondocks-setup)
        target_sources(${program} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/icon.rc)
    endforeach()
    # A released game opens no console window.
    set_target_properties(goondocks PROPERTIES WIN32_EXECUTABLE "$<CONFIG:Release>")
    install(FILES $<TARGET_RUNTIME_DLLS:goondocks> DESTINATION .)
    set(CPACK_GENERATOR ZIP)
    set(GD_PACKAGE_SYSTEM Windows-x64)
    install(FILES ${CMAKE_CURRENT_LIST_DIR}/LICENSE-mingw-w64-runtime.txt DESTINATION .)
else()
    set(CPACK_GENERATOR TGZ)
    set(GD_PACKAGE_SYSTEM Linux-x64)
    # SDL travels with the programs, which look for it beside themselves: few systems have it.
    set_target_properties(goondocks goondocks-setup goondocks-import PROPERTIES
        INSTALL_RPATH "$ORIGIN")
    install(FILES "$<TARGET_FILE:SDL3::SDL3>" DESTINATION .
        RENAME "$<TARGET_SONAME_FILE_NAME:SDL3::SDL3>")
endif()

install(TARGETS goondocks goondocks-setup goondocks-import RUNTIME DESTINATION .)
install(FILES
    ${PROJECT_SOURCE_DIR}/images/logo.png
    ${PROJECT_SOURCE_DIR}/images/icon.png
    ${PROJECT_SOURCE_DIR}/LICENSE
    ${CMAKE_CURRENT_LIST_DIR}/README.txt
    ${CMAKE_CURRENT_LIST_DIR}/THIRD-PARTY.txt
    # What RecompLauncher reads; it names each program for both systems.
    ${CMAKE_CURRENT_LIST_DIR}/recomplauncher.json
    DESTINATION .)

set(CPACK_PACKAGE_NAME GoonDocks)
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_FILE_NAME GoonDocks-v${PROJECT_VERSION}-${GD_PACKAGE_SYSTEM})
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)
set(CPACK_STRIP_FILES ON)
include(CPack)
