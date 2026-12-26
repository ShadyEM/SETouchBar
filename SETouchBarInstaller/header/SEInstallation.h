// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>

#include <windows.h>

/// What is on the computer once the app is installed: its files, Start menu
/// entry, the line in the list of apps, and the task that turns on the Touch Bar.
namespace SEInstallation
{
/// Where the app goes, ending in a backslash.
std::wstring Folder();

std::wstring AppPath();

std::wstring OwnPath();

bool IsInstalled();

/// These two need administrator rights, and return a Windows error code. They
/// close the app first, and return ERROR_BUSY if it cannot close now.
DWORD Install();

DWORD Remove();

/// The parts of Install and Remove that only concern the files.
DWORD CopyFiles( const std::wstring& _Folder );

DWORD RemoveFiles( const std::wstring& _Folder );
} // namespace SEInstallation
