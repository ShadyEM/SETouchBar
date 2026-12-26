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

std::vector<SEJson>* SEModeEditor::LayersOf( int _iGroup )
{
	for ( auto& member : m_Doc.m_Members )
	{
		if ( member.first == SETOUCHBAR_GROUPS[_iGroup] && member.second.m_Type == SEJson::Array )
		{
			return &member.second.m_Items;
		}
	}
	return nullptr;
}

SEJson* SEModeEditor::Layer()
{
	std::vector<SEJson>* list = LayersOf( m_iGroup );
	return list && m_iIndex >= 0 && m_iIndex < static_cast<int>( list->size() ) ? &( *list )[static_cast<std::size_t>( m_iIndex )] : nullptr;
}

std::string SEModeEditor::TextIn( const SEJson& _Json, const char* _szName )
{
	const SEJson* value = _Json.Find( _szName );
	return value ? value->m_Text : "";
}

void SEModeEditor::FillLayers()
{
	m_bFilling = true;
	SendMessageW( m_Layers, WM_SETREDRAW, FALSE, 0 );
	const LRESULT top = SendMessageW( m_Layers, LB_GETTOPINDEX, 0, 0 );
	SendMessageW( m_Layers, LB_RESETCONTENT, 0, 0 );
	m_Places.clear();
	const auto add = [&]( const std::wstring& _Text, int _iGroup, int _iIndex )
	{
		SendMessageW( m_Layers, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>( _Text.c_str() ) );
		if ( _iGroup == m_iGroup && _iIndex == m_iIndex )
		{
			SendMessageW( m_Layers, LB_SETCURSEL, m_Places.size(), 0 );
		}
		m_Places.push_back( { _iGroup, _iIndex } );
	};
	for ( int group = 0; group < 3; ++group )
	{
		add( SETOUCHBAR_GROUP_TITLES[group], group, -1 );
		if ( const std::vector<SEJson>* list = LayersOf( group ) )
		{
			for ( std::size_t i = 0; i < list->size(); ++i )
			{
				const std::string when = TextIn( ( *list )[i], "when" );
				add( L"    " + Wide( TextIn( ( *list )[i], "type" ) + ( when.empty() ? "" : "  (" + when + ")" ) ), group, static_cast<int>( i ) );
			}
		}
	}
	SendMessageW( m_Layers, LB_SETTOPINDEX, static_cast<WPARAM>( top ), 0 );
	SendMessageW( m_Layers, WM_SETREDRAW, TRUE, 0 );
	InvalidateRect( m_Layers, nullptr, TRUE );
	m_bFilling = false;
}

void SEModeEditor::ShowLayer()
{
	m_bFilling = true;
	for ( const SESettingRow& row : m_Rows )
	{
		for ( HWND window : { row.m_Label, row.m_Slider, row.m_Number } )
		{
			if ( window )
			{
				DestroyWindow( window );
			}
		}
		for ( HWND window : row.m_Swatches )
		{
			DestroyWindow( window );
		}
	}
	m_Rows.clear();
	if ( m_When )
	{
		DestroyWindow( m_When );
	}
	if ( m_WhenLabel )
	{
		DestroyWindow( m_WhenLabel );
	}
	m_When = m_WhenLabel = nullptr;

	const SEJson* chosen = Layer();
	const SELayerType* type = chosen ? SELayerTypes::Find( TextIn( *chosen, "type" ) ) : nullptr;
	SetWindowTextW( m_Heading, type ? Wide( type->m_szName ).c_str() : L"Nothing chosen" );
	SetWindowTextW( m_Help, type ? Wide( type->m_szHelp ).c_str() : L"Choose a layer to change it, or Add one here." );
	int y = SETOUCHBAR_ROWS_TOP;
	if ( type && m_iGroup == 1 )
	{
		m_WhenLabel = Label( L"when", SETOUCHBAR_RIGHT, y + 4, 80, 18, false );
		m_When = Control( L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, SETOUCHBAR_WHEN, SETOUCHBAR_RIGHT + 84, y, 200, 400, false );
		const std::string now = TextIn( *chosen, "when" );
		bool known = false;
		for ( const char* choice : SETOUCHBAR_WHEN_CHOICES )
		{
			const LRESULT at = SendMessageW( m_When, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>( *choice ? Wide( choice ).c_str() : L"always" ) );
			if ( now == choice )
			{
				SendMessageW( m_When, CB_SETCURSEL, static_cast<WPARAM>( at ), 0 );
				known = true;
			}
		}
		if ( !known ) // one written by hand
		{
			SendMessageW( m_When, CB_SETCURSEL,
			              static_cast<WPARAM>( SendMessageW( m_When, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>( Wide( now ).c_str() ) ) ), 0 );
		}
		y += SETOUCHBAR_ROW_HEIGHT;
	}
	if ( type )
	{
		for ( const SELayerField& field : type->m_Fields )
		{
			const int id = SETOUCHBAR_FIRST_ROW + static_cast<int>( m_Rows.size() ) * 100;
			SESettingRow row{ &field };
			row.m_Label = Label( Wide( field.m_szName ), SETOUCHBAR_RIGHT, y + 4, 80, 18, false );
			if ( field.m_Kind == SELayerField::Number )
			{
				const SEJson* value = chosen->Find( field.m_szName );
				const int number = value ? static_cast<int>( value->m_dNumber ) : std::atoi( field.m_szFallback );
				row.m_Slider = Control( TRACKBAR_CLASSW, L"", WS_TABSTOP | TBS_NOTICKS, id, SETOUCHBAR_RIGHT + 78, y, 250, 24, false );
				SendMessageW( row.m_Slider, TBM_SETRANGEMIN, FALSE, field.m_iLow );
				SendMessageW( row.m_Slider, TBM_SETRANGEMAX, FALSE, field.m_iHigh );
				SendMessageW( row.m_Slider, TBM_SETPOS, TRUE, number );
				row.m_Number =
				    Control( L"EDIT", std::to_wstring( number ), WS_TABSTOP | ES_AUTOHSCROLL, id + 1, SETOUCHBAR_RIGHT + 336, y, 60, 24, false );
			}
			else
			{
				row.m_Colors = ColorsOf( *chosen, field );
				const int count = static_cast<int>( row.m_Colors.size() );
				const bool more = field.m_Kind == SELayerField::Colors ? count < 16 : count == 0;
				const int each = std::min( 44, 308 / std::max( 1, count + more ) );
				for ( int i = 0; i < count + more; ++i )
				{
					row.m_Swatches.push_back( Control( L"BUTTON", i < count ? Wide( row.m_Colors[static_cast<std::size_t>( i )] ) : L"Add a color",
					                                   WS_TABSTOP | BS_OWNERDRAW, id + 10 + i, SETOUCHBAR_RIGHT + 84 + i * each, y, each - 3, 24,
					                                   false ) );
				}
			}
			m_Rows.push_back( row );
			y += SETOUCHBAR_ROW_HEIGHT;
		}
	}
	m_bFilling = false;
	InvalidateRect( m_Window, nullptr, TRUE );
}

void SEModeEditor::DrawSwatch( const DRAWITEMSTRUCT& _Item )
{
	const int row = ( static_cast<int>( _Item.CtlID ) - SETOUCHBAR_FIRST_ROW ) / 100,
	          at = ( static_cast<int>( _Item.CtlID ) - SETOUCHBAR_FIRST_ROW ) % 100 - 10;
	if ( row < 0 || row >= static_cast<int>( m_Rows.size() ) || at < 0 )
	{
		return;
	}
	const std::vector<std::string>& colors = m_Rows[static_cast<std::size_t>( row )].m_Colors;
	const std::string color = at < static_cast<int>( colors.size() ) ? colors[static_cast<std::size_t>( at )] : "+";
	RECT area = _Item.rcItem;
	HBRUSH brush = CreateSolidBrush( color[0] == '#' ? ToColorRef( color ) : GetSysColor( COLOR_BTNFACE ) );
	FillRect( _Item.hDC, &area, brush );
	DeleteObject( brush );
	FrameRect( _Item.hDC, &area, static_cast<HBRUSH>( GetStockObject( _Item.itemState & ODS_FOCUS ? BLACK_BRUSH : GRAY_BRUSH ) ) );
	if ( color[0] != '#' )
	{
		SetBkMode( _Item.hDC, TRANSPARENT );
		SetTextColor( _Item.hDC, GetSysColor( COLOR_BTNTEXT ) );
		DrawTextW( _Item.hDC, color == "key" ? L"Key" : color == "contrast" ? L"Auto" : L"+", -1, &area, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
	}
}

int SEModeEditor::PopUp( HMENU _Menu, HWND _Under )
{
	RECT at;
	GetWindowRect( _Under, &at );
	const int choice = TrackPopupMenu( _Menu, TPM_RETURNCMD | TPM_NONOTIFY, at.left, at.bottom, 0, m_Window, nullptr );
	DestroyMenu( _Menu );
	return choice;
}

bool SEModeEditor::ChooseLayerColor( std::string& _Color )
{
	static COLORREF custom[16] = {};
	CHOOSECOLORW dialog{};
	dialog.lStructSize = sizeof( dialog );
	dialog.hwndOwner = m_Window;
	dialog.rgbResult = ToColorRef( _Color );
	dialog.lpCustColors = custom;
	dialog.Flags = CC_FULLOPEN | CC_RGBINIT;
	if ( !ChooseColorW( &dialog ) )
	{
		return false;
	}
	_Color = FromColorRef( dialog.rgbResult );
	return true;
}

void SEModeEditor::SwatchPressed( int _iRowIndex, int _iAt )
{
	const SESettingRow row = m_Rows[static_cast<std::size_t>( _iRowIndex )];
	std::vector<std::string> colors = row.m_Colors;
	const bool adding = _iAt >= static_cast<int>( colors.size() );
	std::string color = adding ? "#ffffff" : colors[static_cast<std::size_t>( _iAt )];
	const bool removable = !adding && ( row.m_pField->m_Kind == SELayerField::OptionalColor || colors.size() > 1 );
	int choice = 1;
	if ( m_iGroup == 1 || removable )
	{
		HMENU menu = CreatePopupMenu();
		AppendMenuW( menu, MF_STRING, 1, L"Choose a color..." );
		if ( m_iGroup == 1 )
		{
			AppendMenuW( menu, MF_STRING, 2, L"The key's own color" );
			AppendMenuW( menu, MF_STRING, 3, L"Black or white, whichever is readable on the key's color" );
		}
		if ( removable )
		{
			AppendMenuW( menu, MF_STRING, 4, L"Remove" );
		}
		choice = PopUp( menu, row.m_Swatches[static_cast<std::size_t>( _iAt )] );
	}
	if ( choice == 0 || ( choice == 1 && !ChooseLayerColor( color ) ) )
	{
		return;
	}
	if ( choice == 2 )
	{
		color = "key";
	}
	if ( choice == 3 )
	{
		color = "contrast";
	}
	if ( choice == 4 )
	{
		colors.erase( colors.begin() + _iAt );
	}
	else if ( adding )
	{
		colors.push_back( color );
	}
	else
	{
		colors[static_cast<std::size_t>( _iAt )] = color;
	}
	Change( 0,
	        [&]
	        {
		        SEJson* target = Layer();
		        if ( !target )
		        {
			        return;
		        }
		        if ( colors.empty() )
		        {
			        target->Remove( row.m_pField->m_szName );
		        }
		        else if ( colors.size() == 1 )
		        {
			        ( *target )[row.m_pField->m_szName] = colors[0];
		        }
		        else
		        {
			        SEJson list = SEJson::MakeArray();
			        for ( const std::string& c : colors )
			        {
				        list.m_Items.push_back( c );
			        }
			        ( *target )[row.m_pField->m_szName] = list;
		        }
	        } );
	PostMessageW( m_Window, SETOUCHBAR_REBUILD, 0, 0 ); // not now: it removes the button being handled
}

void SEModeEditor::SetNumber( int _iRowIndex, int _iNumber, bool _bFromSlider )
{
	const SESettingRow& row = m_Rows[static_cast<std::size_t>( _iRowIndex )];
	_iNumber = std::clamp( _iNumber, row.m_pField->m_iLow, row.m_pField->m_iHigh );
	m_bFilling = true;
	if ( _bFromSlider )
	{
		SetWindowTextW( row.m_Number, std::to_wstring( _iNumber ).c_str() );
	}
	else
	{
		SendMessageW( row.m_Slider, TBM_SETPOS, TRUE, _iNumber );
	}
	m_bFilling = false;
	Change( SETOUCHBAR_FIRST_ROW + _iRowIndex,
	        [&]
	        {
		        if ( SEJson* target = Layer() )
		        {
			        ( *target )[row.m_pField->m_szName] = _iNumber;
		        }
	        } );
}

void SEModeEditor::Slid( HWND _Slider )
{
	const int position = static_cast<int>( SendMessageW( _Slider, TBM_GETPOS, 0, 0 ) );
	if ( _Slider == m_Margin )
	{
		Change( SETOUCHBAR_MARGIN,
		        [&]
		        {
			        const SEJson* before = m_Doc.Find( "margin" );
			        const int moved = position - ( before ? static_cast<int>( before->m_dNumber ) : 48 );
			        m_Doc["margin"] = position;
			        if ( SEJson* tight = m_Doc.Find( "tightMargin" ) ? &m_Doc["tightMargin"] : nullptr )
			        {
				        *tight = std::max( 0, static_cast<int>( tight->m_dNumber ) + moved );
			        }
		        } );
	}
	for ( std::size_t i = 0; i < m_Rows.size(); ++i )
	{
		if ( m_Rows[i].m_Slider == _Slider )
		{
			SetNumber( static_cast<int>( i ), position, true );
		}
	}
}

void SEModeEditor::AddLayer()
{
	HMENU menu = CreatePopupMenu();
	const std::vector<SELayerType>& types = SELayerTypes::GetAll();
	for ( std::size_t i = 0; i < types.size(); ++i )
	{
		if ( m_iGroup == 1 ? types[i].m_bOnKeys : types[i].m_bOnBar )
		{
			AppendMenuW( menu, MF_STRING, i + 1, ( Wide( types[i].m_szName ) + L"\t" + Wide( types[i].m_szHelp ) ).c_str() );
		}
	}
	const int choice = PopUp( menu, GetDlgItem( m_Window, SETOUCHBAR_ADD ) );
	if ( !choice )
	{
		return;
	}
	Change( 0,
	        [&]
	        {
		        if ( !LayersOf( m_iGroup ) )
		        {
			        m_Doc[SETOUCHBAR_GROUPS[m_iGroup]] = SEJson::MakeArray();
		        }
		        std::vector<SEJson>& list = *LayersOf( m_iGroup );
		        SEJson added = SEJson::MakeObject();
		        added["type"] = types[static_cast<std::size_t>( choice - 1 )].m_szName;
		        m_iIndex = m_iIndex < 0 ? static_cast<int>( list.size() ) : std::min( m_iIndex + 1, static_cast<int>( list.size() ) );
		        list.insert( list.begin() + m_iIndex, added );
	        } );
	FillLayers();
	ShowLayer();
}

void SEModeEditor::Arrange( int _iId )
{
	if ( !Layer() )
	{
		return;
	}
	std::vector<SEJson>& list = *LayersOf( m_iGroup );
	const int to = m_iIndex + ( _iId == SETOUCHBAR_UP ? -1 : 1 );
	if ( ( _iId == SETOUCHBAR_UP || _iId == SETOUCHBAR_DOWN ) && ( to < 0 || to >= static_cast<int>( list.size() ) ) )
	{
		return;
	}
	Change( 0,
	        [&]
	        {
		        if ( _iId == SETOUCHBAR_UP || _iId == SETOUCHBAR_DOWN )
		        {
			        std::swap( list[static_cast<std::size_t>( m_iIndex )], list[static_cast<std::size_t>( to )] );
		        }
		        if ( _iId == SETOUCHBAR_UP || _iId == SETOUCHBAR_DOWN )
		        {
			        m_iIndex = to;
		        }
		        if ( _iId == SETOUCHBAR_COPY )
		        {
			        const SEJson copy = list[static_cast<std::size_t>( m_iIndex )];
			        list.insert( list.begin() + ++m_iIndex, copy );
		        }
		        if ( _iId == SETOUCHBAR_REMOVE )
		        {
			        list.erase( list.begin() + m_iIndex );
			        m_iIndex = std::min( m_iIndex, static_cast<int>( list.size() ) - 1 );
		        }
	        } );
	FillLayers();
	ShowLayer();
}
