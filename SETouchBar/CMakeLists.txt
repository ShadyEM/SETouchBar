file(GLOB_RECURSE APP_FILES CONFIGURE_DEPENDS header/*.h source/*.cpp)
file(GLOB APP_MODES CONFIGURE_DEPENDS data/modes/*.json)
if(WIN32)
    list(FILTER APP_FILES EXCLUDE REGEX "/Linux/")
    add_executable(SETouchBar WIN32 ${APP_FILES} data/SETouchBar.rc)
    set_source_files_properties(data/SETouchBar.rc PROPERTIES OBJECT_DEPENDS "${APP_MODES};${CMAKE_CURRENT_SOURCE_DIR}/data/SEVersion.h"
        INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/data)
    target_link_libraries(SETouchBar PRIVATE touchbar user32 gdi32 shell32 advapi32 comctl32 comdlg32 ole32 oleaut32 taskschd wtsapi32 powrprof dwmapi dxva2 windowscodecs windowsapp)
    add_dependencies(SETouchBar touchbar-setup)
else()
    list(FILTER APP_FILES EXCLUDE REGEX "/Windows/")
    add_executable(SETouchBar ${APP_FILES})
    # The library itself is for Windows, but its colors and touches are shared.
    target_include_directories(SETouchBar PRIVATE ${PROJECT_SOURCE_DIR}/TouchBar/header)
    include(Linux.cmake)
endif()
target_include_directories(SETouchBar PRIVATE header data)
target_compile_definitions(SETouchBar PRIVATE ${SETOUCHBAR_DEFINITIONS})
target_compile_options(SETouchBar PRIVATE ${SETOUCHBAR_WARNINGS})

# Only if missing: people edit their copy.
add_custom_command(TARGET SETouchBar POST_BUILD COMMAND ${CMAKE_COMMAND}
    -D FROM=${CMAKE_CURRENT_SOURCE_DIR}/data/apps.ini -D TO=$<TARGET_FILE_DIR:SETouchBar>/apps.ini
    -P ${CMAKE_CURRENT_SOURCE_DIR}/CopyIfMissing.cmake)
