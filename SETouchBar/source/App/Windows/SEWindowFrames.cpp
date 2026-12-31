// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <windows.h>
#include <dwmapi.h>

#include <App/Windows/SEWindowFrames.h>

namespace
{

// By number, because older versions of the Windows SDK do not have the names.
const DWORD SETOUCHBAR_CORNERS = 33, SETOUCHBAR_EDGE = 34, SETOUCHBAR_TITLE_BAR = 35, SETOUCHBAR_TITLE_TEXT = 36;
const DWORD SETOUCHBAR_NORMAL_CORNERS = 0, SETOUCHBAR_NORMAL_COLOR = 0xffffffff;

bool Set( HWND _Window, DWORD _dwAttribute, DWORD _dwValue )
{
	return SUCCEEDED( DwmSetWindowAttribute( _Window, _dwAttribute, &_dwValue, sizeof( _dwValue ) ) );
}

DWORD CornersOf( HWND _Window )
{
	DWORD corners = SETOUCHBAR_NORMAL_CORNERS;
	return SUCCEEDED( DwmGetWindowAttribute( _Window, SETOUCHBAR_CORNERS, &corners, sizeof( corners ) ) ) ? corners : SETOUCHBAR_NORMAL_CORNERS;
}

DWORD CornersOf( const SEFrameStyle& _Style )
{
	return _Style.m_Corners == SEFrameStyle::Square ? 1u : _Style.m_Corners == SEFrameStyle::Round ? 2u : 3u;
}

DWORD Rgb( SEColor _Color )
{
	return RGB( _Color.m_R, _Color.m_G, _Color.m_B );
}

// Not menus, tooltips, the taskbar or full-screen games.
bool HasFrame( HWND _Window )
{
	const auto style = static_cast<DWORD>( GetWindowLongW( _Window, GWL_STYLE ) );
	return ( style & WS_CAPTION ) == WS_CAPTION && !( style & WS_CHILD ) && IsWindowVisible( _Window );
}

bool IsHighContrast()
{
	HIGHCONTRASTW contrast{};
	contrast.cbSize = sizeof( contrast );
	return SystemParametersInfoW( SPI_GETHIGHCONTRAST, sizeof( contrast ), &contrast, 0 ) && ( contrast.dwFlags & HCF_HIGHCONTRASTON );
}

} // namespace

SEWindowFrames* SEWindowFrames::s_pWorn = nullptr;

SEWindowFrames::~SEWindowFrames()
{
	TakeOff();
}

bool SEWindowFrames::IsAvailable( HWND _Window )
{
	return Set( _Window, SETOUCHBAR_CORNERS, CornersOf( _Window ) );
}

void SEWindowFrames::Wear( const SEFrameStyle& _Style )
{
	if ( IsHighContrast() ) // someone needs those colors
	{
		TakeOff();
		return;
	}
	m_Style = _Style;
	m_Active = GetForegroundWindow();
	if ( !s_pWorn )
	{
		s_pWorn = this;
		m_hOpened = SetWinEventHook( EVENT_OBJECT_DESTROY, EVENT_OBJECT_SHOW, nullptr, OnEvent, 0, 0, WINEVENT_OUTOFCONTEXT );
		m_hActivated = SetWinEventHook( EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, OnEvent, 0, 0, WINEVENT_OUTOFCONTEXT );
	}
	EnumWindows(
	    []( HWND _Window, LPARAM _Frames ) -> BOOL
	    {
		    reinterpret_cast<SEWindowFrames*>( _Frames )->Dress( _Window );
		    return TRUE;
	    },
	    reinterpret_cast<LPARAM>( this ) );
}

void SEWindowFrames::TakeOff()
{
	if ( s_pWorn != this )
	{
		return;
	}
	s_pWorn = nullptr;
	UnhookWinEvent( m_hOpened );
	UnhookWinEvent( m_hActivated );
	for ( const auto& window : m_Corners )
	{
		Set( window.first, SETOUCHBAR_CORNERS, window.second );
		for ( const DWORD color : { SETOUCHBAR_EDGE, SETOUCHBAR_TITLE_BAR, SETOUCHBAR_TITLE_TEXT } )
		{
			Set( window.first, color, SETOUCHBAR_NORMAL_COLOR );
		}
	}
	m_Corners.clear();
}

void SEWindowFrames::Dress( HWND _Window )
{
	if ( !HasFrame( _Window ) )
	{
		return;
	}
	const DWORD before = CornersOf( _Window );
	if ( !Set( _Window, SETOUCHBAR_CORNERS, CornersOf( m_Style ) ) )
	{
		return;
	}
	m_Corners.emplace( _Window, before ); // keeps the first
	// Only the active one gets the title's color, or they could not be told apart.
	const bool active = _Window == m_Active;
	Set( _Window, SETOUCHBAR_EDGE, Rgb( m_Style.m_Border ) );
	Set( _Window, SETOUCHBAR_TITLE_BAR, active ? Rgb( m_Style.m_Title ) : SETOUCHBAR_NORMAL_COLOR );
	Set( _Window, SETOUCHBAR_TITLE_TEXT, active ? Rgb( m_Style.m_TitleText ) : SETOUCHBAR_NORMAL_COLOR );
}

void SEWindowFrames::Activate( HWND _Window )
{
	const HWND before = m_Active;
	m_Active = _Window;
	if ( before != _Window )
	{
		Dress( before );
	}
	Dress( _Window );
}

void CALLBACK SEWindowFrames::OnEvent( HWINEVENTHOOK, DWORD _dwEvent, HWND _Window, LONG _lObject, LONG _lChild, DWORD, DWORD )
{
	if ( !s_pWorn || !_Window || _lObject != OBJID_WINDOW || _lChild != CHILDID_SELF )
	{
		return;
	}
	switch ( _dwEvent )
	{
	case EVENT_OBJECT_DESTROY:
		s_pWorn->m_Corners.erase( _Window ); // Windows may use the number again
		break;
	case EVENT_OBJECT_SHOW:
		s_pWorn->Dress( _Window );
		break;
	case EVENT_SYSTEM_FOREGROUND:
		s_pWorn->Activate( _Window );
		break;
	}
}
