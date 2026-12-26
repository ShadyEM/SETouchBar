// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>

#include <SERenderText.h>
#include <SESignInScreen.h>

namespace
{

const wchar_t SETOUCHBAR_DIGITS[] = L"1234567890";
const wchar_t SETOUCHBAR_SYMBOLS[] = L"!@#$%&*-_+=.,?/";
const wchar_t SETOUCHBAR_MORE_SYMBOLS[] = L"\"'\u00a3\u20ac^()[]{}<>:;\\|~`";

const SEColor SETOUCHBAR_FACE{ 44, 44, 52 }, SETOUCHBAR_INK{ 255, 255, 255 }, SETOUCHBAR_HELD{ 0, 190, 230 }, SETOUCHBAR_LIT{ 0, 170, 80 };
const SEColor SETOUCHBAR_RAINBOW[] = { { 255, 64, 64 }, { 255, 220, 0 }, { 0, 210, 90 }, { 0, 200, 255 } };
const int SETOUCHBAR_GAP = 6, SETOUCHBAR_STRIPE = 5, SETOUCHBAR_TEXT = 36, SETOUCHBAR_SMALL_TEXT = 26;

std::uint8_t Blend( std::uint8_t _From, std::uint8_t _To, int _iAmount )
{
	return static_cast<std::uint8_t>( _From + ( _To - _From ) * _iAmount / 255 );
}

} // namespace

SESignInScreen::SESignInScreen( int _iWidth, int _iHeight ) : m_iWidth( _iWidth ), m_iHeight( _iHeight )
{
	m_Pixels.resize( static_cast<std::size_t>( _iWidth ) * _iHeight );
	SetPage( true, false );
}

void SESignInScreen::SetPage( bool _bLetters, bool _bShift )
{
	m_bShift = _bShift;
	m_Keys = { { SESignInKey::Shift, 0, L"\u25b2" } };
	const auto add = [&]( const wchar_t* _wszCharacters, SESignInKey::eSEKind _Kind )
	{
		for ( const wchar_t* c = _wszCharacters; *c; ++c )
		{
			m_Keys.push_back( { _Kind, *c, std::wstring( 1, *c ) } );
		}
	};
	if ( _bLetters )
	{
		add( _bShift ? L"ABCDEFGHIJKLMNOPQRSTUVWXYZ" : L"abcdefghijklmnopqrstuvwxyz", SESignInKey::Letter );
	}
	else if ( _bShift )
	{
		add( SETOUCHBAR_MORE_SYMBOLS, SESignInKey::Symbol );
	}
	else
	{
		add( SETOUCHBAR_DIGITS, SESignInKey::Letter );
		add( SETOUCHBAR_SYMBOLS, SESignInKey::Symbol );
	}
	if ( !_bLetters )
	{
		m_Keys.push_back( { SESignInKey::Space, L' ', L"\u2423" } );
	}
	m_Keys.push_back( { SESignInKey::Backspace, 0, L"\u2190" } );
	m_Keys.push_back( { SESignInKey::OtherPage, 0, _bLetters ? L"123" : L"abc" } );
	m_Keys.push_back( { SESignInKey::Enter, 0, L"OK" } );
}

int SESignInScreen::KeyAt( int _iX ) const
{
	const int count = static_cast<int>( m_Keys.size() );
	for ( int i = count - 1; i > 0; --i )
	{
		if ( _iX >= LeftOf( i ) )
		{
			return i;
		}
	}
	return 0;
}

const SEColor* SESignInScreen::Render( int _iHeld )
{
	std::fill( m_Pixels.begin(), m_Pixels.end(), SEColor{} );
	for ( int i = 0; i < static_cast<int>( m_Keys.size() ); ++i )
	{
		DrawKey( i, i == _iHeld );
	}
	return m_Pixels.data();
}

void SESignInScreen::DrawKey( int _iIndex, bool _bHeld )
{
	const SESignInKey& key = m_Keys[static_cast<std::size_t>( _iIndex )];
	const int left = LeftOf( _iIndex ), right = LeftOf( _iIndex + 1 ) - SETOUCHBAR_GAP;
	const bool lit = key.m_Kind == SESignInKey::Enter || ( key.m_Kind == SESignInKey::Shift && m_bShift );
	const SEColor face = _bHeld ? SETOUCHBAR_HELD : lit ? SETOUCHBAR_LIT : SETOUCHBAR_FACE;
	for ( int y = 0; y < m_iHeight; ++y )
	{
		const SEColor color = y < m_iHeight - SETOUCHBAR_STRIPE ? face : SETOUCHBAR_RAINBOW[_iIndex * 4 / static_cast<int>( m_Keys.size() )];
		std::fill( m_Pixels.begin() + y * m_iWidth + left, m_Pixels.begin() + y * m_iWidth + right, color );
	}

	const int height = m_iHeight - SETOUCHBAR_STRIPE;
	const SEMask text = RenderText( key.m_Label.c_str(), height, key.m_Label.size() > 1 ? SETOUCHBAR_SMALL_TEXT : SETOUCHBAR_TEXT );
	const int start = ( left + right - text.m_iWidth ) / 2;
	for ( int y = 0; y < height; ++y )
	{
		for ( int x = 0; x < text.m_iWidth; ++x )
		{
			if ( start + x < left || start + x >= right )
			{
				continue;
			}
			SEColor& pixel = m_Pixels[static_cast<std::size_t>( y ) * m_iWidth + start + x];
			const int amount = text.m_Coverage[static_cast<std::size_t>( y ) * text.m_iWidth + x];
			pixel = { Blend( pixel.m_R, SETOUCHBAR_INK.m_R, amount ), Blend( pixel.m_G, SETOUCHBAR_INK.m_G, amount ),
				      Blend( pixel.m_B, SETOUCHBAR_INK.m_B, amount ) };
		}
	}
}
