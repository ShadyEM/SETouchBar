// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <string>
#include <thread>

#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>
#include <wtsapi32.h>

#include <SEVersion.h>
#include <App/Windows/SEAppProcess.h>
#include <App/Windows/SEMainWindow.h>
#include <App/Windows/SEModeEditor.h>
#include <App/Windows/SEWindowsHelpers.h>
#include <App/Windows/SEWindowsLook.h>
#include <Bar/Windows/SEScreenStrip.h>
#include <Bar/Windows/SETouchBarSurface.h>
#include <Text/Windows/SEUnicode.h>

using namespace SEAppProcess;
using namespace SEUnicode;
using namespace SEWindowsHelpers;

namespace
{

const wchar_t SETOUCHBAR_TITLE[] = L"SE TouchBar";
const wchar_t SETOUCHBAR_TITLE_AND_VERSION[] = L"SE TouchBar " SETOUCHBAR_VERSION_TEXT;
const wchar_t SETOUCHBAR_SETTINGS_KEY[] = L"Software\\SETouchBar";
const UINT SETOUCHBAR_STARTED = WM_APP + 1; // wParam: setup's exit code
const UINT SETOUCHBAR_LOST = WM_APP + 2;
const UINT SETOUCHBAR_TRAY = WM_APP + 3;
const UINT SETOUCHBAR_MODE_CHANGED = WM_APP + 4;
const UINT SETOUCHBAR_STRIP_LOST = WM_APP + 5;
const UINT SETOUCHBAR_SIGN_IN_KEYS_SET = WM_APP + 6; // wParam: error code
const UINT SETOUCHBAR_WINDOWS_DRESSED = WM_APP + 7;  // wParam: whether it worked, lParam: whether it was asked for
const UINT_PTR SETOUCHBAR_PREVIEW_TIMER = 1, SETOUCHBAR_FILES_TIMER = 2, SETOUCHBAR_DEMO_TIMER = 3, SETOUCHBAR_FOLLOW_TIMER = 4;
const UINT SETOUCHBAR_DEMO_STEP = 5000; // ms for each mode

enum eSEControlId
{
	SETOUCHBAR_TOGGLE = 100,
	SETOUCHBAR_FUNCTION_KEYS,
	SETOUCHBAR_APP_CONTROLS,
	SETOUCHBAR_EDIT_APPS,
	SETOUCHBAR_SHOW,
	SETOUCHBAR_QUIT,
	SETOUCHBAR_MODE,
	SETOUCHBAR_NEXT_MODE,
	SETOUCHBAR_CUSTOMIZE,
	SETOUCHBAR_DEMO,
	SETOUCHBAR_SHOW_STRIP,
	SETOUCHBAR_TRAY_STRIP,
	SETOUCHBAR_SIGN_IN,
	SETOUCHBAR_SIGN_IN_KEYS,
	SETOUCHBAR_WINDOWS_LOOK,
	SETOUCHBAR_BORDER,
	SETOUCHBAR_TRAY_BORDER,
	SETOUCHBAR_FRAMES
};

DWORD ReadSetting( const wchar_t* _wszKey, const wchar_t* _wszName, DWORD _dwFallback )
{
	DWORD value = 0, size = sizeof( value );
	return RegGetValueW( HKEY_CURRENT_USER, _wszKey, _wszName, RRF_RT_REG_DWORD, nullptr, &value, &size ) == ERROR_SUCCESS ? value : _dwFallback;
}

void WriteSetting( const wchar_t* _wszName, DWORD _dwValue )
{
	RegSetKeyValueW( HKEY_CURRENT_USER, SETOUCHBAR_SETTINGS_KEY, _wszName, REG_DWORD, &_dwValue, sizeof( _dwValue ) );
}

// The sign-in keys may have turned on the bar, which closes Boot Camp's helper.
void RestoreBootCampHelper()
{
	WaitForBootCampHelper();
	if ( IsBootCampHelperMissing() )
	{
		StartBootCampHelper();
	}
}

} // namespace

SEMainWindow::SEMainWindow( bool _bScreenOnly )
    : m_Modes( ModesFolder() ), m_bHasTouchBar( !_bScreenOnly && HasTouchBar() ), m_bCanHaveSignInKeys( m_bHasTouchBar && CanHaveSignInKeys() )
{
	SEBarControllerDescriptor descriptor;
	descriptor.m_pSettings = &m_Settings;
	descriptor.m_pModes = &m_Modes;
	descriptor.m_pMusic = &m_Music;
	descriptor.m_AppsFile = AppsFile();
	descriptor.m_fnOpen = []
	{
		return std::make_unique<SETouchBarSurface>();
	};
	descriptor.m_fnOnLost = [this]
	{
		PostMessageW( m_Window, SETOUCHBAR_LOST, 0, 0 );
	};
	descriptor.m_fnOnMode = [this]
	{
		PostMessageW( m_Window, SETOUCHBAR_MODE_CHANGED, 0, 0 );
	};
	m_pBar = std::make_unique<SEBarController>( &descriptor );

	descriptor.m_fnOpen = [this]
	{
		return std::make_unique<SEScreenStrip>( m_Settings.m_Border );
	};
	descriptor.m_bNeverPlain = true;
	descriptor.m_fnOnLost = [this]
	{
		PostMessageW( m_Window, SETOUCHBAR_STRIP_LOST, 0, 0 );
	};
	m_pStrip = std::make_unique<SEBarController>( &descriptor );
}

int SEMainWindow::Run( HINSTANCE _Instance, bool _bInTray, bool _bSignIn )
{
	// Start out the way the user has set up Boot Camp's own keys.
	const bool bootCampFunctionKeys = ReadSetting( L"Software\\Apple Inc.\\Apple Keyboard Support", L"OSXFnBehavior", 1 ) == 0;
	m_Settings.m_FunctionKeysFirst = ReadSetting( SETOUCHBAR_SETTINGS_KEY, L"FunctionKeysFirst", bootCampFunctionKeys ) != 0;
	m_Settings.m_AppControls = ReadSetting( SETOUCHBAR_SETTINGS_KEY, L"AppControls", 1 ) != 0;
	m_Settings.m_Border = ReadSetting( SETOUCHBAR_SETTINGS_KEY, L"Border", 0 ) != 0;
	m_bFrames = ReadSetting( SETOUCHBAR_SETTINGS_KEY, L"WindowFrames", 0 ) != 0;

	wchar_t id[200];
	DWORD size = sizeof( id );
	if ( RegGetValueW( HKEY_CURRENT_USER, SETOUCHBAR_SETTINGS_KEY, L"ModeId", RRF_RT_REG_SZ, nullptr, id, &size ) == ERROR_SUCCESS )
	{
		m_Modes.Select( Narrow( id ) );
	}
	else // saved by an earlier version
	{
		m_Modes.Select( SEModeLibrary::BuiltInId( static_cast<int>( ReadSetting( SETOUCHBAR_SETTINGS_KEY, L"Mode", 0 ) ) ) );
	}

	WNDCLASSW type{};
	type.lpfnWndProc = Procedure;
	type.hInstance = _Instance;
	type.lpszClassName = WindowClass;
	type.hCursor = LoadCursorW( nullptr, MAKEINTRESOURCEW( 32512 ) ); // arrow
	type.hbrBackground = GetSysColorBrush( COLOR_WINDOW );
	RegisterClassW( &type );
	CreateWindowExW( 0, type.lpszClassName, SETOUCHBAR_TITLE, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT,
	                 100, 100, nullptr, nullptr, _Instance, this );
	if ( !_bInTray && !_bSignIn )
	{
		::ShowWindow( m_Window, SW_SHOWNORMAL );
	}

	WTSRegisterSessionNotification( m_Window, NOTIFY_FOR_THIS_SESSION );
	if ( m_bHasTouchBar && IsLocked() && HasSignInKeys() )
	{
		// After a restart Windows can sign the user in behind the lock screen. The
		// password is still to be typed on the bar, so leave it alone until then.
		m_bOpenBarLater = true;
		m_bOpenedAtSignIn = _bSignIn;
	}
	else
	{
		OpenBar( _bSignIn );
	}
	if ( ReadSetting( SETOUCHBAR_SETTINGS_KEY, L"ScreenStrip", 0 ) )
	{
		ShowStrip( true );
	}
	MSG message;
	while ( GetMessageW( &message, nullptr, 0, 0 ) > 0 )
	{
		if ( IsDialogMessageW( m_Window, &message ) )
		{
			continue;
		}
		TranslateMessage( &message );
		DispatchMessageW( &message );
	}
	return 0;
}

LRESULT CALLBACK SEMainWindow::Procedure( HWND _Window, UINT _uiMessage, WPARAM _W, LPARAM _L )
{
	if ( _uiMessage == WM_NCCREATE )
	{
		auto* app = static_cast<SEMainWindow*>( reinterpret_cast<CREATESTRUCTW*>( _L )->lpCreateParams );
		app->m_Window = _Window;
		SetWindowLongPtrW( _Window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>( app ) );
	}
	auto* app = reinterpret_cast<SEMainWindow*>( GetWindowLongPtrW( _Window, GWLP_USERDATA ) );
	return app ? app->Handle( _uiMessage, _W, _L ) : DefWindowProcW( _Window, _uiMessage, _W, _L );
}

LRESULT SEMainWindow::Handle( UINT _uiMessage, WPARAM _W, LPARAM _L )
{
	if ( _uiMessage == m_uiTaskbarCreated && m_uiTaskbarCreated )
	{
		// Explorer restarted
		AddTrayIcon();
		return 0;
	}
	if ( _uiMessage == m_uiClose && m_uiClose )
	{
		// The installer is about to replace or remove the app.
		if ( IsWindowEnabled( m_Window ) && m_State != eSEState::Starting && !m_bDressing )
		{
			DestroyWindow( m_Window );
		}
		return 0;
	}
	if ( _uiMessage == m_uiWindowsLook && m_uiWindowsLook )
	{
		ShowWindowsLook();
		return 0;
	}
	switch ( _uiMessage )
	{
	case WM_CREATE:
		LoadIcons(); // always the same, whatever the look
		CreateControls();
		m_uiTaskbarCreated = RegisterWindowMessageW( L"TaskbarCreated" );
		m_uiClose = RegisterWindowMessageW( L"SETouchBarClose" );
		m_uiWindowsLook = RegisterWindowMessageW( WindowsLookMessage );
		AddTrayIcon();
		return 0;
	case WM_DPICHANGED:
		LayOut();
		return 0;
	case WM_SETTINGCHANGE:
		if ( _W == SPI_SETHIGHCONTRAST )
		{
			ShowFrames();
		}
		return 0;
	case WM_PAINT:
		PaintBanner();
		return 0;
	case WM_CTLCOLORSTATIC:
		SetBkMode( reinterpret_cast<HDC>( _W ), TRANSPARENT );
		return reinterpret_cast<LRESULT>( GetSysColorBrush( COLOR_WINDOW ) );
	case WM_COMMAND:
		if ( LOWORD( _W ) != SETOUCHBAR_MODE || HIWORD( _W ) == CBN_SELCHANGE )
		{
			Command( LOWORD( _W ) );
		}
		return 0;
	case SETOUCHBAR_STARTED:
		Started( static_cast<DWORD>( _W ) );
		return 0;
	case SETOUCHBAR_MODE_CHANGED: // chosen on the bar
		EndDemo( false );
		ModeChanged();
		return 0;
	case WM_MEASUREITEM:
		reinterpret_cast<MEASUREITEMSTRUCT*>( _L )->itemHeight = static_cast<UINT>( Scaled( 22 ) );
		return TRUE;
	case WM_DRAWITEM:
		DrawMode( *reinterpret_cast<const DRAWITEMSTRUCT*>( _L ) );
		return TRUE;
	case WM_TIMER:
		if ( _W == SETOUCHBAR_DEMO_TIMER )
		{
			StepDemo();
		}
		if ( _W == SETOUCHBAR_FOLLOW_TIMER )
		{
			FollowWithWindows();
		}
		if ( _W == SETOUCHBAR_FILES_TIMER && m_Modes.Refresh() )
		{
			FillModes();
		}
		if ( _W == SETOUCHBAR_PREVIEW_TIMER && IsWindowVisible( m_Window ) && !IsIconic( m_Window ) )
		{
			HDC dc = GetDC( m_Window );
			PaintPreview( dc );
			ReleaseDC( m_Window, dc );
		}
		return 0;
	case SETOUCHBAR_LOST:
		m_pBar->Stop();
		SetState( eSEState::Off, L"The bar went back to its normal keys, probably because the "
		                         L"computer slept or restarted. Press Start to turn it on again." );
		return 0;
	case WM_WTSSESSION_CHANGE:
		if ( _W == WTS_SESSION_LOCK || _W == WTS_SESSION_UNLOCK )
		{
			SetLocked( _W == WTS_SESSION_LOCK );
		}
		return 0;
	case SETOUCHBAR_SIGN_IN_KEYS_SET:
		EnableWindow( m_SignInKeys, TRUE );
		SendMessageW( m_SignInKeys, BM_SETCHECK, HasSignInKeys(), 0 );
		if ( _W != ERROR_SUCCESS && _W != Cancelled )
		{
			MessageBoxW( m_Window, L"The keys for the sign-in screen could not be changed. Restart Windows and try again.", SETOUCHBAR_TITLE,
			             MB_ICONERROR );
		}
		return 0;
	case SETOUCHBAR_WINDOWS_DRESSED:
		m_bDressing = false;
		ShowWindowsLook();
		if ( !_W && _L )
		{
			MessageBoxW( m_Window, L"The look could not be put on Windows, so nothing was changed. It is not for use with high contrast.",
			             SETOUCHBAR_TITLE, MB_ICONERROR );
		}
		return 0;
	case SETOUCHBAR_STRIP_LOST:
		ShowStrip( false );
		return 0;
	case SETOUCHBAR_TRAY:
		if ( LOWORD( _L ) == WM_LBUTTONUP )
		{
			ShowWindow();
		}
		if ( LOWORD( _L ) == WM_RBUTTONUP )
		{
			TrayMenu();
		}
		return 0;
	case WM_CLOSE:
		if ( m_State == eSEState::Off && !m_pStrip->IsRunning() )
		{
			DestroyWindow( m_Window );
		}
		else
		{
			::ShowWindow( m_Window, SW_HIDE ); // keep running in the tray
		}
		return 0;
	case WM_ENDSESSION:
		if ( _W )
		{
			StopStrip();
			m_pBar->Stop(); // Windows brings the normal keys back at the next start
		}
		return 0;
	case WM_DESTROY:
	{
		NOTIFYICONDATAW tray = TrayIcon();
		Shell_NotifyIconW( NIM_DELETE, &tray );
		m_Frames.TakeOff();
		StopStrip();
		m_pBar->Stop();
		PostQuitMessage( 0 );
		return 0;
	}
	}
	return DefWindowProcW( m_Window, _uiMessage, _W, _L );
}

HWND SEMainWindow::Control( const wchar_t* _wszType, const wchar_t* _wszText, DWORD _dwStyle, int _iId )
{
	return CreateWindowExW( 0, _wszType, _wszText, WS_CHILD | WS_VISIBLE | _dwStyle, 0, 0, 0, 0, m_Window,
	                        reinterpret_cast<HMENU>( static_cast<INT_PTR>( _iId ) ), nullptr, nullptr );
}

void SEMainWindow::CreateControls()
{
	m_Status = Control( L"STATIC", L"", SS_NOPREFIX, 0 );
	m_Toggle = Control( L"BUTTON", L"", WS_TABSTOP | BS_DEFPUSHBUTTON, SETOUCHBAR_TOGGLE );
	m_ModeLabel = Control( L"STATIC", L"", SS_NOPREFIX | SS_ENDELLIPSIS, 0 );
	m_Mode = Control( L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS, SETOUCHBAR_MODE );
	m_Customize = Control( L"BUTTON", L"Customize...", WS_TABSTOP, SETOUCHBAR_CUSTOMIZE );
	m_WindowsLook = Control( L"BUTTON", L"", WS_TABSTOP | BS_AUTOCHECKBOX, SETOUCHBAR_WINDOWS_LOOK );
	m_FramesBox = Control( L"BUTTON", L"Give all windows the look's corners, border and title bar", WS_TABSTOP | BS_AUTOCHECKBOX, SETOUCHBAR_FRAMES );
	if ( !SEWindowFrames::IsAvailable( m_Window ) )
	{
		m_bFrames = false;
		EnableWindow( m_FramesBox, FALSE );
		SetWindowTextW( m_FramesBox, L"Give all windows the look's frame (needs Windows 11)" );
	}
	SendMessageW( m_FramesBox, BM_SETCHECK, m_bFrames, 0 );
	m_Border = Control( L"BUTTON", L"Carry the look on as a border around the whole screen", WS_TABSTOP | BS_AUTOCHECKBOX, SETOUCHBAR_BORDER );
	EnableWindow( m_Border, !m_bHasTouchBar ); // until the keys are on the screen
	m_FunctionKeys =
	    Control( L"BUTTON", L"Show F1-F12 first (tap FN on the bar for media keys)", WS_TABSTOP | BS_AUTOCHECKBOX, SETOUCHBAR_FUNCTION_KEYS );
	m_AppControls = Control( L"BUTTON", L"Show controls for the app I am using", WS_TABSTOP | BS_AUTOCHECKBOX, SETOUCHBAR_APP_CONTROLS );
	m_ShowStrip = Control( L"BUTTON", L"Show the keys on the screen too, above the taskbar", WS_TABSTOP | BS_AUTOCHECKBOX, SETOUCHBAR_SHOW_STRIP );
	::ShowWindow( m_ShowStrip, m_bHasTouchBar ? SW_SHOW : SW_HIDE );
	m_SignIn = Control( L"BUTTON", L"Start when I sign in to Windows", WS_TABSTOP | BS_AUTOCHECKBOX, SETOUCHBAR_SIGN_IN );
	m_SignInKeys = Control( L"BUTTON", L"Show letter keys when Windows asks for my password", WS_TABSTOP | BS_AUTOCHECKBOX, SETOUCHBAR_SIGN_IN_KEYS );
	::ShowWindow( m_SignInKeys, m_bCanHaveSignInKeys ? SW_SHOW : SW_HIDE );
	SendMessageW( m_SignInKeys, BM_SETCHECK, HasSignInKeys(), 0 );
	m_EditApps = Control( L"BUTTON", L"Edit app controls...", WS_TABSTOP, SETOUCHBAR_EDIT_APPS );
	m_Demo = Control( L"BUTTON", L"Play demo", WS_TABSTOP, SETOUCHBAR_DEMO );
	SendMessageW( m_FunctionKeys, BM_SETCHECK, m_Settings.m_FunctionKeysFirst, 0 );
	SendMessageW( m_AppControls, BM_SETCHECK, m_Settings.m_AppControls, 0 );
	SendMessageW( m_Border, BM_SETCHECK, m_Settings.m_Border, 0 );
	SendMessageW( m_SignIn, BM_SETCHECK, StartsAtSignIn(), 0 );
	LayOut();
	SetState( eSEState::Off, nullptr );
	FillModes();
	SetTimer( m_Window, SETOUCHBAR_PREVIEW_TIMER, 40, nullptr );
	SetTimer( m_Window, SETOUCHBAR_FILES_TIMER, 1000, nullptr );
}

HFONT SEMainWindow::Font( int _iSize, int _iWeight ) const
{
	return CreateFontW( -Scaled( _iSize ), 0, 0, 0, _iWeight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
	                    CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI" );
}

void SEMainWindow::LayOut()
{
	const HFONT oldNormal = m_Normal, oldLarge = m_Large;
	m_Normal = Font( 14, FW_NORMAL );
	m_Large = Font( 18, FW_SEMIBOLD );

	const int signIn = m_bHasTouchBar ? 446 : 418;
	const int bottom = signIn + ( m_bCanHaveSignInKeys ? 62 : 34 ); // of the last row

	const struct
	{
		HWND m_Window;
		int m_iY, m_iHeight;
		HFONT m_Font;
	} rows[] = {
		{ m_Status, 102, 44, m_Normal },
		{ m_Toggle, 152, 48, m_Large },
		{ m_ModeLabel, 214, 20, m_Normal },
		{ m_Mode, 236, 400, m_Normal }, // with its list
		{ m_WindowsLook, 278, 24, m_Normal },
		{ m_FramesBox, 306, 24, m_Normal },
		{ m_FunctionKeys, 362, 24, m_Normal },
		{ m_AppControls, 390, 24, m_Normal },
		{ m_ShowStrip, 418, 24, m_Normal },
		{ m_Border, 334, 24, m_Normal },
		{ m_SignIn, signIn, 24, m_Normal },
		{ m_SignInKeys, signIn + 28, 24, m_Normal },
		{ m_EditApps, bottom, 30, m_Normal },
		{ m_Customize, 235, 30, m_Normal },
		{ m_Demo, bottom, 30, m_Normal },
	};

	for ( const auto& row : rows )
	{
		const bool atRight = row.m_Window == m_Customize || row.m_Window == m_Demo;
		const int width = row.m_Window == m_EditApps ? 160 : row.m_Window == m_Mode ? 280 : atRight ? 112 : 400;
		SetWindowPos( row.m_Window, nullptr, Scaled( atRight ? 308 : 20 ), Scaled( row.m_iY ), Scaled( width ), Scaled( row.m_iHeight ),
		              SWP_NOZORDER );
		SendMessageW( row.m_Window, WM_SETFONT, reinterpret_cast<WPARAM>( row.m_Font ), TRUE );
	}
	SendMessageW( m_Mode, CB_SETITEMHEIGHT, static_cast<WPARAM>( -1 ), Scaled( 22 ) );
	SendMessageW( m_Mode, CB_SETITEMHEIGHT, 0, Scaled( 22 ) );
	RECT size{ 0, 0, Scaled( 440 ), Scaled( bottom + 48 ) };
	AdjustWindowRectExForDpi( &size, static_cast<DWORD>( GetWindowLongW( m_Window, GWL_STYLE ) ), FALSE, 0, GetDpiForWindow( m_Window ) );
	SetWindowPos( m_Window, nullptr, 0, 0, size.right - size.left, size.bottom - size.top, SWP_NOMOVE | SWP_NOZORDER );
	if ( oldNormal )
	{
		DeleteObject( oldNormal );
	}
	if ( oldLarge )
	{
		DeleteObject( oldLarge );
	}
	InvalidateRect( m_Window, nullptr, TRUE );
}

void SEMainWindow::PaintBanner()
{
	PAINTSTRUCT paint;
	HDC dc = BeginPaint( m_Window, &paint );
	RECT banner;
	GetClientRect( m_Window, &banner );
	banner.bottom = Scaled( 60 );
	FillRect( dc, &banner, static_cast<HBRUSH>( GetStockObject( BLACK_BRUSH ) ) );
	DrawIconEx( dc, Scaled( 440 - 48 - 16 ), Scaled( 6 ), m_BannerIcon, Scaled( 48 ), Scaled( 48 ), 0, nullptr, DI_NORMAL );
	SetBkMode( dc, TRANSPARENT );
	SetTextColor( dc, RGB( 255, 255, 255 ) );
	HFONT title = Font( 24, FW_BOLD );
	HGDIOBJ oldFont = SelectObject( dc, title );
	banner.left = Scaled( 20 );
	DrawTextW( dc, SETOUCHBAR_TITLE, -1, &banner, DT_SINGLELINE | DT_VCENTER );
	RECT version = banner;
	DrawTextW( dc, SETOUCHBAR_TITLE, -1, &version, DT_SINGLELINE | DT_CALCRECT );
	version = { version.right + Scaled( 10 ), banner.top + Scaled( 6 ), banner.right, banner.bottom }; // on the title's baseline
	HFONT light = Font( 14, FW_NORMAL );
	SelectObject( dc, light );
	SetTextColor( dc, RGB( 170, 170, 170 ) );
	DrawTextW( dc, SETOUCHBAR_VERSION_TEXT, -1, &version, DT_SINGLELINE | DT_VCENTER );
	SelectObject( dc, oldFont );
	DeleteObject( title );
	DeleteObject( light );
	PaintPreview( dc );
	EndPaint( m_Window, &paint );
}

void SEMainWindow::PaintPreview( HDC _Dc )
{
	const RECT area{ 0, Scaled( 64 ), Scaled( 440 ), Scaled( 88 ) };
	const SEMusicFrame music = m_Music.GetFrame();
	DrawScreen( _Dc, area, m_Preview, PreviewWidth, PreviewHeight, {}, &music );
}

void SEMainWindow::FillModes()
{
	m_Ids.clear();
	SendMessageW( m_Mode, CB_RESETCONTENT, 0, 0 );
	for ( const SEModeEntry& entry : m_Modes.List() )
	{
		std::wstring name = Wide( entry.m_Style->m_Name );
		if ( entry.m_bBuiltIn && entry.m_bChanged )
		{
			name += L" (changed)";
		}
		m_Ids.push_back( entry.m_Id );
		SendMessageW( m_Mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>( name.c_str() ) );
	}
	ModeChanged();
}

void SEMainWindow::ModeChanged()
{
	const SEModeEntry entry = m_Modes.Find( m_Modes.CurrentId() );
	for ( std::size_t i = 0; i < m_Ids.size(); ++i )
	{
		if ( m_Ids[i] == entry.m_Id )
		{
			SendMessageW( m_Mode, CB_SETCURSEL, i, 0 );
		}
	}
	const std::wstring id = Wide( entry.m_Id );
	if ( m_iDemoStep < 0 ) // the demo does not change what the user chose
	{
		RegSetKeyValueW( HKEY_CURRENT_USER, SETOUCHBAR_SETTINGS_KEY, L"ModeId", REG_SZ, id.c_str(),
		                 static_cast<DWORD>( ( id.size() + 1 ) * sizeof( wchar_t ) ) );
	}
	SetWindowTextW( m_ModeLabel, entry.m_Error.empty() ? L"Look (or hold FN on the bar to flip through):" : Wide( entry.m_Error ).c_str() );
	InvalidateRect( m_ModeLabel, nullptr, TRUE );
	ShowWindowsLook();
	SetTimer( m_Window, SETOUCHBAR_FOLLOW_TIMER, 1500, nullptr ); // starts over with each look flipped through
	ShowFrames();
	m_Preview.SetMode( entry.m_Style, false, 0 );
	m_Preview.SetFaces( SampleFaces(), 1, 0, true );

	const RECT banner{ 0, 0, Scaled( 440 ), Scaled( 60 ) };
	InvalidateRect( m_Window, &banner, TRUE );
}

void SEMainWindow::StartDemo()
{
	m_BeforeDemo = m_Modes.CurrentId();
	m_DemoModes.clear();
	for ( const SEModeEntry& entry : m_Modes.List() )
	{
		if ( entry.m_bBuiltIn )
		{
			m_DemoModes.push_back( entry.m_Id );
		}
	}
	m_Settings.m_StayBright = true;
	SetWindowTextW( m_Demo, L"Stop demo" );
	SetTimer( m_Window, SETOUCHBAR_DEMO_TIMER, SETOUCHBAR_DEMO_STEP, nullptr );
	StepDemo();
}

void SEMainWindow::StepDemo()
{
	if ( ++m_iDemoStep >= static_cast<int>( m_DemoModes.size() ) )
	{
		return EndDemo( true );
	}
	m_Modes.Select( m_DemoModes[static_cast<std::size_t>( m_iDemoStep )] );
	ModeChanged();
}

void SEMainWindow::EndDemo( bool _bGoBack )
{
	if ( m_iDemoStep < 0 )
	{
		return;
	}
	m_iDemoStep = -1;
	KillTimer( m_Window, SETOUCHBAR_DEMO_TIMER );
	m_Settings.m_StayBright = false;
	SetWindowTextW( m_Demo, L"Play demo" );
	if ( _bGoBack )
	{
		m_Modes.Select( m_BeforeDemo );
	}
	ModeChanged();
}

void SEMainWindow::SetState( eSEState _State, const wchar_t* _wszDetail )
{
	m_State = _State;
	if ( !IsShowing() )
	{
		EndDemo( true );
	}
	EnableWindow( m_Demo, IsShowing() );
	const wchar_t* text = L"";
	switch ( _State )
	{
	case eSEState::Off:
		text =
		    m_bHasTouchBar ? L"Off. The bar shows its normal Boot Camp keys." : L"Off. Press Start to show the keys along the bottom of the screen.";
		break;
	case eSEState::Starting:
		text = L"Turning on... Windows may ask for permission.";
		break;
	case eSEState::Running:
		text = L"On. Close this window to keep it running in the tray.";
		break;
	case eSEState::Plain:
		text = L"Stopped, showing plain keys. Keep the app in the tray until you restart "
		       L"Windows, which brings back Boot Camp's own keys.";
		break;
	}
	SetWindowTextW( m_Status, _wszDetail ? _wszDetail : text );
	SetWindowTextW( m_Toggle, _State == eSEState::Running ? L"Stop" : L"Start" );
	EnableWindow( m_Toggle, _State != eSEState::Starting );
	InvalidateRect( m_Status, nullptr, TRUE );
}

void SEMainWindow::Command( int _iId )
{
	switch ( _iId )
	{
	case SETOUCHBAR_TOGGLE:
		if ( !m_bHasTouchBar )
		{
			ShowStrip( !m_pStrip->IsRunning() );
		}
		else if ( m_State == eSEState::Off )
		{
			Start( false );
		}
		else if ( m_State == eSEState::Running )
		{
			Show( eSEState::Plain );
		}
		else if ( m_State == eSEState::Plain )
		{
			Show( eSEState::Running );
		}
		break;
	case SETOUCHBAR_FUNCTION_KEYS:
		m_Settings.m_FunctionKeysFirst = SendMessageW( m_FunctionKeys, BM_GETCHECK, 0, 0 ) != 0;
		WriteSetting( L"FunctionKeysFirst", m_Settings.m_FunctionKeysFirst );
		break;
	case SETOUCHBAR_APP_CONTROLS:
		m_Settings.m_AppControls = SendMessageW( m_AppControls, BM_GETCHECK, 0, 0 ) != 0;
		WriteSetting( L"AppControls", m_Settings.m_AppControls );
		break;
	case SETOUCHBAR_BORDER:
		ShowBorder( SendMessageW( m_Border, BM_GETCHECK, 0, 0 ) != 0 );
		break;
	case SETOUCHBAR_FRAMES:
		m_bFrames = SendMessageW( m_FramesBox, BM_GETCHECK, 0, 0 ) != 0;
		WriteSetting( L"WindowFrames", m_bFrames );
		ShowFrames();
		break;
	case SETOUCHBAR_TRAY_BORDER:
		ShowBorder( !m_Settings.m_Border );
		break;
	case SETOUCHBAR_SIGN_IN:
		SetStartsAtSignIn( SendMessageW( m_SignIn, BM_GETCHECK, 0, 0 ) != 0 );
		break;
	case SETOUCHBAR_WINDOWS_LOOK:
		ToggleWindowsLook();
		break;
	case SETOUCHBAR_SIGN_IN_KEYS:
		ToggleSignInKeys();
		break;
	case SETOUCHBAR_TRAY_STRIP:
		ShowStrip( !m_pStrip->IsRunning() );
		break;
	case SETOUCHBAR_SHOW_STRIP:
		ShowStrip( SendMessageW( m_ShowStrip, BM_GETCHECK, 0, 0 ) != 0 );
		break;
	case SETOUCHBAR_MODE:
		if ( const LRESULT at = SendMessageW( m_Mode, CB_GETCURSEL, 0, 0 ); at >= 0 )
		{
			m_Modes.Select( m_Ids[static_cast<std::size_t>( at )] );
		}
		EndDemo( false );
		ModeChanged();
		break;
	case SETOUCHBAR_NEXT_MODE:
		EndDemo( false );
		m_Modes.Next();
		ModeChanged();
		break;
	case SETOUCHBAR_DEMO:
		if ( m_iDemoStep >= 0 )
		{
			EndDemo( true );
		}
		else if ( IsShowing() )
		{
			StartDemo();
		}
		break;
	case SETOUCHBAR_CUSTOMIZE:
		EndDemo( false );
		if ( const SEModeEntry entry = m_Modes.Find( m_Modes.CurrentId() ); entry.m_Error.empty() )
		{
			SEModeEditor::Edit( m_Window, &m_Modes, &m_Music, entry.m_Id );
		}
		else
		{
			SEModeEditor::EditFile( m_Window, &m_Modes, entry.m_Id ); // to mend it
		}
		FillModes();
		break;
	case SETOUCHBAR_EDIT_APPS:
		ShellExecuteW( m_Window, L"open", L"notepad.exe", ( L"\"" + AppsFile() + L"\"" ).c_str(), nullptr, SW_SHOWNORMAL );
		break;
	case SETOUCHBAR_SHOW:
		ShowWindow();
		break;
	case SETOUCHBAR_QUIT:
		if ( !m_bHasTouchBar || m_State == eSEState::Off ||
		     ( m_State != eSEState::Starting && MessageBoxW( m_Window,
		                                                     L"The Touch Bar will stay dark, without Esc or function keys, until "
		                                                     L"you restart Windows or open this app again.\n\nQuit anyway?",
		                                                     SETOUCHBAR_TITLE, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 ) == IDYES ) )
		{
			DestroyWindow( m_Window );
		}
		break;
	}
}

void SEMainWindow::Start( bool _bSignIn )
{
	SetState( eSEState::Starting, nullptr );
	std::thread(
	    [window = m_Window, _bSignIn]
	    {
		    if ( _bSignIn )
		    {
			    WaitForBootCampHelper();
		    }
		    const DWORD code = TurnOnDisplay();
		    if ( code != Cancelled )
		    {
			    StartBootCampHelper();
		    }
		    PostMessageW( window, SETOUCHBAR_STARTED, code, 0 );
	    } )
	    .detach();
}

void SEMainWindow::Started( DWORD _dwCode )
{
	if ( _dwCode == 0 )
	{
		Show( eSEState::Running );
	}
	else if ( _dwCode == Cancelled )
	{
		SetState( eSEState::Off, nullptr );
	}
	else
	{
		SetState( eSEState::Off, L"Could not turn on. If the bar is dark, restart Windows to bring "
		                         L"the normal keys back." );
	}
}

void SEMainWindow::ToggleSignInKeys()
{
	const bool on = SendMessageW( m_SignInKeys, BM_GETCHECK, 0, 0 ) != 0;
	EnableWindow( m_SignInKeys, FALSE );
	std::thread( [window = m_Window, on] { PostMessageW( window, SETOUCHBAR_SIGN_IN_KEYS_SET, SetSignInKeys( on ), 0 ); } ).detach();
}

void SEMainWindow::ToggleWindowsLook()
{
	if ( m_bDressing )
	{
		return;
	}
	DressWindows( SEWindowsLook::Current().empty(), false );
}

// When another look is chosen while Windows wears one.
void SEMainWindow::FollowWithWindows()
{
	if ( m_bDressing || m_iDemoStep >= 0 )
	{
		return; // the timer comes again
	}
	KillTimer( m_Window, SETOUCHBAR_FOLLOW_TIMER );
	const std::string worn = SEWindowsLook::Current();
	if ( !worn.empty() && worn != m_Modes.CurrentId() )
	{
		DressWindows( true, true );
	}
}

void SEMainWindow::DressWindows( bool _bOn, bool _bFollowing )
{
	m_bDressing = true;
	EnableWindow( m_WindowsLook, FALSE );
	std::thread(
	    [window = m_Window, _bOn, _bFollowing, mode = m_Modes.Find( m_Modes.CurrentId() )]
	    {
		    const HRESULT com = CoInitializeEx( nullptr, COINIT_APARTMENTTHREADED );
		    bool done = true;
		    if ( _bOn )
		    {
			    done = mode.m_Style && SEWindowsLook::Apply( mode.m_Id, *mode.m_Style );
		    }
		    else
		    {
			    SEWindowsLook::Restore();
		    }
		    if ( SUCCEEDED( com ) )
		    {
			    CoUninitialize();
		    }
		    PostMessageW( window, SETOUCHBAR_WINDOWS_DRESSED, done, !_bFollowing );
	    } )
	    .detach();
}

void SEMainWindow::ShowWindowsLook()
{
	const std::string worn = SEWindowsLook::Current();
	const SEModeEntry mode = m_Modes.Find( worn ); // may have been deleted since
	const std::wstring text = worn.empty()   ? L"Dress Windows in this look too: colors, wallpaper, sounds"
	                          : mode.m_Style ? L"Windows wears the " + Wide( mode.m_Style->m_Name ) + L" look (untick to undo)"
	                                         : L"Windows wears a look (untick to undo)";
	if ( WindowText( m_WindowsLook ) != text )
	{
		SetWindowTextW( m_WindowsLook, text.c_str() );
	}
	SendMessageW( m_WindowsLook, BM_SETCHECK, !worn.empty(), 0 );
	EnableWindow( m_WindowsLook, !m_bDressing );
}

void SEMainWindow::LoadIcons()
{
	const auto load = []( int _iWidth, int _iHeight )
	{
		return static_cast<HICON>( LoadImageW( GetModuleHandleW( nullptr ), MAKEINTRESOURCEW( 1 ), IMAGE_ICON, GetSystemMetrics( _iWidth ),
		                                       GetSystemMetrics( _iHeight ), LR_SHARED ) );
	};
	m_SmallIcon = load( SM_CXSMICON, SM_CYSMICON );
	LoadIconWithScaleDown( GetModuleHandleW( nullptr ), MAKEINTRESOURCEW( 1 ), Scaled( 48 ), Scaled( 48 ), &m_BannerIcon );
	SendMessageW( m_Window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>( load( SM_CXICON, SM_CYICON ) ) );
	SendMessageW( m_Window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>( m_SmallIcon ) );
}

void SEMainWindow::OpenBar( bool _bSignIn )
{
	for ( int i = 0; i < 15 && m_bHasTouchBar && HasSignInKeys() && !SETouchBarSurface::IsAvailable(); ++i )
	{
		Sleep( 200 ); // the sign-in keys are just letting go of it
	}
	const bool plain = ReadSetting( SETOUCHBAR_SETTINGS_KEY, L"Plain", 0 ) != 0;
	if ( m_bHasTouchBar && SETouchBarSurface::IsAvailable() )
	{
		// Still in display mode, perhaps after a crash: carry on.
		Show( plain ? eSEState::Plain : eSEState::Running );
		if ( _bSignIn && HasSignInKeys() )
		{
			std::thread( RestoreBootCampHelper ).detach();
		}
	}
	else if ( m_bHasTouchBar && _bSignIn && !plain ) // after Stop, Boot Camp's own keys stay
	{
		Start( true );
	}
}

void SEMainWindow::SetLocked( bool _bLocked )
{
	if ( !_bLocked && m_bOpenBarLater )
	{
		m_bOpenBarLater = false;
		OpenBar( m_bOpenedAtSignIn );
		return;
	}
	if ( _bLocked && m_pBar->IsRunning() && HasSignInKeys() )
	{
		m_pBar->Stop();
		m_bLentBar = true;
	}
	else if ( !_bLocked && m_bLentBar )
	{
		m_bLentBar = false;
		m_pBar->Start(); // tries again for a while if the keys are still there
		std::thread( RestoreBootCampHelper ).detach();
	}
}

void SEMainWindow::StopStrip()
{
	// When the strip gives its room back, Windows tells every window and waits for
	// the answers. So keep answering here, or both would wait for each other.
	m_pStrip->AskToStop();
	while ( !m_pStrip->HasEnded() )
	{
		MsgWaitForMultipleObjects( 0, nullptr, FALSE, 10, QS_SENDMESSAGE );
		MSG message;
		PeekMessageW( &message, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE );
	}
	m_pStrip->Stop();
}

void SEMainWindow::ShowFrames()
{
	const SEModeEntry mode = m_Modes.Find( m_Modes.CurrentId() );
	if ( m_bFrames && mode.m_Style )
	{
		m_Frames.Wear( mode.m_Style->m_Windows.m_Frame );
	}
	else
	{
		m_Frames.TakeOff();
	}
}

void SEMainWindow::ShowStrip( bool _bShow )
{
	if ( _bShow && !m_pStrip->IsRunning() )
	{
		m_pStrip->Start();
	}
	else if ( !_bShow )
	{
		StopStrip();
	}
	WriteSetting( L"ScreenStrip", _bShow );
	SendMessageW( m_ShowStrip, BM_SETCHECK, _bShow, 0 );
	EnableWindow( m_Border, !m_bHasTouchBar || _bShow );
	SetState( m_bHasTouchBar ? m_State : _bShow ? eSEState::Running : eSEState::Off, nullptr );
}

void SEMainWindow::ShowBorder( bool _bShow )
{
	m_Settings.m_Border = _bShow;
	WriteSetting( L"Border", _bShow );
	SendMessageW( m_Border, BM_SETCHECK, _bShow, 0 );
	if ( m_pStrip->IsRunning() ) // open it again the other way
	{
		StopStrip();
		m_pStrip->Start();
	}
}

void SEMainWindow::Show( eSEState _State )
{
	m_Settings.m_Plain = _State == eSEState::Plain;
	WriteSetting( L"Plain", m_Settings.m_Plain );
	if ( !m_pBar->IsRunning() )
	{
		m_pBar->Start();
	}
	if ( !m_hGuard || WaitForSingleObject( m_hGuard, 0 ) == WAIT_OBJECT_0 )
	{
		if ( m_hGuard )
		{
			CloseHandle( m_hGuard );
		}
		m_hGuard = LaunchSelf( L"--guard " + std::to_wstring( GetCurrentProcessId() ) );
	}
	SetState( _State, nullptr );
}

NOTIFYICONDATAW SEMainWindow::TrayIcon() const
{
	NOTIFYICONDATAW data{};
	data.cbSize = sizeof( data );
	data.hWnd = m_Window;
	data.uID = 1;
	data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
	data.uCallbackMessage = SETOUCHBAR_TRAY;
	data.hIcon = m_SmallIcon;
	wcscpy_s( data.szTip, SETOUCHBAR_TITLE_AND_VERSION );
	return data;
}

void SEMainWindow::AddTrayIcon()
{
	NOTIFYICONDATAW data = TrayIcon();
	Shell_NotifyIconW( NIM_ADD, &data );
}

void SEMainWindow::TrayMenu()
{
	HMENU menu = CreatePopupMenu();
	const bool busy = m_State == eSEState::Starting;
	AppendMenuW( menu, MF_STRING | MF_GRAYED, 0, SETOUCHBAR_TITLE_AND_VERSION );
	AppendMenuW( menu, MF_SEPARATOR, 0, nullptr );
	AppendMenuW( menu, MF_STRING, SETOUCHBAR_SHOW, L"Open" );
	AppendMenuW( menu, MF_STRING | ( busy ? MF_GRAYED : 0 ), SETOUCHBAR_TOGGLE, m_State == eSEState::Running ? L"Stop" : L"Start" );
	if ( m_bHasTouchBar )
	{
		AppendMenuW( menu, MF_STRING | ( m_pStrip->IsRunning() ? MF_CHECKED : 0 ), SETOUCHBAR_TRAY_STRIP, L"Show on the screen too" );
	}
	AppendMenuW( menu, MF_STRING | ( m_Settings.m_Border ? MF_CHECKED : 0 ) | ( m_pStrip->IsRunning() ? 0 : MF_GRAYED ), SETOUCHBAR_TRAY_BORDER,
	             L"Border around the screen" );
	AppendMenuW( menu, MF_STRING, SETOUCHBAR_NEXT_MODE, L"Next look" );
	AppendMenuW( menu, MF_STRING | ( IsShowing() ? 0 : MF_GRAYED ), SETOUCHBAR_DEMO, m_iDemoStep >= 0 ? L"Stop demo" : L"Play demo" );
	AppendMenuW( menu, MF_STRING | ( busy ? MF_GRAYED : 0 ), SETOUCHBAR_QUIT, L"Quit" );
	POINT at;
	GetCursorPos( &at );
	SetForegroundWindow( m_Window ); // so that the menu closes when clicking elsewhere
	TrackPopupMenu( menu, TPM_RIGHTBUTTON, at.x, at.y, 0, m_Window, nullptr );
	DestroyMenu( menu );
}

void SEMainWindow::ShowWindow()
{
	::ShowWindow( m_Window, SW_SHOWNORMAL );
	SetForegroundWindow( m_Window );
}

void SEMainWindow::DrawMode( const DRAWITEMSTRUCT& _Item )
{
	// a line of the list: icon and name
	if ( _Item.itemID >= m_Ids.size() )
	{
		return;
	}
	const bool chosen = ( _Item.itemState & ODS_SELECTED ) != 0;
	const int back = chosen ? COLOR_HIGHLIGHT : COLOR_WINDOW;
	FillRect( _Item.hDC, &_Item.rcItem, GetSysColorBrush( back ) );
	const int size = Scaled( 16 );
	RECT area = _Item.rcItem;
	if ( const SEModeEntry entry = m_Modes.Find( m_Ids[_Item.itemID] ); entry.m_Style )
	{
		DrawModeIcon( _Item.hDC, area.left + Scaled( 5 ), ( area.top + area.bottom - size ) / 2, size, *entry.m_Style, GetSysColor( back ) );
	}
	wchar_t name[200] = L"";
	if ( SendMessageW( m_Mode, CB_GETLBTEXTLEN, _Item.itemID, 0 ) < 200 )
	{
		SendMessageW( m_Mode, CB_GETLBTEXT, _Item.itemID, reinterpret_cast<LPARAM>( name ) );
	}
	area.left += Scaled( 28 );
	SetBkMode( _Item.hDC, TRANSPARENT );
	SetTextColor( _Item.hDC, GetSysColor( chosen ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT ) );
	DrawTextW( _Item.hDC, name, -1, &area, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS );
}
