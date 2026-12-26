// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>

#include <Bar/SEKeyCode.h>

/// What the bar asks of the computer it runs on. Each system has its own
/// SEComputer.cpp.
namespace SEComputer
{
void SendKey( eSEKeyCode _Key, bool _bDown );

/// Of the main screen; 1 or -1.
void ChangeBrightness( int _iStep );

/// Whether ChangeBrightness does anything. Asking a monitor can take a while.
bool CanChangeBrightness();

/// The program in use, such as "chrome.exe". Empty if there is none.
std::string ForegroundProgram();

/// Milliseconds since anyone used the keyboard or mouse.
long long IdleTime();
} // namespace SEComputer
