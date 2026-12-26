# Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
# The Linux parts of SE TouchBar: an X11 strip along the bottom of the screen.

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(SETOUCHBAR_LINUX REQUIRED IMPORTED_TARGET
    x11 xext xi xtst xrandr xscrnsaver freetype2 fontconfig libpulse dbus-1)
target_link_libraries(SETouchBar PRIVATE PkgConfig::SETOUCHBAR_LINUX Threads::Threads)
# In lower case, as Linux programs are; it also keeps clear of the SETouchBar build folder.
set_target_properties(SETouchBar PROPERTIES OUTPUT_NAME setouchbar)

# The built-in modes go into the program, as SEBuiltInModes.cpp includes them.
set(SETOUCHBAR_MODES_FILE ${CMAKE_CURRENT_BINARY_DIR}/generated/SEModeFiles.inc)
add_custom_command(OUTPUT ${SETOUCHBAR_MODES_FILE}
    COMMAND ${CMAKE_COMMAND} -D TO=${SETOUCHBAR_MODES_FILE} -D FROM=${CMAKE_CURRENT_SOURCE_DIR}/data/modes
        -P ${CMAKE_CURRENT_SOURCE_DIR}/EmbedModes.cmake
    DEPENDS ${APP_MODES} ${CMAKE_CURRENT_SOURCE_DIR}/EmbedModes.cmake
    COMMENT "Embedding the built-in modes")
set(SETOUCHBAR_ICON_FILE ${CMAKE_CURRENT_BINARY_DIR}/generated/SEIconFile.inc)
add_custom_command(OUTPUT ${SETOUCHBAR_ICON_FILE}
    COMMAND ${CMAKE_COMMAND} -D TO=${SETOUCHBAR_ICON_FILE} -D FROM=${CMAKE_CURRENT_SOURCE_DIR}/data/SETouchBar.ico
        -P ${CMAKE_CURRENT_SOURCE_DIR}/EmbedIcon.cmake
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/data/SETouchBar.ico ${CMAKE_CURRENT_SOURCE_DIR}/EmbedIcon.cmake
    COMMENT "Embedding the icon")
target_sources(SETouchBar PRIVATE ${SETOUCHBAR_MODES_FILE} ${SETOUCHBAR_ICON_FILE})
target_include_directories(SETouchBar PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
