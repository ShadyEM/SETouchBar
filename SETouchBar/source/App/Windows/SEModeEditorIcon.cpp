// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cstdlib>

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <App/Windows/SEModeEditor.h>
#include <App/Windows/SEModeEditorTools.h>
#include <App/Windows/SEWindowsHelpers.h>
#include <Layers/SELayerTypes.h>
#include <Text/Windows/SEUnicode.h>

using namespace SEModeEditorTools;
using namespace SEUnicode;
using namespace SEWindowsHelpers;

std::vector<std::pair<std::string, std::string>> SEModeEditor::Palette() const
{
	std::vector<std::pair<std::string, std::string>> colors;
	const SEJson* icon = m_Doc.Find( "icon" );
	const SEJson* list = icon ? icon->Find( "colors" ) : nullptr;
	if ( list )
	{
		for ( const auto& member : list->m_Members )
		{
			colors.push_back( { member.first, member.second.m_Text } );
		}
	}
	return colors;
}

RECT SEModeEditor::SwatchArea( int _iI ) const
{
	const int x = SETOUCHBAR_ICON_LEFT + _iI % SETOUCHBAR_PER_ROW * ( SETOUCHBAR_SWATCH + 2 ),
	          y = SETOUCHBAR_PALETTE_TOP + _iI / SETOUCHBAR_PER_ROW * ( SETOUCHBAR_SWATCH + 2 );
	return ScaledArea( RECT{ x, y, x + SETOUCHBAR_SWATCH, y + SETOUCHBAR_SWATCH } );
}

void SEModeEditor::PaintIcon( HDC _Dc )
{
	if ( !m_Style )
	{
		return;
	}
	for ( int y = 0; y < SETOUCHBAR_ICON_SIZE; ++y )
	{
		for ( int x = 0; x < SETOUCHBAR_ICON_SIZE; ++x )
		{
			const RECT cell =
			    ScaledArea( RECT{ SETOUCHBAR_ICON_LEFT + x * SETOUCHBAR_CELL, SETOUCHBAR_ICON_TOP + y * SETOUCHBAR_CELL,
			                      SETOUCHBAR_ICON_LEFT + ( x + 1 ) * SETOUCHBAR_CELL, SETOUCHBAR_ICON_TOP + ( y + 1 ) * SETOUCHBAR_CELL } );
			const std::uint32_t p = m_Style->m_Icon[static_cast<std::size_t>( y * SETOUCHBAR_ICON_SIZE + x )];
			const COLORREF empty = ( x + y ) % 2 ? RGB( 225, 225, 225 ) : RGB( 245, 245, 245 );
			HBRUSH brush = CreateSolidBrush( p ? RGB( p >> 16 & 255, p >> 8 & 255, p & 255 ) : empty );
			FillRect( _Dc, &cell, brush );
			DeleteObject( brush );
		}
	}
	const auto colors = Palette();
	const int count = static_cast<int>( colors.size() );
	for ( int i = 0; i <= count + 1 && i <= 17; ++i )
	{
		// clear, the colors, and one to add
		RECT area = SwatchArea( i );
		HBRUSH brush =
		    CreateSolidBrush( i > 0 && i <= count ? ToColorRef( colors[static_cast<std::size_t>( i - 1 )].second ) : RGB( 240, 240, 240 ) );
		FillRect( _Dc, &area, brush );
		DeleteObject( brush );
		if ( i == 0 || i > count )
		{
			SetBkMode( _Dc, TRANSPARENT );
			SetTextColor( _Dc, RGB( 0, 0, 0 ) );
			DrawTextW( _Dc, i == 0 ? L"\x00d7" : L"+", 1, &area, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}
		FrameRect( _Dc, &area, static_cast<HBRUSH>( GetStockObject( GRAY_BRUSH ) ) );
		if ( i == m_iColor )
		{
			for ( COLORREF edge : { RGB( 0, 0, 0 ), RGB( 255, 255, 255 ) } )
			{
				HBRUSH frame = CreateSolidBrush( edge );
				FrameRect( _Dc, &area, frame );
				DeleteObject( frame );
				InflateRect( &area, -1, -1 );
			}
		}
	}
}

void SEModeEditor::PrepareIcon()
{
	SEJson& icon = m_Doc["icon"];
	if ( !icon.Find( "colors" ) )
	{
		icon["colors"] = SEJson::MakeObject();
	}
	SEJson& rows = icon["pixels"];
	if ( rows.m_Type != SEJson::Array )
	{
		rows = SEJson::MakeArray();
	}
	rows.m_Items.resize( SETOUCHBAR_ICON_SIZE, std::string() );
	for ( SEJson& row : rows.m_Items )
	{
		row.m_Type = SEJson::String;
		row.m_Text.resize( SETOUCHBAR_ICON_SIZE, '.' );
	}
}

void SEModeEditor::PaintCell( int _iMouseX, int _iMouseY )
{
	const int x = _iMouseX * 96 / m_iDpi - SETOUCHBAR_ICON_LEFT, y = _iMouseY * 96 / m_iDpi - SETOUCHBAR_ICON_TOP;
	if ( x < 0 || y < 0 || x >= SETOUCHBAR_ICON_SIZE * SETOUCHBAR_CELL || y >= SETOUCHBAR_ICON_SIZE * SETOUCHBAR_CELL )
	{
		return;
	}
	const auto colors = Palette();
	const char letter =
	    m_iColor > 0 && m_iColor <= static_cast<int>( colors.size() ) ? colors[static_cast<std::size_t>( m_iColor - 1 )].first[0] : '.';
	Change(
	    StrokeChange + m_iStroke,
	    [&]
	    {
		    PrepareIcon();
		    m_Doc["icon"]["pixels"].m_Items[static_cast<std::size_t>( y / SETOUCHBAR_CELL )].m_Text[static_cast<std::size_t>( x / SETOUCHBAR_CELL )] =
		        letter;
	    } );
}

void SEModeEditor::Pressed( int _iX, int _iY, bool _bRight )
{
	SetFocus( m_Window );
	const RECT bar = ScaledArea( SETOUCHBAR_PREVIEW_AREA );
	const POINT at{ _iX, _iY };
	if ( PtInRect( &bar, at ) )
	{
		m_Held = { m_Preview.KeyAt( ( _iX - bar.left ) * PreviewWidth / ( bar.right - bar.left ) ) };
		SetCapture( m_Window );
		return;
	}
	const auto colors = Palette();
	const int count = static_cast<int>( colors.size() );
	for ( int i = 0; i <= count + 1 && i <= 17; ++i )
	{
		const RECT area = SwatchArea( i );
		if ( !PtInRect( &area, at ) )
		{
			continue;
		}
		const bool adding = i > count;
		if ( adding && count >= 16 )
		{
			return;
		}
		if ( adding || ( _bRight && i > 0 ) )
		{
			std::string color = adding ? "#ffffff" : colors[static_cast<std::size_t>( i - 1 )].second;
			if ( !ChooseLayerColor( color ) )
			{
				return;
			}
			std::string letter = adding ? "" : colors[static_cast<std::size_t>( i - 1 )].first;
			for ( char c = 'a'; letter.empty(); ++c )
			{
				if ( std::none_of( colors.begin(), colors.end(), [&]( const auto& _Known ) { return _Known.first[0] == c; } ) )
				{
					letter = c;
				}
			}
			Change( 0,
			        [&]
			        {
				        PrepareIcon();
				        m_Doc["icon"]["colors"][letter] = color;
			        } );
		}
		m_iColor = i;
		const RECT icon = ScaledArea( RECT{ SETOUCHBAR_ICON_LEFT - 2, SETOUCHBAR_ICON_TOP - 2, 250, 560 } );
		InvalidateRect( m_Window, &icon, TRUE );
		return;
	}
	if ( !_bRight )
	{
		m_bPainting = true;
		++m_iStroke;
		SetCapture( m_Window );
		PaintCell( _iX, _iY );
	}
}
