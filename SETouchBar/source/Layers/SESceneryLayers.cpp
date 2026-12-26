// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>

#include <Layers/SESceneryLayers.h>
#include <Layers/SELayerTools.h>

using namespace SELayerTools;

namespace SESceneryLayers
{

void DrawDrift( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	for ( int x = 0; x < c.m_iWidth; x += 2 )
	{
		c.Rect( x, 0, 2, c.m_iHeight, _L.Color( "color", nullptr, 0 ),
		        static_cast<int>( std::min( 255.0f, _L.Amount() * ( 1.0f + 1.5f * _D.Beat() ) ) * Noise( x * 0.004f - _D.m_iFrame * 0.01f, 3 ) ) );
	}
}

void DrawHills( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int tall = _L.Number( "height" ) * c.m_iHeight / BarHeight / 4;
	for ( int x = 0; x < c.m_iWidth; x += 4 )
	{
		const int hill = static_cast<int>( tall * Noise( ( x / 4 + _D.m_iFrame / 3 ) * 0.05f, 1 ) + _D.BandAt( x ) * 5.0f ) * 4;
		c.Rect( x, c.m_iHeight - hill, 4, hill, _L.Color( "color", nullptr, 0 ), 255 );
	}
}

void DrawClouds( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	for ( int x = 0; x < c.m_iWidth; x += 4 )
	{
		for ( int row = 0; row <= c.m_iHeight / 120; ++row )
		{
			if ( Noise( ( x / 4 + _D.m_iFrame / 6 ) * 0.08f, 9.0f + row * 3 ) > 0.68f )
			{
				c.Rect( x, 4 + row * 28, 4, 8, _L.Color( "color", nullptr, 0 ), _L.Amount() );
			}
		}
	}
}

void DrawGround( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	for ( int x = 0; x < c.m_iWidth; x += 4 )
	{
		c.Rect( x, c.m_iHeight - 8, 4, 8, _L.Color( Wrap( x / 4 + _D.m_iFrame / 2, 8 ) == 0 ? "marks" : "color", nullptr, 0 ), 255 );
	}
}

int HorizonOf( const SECanvas& _C )
{
	return _C.m_iHeight * 34 / BarHeight;
}

void DrawSunset( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int horizon = HorizonOf( c ), scale = std::max( 1, c.m_iHeight / BarHeight );
	const int radius = static_cast<int>( _L.Number( "size" ) * scale * ( 1.0f + 0.4f * _D.Beat() ) );
	const int suns = scale > 1 ? 1 : 3; // one is enough for a picture
	c.Gradient( 0, 0, c.m_iWidth, horizon, _L.Color( "sky", nullptr, 0 ), _L.Color( "glow", nullptr, 0 ) );
	for ( int sun = c.m_iWidth / ( 2 * suns ); sun < c.m_iWidth; sun += std::max( 1, c.m_iWidth / suns ) )
	{
		for ( int y = 2; y < horizon; ++y )
		{
			const int up = horizon - y, half = static_cast<int>( std::sqrt( std::max( 0, radius * radius - up * up ) ) );
			if ( up < 20 * scale && Wrap( y + _D.m_iFrame / 6, 6 * scale ) < 2 * scale )
			{
				continue; // slats
			}
			c.Rect( sun - half, y, 2 * half, 1, SEInk::Mix( _L.Color( "sun", nullptr, 0 ), _L.Color( "sunset", nullptr, 0 ), y * 255 / horizon ),
			        255 );
		}
	}
}

void DrawGrid( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int horizon = HorizonOf( c ), lines = 5 + ( c.m_iHeight - BarHeight ) / 40;
	c.Rect( 0, horizon, c.m_iWidth, c.m_iHeight - horizon, _L.Color( "floor", nullptr, 0 ), 255 );
	for ( int i = 0; i < lines; ++i )
	{
		// lines rushing closer
		const float nearness = ( i + ( _D.m_iFrame % 20 ) / 20.f ) / lines;
		c.Rect( 0, horizon + static_cast<int>( nearness * nearness * ( c.m_iHeight - horizon ) ), c.m_iWidth, 1,
		        Flash( _D, _L.Color( "across", nullptr, 0 ) ), 255 );
	}
	const SEColor along = Flash( _D, _L.Color( "along", nullptr, 0 ) );
	for ( int i = -40; i <= 40; ++i )
	{
		for ( int y = horizon; y < c.m_iHeight; ++y )
		{
			if ( c.m_iHeight <= 2 * BarHeight )
			{
				c.Set( c.m_iWidth / 2 + i * ( 28 + ( y - horizon ) * 3 ), y, along );
			}
			else // closer together, and without gaps
			{
				c.Rect( c.m_iWidth / 2 + i * ( 28 + y - horizon ) - std::max( 0, -i ), y, std::max( 1, std::abs( i ) ), 1, along, 255 );
			}
		}
	}
}

void DrawTwinkle( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	for ( int i = 0; i < _L.Number( "count" ); ++i )
	{
		c.Set( Hash( i, 0 ) % c.m_iWidth, Hash( i, 1 ) % c.m_iHeight,
		       SEInk::Mix( SEInk::Black, _L.Color( "color", nullptr, 0 ),
		                   std::min( 255, 60 + static_cast<int>( Hash( i, _D.m_iFrame / 20 ) & 127 ) + static_cast<int>( _D.Beat() * 120.0f ) ) ) );
	}
}

void DrawFire( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const SEColor ember = _L.Color( "ember", nullptr, 0 ), flameColor = _L.Color( "flame", nullptr, 0 ), core = _L.Color( "core", nullptr, 0 ),
	              smoke = _L.Color( "smoke", nullptr, 0 );
	const float tall = _L.Number( "height" ) / 100.f;
	std::vector<float> push( static_cast<std::size_t>( c.m_iWidth / 4 + 1 ) ); // each part of the fire follows its own notes
	for ( std::size_t i = 0; i < push.size(); ++i )
	{
		push[i] = 0.2f * _D.Level() + 0.45f * _D.BandAt( static_cast<int>( i ) * 4 ) + 0.15f * _D.Beat();
	}
	for ( int y = 0; y < c.m_iHeight; y += 3 )
	{
		for ( int x = 0; x < c.m_iWidth; x += 4 )
		{
			const float up = 1 - y / static_cast<float>( c.m_iHeight );
			const float flame =
			    0.65f * Noise( x * 0.02f, y * 0.05f + _D.m_iFrame * 0.09f ) + 0.35f * Noise( x * 0.06f, y * 0.1f + _D.m_iFrame * 0.17f );
			const int heat =
			    std::clamp( static_cast<int>( 255 * ( flame * 1.7f + tall + push[static_cast<std::size_t>( x / 4 )] - up * 1.15f ) ), 0, 255 );
			c.Rect( x, y, 4, 3,
			        heat < 90    ? SEInk::Mix( smoke, ember, heat * 255 / 90 )
			        : heat < 180 ? SEInk::Mix( ember, flameColor, ( heat - 90 ) * 255 / 90 )
			                     : SEInk::Mix( flameColor, core, ( heat - 180 ) * 255 / 75 ),
			        255 );
		}
	}
}

void DrawPlasma( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const float t = _D.m_iFrame * 0.03f, detail = _L.Number( "detail" ) / 100.f;
	for ( int y = 0; y < c.m_iHeight; y += 4 )
	{
		for ( int x = 0; x < c.m_iWidth; x += 4 )
		{
			const SERing::SESpot at = _D.m_pRing ? _D.m_pRing->OnScreen( x, y ) : SERing::SESpot{ x, y };
			const float v = std::sin( at.m_iX * 0.012f * detail + t ) + std::sin( at.m_iY * 0.07f * detail - t * 1.3f ) +
			                std::sin( ( at.m_iX + at.m_iY * 4 ) * 0.008f * detail + t * 0.7f ) +
			                std::sin( std::sqrt( ( at.m_iX - 1085.f ) * ( at.m_iX - 1085.f ) * 0.0004f + at.m_iY * 0.6f ) + t );
			c.Rect( x, y, 4, 4, Flash( _D, Hue( v * ( 0.16f + 0.10f * _D.Bass() ) + t * 0.05f ) ), _L.Amount() );
		}
	}
}

void DrawWarp( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const SEColor distant = _L.Color( "far", nullptr, 0 ), closeBy = _L.Color( "near", nullptr, 0 );
	for ( int i = 0; i < _L.Number( "count" ); ++i )
	{
		const int age = Wrap( _D.m_iFrame * 2 + static_cast<int>( Hash( i, 0 ) % 200 ), 200 );
		const float nearness = 1 / ( 1.06f - age / 200.f ); // 1 to 17
		const float x = ( static_cast<int>( Hash( i, 1 ) % 600 ) - 300 ) * nearness * 0.6f,
		            y = ( static_cast<int>( Hash( i, 2 ) % 60 ) - 30 ) * nearness * 0.35f * c.m_iHeight / BarHeight;
		const int length = 1 + static_cast<int>( nearness * nearness * ( 0.25f + 0.4f * _D.Beat() ) ), size = nearness > 6 ? 3 : nearness > 3 ? 2 : 1;
		c.Rect( c.m_iWidth / 2 + static_cast<int>( x ) - ( x < 0 ? length : 0 ), c.m_iHeight / 2 + static_cast<int>( y ), length, size,
		        SEInk::Mix( distant, closeBy, std::min( 255, age * 2 ) ), 255 );
	}
}

void DrawLava( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const float t = _D.m_iFrame * 0.015f;
	const float swell = 1.0f + 0.7f * _D.Bass() + 0.3f * _D.Beat();
	const float scale = static_cast<float>( c.m_iHeight ) / BarHeight; // of the blobs
	const int spacing = 155, count = static_cast<int>( c.m_iWidth / scale ) / spacing + 2;
	const SEColor top = _L.Color( "top", nullptr, 0 ), bottom = _L.Color( "bottom", nullptr, 0 ), edge = _L.Color( "edge", nullptr, 0 ),
	              core = _L.Color( "core", nullptr, 0 );
	for ( int x = 0; x < c.m_iWidth; x += 4 )
	{
		const float atX = x / scale;
		const int nearest = static_cast<int>( atX ) / spacing;
		for ( int y = 0; y < c.m_iHeight; y += 4 )
		{
			float heat = 0;
			for ( int i = std::max( 0, nearest - 1 ); i < std::min( count, nearest + 3 ); ++i )
			{
				const float dx = atX - ( i * spacing + 50 * std::sin( t * 0.7f + i * 1.9f ) );
				const float dy = ( y / scale - ( 30 + 34 * std::sin( t + i * 2.3f ) ) ) * 1.4f;
				heat += swell * ( 700.f + 260 * ( Hash( i, 0 ) & 1 ) ) / ( dx * dx + dy * dy + 90 );
			}
			c.Rect( x, y, 4, 4,
			        heat > 1 ? SEInk::Mix( edge, core, std::min( 255, static_cast<int>( ( heat - 1 ) * 160 ) ) )
			                 : SEInk::Mix( SEInk::Mix( top, bottom, y * 255 / c.m_iHeight ), edge, static_cast<int>( heat * heat * 110 ) ),
			        255 );
		}
	}
}

void DrawLightning( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	// It strikes on the beat, and now and then when there is no music.
	const bool onBeat = _D.m_fReact > 0.0f && _D.m_pMusic->m_fBeat > 0.02f;
	const int round = onBeat ? _D.m_pMusic->m_iBeatCount : _D.m_iFrame / 70;
	const int step = onBeat ? static_cast<int>( ( 1.0f - _D.m_pMusic->m_fBeat ) * 13.0f ) : Wrap( _D.m_iFrame, 70 );
	if ( step > 12 )
	{
		return;
	}
	const SEColor color = _L.Color( "color", nullptr, 0 );
	c.Rect( 0, 0, c.m_iWidth, c.m_iHeight, color, step % 6 < 3 ? 60 - step * 4 : 0 );
	for ( int bolt = 0; bolt < _L.Number( "count" ); ++bolt )
	{
		int x = static_cast<int>( Hash( bolt, round ) % static_cast<unsigned>( c.m_iWidth ) );
		for ( int y = 0; y < c.m_iHeight; y += 6 )
		{
			const int to = x + static_cast<int>( Hash( bolt * 31 + y, round ) % 27 ) - 13;
			Limb( c, static_cast<float>( x ), static_cast<float>( y ), static_cast<float>( to ), static_cast<float>( y + 6 ), 1,
			      SEInk::Mix( color, SEInk::White, 255 - step * 18 ) );
			x = to;
		}
	}
}

void DrawEmbers( SELayerDrawing& _D, const SELayer& _L )
{
	SECanvas& c = _D.m_Canvas;
	const int size = 3 + static_cast<int>( _D.Beat() * 3.0f );
	for ( int i = 0; i < _L.Number( "count" ); ++i )
	{
		const int life = 60 + static_cast<int>( Hash( i, 4 ) % 80 ), age = Wrap( _D.m_iFrame + static_cast<int>( Hash( i, 5 ) % 200 ), life );
		const int x = static_cast<int>( Hash( i, 6 ) % static_cast<unsigned>( c.m_iWidth ) ) + static_cast<int>( 8 * std::sin( age * 0.09f + i ) );
		c.Rect( x, c.m_iHeight - age * c.m_iHeight / life, size, size, _L.Color( "colors", nullptr, i ), 255 - age * 200 / life );
	}
}

namespace
{

// The meadow. Lengths are in heights of the picture, so that a wide one shows more
// of the land rather than a stretched one.

float Grain( int _iX, int _iY )
{
	std::uint32_t h = static_cast<std::uint32_t>( _iX ) * 374761393u + static_cast<std::uint32_t>( _iY ) * 668265263u;
	h = ( h ^ ( h >> 13 ) ) * 1274126177u;
	return static_cast<float>( ( h ^ ( h >> 16 ) ) & 0xffff ) / 65535.0f;
}

float FineNoise( float _fX, float _fY )
{
	const float left = std::floor( _fX ), top = std::floor( _fY );
	const int x = static_cast<int>( left ), y = static_cast<int>( top );
	float u = _fX - left, v = _fY - top;
	u = u * u * ( 3 - 2 * u );
	v = v * v * ( 3 - 2 * v );
	const float above = Grain( x, y ) + ( Grain( x + 1, y ) - Grain( x, y ) ) * u;
	const float below = Grain( x, y + 1 ) + ( Grain( x + 1, y + 1 ) - Grain( x, y + 1 ) ) * u;
	return above + ( below - above ) * v;
}

// Several sizes of noise on top of each other, 0 to 1.
float Fractal( float _fX, float _fY, int _iOctaves )
{
	float sum = 0, weight = 0.5f, total = 0;
	for ( int i = 0; i < _iOctaves; ++i )
	{
		sum += FineNoise( _fX, _fY ) * weight;
		total += weight;
		weight *= 0.5f;
		_fX = _fX * 2.03f + 17.1f;
		_fY = _fY * 2.03f + 9.7f;
	}
	return sum / total;
}

float Smooth( float _fFrom, float _fTo, float _fX )
{
	const float t = std::clamp( ( _fX - _fFrom ) / ( _fTo - _fFrom ), 0.0f, 1.0f );
	return t * t * ( 3 - 2 * t );
}

SEColor Blend( SEColor _A, SEColor _B, float _fAmount )
{
	return SEInk::Mix( _A, _B, static_cast<int>( std::clamp( _fAmount, 0.0f, 1.0f ) * 255.0f ) );
}

SEColor MeadowAt( float _fX, float _fY )
{
	const float farHill = 0.635f + 0.045f * std::sin( _fX * 1.7f + 0.6f ) + 0.018f * std::sin( _fX * 4.1f );
	const float nearHill = 0.735f + 0.085f * std::sin( _fX * 1.15f + 3.4f ) + 0.012f * std::sin( _fX * 3.3f + 1.0f );
	if ( _fY < std::min( farHill, nearHill ) )
	{
		const SEColor sky = Blend( { 38, 98, 214 }, { 168, 208, 248 }, std::pow( _fY / 0.68f, 1.25f ) );
		// Clouds lie flatter towards the horizon.
		const float flat = 1.6f + _fY * 3.2f;
		const float cloud = Fractal( _fX * 1.5f + 4.0f, _fY * flat * 1.5f, 6 );
		const float light = Fractal( _fX * 1.5f + 4.05f, _fY * flat * 1.5f + 0.09f, 4 );
		const float cover = Smooth( 0.53f, 0.74f, cloud ) * 0.92f;
		return Blend( sky, Blend( { 255, 255, 255 }, { 196, 212, 236 }, Smooth( 0.45f, 0.75f, light ) * 0.6f ), cover );
	}
	const bool isNear = _fY >= nearHill;
	const float hill = isNear ? nearHill : farHill, depth = _fY - hill;
	const float shade = Fractal( _fX * 2.2f + ( isNear ? 0.0f : 50.0f ), _fY * 5.0f, 4 );      // shadows of clouds
	const float grass = Fractal( _fX * 130.0f, _fY * ( isNear ? 210.0f : 330.0f ), 3 ) - 0.5f; // blades
	SEColor color = isNear ? Blend( { 122, 190, 52 }, { 50, 122, 22 }, depth / 0.33f ) : Blend( { 134, 194, 84 }, { 88, 160, 56 }, depth / 0.16f );
	color = Blend( color, { 26, 84, 16 }, Smooth( 0.42f, 0.72f, shade ) * 0.42f );
	return grass > 0 ? Blend( color, { 190, 224, 96 }, grass * ( isNear ? 0.75f : 0.35f ) )
	                 : Blend( color, { 18, 66, 10 }, -grass * ( isNear ? 0.85f : 0.4f ) );
}

} // namespace

void DrawMeadow( SELayerDrawing& _D, const SELayer& )
{
	SECanvas& c = _D.m_Canvas;
	const int fine = c.m_iHeight <= 4 * BarHeight ? 2 : 1; // the bar is drawn many times a second
	const auto draw = [&]( int _iFirst, int _iStep )
	{
		for ( int y = _iFirst; y < c.m_iHeight; y += _iStep )
		{
			for ( int x = 0; x < c.m_iWidth; x += fine )
			{
				c.Rect( x, y, fine, 1, MeadowAt( ( x + _D.m_iFrame * 0.25f ) / c.m_iHeight, static_cast<float>( y ) / c.m_iHeight ), 255 );
			}
		}
	};
	// A wallpaper has many times the pixels of the bar. Leaves room for the rest of the computer.
	const int count = c.m_iHeight <= 4 * BarHeight ? 1 : std::clamp( static_cast<int>( std::thread::hardware_concurrency() ) / 2, 1, 8 );
	std::vector<std::thread> threads;
	for ( int i = 1; i < count; ++i )
	{
		threads.emplace_back( draw, i, count );
	}
	draw( 0, count );
	for ( std::thread& thread : threads )
	{
		thread.join();
	}
}

} // namespace SESceneryLayers
