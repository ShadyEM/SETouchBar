// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cstdint>

#include <windows.h>
#include <shellapi.h>

#include <Bar/Windows/SEScreenBorder.h>
#include <TouchBar/SETouchBar.h>

namespace
{

const wchar_t SETOUCHBAR_BORDER_CLASS[] = L"SETouchBarBorder";
const UINT SETOUCHBAR_BORDER_NEWS = WM_APP + 1; // from the taskbar; the strip hears the same and acts on it
const UINT SETOUCHBAR_EDGES[] = { ABE_LEFT, ABE_TOP, ABE_RIGHT };

APPBARDATA DockData( HWND _Window, UINT _uiEdge )
{
	APPBARDATA data{};
	data.cbSize = sizeof( data );
	data.hWnd = _Window;
	data.uCallbackMessage = SETOUCHBAR_BORDER_NEWS;
	data.uEdge = _uiEdge;
	return data;
}

} // namespace

struct SEScreenBorder::SESide
{
	~SESide();

	void Open( UINT _uiEdge );
	void Put( HDC _Dc ) const;

	static LRESULT CALLBACK Procedure( HWND _Window, UINT _uiMessage, WPARAM _W, LPARAM _L );

	HWND m_Window = nullptr;
	UINT m_uiEdge = 0;
	bool m_bDocked = false;
	RECT m_Place{};
	int m_iScale = 1, m_iWidth = 0, m_iHeight = 0; // the last two in the bar's pixels
	std::vector<std::uint32_t> m_Pixels;
	std::vector<std::size_t> m_Sources; // of each pixel in the picture
};

SEScreenBorder::SESide::~SESide()
{
	if ( m_bDocked )
	{
		APPBARDATA data = DockData( m_Window, m_uiEdge );
		SHAppBarMessage( ABM_REMOVE, &data ); // gives the room back to other windows
	}
	if ( m_Window )
	{
		DestroyWindow( m_Window );
	}
}

void SEScreenBorder::SESide::Open( UINT _uiEdge )
{
	m_uiEdge = _uiEdge;
	m_Window = CreateWindowExW( WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, SETOUCHBAR_BORDER_CLASS, L"SE TouchBar border", WS_POPUP, 0, 0,
	                            0, 0, nullptr, nullptr, GetModuleHandleW( nullptr ), this );
	if ( !m_Window )
	{
		throw SETouchBarError( "the border could not be opened" );
	}
	APPBARDATA data = DockData( m_Window, m_uiEdge );
	m_bDocked = SHAppBarMessage( ABM_NEW, &data ) != 0;
}

void SEScreenBorder::SESide::Put( HDC _Dc ) const
{
	BITMAPINFO info{};
	info.bmiHeader.biSize = sizeof( info.bmiHeader );
	info.bmiHeader.biWidth = m_iWidth;
	info.bmiHeader.biHeight = -m_iHeight;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	SetStretchBltMode( _Dc, COLORONCOLOR ); // sharp, not smoothed
	StretchDIBits( _Dc, 0, 0, m_iWidth * m_iScale, m_iHeight * m_iScale, 0, 0, m_iWidth, m_iHeight, m_Pixels.data(), &info, DIB_RGB_COLORS, SRCCOPY );
}

LRESULT CALLBACK SEScreenBorder::SESide::Procedure( HWND _Window, UINT _uiMessage, WPARAM _W, LPARAM _L )
{
	if ( _uiMessage == WM_NCCREATE )
	{
		SetWindowLongPtrW( _Window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>( reinterpret_cast<CREATESTRUCTW*>( _L )->lpCreateParams ) );
	}
	const auto* side = reinterpret_cast<const SESide*>( GetWindowLongPtrW( _Window, GWLP_USERDATA ) );
	switch ( _uiMessage )
	{
	case WM_MOUSEACTIVATE:
		return MA_NOACTIVATE;
	case WM_POINTERACTIVATE:
		return PA_NOACTIVATE;
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT:
		if ( side )
		{
			PAINTSTRUCT paint;
			side->Put( BeginPaint( _Window, &paint ) );
			EndPaint( _Window, &paint );
			return 0;
		}
		break;
	case WM_CLOSE:
		return 0; // the app decides
	}
	return DefWindowProcW( _Window, _uiMessage, _W, _L );
}

SEScreenBorder::SEScreenBorder( const RECT& _Strip, int _iThickness, int _iScale )
    : m_Strip( _Strip ), m_iThickness( _iThickness ), m_iScale( _iScale )
{
	WNDCLASSW type{};
	type.lpfnWndProc = SESide::Procedure;
	type.hInstance = GetModuleHandleW( nullptr );
	type.lpszClassName = SETOUCHBAR_BORDER_CLASS;
	type.hCursor = LoadCursorW( nullptr, MAKEINTRESOURCEW( 32512 ) ); // arrow
	RegisterClassW( &type );                                          // fails harmlessly the second time

	for ( const UINT edge : SETOUCHBAR_EDGES )
	{
		m_Sides.push_back( std::make_unique<SESide>() );
		m_Sides.back()->Open( edge );
	}
	const std::vector<RECT> places = FindPlaces();
	for ( std::size_t i = 0; i < m_Sides.size(); ++i )
	{
		SESide& side = *m_Sides[i];
		side.m_Place = places[i];
		if ( side.m_bDocked )
		{
			APPBARDATA data = DockData( side.m_Window, side.m_uiEdge );
			data.rc = side.m_Place;
			SHAppBarMessage( ABM_SETPOS, &data );
		}
		const int width = side.m_Place.right - side.m_Place.left, height = std::max( 1L, side.m_Place.bottom - side.m_Place.top );
		side.m_iScale = m_iScale;
		side.m_iWidth = ( width + m_iScale - 1 ) / m_iScale; // a cut pixel rather than a gap at the end
		side.m_iHeight = ( height + m_iScale - 1 ) / m_iScale;
		side.m_Pixels.assign( static_cast<std::size_t>( side.m_iWidth ) * side.m_iHeight, 0 );
		SetWindowPos( side.m_Window, HWND_TOPMOST, side.m_Place.left, side.m_Place.top, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW );
	}

	const SERing ring = Ring();
	const SERing::SESpot corners[] = { { 0, m_iThickness }, { 0, 0 }, { ring.m_iWidth - m_iThickness, m_iThickness } }; // of each side
	for ( std::size_t i = 0; i < m_Sides.size(); ++i )
	{
		for ( int y = 0; y < m_Sides[i]->m_iHeight; ++y )
		{
			for ( int x = 0; x < m_Sides[i]->m_iWidth; ++x )
			{
				const SERing::SESpot at = ring.InPicture( std::min( corners[i].m_iX + x, ring.m_iWidth - 1 ), corners[i].m_iY + y );
				m_Sides[i]->m_Sources.push_back( static_cast<std::size_t>( at.m_iY ) * ring.Length() + at.m_iX );
			}
		}
	}
}

SEScreenBorder::~SEScreenBorder() = default;

// The top goes all the way across, and the sides from there down to the strip.
std::vector<RECT> SEScreenBorder::FindPlaces() const
{
	MONITORINFO info{};
	info.cbSize = sizeof( info );
	GetMonitorInfoW( MonitorFromRect( &m_Strip, MONITOR_DEFAULTTOPRIMARY ), &info );
	const LONG thick = m_iThickness * m_iScale;
	const auto ask = [&]( std::size_t _uiSide, RECT _Wanted ) // other docked windows may be in the way
	{
		if ( m_Sides[_uiSide]->m_bDocked )
		{
			APPBARDATA data = DockData( m_Sides[_uiSide]->m_Window, m_Sides[_uiSide]->m_uiEdge );
			data.rc = _Wanted;
			SHAppBarMessage( ABM_QUERYPOS, &data );
			return data.rc;
		}
		return _Wanted;
	};
	const LONG top = ask( 1, { m_Strip.left, info.rcMonitor.top, m_Strip.right, m_Strip.top } ).top;
	const LONG left = ask( 0, { info.rcMonitor.left, top + thick, m_Strip.right, m_Strip.top } ).left;
	const LONG right = ask( 2, { m_Strip.left, top + thick, info.rcMonitor.right, m_Strip.top } ).right;
	return { { left, top + thick, left + thick, m_Strip.top },
		     { left, top, right, top + thick },
		     { right - thick, top + thick, right, m_Strip.top } };
}

SERing SEScreenBorder::Ring() const
{
	return { static_cast<int>( m_Strip.right - m_Strip.left ) / m_iScale, m_Sides[0]->m_iHeight + 2 * m_iThickness };
}

void SEScreenBorder::Draw( const SECanvas& _Picture )
{
	for ( const auto& pointer : m_Sides )
	{
		SESide& side = *pointer;
		for ( std::size_t i = 0; i < side.m_Pixels.size(); ++i )
		{
			const SEColor c = _Picture.m_Pixels[side.m_Sources[i]];
			side.m_Pixels[i] = static_cast<std::uint32_t>( c.m_R << 16 | c.m_G << 8 | c.m_B );
		}
		HDC dc = GetDC( side.m_Window );
		side.Put( dc );
		ReleaseDC( side.m_Window, dc );
	}
}

void SEScreenBorder::Raise( bool _bOver )
{
	for ( const auto& side : m_Sides )
	{
		SetWindowPos( side->m_Window, _bOver ? HWND_TOPMOST : HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE );
	}
}

bool SEScreenBorder::IsMisplaced() const
{
	const std::vector<RECT> places = FindPlaces();
	for ( std::size_t i = 0; i < places.size(); ++i )
	{
		if ( !EqualRect( &places[i], &m_Sides[i]->m_Place ) )
		{
			return true;
		}
	}
	return false;
}
