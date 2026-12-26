// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>

/// Switches the Touch Bar between its built-in keys and display mode, using only
/// drivers built into Windows.
namespace SETouchBarSetup
{
bool IsElevated();

/// _strCommand: start, stop or status. _bGui: show problems in a message box.
/// Returns the program's exit code.
int Run( const std::wstring& _strCommand, bool _bGui );
} // namespace SETouchBarSetup
