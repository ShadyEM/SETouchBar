// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <windows.h>

#include <Text/SEFont.h>
#include <Text/Windows/SEUnicode.h>

struct SEFont::SEImpl
{
	HDC m_Dc = nullptr;
	HFONT m_Font = nullptr;
	HGDIOBJ m_OldFont = nullptr;
	int m_iHeight = 0;
};

SEFont::SEFont( const SETextFont* _pFont ) : m_pImpl( std::make_unique<SEImpl>() )
{
	m_pImpl->m_Dc = CreateCompatibleDC( nullptr );
	m_pImpl->m_Font =
	    CreateFontW( -_pFont->m_iHeight, 0, 0, 0, _pFont->m_bBold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET, OUT_DEFAULT_PRECIS,
	                 CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, SEUnicode::Wide( _pFont->m_Face ).c_str() );
	m_pImpl->m_OldFont = SelectObject( m_pImpl->m_Dc, m_pImpl->m_Font );
	TEXTMETRICW metrics{};
	GetTextMetricsW( m_pImpl->m_Dc, &metrics );
	m_pImpl->m_iHeight = metrics.tmHeight;
}

SEFont::~SEFont()
{
	SelectObject( m_pImpl->m_Dc, m_pImpl->m_OldFont );
	DeleteObject( m_pImpl->m_Font );
	DeleteDC( m_pImpl->m_Dc );
}

int SEFont::Height() const
{
	return m_pImpl->m_iHeight;
}

int SEFont::WidthOf( char _cLetter ) const
{
	SIZE size{};
	GetTextExtentPoint32A( m_pImpl->m_Dc, &_cLetter, 1, &size );
	return size.cx;
}

void SEFont::Draw( const std::vector<SELetter>& _Letters, int _iTop, SETextPicture* _pPicture ) const
{
	if ( _pPicture->m_iWidth == 0 )
	{
		return;
	}
	HDC dc = m_pImpl->m_Dc;
	BITMAPINFO info{};
	info.bmiHeader.biSize = sizeof( info.bmiHeader );
	info.bmiHeader.biWidth = _pPicture->m_iWidth;
	info.bmiHeader.biHeight = -_pPicture->m_iHeight;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	void* bits = nullptr;
	HBITMAP bitmap = CreateDIBSection( dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0 );
	if ( !bitmap )
	{
		return;
	}
	HGDIOBJ oldBitmap = SelectObject( dc, bitmap );
	SetTextColor( dc, RGB( 255, 255, 255 ) );
	SetBkMode( dc, TRANSPARENT );
	for ( const SELetter& letter : _Letters )
	{
		TextOutA( dc, letter.m_iLeft, _iTop, &letter.m_cLetter, 1 );
	}
	GdiFlush();
	const auto* source = static_cast<const std::uint32_t*>( bits );
	for ( std::size_t i = 0; i < _pPicture->m_Coverage.size(); ++i )
	{
		_pPicture->m_Coverage[i] = static_cast<std::uint8_t>( source[i] >> 8 );
	}
	SelectObject( dc, oldBitmap );
	DeleteObject( bitmap );
}
