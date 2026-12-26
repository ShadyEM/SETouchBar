// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <memory>
#include <vector>

#include <Text/SEText.h>

struct SELetter
{
	char m_cLetter;
	int m_iLeft;
};

/// One of the computer's fonts, or the nearest there is to it. Each system has
/// its own SEFont.cpp.
class SEFont
{
public:
	/// m_iHeight is that of the letters, without the space between lines.
	explicit SEFont( const SETextFont* _pFont );
	~SEFont();

	int Height() const; // of a whole line
	int WidthOf( char _cLetter ) const;

	/// Draws letters on a line that starts at _iTop. The picture must be empty.
	void Draw( const std::vector<SELetter>& _Letters, int _iTop, SETextPicture* _pPicture ) const;

private:
	struct SEImpl;
	std::unique_ptr<SEImpl> m_pImpl;
};
