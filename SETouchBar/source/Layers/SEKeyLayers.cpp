// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cmath>
#include <vector>

#include <Layers/SEKeyLayers.h>
#include <Layers/SELayerTools.h>

using namespace SELayerTools;

namespace SEKeyLayers
{

void DrawLabel( SELayerDrawing& _D, const SELayer& _L )
{
	const SEKeyView& k = *_D.m_pKey;
	const SETextPicture& text = *k.m_pText;
	SECanvas& c = _D.m_Canvas;
	int insetLeft = _L.Number( "left" ), insetRight = _L.Number( "right" );
	if ( k.m_bTight ) // no badge beside it, and little room
	{
		const int most = std::max( 0, ( k.m_iWidth - _D.m_iTaken - text.m_iWidth ) / 2 );
		insetLeft = insetRight = std::min( { insetLeft, insetRight, most } );
	}
	const int left = k.m_iX + insetLeft, right = k.m_iX + k.m_iWidth - _D.m_iTaken - insetRight;
	const int room = right - left,
	          top = ( c.m_iHeight - text.m_iHeight ) / 2 + _L.Number( "down" ) - static_cast<int>( std::lround( _D.Beat() * 4.0f ) );
	const bool scrolling = k.m_bScrolls && text.m_iWidth > room;
	const int loop = text.m_iWidth + 160;
	const SEColor color = Own( _D, _L, "color" ), to = _L.Has( "to" ) ? Own( _D, _L, "to" ) : color;
	const bool glints = _L.Has( "glint" );
	const SEColor glint = Own( _D, _L, "glint" );
	const int sweep = ( _D.m_iFrame * 16 ) % ( c.m_iWidth * 3 );
	for ( int x = std::max( left, 0 ); x < std::min( right, c.m_iWidth ); ++x )
	{
		const int column = scrolling ? Wrap( x - left + _D.m_iFrame * 2, loop ) : x - left - ( room - text.m_iWidth ) / 2;
		if ( column < 0 || column >= text.m_iWidth )
		{
			continue;
		}
		for ( int y = 0; y < text.m_iHeight; ++y )
		{
			const int amount = text.At( column, y );
			if ( !amount )
			{
				continue;
			}
			const int distance = x + top + y - sweep;
			c.Blend( x, top + y, glints && distance >= 0 && distance < 32 ? glint : SEInk::Mix( color, to, y * 255 / text.m_iHeight ), amount );
		}
	}
}

void DrawTapeBorder( SELayerDrawing& _D, const SELayer& _L )
{
	const SEKeyView& k = *_D.m_pKey;
	const int thick = _L.Number( "thickness" );
	const char* name = k.m_bActive ? "loading" : "colors";
	for ( int x = k.m_iX; x < k.m_iX + k.m_iWidth; x += 4 )
	{
		const int turn = k.m_bActive ? static_cast<int>( Hash( ( x / 4 + _D.m_iFrame * 3 ) / 4, 0 ) & 0xffff ) : ( x / 4 + _D.m_iFrame / 2 ) / 12;
		const SEColor color = Flash( _D, _L.Color( name, _D.m_pKey, turn ) );
		_D.m_Canvas.Rect( x, 0, 4, thick, color, 255 );
		_D.m_Canvas.Rect( x, _D.m_Canvas.m_iHeight - thick, 4, thick, color, 255 );
	}
}

void DrawSlashes( SELayerDrawing& _D, const SELayer& _L )
{
	const SEKeyView& k = *_D.m_pKey;
	const int stripe = std::max( 4, _L.Number( "thickness" ) - ( k.m_iCrowd > 10 ? 8 : k.m_iCrowd > 8 ? 4 : 0 ) );
	const int border = _L.Number( "inset" ), count = _L.ColorCount( "colors" );
	const int end = k.m_iX + k.m_iWidth - count * stripe, lean = ( _D.m_Canvas.m_iHeight - 2 * border ) / 4;
	const SEColor paper = Own( _D, _L, "paper" );
	for ( int row = 0; row < lean; ++row )
	{
		const int shift = ( lean - 1 - row - lean / 2 ) * 4, y = border + row * 4;
		const int from = k.m_iX == 0 ? 0 : k.m_iX + shift;
		_D.m_Canvas.Rect( from, y, end + shift - from, 4, paper, 255 );
		for ( int i = 0; i < count; ++i )
		{
			_D.m_Canvas.Rect( end + shift + i * stripe, y, stripe, 4, Flash( _D, _L.Color( "colors", _D.m_pKey, i ) ), 255 );
		}
	}
	_D.m_iTaken = count * stripe;
}

void DrawAnalyzer( SELayerDrawing& _D, const SELayer& _L )
{
	const SELayerBox b = BoxOf( _D, _L );
	const SEColor low = _L.Color( "low", _D.m_pKey, 0 ), middle = _L.Color( "middle", _D.m_pKey, 0 ), high = _L.Color( "high", _D.m_pKey, 0 );
	for ( int bar = b.m_iX + 6; bar + 6 <= b.m_iX + b.m_iW - 4; bar += 8 )
	{
		const float wave = Noise( bar * 0.05f, _D.m_iFrame * 0.16f );
		const int height = static_cast<int>( ( b.m_iH - 6 ) * std::min( 1.0f, 0.05f + _D.BandAt( bar ) * ( 0.7f + 0.6f * wave ) ) );
		for ( int i = 0; i < height; i += 3 )
		{
			const int heat = i * 255 / ( b.m_iH - 6 );
			_D.m_Canvas.Rect( bar, b.m_iY + b.m_iH - 5 - i, 6, 2,
			                  heat < 128 ? SEInk::Mix( low, middle, heat * 2 ) : SEInk::Mix( middle, high, heat * 2 - 255 ), _L.Amount() );
		}
	}
}

void DrawFlower( SELayerDrawing& _D, const SELayer& _L )
{
	if ( _D.m_pKey->m_bTight )
	{
		return; // the letter needs the room
	}
	const int cx = _D.m_pKey->m_iX + _L.Number( "left" ), cy = _D.m_Canvas.m_iHeight / 2;
	const int turning = ( ( _D.m_iFrame + _D.m_pKey->m_iIndex * 11 ) / 6 ) % 8;
	const float reach = 10.0f + 4.0f * _D.Beat();
	for ( int i = 0; i < 8; ++i )
	{
		const float angle = Tau * i / 8;
		const int x = cx + static_cast<int>( std::lround( std::cos( angle ) * reach ) );
		const int y = cy + static_cast<int>( std::lround( std::sin( angle ) * reach ) );
		_D.m_Canvas.Disc( x, y, 5, SEInk::Mix( Own( _D, _L, "petals" ), SEInk::Black, 165 ) );
		_D.m_Canvas.Disc( x, y, 4, Own( _D, _L, i == turning ? "turning" : "petals" ) );
	}
	_D.m_Canvas.Disc( cx, cy, 5, Own( _D, _L, "center" ) );
}

void DrawBuddy( SELayerDrawing& _D, const SELayer& _L )
{
	if ( _D.m_pKey->m_bTight )
	{
		return; // the letter needs the room
	}
	const SEColor color = Own( _D, _L, "colors" );
	const int x = _D.m_pKey->m_iX + _L.Number( "left" );
	const int y =
	    _D.m_Canvas.m_iHeight / 2 + static_cast<int>( std::lround( 2 * std::sin( _D.m_iFrame * 0.08f + _D.m_pKey->m_iIndex ) - 7 * _D.Beat() ) );
	_D.m_Canvas.RoundGradient( x - 10, y + 1, 20, 17, 9, SEInk::Mix( color, SEInk::White, 90 ), color, 255 );
	_D.m_Canvas.Disc( x, y - 7, 7, SEInk::Mix( color, SEInk::Black, 50 ) );
	_D.m_Canvas.Disc( x, y - 7, 6, color );
	_D.m_Canvas.Disc( x - 2, y - 9, 2, SEInk::Mix( color, SEInk::White, 180 ) );
}

void DrawCursor( SELayerDrawing& _D, const SELayer& _L )
{
	const SEKeyView& k = *_D.m_pKey;
	if ( k.m_bScrolls || !( ( _D.m_iFrame / 25 + k.m_iIndex ) % 2 ) )
	{
		return;
	}
	const int x = k.m_iX + ( k.m_iWidth + k.m_pText->m_iWidth ) / 2;
	if ( x + 14 < k.m_iX + k.m_iWidth - 8 )
	{
		_D.m_Canvas.Rect( x, 16, 12, 28, Own( _D, _L, "color" ), 255 );
	}
}

void DrawUnderline( SELayerDrawing& _D, const SELayer& _L )
{
	const SEKeyView& k = *_D.m_pKey;
	if ( k.m_bActive || ( k.m_iIndex == Wrap( _D.m_iFrame / 50, k.m_iCrowd ) && _D.m_iFrame / 12 % 2 ) )
	{
		_D.m_Canvas.Rect( k.m_iX + ( k.m_iWidth - k.m_pText->m_iWidth ) / 2, _L.Number( "top" ), std::min( k.m_pText->m_iWidth, k.m_iWidth - 36 ),
		                  3 + static_cast<int>( _D.Beat() * 4.0f ), Own( _D, _L, "color" ), 255 );
	}
}

void DrawFocus( SELayerDrawing& _D, const SELayer& _L )
{
	const SELayerBox b = BoxOf( _D, _L );
	for ( int i = b.m_iX; i < b.m_iX + b.m_iW; i += 4 )
	{
		_D.m_Canvas.Rect( i, b.m_iY, 2, 2, Own( _D, _L, "color" ), 255 );
		_D.m_Canvas.Rect( i, b.m_iY + b.m_iH - 2, 2, 2, Own( _D, _L, "color" ), 255 );
	}
}

void DrawShine( SELayerDrawing& _D, const SELayer& _L )
{
	const SELayerBox b = BoxOf( _D, _L );
	const int width = _L.Number( "width" ), at = Wrap( _D.m_iFrame * 12, _D.m_Canvas.m_iWidth * 2 );
	for ( int x = std::max( b.m_iX, at ); x < std::min( b.m_iX + b.m_iW, at + width ); ++x )
	{
		_D.m_Canvas.Rect( x, b.m_iY, 1, b.m_iH, Own( _D, _L, "color" ),
		                  std::min( 255, static_cast<int>( _L.Amount() * ( 1.0f + _D.Beat() ) ) ) *
		                      ( width / 2 + 5 - std::abs( x - at - width / 2 ) ) / ( width / 2 + 5 ) );
	}
}

void DrawAnts( SELayerDrawing& _D, const SELayer& _L )
{
	const SEKeyView& k = *_D.m_pKey;
	if ( k.m_iIndex != Wrap( _D.m_iFrame / 40, k.m_iCrowd ) )
	{
		return;
	}
	const SELayerBox b = BoxOf( _D, _L );
	for ( int i = 0; i < b.m_iW; ++i )
	{
		if ( ( i + _D.m_iFrame / 2 ) / 6 % 2 )
		{
			_D.m_Canvas.Rect( b.m_iX + i, b.m_iY, 1, 2, Own( _D, _L, "color" ), 255 );
			_D.m_Canvas.Rect( b.m_iX + b.m_iW - 1 - i, b.m_iY + b.m_iH - 2, 1, 2, Own( _D, _L, "color" ), 255 );
		}
	}
}

} // namespace SEKeyLayers
