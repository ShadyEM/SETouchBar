// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>

#include <Modes/SEModeStyle.h>

/// Dresses Windows itself in a look: colors, wallpaper, pointer and sounds, all
/// through its ordinary settings. What was there before is written down first.
/// Apply and Restore need COM and can take a few seconds.
namespace SEWindowsLook
{
/// The mode Windows wears now. Empty if it looks the way the user left it.
std::string Current();

/// Instead of the look it wears now, if any.
bool Apply( const std::string& _ModeId, const SEModeStyle& _Style );

/// Puts back what Apply changed, except what the user has changed since.
void Restore();
} // namespace SEWindowsLook
