// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <windows.h>

/// Text rendering with GDI.

/// How strongly each pixel is covered by text, 0-255.
struct SEMask
{
	int m_iWidth = 0, m_iHeight = 0;
	std::vector<std::uint8_t> m_Coverage;
};

/// Renders one line of text, centered vertically in the given height.
inline SEMask RenderText( const wchar_t* _wszText, int _iHeight, int _iFontSize )
{
	HDC dc = CreateCompatibleDC( nullptr );
	HFONT font = CreateFontW( -_iFontSize, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
	                          ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI" );
	HGDIOBJ oldFont = SelectObject( dc, font );
	RECT area{};
	DrawTextW( dc, _wszText, -1, &area, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX );

	SEMask mask;
	mask.m_iWidth = area.right > 0 ? area.right : 1;
	mask.m_iHeight = _iHeight;
	mask.m_Coverage.resize( static_cast<std::size_t>( mask.m_iWidth ) * _iHeight );

	BITMAPINFO info{};
	info.bmiHeader.biSize = sizeof( info.bmiHeader );
	info.bmiHeader.biWidth = mask.m_iWidth;
	info.bmiHeader.biHeight = -_iHeight; // negative: rows run top to bottom
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	void* bits = nullptr;
	if ( HBITMAP bitmap = CreateDIBSection( dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0 ) )
	{
		HGDIOBJ oldBitmap = SelectObject( dc, bitmap );
		SetTextColor( dc, RGB( 255, 255, 255 ) );
		SetBkMode( dc, TRANSPARENT );
		area = { 0, 0, mask.m_iWidth, _iHeight };
		DrawTextW( dc, _wszText, -1, &area, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX );
		GdiFlush();
		const auto* source = static_cast<const RGBQUAD*>( bits );
		for ( std::size_t i = 0; i < mask.m_Coverage.size(); ++i )
		{
			mask.m_Coverage[i] = source[i].rgbGreen;
		}
		SelectObject( dc, oldBitmap );
		DeleteObject( bitmap );
	}
	SelectObject( dc, oldFont );
	DeleteObject( font );
	DeleteDC( dc );
	return mask;
}
