// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cmath>
#include <vector>

#include <Layers/SEComputerLayers.h>
#include <Layers/SELayerTools.h>

using namespace SELayerTools;

namespace SEComputerLayers
{

void DrawRasterBars( SELayerDrawing& _D, const SELayer& _L )
{
	const int count = _L.ColorCount( "colors" );
	for ( int y = 0; y < _D.m_Canvas.m_iHeight; y += 4 )
	{
		if ( const int bar = Wrap( y / 4 + _D.m_iFrame / 5, 24 ); bar < count )
		{
			_D.m_Canvas.Rect( 0, y, _D.m_Canvas.m_iWidth, 4, Flash( _D, _L.Color( "colors", nullptr, bar ) ), 255 );
		}
	}
}

void DrawCopperBars( SELayerDrawing& _D, const SELayer& _L )
{
	const SECanvas& c = _D.m_Canvas;
	const int count = _L.Number( "count" );
	for ( int i = 0; i < count; ++i )
	{
		const int center = c.m_iHeight / 2 + static_cast<int>( 26 * c.m_iHeight / BarHeight * std::sin( _D.m_iFrame * 0.04f + i * 1.1f ) );
		const SEColor color = Hue( i / static_cast<float>( count ) + _D.m_iFrame * 0.001f );
		const int half = 6 * c.m_iHeight / BarHeight + static_cast<int>( _D.Beat() * 6.0f );
		for ( int y = -half; y <= half; ++y )
		{
			_D.m_Canvas.Rect( 0, center + y, _D.m_Canvas.m_iWidth, 1, color, 200 - std::abs( y ) * 180 / half );
		}
	}
}

void DrawBall( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int path = std::max( 1, c.m_iWidth - 50 ), ball = std::abs( Wrap( _D.m_iFrame * 3, 2 * path ) - path ) + 25;
	const int cy = c.m_iHeight - 23 - static_cast<int>( 16 * c.m_iHeight / BarHeight * std::abs( std::sin( _D.m_iFrame * 0.07f ) ) );
	for ( int dy = -20; dy <= 20; ++dy )
	{
		for ( int dx = -20; dx <= 20; ++dx )
		{
			if ( dx * dx + dy * dy > 400 )
			{
				continue;
			}
			const float across = std::asin( dx / std::sqrt( 401.f - dy * dy ) ), down = std::asin( dy / 20.5f );
			const int check = static_cast<int>( std::floor( across * 2.5f + _D.m_iFrame * 0.06f ) ) + static_cast<int>( std::floor( down * 2.5f ) );
			c.Set( ball + dx, cy + dy, Flash( _D, _L.Color( "colors", nullptr, check & 1 ) ) );
		}
	}
}

void DrawProgress( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	for ( int x = Wrap( _D.m_iFrame * 2, 48 ) - 48; x < c.m_iWidth; x += 48 )
	{
		const int thick = _L.Number( "thickness" ) + static_cast<int>( _D.BandAt( x ) * 4.0f );
		c.Rect( x, 0, 36, thick, _L.Color( "color", nullptr, 0 ), 255 );
		c.Rect( c.m_iWidth - x - 36, c.m_iHeight - thick, 36, thick, _L.Color( "color", nullptr, 0 ), 255 );
	}
}

void DrawChecker( SELayerDrawing& _D, const SELayer& _L )
{
	const int size = _L.Number( "size" ), swap = _D.m_fReact > 0.0f ? _D.m_pMusic->m_iBeatCount : 0; // colors trade places on the beat
	const SEColor colors[] = { _L.Color( "colors", nullptr, 0 ), _L.Color( "colors", nullptr, 1 ) };
	FillByPlace( _D, 1, [&]( int _iX, int _iY ) { return colors[( _iX / size + _iY / size + swap ) & 1]; } );
}

void DrawDiagonals( SELayerDrawing& _D, const SELayer& _L )
{
	const int size = _L.Number( "size" ), count = _L.ColorCount( "colors" );
	const int width = _D.m_pRing ? _D.m_pRing->m_iWidth : _D.m_Canvas.m_iWidth, height = _D.m_pRing ? _D.m_pRing->m_iHeight : _D.m_Canvas.m_iHeight;
	std::vector<SEColor> stripes( static_cast<std::size_t>( width / 4 + height / 4 + 2 ) ); // by how far right and down
	for ( std::size_t i = 0; i < stripes.size(); ++i )
	{
		stripes[i] = Flash( _D, _L.Color( "colors", nullptr, Wrap( static_cast<int>( i ) - _D.m_iFrame / 3, size * count ) / size ) );
	}
	FillByPlace( _D, _D.m_pRing ? 1 : 4, [&]( int _iX, int _iY ) { return stripes[static_cast<std::size_t>( _iX / 4 + _iY / 4 )]; } );
}

// As the border of a ZX Spectrum while it loads from tape: wide, even bands during
// the tone at the start, then a narrow or a wide pair for each bit.
void DrawLoading( SELayerDrawing& _D, const SELayer& _L )
{
	const int tone = 250, data = 900; // frames
	const int size = _L.Number( "size" ), clock = Wrap( _D.m_iFrame, tone + data );
	const bool isTone = clock < tone;
	const char* const colors = isTone ? "tone" : "data";
	const SEColor pair[] = { Flash( _D, _L.Color( colors, nullptr, 0 ) ), Flash( _D, _L.Color( colors, nullptr, 1 ) ) };
	std::vector<SEColor> bands; // from top to bottom, over and over
	for ( int bit = 0; bit < ( isTone ? 1 : 97 ); ++bit )
	{
		const int thick = std::max( 1, isTone ? size : Hash( bit, 21 ) & 1 ? size * 4 / 5 : size * 2 / 5 );
		bands.insert( bands.end(), static_cast<std::size_t>( thick ), pair[0] );
		bands.insert( bands.end(), static_cast<std::size_t>( thick ), pair[1] );
	}
	const int roll = isTone ? clock : clock * 2;
	std::vector<SEColor> rows( static_cast<std::size_t>( _D.m_pRing ? _D.m_pRing->m_iHeight : _D.m_Canvas.m_iHeight ) );
	for ( std::size_t y = 0; y < rows.size(); ++y )
	{
		rows[y] = bands[( y + static_cast<std::size_t>( roll ) ) % bands.size()];
	}
	FillByPlace( _D, 1, [&]( int, int _iY ) { return rows[static_cast<std::size_t>( _iY )]; } );
}

void DrawBeam( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int beam = Wrap( _D.m_iFrame, std::max( 150, c.m_iHeight + 30 ) );
	for ( int y = 0; y < c.m_iHeight; ++y )
	{
		c.Rect( 0, y, c.m_iWidth, 1,
		        SEInk::Mix( _L.Color( "color", nullptr, 0 ), _L.Color( "beam", nullptr, 0 ),
		                    std::clamp( 160 - std::abs( y - beam ) * 16 + static_cast<int>( _D.Bass() * 90.0f ), 0, 255 ) ),
		        255 );
	}
}

void DrawMosaic( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	for ( int x = 0; x < c.m_iWidth; x += 8 )
	{
		const int tall = ( 5 + static_cast<int>( _D.BandAt( x ) * 11.0f ) ) * c.m_iHeight / BarHeight;
		const std::uint32_t bits = Hash( x / 8 + _D.m_iFrame / 10, 5 );
		c.Rect( x, 0, 7, tall, _L.Color( "colors", nullptr, x / 64 ), bits & 1 ? 255 : 60 );
		c.Rect( x, c.m_iHeight - tall, 7, tall, _L.Color( "colors", nullptr, x / 64 + 3 ), bits & 2 ? 255 : 60 );
	}
}

void DrawCode( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int cycle = std::max( 170, c.m_iHeight + 110 ), longer = std::max( 1, c.m_iHeight / 120 );
	const SEColor head = _L.Color( "head", nullptr, 0 ), tail = Flash( _D, _L.Color( "color", nullptr, 0 ) );
	for ( int column = 0; column * 14 < c.m_iWidth; ++column )
	{
		const int speed = 1 + static_cast<int>( Hash( column, 0 ) % 3 ), length = 90 * longer + static_cast<int>( _D.BandAt( column * 14 ) * 70.0f );
		const int front = Wrap( _D.m_iFrame * speed + static_cast<int>( Hash( column, 1 ) % static_cast<unsigned>( cycle ) ), cycle );
		for ( int row = 0; row * 14 < c.m_iHeight; ++row )
		{
			const int behind = front - row * 14;
			if ( behind < 0 || behind > length )
			{
				continue;
			}
			const SEColor color = behind < 14 ? head : SEInk::Mix( tail, SEInk::Black, behind * 255 / length );
			const std::uint32_t shape = Hash( column * 31 + row, _D.m_iFrame / 12 + row );
			for ( int i = 0; i < 15; ++i ) // an invented 3 by 5 character
			{
				if ( ( shape >> i ) & 1 )
				{
					c.Rect( column * 14 + ( i % 3 ) * 3, row * 14 + ( i / 3 ) * 2, 3, 2, color, 255 );
				}
			}
		}
	}
}

} // namespace SEComputerLayers
