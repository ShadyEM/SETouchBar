// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cmath>
#include <deque>
#include <vector>

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>

#include <Bar/SEClock.h>
#include <Bar/Windows/SEScreenBorder.h>
#include <Bar/Windows/SEScreenStrip.h>

namespace
{

const int SETOUCHBAR_STRIP_HEIGHT = 60; // in the bar's pixels, for which SEBarScreen draws keys
const int SETOUCHBAR_MOUSE = -1;        // the finger of the mouse; Windows numbers touches from 0
const wchar_t SETOUCHBAR_STRIP_CLASS[] = L"SETouchBarStrip";
const wchar_t SETOUCHBAR_STRIP_KEY[] = L"Software\\SETouchBar";
const wchar_t SETOUCHBAR_STRIP_VALUE[] = L"DockedWindow";
const UINT SETOUCHBAR_DOCK_NEWS = WM_APP + 1; // from the taskbar; wParam: what happened

// Whether there is a screen to touch. Programs that send touches of their own, for
// instance for remote control, make Windows count a digitizer that is not one.
bool HasTouchScreen()
{
	if ( !( GetSystemMetrics( SM_DIGITIZER ) & NID_READY ) || GetSystemMetrics( SM_MAXIMUMTOUCHES ) <= 0 )
	{
		return false;
	}
	UINT32 count = 0;
	if ( !GetPointerDevices( &count, nullptr ) )
	{
		return true; // so says Windows
	}
	std::vector<POINTER_DEVICE_INFO> devices( count );
	if ( count && !GetPointerDevices( &count, devices.data() ) )
	{
		return true;
	}
	devices.resize( std::min<std::size_t>( count, devices.size() ) );
	return std::any_of(
	    devices.begin(), devices.end(), []( const POINTER_DEVICE_INFO& _Device )
	    { return _Device.pointerDeviceType == POINTER_DEVICE_TYPE_TOUCH && !wcsstr( _Device.productString, L"VIRTUAL_DIGITIZER" ); } );
}

// How many pixels of the screen a pixel of the bar takes, across and down. Whole
// numbers keep the pictures sharp. Fingers need more room than a mouse.
int ScaleFor( UINT _uiDpi )
{
	const double wanted = _uiDpi / 96.0;
	return std::clamp( static_cast<int>( std::floor( wanted + ( HasTouchScreen() ? 0.5 : 0.4 ) ) ), 1, 4 );
}

// Windows keeps the room of a strip whose program was killed. So its window is
// written down while it is open, for the next one to give that room back.
void RememberDock( HWND _Window )
{
	const auto value = static_cast<DWORD>( reinterpret_cast<ULONG_PTR>( _Window ) ); // window handles fit in 32 bits
	RegSetKeyValueW( HKEY_CURRENT_USER, SETOUCHBAR_STRIP_KEY, SETOUCHBAR_STRIP_VALUE, REG_DWORD, &value, sizeof( value ) );
}

bool IsDockLeftOver()
{
	DWORD value = 0, size = sizeof( value );
	RegGetValueW( HKEY_CURRENT_USER, SETOUCHBAR_STRIP_KEY, SETOUCHBAR_STRIP_VALUE, RRF_RT_REG_DWORD, nullptr, &value, &size );
	return value && !IsWindow( reinterpret_cast<HWND>( static_cast<ULONG_PTR>( value ) ) );
}

} // namespace

struct SEScreenStrip::SEImpl
{
	~SEImpl();

	void Open();
	void Dock();
	RECT FindPlace() const;
	void Put( HDC _Dc ) const;

	static LRESULT CALLBACK Procedure( HWND _Window, UINT _uiMessage, WPARAM _W, LPARAM _L );
	LRESULT Handle( UINT _uiMessage, WPARAM _W, LPARAM _L );
	bool HandlePointer( UINT _uiMessage, WPARAM _W );
	void Add( SETouch::eSEKind _Kind, int _iFinger, int _iX );
	APPBARDATA DockData() const;

	HWND m_Window = nullptr;
	HANDLE m_hTimer = nullptr; // for waits more exact than Windows' usual 16 ms
	UINT m_uiTaskbarCreated = 0;
	bool m_bDocked = false, m_bMouseDown = false;
	bool m_bStale = false;       // the screen changed: open again
	bool m_bTaskbarNews = false; // something docked or moved, perhaps only this strip
	RECT m_Place{};
	int m_iScale = 1, m_iWidth = 0; // m_iWidth in the bar's pixels
	int m_iHover = -1;              // where the mouse is, in the bar's pixels, or -1
	int m_iWheel = 0;               // turned but not yet taken; WHEEL_DELTA is one step
	std::vector<std::uint32_t> m_Pixels;
	std::deque<SETouch> m_Touches;
	std::unique_ptr<SEScreenBorder> m_pBorder; // if wanted
};

SEScreenStrip::SEImpl::~SEImpl()
{
	m_pBorder.reset();
	if ( m_bDocked )
	{
		APPBARDATA data = DockData();
		SHAppBarMessage( ABM_REMOVE, &data ); // gives the room back to other windows
		RememberDock( nullptr );
	}
	if ( m_Window )
	{
		DestroyWindow( m_Window );
	}
	if ( m_hTimer )
	{
		CloseHandle( m_hTimer );
	}
}

APPBARDATA SEScreenStrip::SEImpl::DockData() const
{
	APPBARDATA data{};
	data.cbSize = sizeof( data );
	data.hWnd = m_Window;
	data.uCallbackMessage = SETOUCHBAR_DOCK_NEWS;
	data.uEdge = ABE_BOTTOM;
	return data;
}

void SEScreenStrip::SEImpl::Open()
{
	WNDCLASSW type{};
	type.lpfnWndProc = Procedure;
	type.hInstance = GetModuleHandleW( nullptr );
	type.lpszClassName = SETOUCHBAR_STRIP_CLASS;
	type.hCursor = LoadCursorW( nullptr, MAKEINTRESOURCEW( 32649 ) ); // hand
	RegisterClassW( &type );                                          // fails harmlessly the second time

	// Never takes the focus, and has no button on the taskbar.
	m_Window = CreateWindowExW( WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, type.lpszClassName, L"SE TouchBar strip", WS_POPUP, 0, 0, 0, 0,
	                            nullptr, nullptr, type.hInstance, this );
	if ( !m_Window )
	{
		throw SETouchBarError( "the strip could not be opened" );
	}
	m_uiTaskbarCreated = RegisterWindowMessageW( L"TaskbarCreated" );
	m_hTimer = CreateWaitableTimerExW( nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS );
	if ( !m_hTimer ) // before Windows 10 version 1803
	{
		m_hTimer = CreateWaitableTimerW( nullptr, FALSE, nullptr );
	}

	// No rings and squares from Windows under the finger.
	const BOOL off = FALSE;
	for ( FEEDBACK_TYPE feedback : { FEEDBACK_TOUCH_CONTACTVISUALIZATION, FEEDBACK_TOUCH_TAP, FEEDBACK_TOUCH_DOUBLETAP, FEEDBACK_TOUCH_PRESSANDHOLD,
	                                 FEEDBACK_TOUCH_RIGHTTAP } )
	{
		SetWindowFeedbackSetting( m_Window, feedback, 0, sizeof( off ), &off );
	}

	const bool leftover = IsDockLeftOver();
	APPBARDATA data = DockData();
	m_bDocked = SHAppBarMessage( ABM_NEW, &data ) != 0;
	Dock();
	if ( m_bDocked && leftover )
	{
		// Windows notices that the old window is gone when another strip leaves.
		SHAppBarMessage( ABM_REMOVE, &data );
		m_bDocked = SHAppBarMessage( ABM_NEW, &data ) != 0;
		Dock();
	}
	RememberDock( m_bDocked ? m_Window : nullptr );
	ShowWindow( m_Window, SW_SHOWNOACTIVATE );
}

// Where the strip belongs now: above the taskbar, on the main screen.
RECT SEScreenStrip::SEImpl::FindPlace() const
{
	MONITORINFO info{};
	info.cbSize = sizeof( info );
	GetMonitorInfoW( MonitorFromPoint( POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY ), &info );
	RECT place = info.rcWork; // if the taskbar does not answer
	if ( m_bDocked )
	{
		APPBARDATA data = DockData();
		data.rc = info.rcMonitor;
		SHAppBarMessage( ABM_QUERYPOS, &data );
		place = data.rc;
	}
	place.top = place.bottom - SETOUCHBAR_STRIP_HEIGHT * m_iScale;
	return place;
}

void SEScreenStrip::SEImpl::Dock()
{
	m_iScale = ScaleFor( GetDpiForWindow( m_Window ) );
	m_Place = FindPlace();
	if ( m_bDocked )
	{
		APPBARDATA data = DockData();
		data.rc = m_Place;
		SHAppBarMessage( ABM_SETPOS, &data );
	}
	SetWindowPos( m_Window, HWND_TOPMOST, m_Place.left, m_Place.top, m_Place.right - m_Place.left, m_Place.bottom - m_Place.top, SWP_NOACTIVATE );
	m_iWidth = std::max( 1, static_cast<int>( m_Place.right - m_Place.left ) / m_iScale );
	m_Pixels.assign( static_cast<std::size_t>( m_iWidth ) * SETOUCHBAR_STRIP_HEIGHT, 0 );
}

void SEScreenStrip::SEImpl::Put( HDC _Dc ) const
{
	BITMAPINFO info{};
	info.bmiHeader.biSize = sizeof( info.bmiHeader );
	info.bmiHeader.biWidth = m_iWidth;
	info.bmiHeader.biHeight = -SETOUCHBAR_STRIP_HEIGHT;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	SetStretchBltMode( _Dc, COLORONCOLOR ); // sharp, not smoothed
	StretchDIBits( _Dc, 0, 0, m_iWidth * m_iScale, SETOUCHBAR_STRIP_HEIGHT * m_iScale, 0, 0, m_iWidth, SETOUCHBAR_STRIP_HEIGHT, m_Pixels.data(),
	               &info, DIB_RGB_COLORS, SRCCOPY );
}

LRESULT CALLBACK SEScreenStrip::SEImpl::Procedure( HWND _Window, UINT _uiMessage, WPARAM _W, LPARAM _L )
{
	if ( _uiMessage == WM_NCCREATE )
	{
		auto* strip = static_cast<SEImpl*>( reinterpret_cast<CREATESTRUCTW*>( _L )->lpCreateParams );
		strip->m_Window = _Window;
		SetWindowLongPtrW( _Window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>( strip ) );
	}
	auto* strip = reinterpret_cast<SEImpl*>( GetWindowLongPtrW( _Window, GWLP_USERDATA ) );
	return strip ? strip->Handle( _uiMessage, _W, _L ) : DefWindowProcW( _Window, _uiMessage, _W, _L );
}

LRESULT SEScreenStrip::SEImpl::Handle( UINT _uiMessage, WPARAM _W, LPARAM _L )
{
	if ( _uiMessage == m_uiTaskbarCreated && m_uiTaskbarCreated )
	{
		m_bStale = true; // Explorer restarted and forgot about the strip
		return 0;
	}
	switch ( _uiMessage )
	{
	case SETOUCHBAR_DOCK_NEWS:
		if ( _W == ABN_POSCHANGED )
		{
			m_bTaskbarNews = true;
		}
		if ( _W == ABN_FULLSCREENAPP ) // a film or a game: get out of its way
		{
			SetWindowPos( m_Window, _L ? HWND_BOTTOM : HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE );
			if ( m_pBorder )
			{
				m_pBorder->Raise( !_L );
			}
		}
		return 0;
	case WM_DISPLAYCHANGE:
	case WM_DPICHANGED:
		m_bStale = true;
		return 0;
	case WM_MOUSEACTIVATE:
		return MA_NOACTIVATE;
	case WM_POINTERACTIVATE:
		return PA_NOACTIVATE;
	case WM_POINTERDOWN:
	case WM_POINTERUPDATE:
	case WM_POINTERUP:
	case WM_POINTERCAPTURECHANGED:
		if ( HandlePointer( _uiMessage, _W ) )
		{
			return 0; // and Windows does not make a click of it
		}
		break;
	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
		m_bMouseDown = true;
		SetCapture( m_Window );
		Add( SETouch::Down, SETOUCHBAR_MOUSE, GET_X_LPARAM( _L ) );
		return 0;
	case WM_MOUSEMOVE:
		if ( m_iHover < 0 )
		{
			TRACKMOUSEEVENT track{ sizeof( track ), TME_LEAVE, m_Window, 0 };
			TrackMouseEvent( &track );
		}
		m_iHover = std::clamp( GET_X_LPARAM( _L ) / m_iScale, 0, m_iWidth - 1 );
		if ( m_bMouseDown )
		{
			Add( SETouch::Move, SETOUCHBAR_MOUSE, GET_X_LPARAM( _L ) );
		}
		return 0;
	case WM_MOUSELEAVE:
		m_iHover = -1;
		return 0;
	case WM_MOUSEWHEEL: // Windows sends it to the window under the mouse
		m_iWheel += GET_WHEEL_DELTA_WPARAM( _W );
		return 0;
	case WM_LBUTTONUP:
		ReleaseCapture();
		return 0;
	case WM_CAPTURECHANGED: // let go, or something else took the mouse away
		if ( m_bMouseDown )
		{
			m_bMouseDown = false;
			POINT at{};
			GetCursorPos( &at );
			ScreenToClient( m_Window, &at );
			Add( SETouch::Up, SETOUCHBAR_MOUSE, at.x );
		}
		return 0;
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT:
	{
		PAINTSTRUCT paint;
		Put( BeginPaint( m_Window, &paint ) );
		EndPaint( m_Window, &paint );
		return 0;
	}
	case WM_CLOSE:
		return 0; // the app decides
	}
	return DefWindowProcW( m_Window, _uiMessage, _W, _L );
}

// A finger or a pen. The mouse comes as ordinary mouse messages.
bool SEScreenStrip::SEImpl::HandlePointer( UINT _uiMessage, WPARAM _W )
{
	const UINT32 id = GET_POINTERID_WPARAM( _W );
	const int finger = static_cast<int>( id );
	if ( _uiMessage == WM_POINTERCAPTURECHANGED )
	{
		Add( SETouch::Up, finger, 0 ); // harmless if it was not down
		return true;
	}
	POINTER_INFO info{};
	if ( !GetPointerInfo( id, &info ) || info.pointerType == PT_MOUSE || info.pointerType == PT_TOUCHPAD )
	{
		return false;
	}
	POINT at = info.ptPixelLocation;
	ScreenToClient( m_Window, &at );
	if ( _uiMessage == WM_POINTERDOWN )
	{
		Add( SETouch::Down, finger, at.x );
	}
	else if ( _uiMessage == WM_POINTERUP )
	{
		Add( SETouch::Up, finger, at.x );
	}
	else if ( info.pointerFlags & POINTER_FLAG_INCONTACT ) // a pen also reports while it hovers
	{
		Add( SETouch::Move, finger, at.x );
	}
	return true;
}

void SEScreenStrip::SEImpl::Add( SETouch::eSEKind _Kind, int _iFinger, int _iX )
{
	SETouch touch;
	touch.m_Kind = _Kind;
	touch.m_iFinger = _iFinger;
	touch.m_iX = std::clamp( _iX / m_iScale, 0, m_iWidth - 1 );
	m_Touches.push_back( touch );
}

SEScreenStrip::SEScreenStrip( bool _bBorder ) : m_pImpl( std::make_unique<SEImpl>() )
{
	m_pImpl->Open();
	if ( _bBorder )
	{
		m_pImpl->m_pBorder = std::make_unique<SEScreenBorder>( m_pImpl->m_Place, SETOUCHBAR_STRIP_HEIGHT, m_pImpl->m_iScale );
	}
}

SEScreenStrip::~SEScreenStrip() = default;

int SEScreenStrip::Width() const
{
	return m_pImpl->m_iWidth;
}

int SEScreenStrip::Height() const
{
	return SETOUCHBAR_STRIP_HEIGHT;
}

SERing SEScreenStrip::Border() const
{
	return m_pImpl->m_pBorder ? m_pImpl->m_pBorder->Ring() : SERing{};
}

void SEScreenStrip::DrawBorder( const SECanvas& _Picture )
{
	m_pImpl->m_pBorder->Draw( _Picture );
}

int SEScreenStrip::HoverX() const
{
	return m_pImpl->m_iHover;
}

int SEScreenStrip::TakeWheel()
{
	const int steps = m_pImpl->m_iWheel / WHEEL_DELTA;
	m_pImpl->m_iWheel -= steps * WHEEL_DELTA; // fine wheels send parts of a step
	return steps;
}

void SEScreenStrip::Draw( const SEColor* _pPixels )
{
	SEImpl& impl = *m_pImpl;
	for ( std::size_t i = 0; i < impl.m_Pixels.size(); ++i )
	{
		impl.m_Pixels[i] = static_cast<std::uint32_t>( _pPixels[i].m_R << 16 | _pPixels[i].m_G << 8 | _pPixels[i].m_B );
	}
	HDC dc = GetDC( impl.m_Window );
	impl.Put( dc );
	ReleaseDC( impl.m_Window, dc );
}

bool SEScreenStrip::NextTouch( SETouch* _pTouch, int _iTimeoutMs )
{
	SEImpl& impl = *m_pImpl;
	const long long until = SEClock::Now() + std::max( 0, _iTimeoutMs );
	for ( ;; )
	{
		MSG message;
		while ( PeekMessageW( &message, nullptr, 0, 0, PM_REMOVE ) )
		{
			DispatchMessageW( &message );
		}
		if ( !impl.m_Touches.empty() )
		{
			*_pTouch = impl.m_Touches.front();
			impl.m_Touches.pop_front();
			return true;
		}
		if ( impl.m_bTaskbarNews )
		{
			impl.m_bTaskbarNews = false;
			const RECT place = impl.FindPlace();
			impl.m_bStale |= !EqualRect( &place, &impl.m_Place ) || ( impl.m_pBorder && impl.m_pBorder->IsMisplaced() );
		}
		if ( impl.m_bStale )
		{
			throw SETouchBarError( "the screen changed" ); // to open again in the right place
		}
		const long long left = until - SEClock::Now();
		if ( left <= 0 )
		{
			return false;
		}
		LARGE_INTEGER due;
		due.QuadPart = -left * 10000; // from now, in units of 100 ns
		SetWaitableTimer( impl.m_hTimer, &due, 0, nullptr, nullptr, FALSE );
		MsgWaitForMultipleObjectsEx( 1, &impl.m_hTimer, static_cast<DWORD>( left + 20 ), QS_ALLINPUT, MWMO_INPUTAVAILABLE );
	}
}
