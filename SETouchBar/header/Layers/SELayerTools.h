// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <cstdint>

#include <Layers/SELayer.h>

/// Small things the layers share. Layers are made for the bar, which is 60 pixels
/// high. On a taller picture, such as a wallpaper, they grow or repeat.
namespace SELayerTools
{
constexpr float Tau = 6.2831853f;
constexpr int BarHeight = 60;

struct SELayerBox
{
	int m_iX, m_iY, m_iW, m_iH;
};

/// A number that looks random but is always the same for the same two.
std::uint32_t Hash( int _iA, int _iB );

/// Smooth noise, 0 to 1.
float Noise( float _fX, float _fY );

/// 0 to 1 goes once around the color wheel.
SEColor Hue( float _fT );

int Wrap( int _iValue, int _iSize );

/// The key, or the whole bar, less the layer's insets.
SELayerBox BoxOf( const SELayerDrawing& _D, const SELayer& _L );

/// The layer's color for the key being drawn.
SEColor Own( const SELayerDrawing& _D, const SELayer& _L, const char* _szName );

/// Makes a color flash toward white with the beat.
SEColor Flash( const SELayerDrawing& _D, SEColor _Color );

/// Fills the picture by place: what is drawn for x and y of the bar, or of the
/// screen for a border, so that all sides of that match up. _iStep: size of a block.
template <typename SEPaint>
void FillByPlace( SELayerDrawing& _D, int _iStep, const SEPaint& _Paint )
{
	SECanvas& c = _D.m_Canvas;
	for ( int y = 0; y < c.m_iHeight; y += _iStep )
	{
		for ( int x = 0; x < c.m_iWidth; x += _iStep )
		{
			const SERing::SESpot at = _D.m_pRing ? _D.m_pRing->OnScreen( x, y ) : SERing::SESpot{ x, y };
			if ( _iStep == 1 )
			{
				c.At( x, y ) = _Paint( at.m_iX, at.m_iY );
			}
			else
			{
				c.Rect( x, y, _iStep, _iStep, _Paint( at.m_iX, at.m_iY ), 255 );
			}
		}
	}
}

/// A line with round ends.
void Limb( SECanvas& _C, float _fX1, float _fY1, float _fX2, float _fY2, int _iThick, SEColor _Color );
} // namespace SELayerTools
