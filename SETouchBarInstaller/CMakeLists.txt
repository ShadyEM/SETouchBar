file(GLOB_RECURSE INSTALLER_FILES CONFIGURE_DEPENDS header/*.h source/*.cpp)
set(APP_DATA ${PROJECT_SOURCE_DIR}/SETouchBar/data)
add_executable(SETouchBarInstaller WIN32 ${INSTALLER_FILES} data/SETouchBarInstaller.rc)
# The app and its setup program are inside the installer.
add_dependencies(SETouchBarInstaller SETouchBar touchbar-setup touchbar-signin)
set_source_files_properties(data/SETouchBarInstaller.rc PROPERTIES
    OBJECT_DEPENDS "$<TARGET_FILE:SETouchBar>;$<TARGET_FILE:touchbar-setup>;$<TARGET_FILE:touchbar-signin>;${APP_DATA}/apps.ini;${APP_DATA}/SEVersion.h"
    INCLUDE_DIRECTORIES "${APP_DATA};$<TARGET_FILE_DIR:SETouchBar>")
target_include_directories(SETouchBarInstaller PRIVATE header ${APP_DATA})
target_compile_definitions(SETouchBarInstaller PRIVATE ${SETOUCHBAR_DEFINITIONS})
target_compile_options(SETouchBarInstaller PRIVATE ${SETOUCHBAR_WARNINGS})
target_link_libraries(SETouchBarInstaller PRIVATE user32 shell32 advapi32 comctl32 ole32 oleaut32 taskschd)
