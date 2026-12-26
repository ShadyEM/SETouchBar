// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <windows.h>

/// Shows the keys on the bar for as long as Windows waits for a password, and
/// presses them. Nothing that is typed is kept, written down or sent anywhere.
namespace SESignInKeys
{
/// Whether nobody is signed in to the session, or it is locked.
bool IsNeeded( DWORD _dwSession );

bool HasDisplay();

/// Returns the program's exit code once the keys are not needed any more.
int Run();
} // namespace SESignInKeys
