// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include <TouchBar/SEColor.h>

namespace SEInk
{
constexpr SEColor Black{ 0, 0, 0 }, Blue{ 0, 0, 255 }, Red{ 255, 0, 0 }, Magenta{ 255, 0, 255 }, Green{ 0, 255, 0 }, Cyan{ 0, 255, 255 },
    Yellow{ 255, 255, 0 }, White{ 255, 255, 255 };

/// _iAmount: 0 (all _A) to 255 (all _B)
inline SEColor Mix( SEColor _A, SEColor _B, int _iAmount )
{
	const auto part = [_iAmount]( int _iFrom, int _iTo )
	{
		return static_cast<std::uint8_t>( _iFrom + ( _iTo - _iFrom ) * _iAmount / 255 );
	};
	return { part( _A.m_R, _B.m_R ), part( _A.m_G, _B.m_G ), part( _A.m_B, _B.m_B ) };
}
} // namespace SEInk

/// A picture of the bar, with the few drawing operations the modes need.
class SECanvas
{
public:
	SECanvas( int _iWidth, int _iHeight ) : m_iWidth( _iWidth ), m_iHeight( _iHeight ), m_Pixels( static_cast<std::size_t>( _iWidth ) * _iHeight ) {}

	void Set( int _iX, int _iY, SEColor _C )
	{
		if ( _iX >= 0 && _iY >= 0 && _iX < m_iWidth && _iY < m_iHeight )
		{
			At( _iX, _iY ) = _C;
		}
	}

	void Blend( int _iX, int _iY, SEColor _C, int _iAmount )
	{
		if ( _iX >= 0 && _iY >= 0 && _iX < m_iWidth && _iY < m_iHeight )
		{
			At( _iX, _iY ) = SEInk::Mix( At( _iX, _iY ), _C, _iAmount );
		}
	}

	void Rect( int _iX, int _iY, int _iW, int _iH, SEColor _C, int _iAmount )
	{
		for ( int j = std::max( _iY, 0 ); j < std::min( _iY + _iH, m_iHeight ); ++j )
		{
			for ( int i = std::max( _iX, 0 ); i < std::min( _iX + _iW, m_iWidth ); ++i )
			{
				At( i, j ) = _iAmount == 255 ? _C : SEInk::Mix( At( i, j ), _C, _iAmount );
			}
		}
	}

	void Gradient( int _iX, int _iY, int _iW, int _iH, SEColor _Top, SEColor _Bottom )
	{
		for ( int j = 0; j < _iH; ++j )
		{
			Rect( _iX, _iY + j, _iW, 1, SEInk::Mix( _Top, _Bottom, j * 255 / std::max( _iH - 1, 1 ) ), 255 );
		}
	}

	void Outline( int _iX, int _iY, int _iW, int _iH, int _iThick, SEColor _C, int _iAmount )
	{
		Rect( _iX, _iY, _iW, _iThick, _C, _iAmount );
		Rect( _iX, _iY + _iH - _iThick, _iW, _iThick, _C, _iAmount );
		Rect( _iX, _iY + _iThick, _iThick, _iH - 2 * _iThick, _C, _iAmount );
		Rect( _iX + _iW - _iThick, _iY + _iThick, _iThick, _iH - 2 * _iThick, _C, _iAmount );
	}

	/// Light from the top left; swap the colors for a pressed look.
	void Bevel( int _iX, int _iY, int _iW, int _iH, int _iThick, SEColor _Light, SEColor _Dark )
	{
		for ( int i = 0; i < _iThick; ++i )
		{
			Rect( _iX + i, _iY + i, _iW - 2 * i, 1, _Light, 255 );
			Rect( _iX + i, _iY + i, 1, _iH - 2 * i, _Light, 255 );
			Rect( _iX + i, _iY + _iH - 1 - i, _iW - 2 * i, 1, _Dark, 255 );
			Rect( _iX + _iW - 1 - i, _iY + i, 1, _iH - 2 * i, _Dark, 255 );
		}
	}

	void RoundGradient( int _iX, int _iY, int _iW, int _iH, int _iRadius, SEColor _Top, SEColor _Bottom, int _iAmount )
	{
		for ( int j = 0; j < _iH; ++j )
		{
			const int inset = CornerInset( j, _iH, _iRadius );
			Rect( _iX + inset, _iY + j, _iW - 2 * inset, 1, SEInk::Mix( _Top, _Bottom, j * 255 / std::max( _iH - 1, 1 ) ), _iAmount );
		}
	}

	void Disc( int _iCx, int _iCy, int _iRadius, SEColor _C )
	{
		for ( int y = -_iRadius; y <= _iRadius; ++y )
		{
			for ( int x = -_iRadius; x <= _iRadius; ++x )
			{
				if ( x * x + y * y <= _iRadius * _iRadius + _iRadius / 2 )
				{
					Set( _iCx + x, _iCy + y, _C );
				}
			}
		}
	}

	/// One bit per pixel, the highest of `columns` bits leftmost.
	void Sprite( const std::uint16_t* _pRows, int _iCount, int _iColumns, int _iX, int _iY, int _iScale, SEColor _C )
	{
		for ( int j = 0; j < _iCount; ++j )
		{
			for ( int i = 0; i < _iColumns; ++i )
			{
				if ( ( _pRows[j] >> ( _iColumns - 1 - i ) ) & 1 )
				{
					Rect( _iX + i * _iScale, _iY + j * _iScale, _iScale, _iScale, _C, 255 );
				}
			}
		}
	}

	static int CornerInset( int _iRow, int _iH, int _iRadius )
	{
		const int fromEdge = std::min( _iRow, _iH - 1 - _iRow );
		if ( fromEdge >= _iRadius )
		{
			return 0;
		}
		const int up = _iRadius - fromEdge;
		int inset = 0;
		while ( inset < _iRadius && ( _iRadius - inset ) * ( _iRadius - inset ) + up * up > _iRadius * _iRadius )
		{
			++inset;
		}
		return inset;
	}

	SEColor& At( int _iX, int _iY ) { return m_Pixels[static_cast<std::size_t>( _iY ) * m_iWidth + _iX]; }

	const int m_iWidth, m_iHeight;
	std::vector<SEColor> m_Pixels;
};
