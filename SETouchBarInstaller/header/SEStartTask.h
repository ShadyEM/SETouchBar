// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>

/// The task that lets the app turn on the Touch Bar without asking each time.
/// It runs as the system, but only ever "touchbar-setup start", from a folder
/// that only administrators can change. Signed-in people can run it, not edit it.
namespace SEStartTask
{
bool Register( const std::wstring& _Program );

bool Unregister();
} // namespace SEStartTask
