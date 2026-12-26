// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cmath>
#include <vector>

#include <Layers/SEShapeLayers.h>
#include <Layers/SELayerTools.h>

using namespace SELayerTools;

namespace SEShapeLayers
{

void DrawBox( SELayerDrawing& _D, const SELayer& _L )
{
	const SELayerBox b = BoxOf( _D, _L );
	const SEColor top = Flash( _D, Own( _D, _L, "color" ) );
	const SEColor bottom = _L.Has( "to" ) ? Flash( _D, Own( _D, _L, "to" ) ) : top;
	_D.m_Canvas.RoundGradient( b.m_iX, b.m_iY, b.m_iW, b.m_iH, std::min( { _L.Number( "radius" ), b.m_iH / 2, b.m_iW / 2 } ), top, bottom,
	                           _L.Amount() );
}

void DrawOutline( SELayerDrawing& _D, const SELayer& _L )
{
	const SELayerBox b = BoxOf( _D, _L );
	_D.m_Canvas.Outline( b.m_iX, b.m_iY, b.m_iW, b.m_iH, _L.Number( "thickness" ) + static_cast<int>( _D.Beat() * 2.0f ),
	                     Flash( _D, Own( _D, _L, "color" ) ), _L.Amount() );
}

void DrawBevel( SELayerDrawing& _D, const SELayer& _L )
{
	const SELayerBox b = BoxOf( _D, _L );
	_D.m_Canvas.Bevel( b.m_iX, b.m_iY, b.m_iW, b.m_iH, _L.Number( "thickness" ), Own( _D, _L, "light" ), Own( _D, _L, "dark" ) );
}

void DrawDivider( SELayerDrawing& _D, const SELayer& _L )
{
	const int thick = _L.Number( "thickness" ), top = _L.Number( "top" ), bottom = _D.m_Canvas.m_iHeight - _L.Number( "bottom" );
	const int x = _D.m_pKey->m_iX + _D.m_pKey->m_iWidth - thick;
	const SEColor color = Own( _D, _L, "color" );
	if ( !_L.Number( "dotted" ) )
	{
		_D.m_Canvas.Rect( x, top, thick, bottom - top, color, 255 );
	}
	else
	{
		for ( int y = top; y < bottom; y += 2 * thick )
		{
			_D.m_Canvas.Rect( x, y, thick, thick, color, 255 );
		}
	}
}

void DrawScanlines( SELayerDrawing& _D, const SELayer& _L )
{
	const SELayerBox b = BoxOf( _D, _L );
	for ( int y = b.m_iY; y < b.m_iY + b.m_iH; y += _L.Number( "step" ) )
	{
		_D.m_Canvas.Rect( b.m_iX, y, b.m_iW, 1, Own( _D, _L, "color" ), std::min( 255, static_cast<int>( _L.Amount() * ( 1.0f + _D.Beat() ) ) ) );
	}
}

void DrawEqualizer( SELayerDrawing& _D, const SELayer& _L )
{
	const SELayerBox b = BoxOf( _D, _L );
	const int width = _L.Number( "width" ), gap = std::max( 1, width / 5 ), step = _L.Number( "step" );
	const SEColor bottom = _L.Color( "color", _D.m_pKey, 0 ), top = _L.Color( "to", _D.m_pKey, 0 );
	for ( int x = b.m_iX; x + width <= b.m_iX + b.m_iW; x += width + gap )
	{
		// Neighbors share a band, so let them differ a little.
		const float differ = 0.75f + 0.5f * Noise( x * 0.11f, _D.m_iFrame * 0.12f );
		const int height = static_cast<int>( b.m_iH * std::min( 1.0f, _D.BandAt( x ) * differ ) );
		for ( int y = 0; y < height; y += step )
		{
			const int size = step > 2 ? step - 1 : step;
			_D.m_Canvas.Rect( x, b.m_iY + b.m_iH - y - size, width, size, SEInk::Mix( bottom, top, y * 255 / std::max( 1, b.m_iH ) ), _L.Amount() );
		}
	}
}

} // namespace SEShapeLayers
