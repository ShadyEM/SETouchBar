// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

/// The Windows service that is there before anyone signs in. It turns on the
/// bar when a password is asked for, and opens this program again on that
/// screen, where only the system's own programs can be.
namespace SESignInService
{
/// Called by Windows. Returns when the service has stopped.
int Run();

/// These need administrator rights and return a Windows error code.
int Install();
int Remove();

/// Stop and start the service, if there is one, around an update of its file.
int Pause();
int Resume();
} // namespace SESignInService
