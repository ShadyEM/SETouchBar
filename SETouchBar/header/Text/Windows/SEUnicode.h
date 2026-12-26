// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>

/// Between UTF-8, as in the mode files, and what Windows uses.
namespace SEUnicode
{
std::wstring Wide( const std::string& _Text );
std::string Narrow( const std::wstring& _Text );
} // namespace SEUnicode
