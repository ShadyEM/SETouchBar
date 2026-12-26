// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include <Layers/SEGameLayers.h>
#include <Layers/SELayerTools.h>

using namespace SELayerTools;

namespace SEGameLayers
{

// A round robot on one wheel, collecting gems.
void Robot( SECanvas& _C, int _iX, int _iY, int _iFrame, SEColor _Color )
{
	const SEColor dark = SEInk::Mix( _Color, SEInk::Black, 150 );
	_C.Disc( _iX, _iY + 7, 4, dark );
	_C.Set( _iX + ( _iFrame / 3 % 2 ? 2 : -2 ), _iY + 7, SEInk::White );
	_C.RoundGradient( _iX - 9, _iY - 7, 19, 12, 4, SEInk::Mix( _Color, SEInk::White, 90 ), _Color, 255 );
	_C.Rect( _iX - 1, _iY - 4, 9, 5, SEInk::Black, 255 );
	_C.Rect( _iX + ( _iFrame / 20 % 3 ) * 2 + 1, _iY - 3, 3, 3, SEInk::White, 255 );
	_C.Rect( _iX - 5, _iY - 11, 1, 4, dark, 255 );
	_C.Disc( _iX - 5, _iY - 12, 1, _iFrame / 12 % 2 ? SEInk::White : _Color );
}

// A beetle that scuttles after it.
void Beetle( SECanvas& _C, int _iX, int _iY, int _iFrame, SEColor _Color )
{
	const SEColor dark = SEInk::Mix( _Color, SEInk::Black, 140 );
	for ( int leg = -1; leg <= 1; ++leg )
	{
		_C.Rect( _iX + leg * 5 + ( _iFrame / 4 + leg ) % 2, _iY + 4, 1, 5, dark, 255 );
	}
	_C.Disc( _iX + 8, _iY + 1, 3, dark );
	for ( int y = -7; y <= 4; ++y )
	{
		const int half = static_cast<int>( std::sqrt( static_cast<float>( 81 - ( y - 1 ) * ( y - 1 ) ) ) );
		_C.Rect( _iX - half, _iY + y, 2 * half, 1, _Color, 255 );
	}
	_C.Rect( _iX - 1, _iY - 6, 1, 10, dark, 255 );
	_C.Disc( _iX - 4, _iY - 2, 1, dark );
	_C.Disc( _iX + 4, _iY - 2, 1, dark );
}

void DrawChase( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int lane = c.m_iHeight - 13, runner = Wrap( _D.m_iFrame * 3, c.m_iWidth + 260 ) - 20;
	const int hop = static_cast<int>( _D.Beat() * 5.0f );
	for ( int x = 10; x < c.m_iWidth; x += 28 )
	{
		const int size = x / 28 % 8 == 0 ? 5 : 3;
		for ( int y = -size; x > runner && y <= size; ++y ) // a gem
		{
			c.Rect( x - size + std::abs( y ), lane + y, 2 * ( size - std::abs( y ) ) + 1, 1, Flash( _D, _L.Color( "gems", nullptr, 0 ) ), 255 );
		}
	}
	Robot( c, runner, lane - hop, _D.m_iFrame, _L.Color( "runner", nullptr, 0 ) );
	for ( int i = 0; i < _L.ColorCount( "chasers" ); ++i )
	{
		Beetle( c, runner - 60 - i * 30, lane - ( i % 2 ? hop : 0 ), _D.m_iFrame, _L.Color( "chasers", nullptr, i ) );
	}
}

void DrawSaucers( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int sway = static_cast<int>( 14 * std::sin( _D.m_iFrame * 0.03f ) );
	for ( int row = 0; row < std::max( 2, c.m_iHeight / 40 ); ++row )
	{
		const SEColor color = _L.Color( "colors", nullptr, row );
		for ( int x = 20 + row % 2 * 30; x < c.m_iWidth + 20; x += 60 )
		{
			const int at = x + ( row % 2 ? -sway : sway );
			const int y = 9 + row * 20 + static_cast<int>( std::lround( 2 * std::sin( _D.m_iFrame * 0.06f + x ) - 4 * _D.BandAt( x ) ) );
			c.Disc( at, y - 1, 5, SEInk::Mix( color, SEInk::White, 150 ) ); // the dome
			c.RoundGradient( at - 13, y, 27, 6, 3, color, SEInk::Mix( color, SEInk::Black, 120 ), 255 );
			for ( int light = 0; light < 4; ++light )
			{
				c.Rect( at - 10 + light * 6, y + 2, 2, 2, ( _D.m_iFrame / 8 + light ) % 4 == 0 ? SEInk::White : SEInk::Black, 255 );
			}
		}
	}
	const int ship = static_cast<int>( ( 0.5f + 0.45f * std::sin( _D.m_iFrame * 0.012f ) ) * c.m_iWidth );
	for ( int y = 0; y < 11; ++y ) // a small rocket
	{
		c.Rect( ship - y / 2, c.m_iHeight - 13 + y, y / 2 * 2 + 1, 1, _L.Color( "ship", nullptr, 0 ), 255 );
	}
	c.Rect( ship - 1, c.m_iHeight - 2, 3, 2, _L.Color( "shot", nullptr, 0 ), 255 );
	c.Disc( ship, c.m_iHeight - 16 - Wrap( _D.m_iFrame * 3, c.m_iHeight - 10 ), 2, Flash( _D, _L.Color( "shot", nullptr, 0 ) ) );
}

const int SETOUCHBAR_PIECE_COUNT = 6;
// Each three rows of three cells: a cross, a cup, a corner, stairs, a small L and a bar.
const int SETOUCHBAR_PIECES[SETOUCHBAR_PIECE_COUNT][3] = { { 2, 7, 2 }, { 0, 5, 7 }, { 4, 4, 7 }, { 4, 6, 3 }, { 0, 4, 6 }, { 0, 0, 7 } };

void DrawBlocks( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int cell = 10, spacing = 40;
	const auto piece = [&]( int _iShape, int _iLeft, int _iTop )
	{
		const SEColor color = Flash( _D, _L.Color( "colors", nullptr, _iShape ) );
		for ( int i = 0; i < 9; ++i )
		{
			if ( ( SETOUCHBAR_PIECES[_iShape][i / 3] >> ( 2 - i % 3 ) ) & 1 )
			{
				const int x = _iLeft + ( i % 3 ) * cell, y = _iTop + ( i / 3 ) * cell;
				c.Rect( x, y, cell, cell, color, 255 );
				c.Outline( x, y, cell, cell, 1, SEInk::Mix( color, SEInk::Black, 130 ), 255 );
				c.Rect( x + 3, y + 3, 4, 4, SEInk::Mix( color, SEInk::White, 150 ), 255 );
			}
		}
	};
	const auto shapeFor = []( int _iA, int _iB )
	{
		return static_cast<int>( Hash( _iA, _iB ) % SETOUCHBAR_PIECE_COUNT );
	};
	if ( c.m_iHeight > 2 * BarHeight ) // a picture: a pile that has grown, and pieces on their way
	{
		for ( int column = 0; column * spacing < c.m_iWidth; ++column )
		{
			const int pile = 1 + static_cast<int>( Hash( column / 2, 7 ) % static_cast<unsigned>( std::max( 1, c.m_iHeight / 90 ) ) );
			for ( int row = 1; row <= pile; ++row )
			{
				piece( shapeFor( column, row ), column * spacing, c.m_iHeight - row * 3 * cell );
			}
			if ( Hash( column, 8 ) % 3 == 0 )
			{
				const int room = std::max( 1, c.m_iHeight / cell - pile * 3 - 6 );
				piece( shapeFor( column, 9 ), column * spacing,
				       ( static_cast<int>( Hash( column, 10 ) % static_cast<unsigned>( room ) ) + _D.m_iFrame / 4 ) % room * cell );
			}
		}
		return;
	}
	for ( int column = 0; column * spacing < c.m_iWidth; ++column )
	{
		const int clock = _D.m_iFrame / 4 + static_cast<int>( Hash( column, 0 ) % 90 ), fall = clock % 9, round = clock / 9;
		for ( int part = 0; part < 2; ++part ) // the one falling, then the one that landed
		{
			const int shape = static_cast<int>( Hash( column, round - part ) % SETOUCHBAR_PIECE_COUNT );
			const int top = part == 0 ? ( fall - 3 ) * cell : 30;
			if ( part == 0 && top > 0 )
			{
				continue;
			}
			piece( shape, column * spacing, top );
		}
	}
}

void DrawMaze( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int cell = _L.Number( "size" ), half = c.m_iWidth / 2 / cell + 1;
	const SEColor wall = Flash( _D, _L.Color( "wall", nullptr, 0 ) ), gem = _L.Color( "gems", nullptr, 0 );
	// The same to the left and right of the middle, and always a way through: each
	// cell has a wall either beside it or below it, never both.
	for ( int row = 0; row * cell < c.m_iHeight; ++row )
	{
		for ( int column = 0; column < half; ++column )
		{
			const int y = row * cell;
			const bool beside = Hash( column, row + 77 ) & 1;
			for ( int side = 0; side < 2; ++side )
			{
				const int x = c.m_iWidth / 2 + ( side ? column * cell : -( column + 1 ) * cell );
				if ( beside )
				{
					c.Rect( side ? x + cell - 1 : x - 1, y - 1, 2, cell + 2, wall, 255 );
				}
				else
				{
					c.Rect( x - 1, y + cell - 1, cell + 2, 2, wall, 255 );
				}
				const int size = Hash( column, row ) % 23 == 0 ? 3 : 1;
				c.Rect( x + cell / 2 - size / 2, y + cell / 2 - size / 2, size, size, gem, 255 );
			}
		}
	}
}

void DrawSnakes( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int across = c.m_iWidth / 6, down = c.m_iHeight / 6, around = 2 * ( across + down ) - 4;
	const auto spot = [&]( int _iAt ) // cells around the edge, clockwise
	{
		int at = Wrap( _iAt, around );
		if ( at < across )
		{
			return std::pair<int, int>{ at, 0 };
		}
		at -= across;
		if ( at < down - 1 )
		{
			return std::pair<int, int>{ across - 1, at + 1 };
		}
		at -= down - 1;
		if ( at < across - 1 )
		{
			return std::pair<int, int>{ across - 2 - at, down - 1 };
		}
		return std::pair<int, int>{ 0, down - 2 - ( at - ( across - 1 ) ) };
	};
	const SEColor color = Flash( _D, _L.Color( "color", nullptr, 0 ) );
	const int count = _L.Number( "count" ), length = _L.Number( "length" ) + static_cast<int>( _D.Bass() * 12.0f );
	for ( int snake = 0; snake < count; ++snake )
	{
		const int head = _D.m_iFrame / 2 + snake * around / count;
		for ( int i = 0; i < length; ++i )
		{
			const auto [x, y] = spot( head - i );
			c.Rect( x * 6, y * 6, 5, 5, color, 255 );
		}
		const auto [x, y] = spot( ( head / 40 + 1 ) * 40 + 5 ); // its next meal
		if ( _D.m_iFrame / 10 % 2 )
		{
			c.Rect( x * 6 + 1, y * 6 + 1, 3, 3, color, 255 );
		}
	}
}

// facing: 1 looks right, -1 left. move: 0 guards, 1 punches, 2 kicks, 3 is hit.
void Fighter( SECanvas& _C, float _fX, float _fGround, int _iFacing, int _iMove, float _fBob, SEColor _Color )
{
	const float f = static_cast<float>( _iFacing ), lean = _iMove == 3 ? -7.f : _iMove ? 4.f : 0.f;
	const float hip = _fGround - 17 + _fBob, neck = hip - 14, top = _fX + lean * f;
	Limb( _C, _fX, hip, _fX - 7 * f, _fGround - 8, 2, _Color ); // back leg
	Limb( _C, _fX - 7 * f, _fGround - 8, _fX - 10 * f, _fGround, 2, _Color );
	if ( _iMove == 2 )
	{
		Limb( _C, _fX, hip, _fX + 23 * f, hip - 9, 2, _Color );
	}
	else
	{
		Limb( _C, _fX, hip, _fX + 8 * f, _fGround - 9, 2, _Color );
		Limb( _C, _fX + 8 * f, _fGround - 9, _fX + 7 * f, _fGround, 2, _Color );
	}
	Limb( _C, _fX, hip, top, neck, 3, _Color );
	_C.Disc( static_cast<int>( top + 2 * f ), static_cast<int>( neck - 7 ), 5, _Color );
	if ( _iMove == 1 )
	{
		Limb( _C, top, neck + 2, top + 21 * f, neck + 1, 2, _Color );
	}
	else if ( _iMove == 3 )
	{
		Limb( _C, top, neck + 2, top + 9 * f, neck + 11, 2, _Color );
	}
	else
	{
		Limb( _C, top, neck + 2, top + 6 * f, neck + 8, 2, _Color );
		Limb( _C, top + 6 * f, neck + 8, top + 12 * f, neck + 1, 2, _Color );
	}
}

void DrawFighters( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int spacing = _L.Number( "spacing" ), ground = c.m_iHeight - 1 - _L.Number( "bottom" );
	for ( int pair = 0; pair * spacing < c.m_iWidth; ++pair )
	{
		const int clock = _D.m_iFrame + static_cast<int>( Hash( pair, 3 ) % 200 ), round = clock / 45, step = clock % 45;
		const std::uint32_t chance = Hash( pair * 7 + 1, _D.m_fReact > 0.0f ? round + _D.m_pMusic->m_iBeatCount : round );
		const bool onBeat = _D.Beat() > 0.25f;
		const bool strikes = onBeat || ( step >= 18 && step < 32 && chance % 4 != 0 ), leftStrikes = ( chance >> 3 ) & 1;
		const int blow = ( chance >> 5 ) & 1 ? 2 : 1;
		const float center = pair * spacing + spacing / 2.f + 14 * std::sin( clock * 0.02f + pair );
		const float bob = std::sin( clock * 0.25f );
		Fighter( c, center - 16, static_cast<float>( ground ), 1, strikes ? ( leftStrikes ? blow : 3 ) : 0, bob,
		         _L.Color( "colors", nullptr, pair * 2 ) );
		Fighter( c, center + 16, static_cast<float>( ground ), -1, strikes ? ( leftStrikes ? 3 : blow ) : 0, -bob,
		         _L.Color( "colors", nullptr, pair * 2 + 1 ) );
		const int since = onBeat ? static_cast<int>( ( 1.0f - _D.m_pMusic->m_fBeat ) * 10.0f ) : step - 18;
		if ( strikes && since < 8 )
		{
			// the spark where it lands
			const int x = static_cast<int>( center ) + ( leftStrikes ? 9 : -9 ), y = ground - 29, reach = 4 + since;
			for ( int i = 0; i < 8; ++i )
			{
				Limb( c, static_cast<float>( x ), static_cast<float>( y ), x + std::cos( Tau * i / 8 ) * reach * ( i % 2 ? 0.6f : 1.f ),
				      y + std::sin( Tau * i / 8 ) * reach * ( i % 2 ? 0.6f : 1.f ), 0, _L.Color( "spark", nullptr, 0 ) );
			}
		}
	}
}

void DrawHealth( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int thick = _L.Number( "thickness" ), top = _L.Number( "top" ), middle = c.m_iWidth / 2, gap = 24, length = std::max( 0, middle - gap - 8 );
	const int clock = Wrap( _D.m_iFrame, 1500 ), round = _D.m_iFrame / 1500;
	for ( int side = 0; side < 2; ++side )
	{
		// Each blow takes a piece; a new round fills the bars again.
		int left = 100;
		for ( int blow = 0; blow < clock / 90; ++blow )
		{
			left -= static_cast<int>( Hash( blow * 2 + side, round ) % 11 );
		}
		const int full = length * std::max( 6, left ) / 100;
		const int x = side ? middle + gap : middle - gap - length;
		c.Rect( x - 2, top - 2, length + 4, thick + 4, _L.Color( "frame", nullptr, 0 ), 255 );
		c.Rect( x, top, length, thick, _L.Color( "lost", nullptr, 0 ), 255 );
		const SEColor color = _L.Color( left < 30 && _D.m_iFrame / 10 % 2 ? "low" : "color", nullptr, 0 );
		for ( int y = 0; y < thick; ++y ) // empties toward the middle
		{
			c.Rect( side ? x : x + length - full, top + y, full, 1, SEInk::Mix( SEInk::Mix( color, SEInk::White, 90 ), color, y * 255 / thick ),
			        255 );
		}
	}
	c.Disc( middle, top + thick / 2, thick / 2 + 3, _L.Color( "frame", nullptr, 0 ) );
	c.Disc( middle, top + thick / 2, thick / 2 + 1, _L.Color( _D.m_iFrame / 25 % 2 ? "color" : "low", nullptr, 0 ) );
}

void DrawEnergy( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int size = static_cast<int>( _L.Number( "size" ) * ( 1.0f + 0.6f * _D.Beat() ) ), y = c.m_iHeight / 2, half = c.m_iWidth / 2,
	          travel = half / 14 + 1;
	const int step = Wrap( _D.m_iFrame, travel + 70 ), boom = step - travel;
	for ( int side = 0; side < 2 && boom < 0; ++side )
	{
		const int x = side ? c.m_iWidth - step * 14 : step * 14, back = side ? 1 : -1;
		const SEColor color = _L.Color( "colors", nullptr, side );
		for ( int i = 14; i >= 0; --i )
		{
			const int wobble = static_cast<int>( std::lround( 4 * std::sin( _D.m_iFrame * 0.6f + i ) ) );
			const int r = size * ( 15 - i ) / 15;
			c.Rect( x + back * i * 8 - r, y + wobble - r / 2, 2 * r, r, color, 150 - i * 9 );
		}
		c.Disc( x, y, size, color );
		c.Disc( x, y, size * 2 / 3, SEInk::Mix( color, SEInk::White, 130 ) );
		c.Disc( x, y, size / 3, SEInk::White );
	}
	if ( boom < 0 || boom >= 24 )
	{
		return;
	}
	for ( int x = std::max( 0, half - boom * 16 ); x < std::min( c.m_iWidth, half + boom * 16 ); x += 2 )
	{
		c.Rect( x, 0, 2, c.m_iHeight, _L.Color( "colors", nullptr, x < half ? 0 : 1 ), 200 - boom * 8 );
	}
}

} // namespace SEGameLayers
