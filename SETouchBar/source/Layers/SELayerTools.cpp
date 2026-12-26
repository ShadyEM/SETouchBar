// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cmath>

#include <Layers/SELayerTools.h>

float SELayerDrawing::BandAt( int _iX ) const
{
	const float at = std::clamp( static_cast<float>( _iX ) / static_cast<float>( m_Canvas.m_iWidth ), 0.0f, 1.0f ) * ( SEMusicFrame::BandCount - 1 );
	const std::size_t band = std::min<std::size_t>( static_cast<std::size_t>( at ), SEMusicFrame::BandCount - 2 );
	const float part = at - static_cast<float>( band );
	return m_fReact * ( m_pMusic->m_afBands[band] * ( 1.0f - part ) + m_pMusic->m_afBands[band + 1] * part );
}

namespace SELayerTools
{

std::uint32_t Hash( int _iA, int _iB )
{
	std::uint32_t h = static_cast<std::uint32_t>( _iA ) * 374761393u + static_cast<std::uint32_t>( _iB ) * 668265263u;
	h = ( h ^ ( h >> 13 ) ) * 1274126177u;
	return h ^ ( h >> 16 );
}

float Noise( float _fX, float _fY )
{
	const int xi = static_cast<int>( std::floor( _fX ) ), yi = static_cast<int>( std::floor( _fY ) );
	const auto corner = []( int _iA, int _iB )
	{
		return static_cast<float>( Hash( _iA, _iB ) & 1023 ) / 1023.f;
	};
	const auto ease = []( float _fT )
	{
		return _fT * _fT * ( 3 - 2 * _fT );
	};
	const float fx = ease( _fX - xi ), fy = ease( _fY - yi );
	const float top = corner( xi, yi ) * ( 1 - fx ) + corner( xi + 1, yi ) * fx;
	const float bottom = corner( xi, yi + 1 ) * ( 1 - fx ) + corner( xi + 1, yi + 1 ) * fx;
	return top * ( 1 - fy ) + bottom * fy;
}

SEColor Hue( float _fT )
{
	// 0 to 1 around the color wheel
	const auto wave = [_fT]( float _fShift )
	{
		return static_cast<std::uint8_t>( 127.5f + 127.5f * std::cos( Tau * ( _fT + _fShift ) ) );
	};
	return { wave( 0 ), wave( -1 / 3.f ), wave( 1 / 3.f ) };
}

int Wrap( int _iValue, int _iSize )
{
	return ( ( _iValue % _iSize ) + _iSize ) % _iSize;
}

SELayerBox BoxOf( const SELayerDrawing& _D, const SELayer& _L )
{
	const int x = _D.m_pKey ? _D.m_pKey->m_iX : 0, w = _D.m_pKey ? _D.m_pKey->m_iWidth : _D.m_Canvas.m_iWidth;
	const int left = _L.Number( "left" ), top = _L.Number( "top" );
	return { x + left, top, std::max( 0, w - left - _L.Number( "right" ) ), std::max( 0, _D.m_Canvas.m_iHeight - top - _L.Number( "bottom" ) ) };
}

SEColor Own( const SELayerDrawing& _D, const SELayer& _L, const char* _szName )
{
	return _L.Color( _szName, _D.m_pKey, _D.m_pKey ? _D.m_pKey->m_iIndex : 0 );
}

void Limb( SECanvas& _C, float _fX1, float _fY1, float _fX2, float _fY2, int _iThick, SEColor _Color )
{
	const int steps = std::max( 1, static_cast<int>( std::max( std::abs( _fX2 - _fX1 ), std::abs( _fY2 - _fY1 ) ) / 2 ) );
	for ( int i = 0; i <= steps; ++i )
	{
		_C.Disc( static_cast<int>( std::lround( _fX1 + ( _fX2 - _fX1 ) * i / steps ) ),
		         static_cast<int>( std::lround( _fY1 + ( _fY2 - _fY1 ) * i / steps ) ), _iThick, _Color );
	}
}

SEColor Flash( const SELayerDrawing& _D, SEColor _Color )
{
	return SEInk::Mix( _Color, SEInk::White, std::min( 255, static_cast<int>( _D.Beat() * 130.0f ) ) );
}

} // namespace SELayerTools
