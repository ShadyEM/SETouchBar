cmake_minimum_required(VERSION 3.16)
project(SETouchBar LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    # The programs run on machines without the Visual C++ runtime installed.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# All programs side by side: the app looks for touchbar-setup next to itself.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
if(WIN32)
    set(SETOUCHBAR_DEFINITIONS UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
if(MSVC)
    set(SETOUCHBAR_WARNINGS /W4 /permissive-)
else()
    set(SETOUCHBAR_WARNINGS -Wall -Wextra)
endif()

if(NOT WIN32) # the Touch Bar itself is only reached from Windows
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE Release)
    endif()
    add_subdirectory(SETouchBar)
    return()
endif()

add_subdirectory(TouchBar)

# Skip the programs when the library is part of another project.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    add_subdirectory(TouchBarSetup)
    add_subdirectory(TouchBarExamples)
    add_subdirectory(TouchBarSignIn)
    if(MSVC) # needs C++/WinRT from the Windows SDK
        add_subdirectory(SETouchBar)
        add_subdirectory(SETouchBarInstaller)
    endif()
endif()
