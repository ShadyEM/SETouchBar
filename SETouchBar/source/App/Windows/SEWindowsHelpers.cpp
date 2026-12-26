// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <App/Windows/SEWindowsHelpers.h>

namespace SEWindowsHelpers
{

std::wstring WindowText( HWND _Window )
{
	std::wstring text( static_cast<std::size_t>( GetWindowTextLengthW( _Window ) ) + 1, L'\0' );
	text.resize( static_cast<std::size_t>( GetWindowTextW( _Window, text.data(), static_cast<int>( text.size() ) ) ) );
	return text;
}

std::vector<SEFace> SampleFaces()
{
	return { { "ESC", SEInk::Red },
		     { SEIcon::Previous, SEInk::Magenta },
		     { SEIcon::Play, SEInk::Green },
		     { SEIcon::Next, SEInk::Magenta },
		     { std::string( SEIcon::Speaker ) + "+", SEInk::Cyan },
		     { "FN", SEInk::White } };
}

void DrawPixels( HDC _Dc, const RECT& _To, const std::uint32_t* _pPixels, int _iWidth, int _iHeight, int _iQuality )
{
	BITMAPINFO info{};
	info.bmiHeader.biSize = sizeof( info.bmiHeader );
	info.bmiHeader.biWidth = _iWidth;
	info.bmiHeader.biHeight = -_iHeight;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	SetStretchBltMode( _Dc, _iQuality );
	StretchDIBits( _Dc, _To.left, _To.top, _To.right - _To.left, _To.bottom - _To.top, 0, 0, _iWidth, _iHeight, _pPixels, &info, DIB_RGB_COLORS,
	               SRCCOPY );
}

void DrawScreen( HDC _Dc, const RECT& _To, SEBarScreen& _Screen, int _iWidth, int _iHeight, const std::set<int>& _Held, const SEMusicFrame* _pMusic )
{
	const SEColor* pixels = _Screen.Render( static_cast<int>( GetTickCount64() / 20 % 1000000 ), _Held, _pMusic, 256 );
	std::vector<std::uint32_t> image( static_cast<std::size_t>( _iWidth ) * _iHeight );
	for ( std::size_t i = 0; i < image.size(); ++i )
	{
		image[i] = static_cast<std::uint32_t>( pixels[i].m_R << 16 | pixels[i].m_G << 8 | pixels[i].m_B );
	}
	DrawPixels( _Dc, _To, image.data(), _iWidth, _iHeight, HALFTONE );
}

void DrawModeIcon( HDC _Dc, int _iX, int _iY, int _iSize, const SEModeStyle& _Style, COLORREF _Background )
{
	std::vector<std::uint32_t> pixels = _Style.m_Icon;
	for ( std::uint32_t& p : pixels )
	{
		if ( !p )
		{
			p = static_cast<std::uint32_t>( GetRValue( _Background ) << 16 | GetGValue( _Background ) << 8 | GetBValue( _Background ) );
		}
	}
	DrawPixels( _Dc, { _iX, _iY, _iX + _iSize, _iY + _iSize }, pixels.data(), SETOUCHBAR_ICON_SIZE, SETOUCHBAR_ICON_SIZE, COLORONCOLOR );
}

} // namespace SEWindowsHelpers
