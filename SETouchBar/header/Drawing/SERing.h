// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <algorithm>

/// A border around a screen, and the long picture that is wrapped around it: from
/// the middle of the bottom to the left, all the way around and back. The top of
/// the picture is at the outside. The sides meet at the corners as those of a
/// picture frame do.
struct SERing
{
	struct SESpot
	{
		int m_iX, m_iY;
	};

	int m_iWidth = 0, m_iHeight = 0; // of the screen inside and out

	int Length() const { return 2 * ( m_iWidth + m_iHeight ); }

	/// Where a spot of the border is in the picture.
	SESpot InPicture( int _iX, int _iY ) const
	{
		const int half = m_iWidth / 2, right = m_iWidth - 1 - _iX, below = m_iHeight - 1 - _iY;
		const int depth = std::min( { _iX, _iY, right, below } );
		if ( depth == _iY )
		{
			return { half + m_iHeight + _iX, depth };
		}
		if ( depth == below )
		{
			return { _iX < half ? half - 1 - _iX : 2 * m_iHeight + m_iWidth + half + right, depth };
		}
		return { depth == _iX ? half + below : half + m_iHeight + m_iWidth + _iY, depth };
	}

	/// The other way around.
	SESpot OnScreen( int _iX, int _iY ) const
	{
		int along = _iX - m_iWidth / 2;
		if ( along < 0 )
		{
			return { -1 - along, m_iHeight - 1 - _iY };
		}
		if ( along < m_iHeight )
		{
			return { _iY, m_iHeight - 1 - along };
		}
		along -= m_iHeight;
		if ( along < m_iWidth )
		{
			return { along, _iY };
		}
		along -= m_iWidth;
		if ( along < m_iHeight )
		{
			return { m_iWidth - 1 - _iY, along };
		}
		return { m_iWidth - 1 - ( along - m_iHeight ), m_iHeight - 1 - _iY };
	}
};
