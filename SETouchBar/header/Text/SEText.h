// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

/// Labels turned into pictures, in the pixel font or one of the computer's fonts.
struct SETextFont
{
	std::string m_Face; // empty: the pixel font, 32 pixels per letter
	int m_iHeight = 0;
	bool m_bBold = false;
};

struct SETextPicture
{
	int m_iWidth = 0, m_iHeight = 0;
	std::vector<std::uint8_t> m_Coverage; // 0 to 255

	int At( int _iX, int _iY ) const
	{
		return _iX < 0 || _iY < 0 || _iX >= m_iWidth || _iY >= m_iHeight ? 0 : m_Coverage[static_cast<std::size_t>( _iY ) * m_iWidth + _iX];
	}
};

namespace SEText
{
SETextPicture Render( const std::string& _Text, const SETextFont& _Font );
} // namespace SEText
