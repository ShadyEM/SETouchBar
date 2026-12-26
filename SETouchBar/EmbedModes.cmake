# Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
# Writes each mode file in the folder FROM as bytes of C++, for SEBuiltInModes.cpp.

file(GLOB FILES ${FROM}/*.json)
list(SORT FILES)

set(OUT "// Made by EmbedModes.cmake from data/modes. Do not edit.\n")
foreach(FILE ${FILES})
    get_filename_component(ID ${FILE} NAME_WE)
    file(READ ${FILE} HEX HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," BYTES "${HEX}")
    string(APPEND OUT "{ \"${ID}\", { ${BYTES} } },\n")
endforeach()
file(WRITE ${TO}.new "${OUT}")
file(COPY_FILE ${TO}.new ${TO} ONLY_IF_DIFFERENT)
file(REMOVE ${TO}.new)
