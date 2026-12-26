// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

/// What the user sees. The work itself is done by a second copy of this program
/// that runs as administrator; this one stays with the user's own rights, so that
/// the app it opens and the settings it changes are the user's.
namespace SEInstallerDialogs
{
int Install();

int Remove();
} // namespace SEInstallerDialogs
