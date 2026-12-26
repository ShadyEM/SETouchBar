// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>
#include <vector>

#include <TouchBar/SEColor.h>

struct SESignInKey
{
	enum eSEKind
	{
		Letter, // or digit: pressed like on a keyboard
		Symbol, // sent as the character itself, whatever the keyboard's language
		Shift,
		OtherPage,
		Space,
		Backspace,
		Enter
	};

	eSEKind m_Kind = Letter;
	wchar_t m_cCharacter = 0;
	std::wstring m_Label;
};

/// The row of keys at the sign-in screen: letters, or digits and symbols.
class SESignInScreen
{
public:
	SESignInScreen( int _iWidth, int _iHeight );

	void SetPage( bool _bLetters, bool _bShift );

	int KeyAt( int _iX ) const;

	const std::vector<SESignInKey>& Keys() const { return m_Keys; }

	/// _iHeld: the key under a finger, or -1.
	const SEColor* Render( int _iHeld );

private:
	void DrawKey( int _iIndex, bool _bHeld );

	int LeftOf( int _iIndex ) const { return _iIndex * m_iWidth / static_cast<int>( m_Keys.size() ); }

	const int m_iWidth, m_iHeight;
	bool m_bShift = false;
	std::vector<SESignInKey> m_Keys;
	std::vector<SEColor> m_Pixels;
};
