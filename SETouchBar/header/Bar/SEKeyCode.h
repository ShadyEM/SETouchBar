// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <cstdint>

/// The keys the bar can press, on any system. Letters and digits are their
/// capital ASCII codes. The numbers are the same as Windows' virtual keys.
enum class eSEKeyCode : std::uint16_t
{
	None = 0,
	Backspace = 0x08,
	Tab = 0x09,
	Enter = 0x0D,
	Shift = 0x10,
	Control = 0x11,
	Alt = 0x12,
	Escape = 0x1B,
	Space = 0x20,
	PageUp = 0x21,
	PageDown = 0x22,
	End = 0x23,
	Home = 0x24,
	Left = 0x25,
	Up = 0x26,
	Right = 0x27,
	Down = 0x28,
	Insert = 0x2D,
	Delete = 0x2E,
	System = 0x5B, // the Windows key
	F1 = 0x70,     // F2 to F24 follow
	VolumeMute = 0xAD,
	VolumeDown = 0xAE,
	VolumeUp = 0xAF,
	MediaNext = 0xB0,
	MediaPrevious = 0xB1,
	MediaPlay = 0xB3,
	Plus = 0xBB,
	Minus = 0xBD,
	Slash = 0xBF,
	Backquote = 0xC0,
	LeftBracket = 0xDB,
	RightBracket = 0xDD,
};
