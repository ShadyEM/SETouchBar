// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>
#include <vector>

#include <Bar/SEBarScreen.h>
#include <Bar/SEKeyCode.h>

struct SEBarKey
{
	enum eSEAction
	{
		Press,
		Dimmer,
		Brighter,
		SwitchKeys,
		HideApp,
		ShowApp,
		ShowLetters,
		ShowNumbers,
		HideLetters,
		Shift,
		Nothing
	};

	SEFace m_Face;
	eSEAction m_Action = Nothing;
	std::vector<eSEKeyCode> m_Shortcut;
	bool m_bIsPlay = false; // label follows whether something is playing
};

/// The ordinary keys.
namespace SEBarKeys
{
/// A key that presses one key of the keyboard.
SEBarKey PressKey( const std::string& _Label, SEColor _Color, eSEKeyCode _Key );

/// The same keys as Boot Camp's, in the same order.
/// _bBrightness: with the keys for the brightness of the screen.
std::vector<SEBarKey> MediaKeys( bool _bBrightness );
std::vector<SEBarKey> FunctionKeys();

/// For typing on the bar, for example when keys of the keyboard are broken.
/// _bShift: the next letter is a capital.
std::vector<SEBarKey> LetterKeys( bool _bShift );
std::vector<SEBarKey> NumberKeys( bool _bShift );
} // namespace SEBarKeys
