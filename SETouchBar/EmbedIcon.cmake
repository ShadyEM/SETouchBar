# Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
# Writes the icon file FROM as bytes of C++, for SETrayIcon.cpp.

file(READ ${FROM} HEX HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," BYTES "${HEX}")
file(WRITE ${TO} "// Made by EmbedIcon.cmake from data/SETouchBar.ico. Do not edit.\n${BYTES}\n")
