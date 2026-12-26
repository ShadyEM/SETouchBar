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

# What the package installs. The app looks for apps.ini beside itself.
install(TARGETS SETouchBar RUNTIME DESTINATION lib/setouchbar)
install(FILES data/apps.ini DESTINATION lib/setouchbar)
install(FILES data/linux/setouchbar.desktop DESTINATION share/applications)
install(FILES data/SETouchBar.png DESTINATION share/icons/hicolor/256x256/apps RENAME setouchbar.png)
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION share/doc/setouchbar RENAME copyright)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/generated)
file(CREATE_LINK ../lib/setouchbar/setouchbar ${CMAKE_CURRENT_BINARY_DIR}/generated/setouchbar SYMBOLIC)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/generated/setouchbar DESTINATION bin)

file(STRINGS data/SEVersion.h SETOUCHBAR_VERSION REGEX "SETOUCHBAR_VERSION_TEXT")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" SETOUCHBAR_VERSION "${SETOUCHBAR_VERSION}")
target_compile_definitions(SETouchBar PRIVATE SETOUCHBAR_VERSION="${SETOUCHBAR_VERSION}")
set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_NAME setouchbar)
set(CPACK_PACKAGE_VERSION ${SETOUCHBAR_VERSION})
set(CPACK_PACKAGE_VENDOR "Split-E, LLC")
set(CPACK_PACKAGE_CONTACT "Shady El Mously <4529162+ShadyEM@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Animated themes that move to your music")
set(CPACK_PACKAGE_DESCRIPTION "A strip of animated keys and a border for the screen, in 26 looks that move to the music.")
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_STRIP_FILES ON)
set(CPACK_DEBIAN_FILE_NAME setouchbar_amd64.deb) # no version, so that links to it stay the same
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE amd64)
set(CPACK_DEBIAN_PACKAGE_SECTION utils)
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE https://github.com/ShadyEM/SETouchBar)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "xdg-utils, libnotify-bin")
include(CPack)
