// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>

#include <windows.h>

/// The app as programs and folders: its files, setup, and the guard that watches over it.
namespace SEAppProcess
{
constexpr DWORD Cancelled = 0xffff; // the user said no, instead of an exit code of setup

std::wstring Folder();

std::wstring ModesFolder();

/// For the wallpaper, pointers and sounds of SEWindowsLook.
std::wstring WindowsLookFolder();

/// The user's own copy of apps.ini, made from the one beside the program if missing.
std::wstring AppsFile();

/// Whether this computer has a Touch Bar, in whatever state it is.
bool HasTouchBar();

/// Runs touchbar-setup as administrator and waits. Asks the user, unless the app
/// is installed: then there is a task that does this and nothing else.
DWORD TurnOnDisplay();

/// At sign-in, Boot Camp's helper may start after the app and get in the way of
/// the switch. Waits for it a little while.
void WaitForBootCampHelper();

/// Whether Windows opens the app when the user signs in.
bool StartsAtSignIn();

void SetStartsAtSignIn( bool _bStarts );

/// The keys at the sign-in screen are a Windows service of their own, which the
/// installed app can turn on and off. That asks the user.
bool CanHaveSignInKeys();

bool HasSignInKeys();

DWORD SetSignInKeys( bool _bOn );

bool IsBootCampHelperMissing();

/// Whether Windows is asking this user for the password.
bool IsLocked();

/// Setup has to close Boot Camp's helper; bring it back, as at sign-in.
void StartBootCampHelper();

HANDLE LaunchSelf( const std::wstring& _Arguments );

/// A second copy of the program waits here for the first to end. If that was a
/// crash, it opens the app again, because the bar has no keys without it.
int Guard( DWORD _dwId );
} // namespace SEAppProcess
