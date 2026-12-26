// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>
#include <string_view>

/// The JSON files that are built into the program. Each system has its own
/// SEBuiltInModes.cpp.
namespace SEBuiltInModes
{
/// The text of data/modes/<id>.json, or nothing if there is no such mode.
std::string_view Find( const std::string& _Id );
} // namespace SEBuiltInModes
