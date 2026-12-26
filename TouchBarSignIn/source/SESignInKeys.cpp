// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <windows.h>
#include <setupapi.h>
#include <wtsapi32.h>

#include <SESignInKeys.h>
#include <SESignInScreen.h>
#include <TouchBar/SETouchBar.h>
#include <TouchBar/SETouchBarInterface.h>

namespace
{

const ULONGLONG SETOUCHBAR_OPEN_FOR = 10 * 1000;       // ms, while the app lets go of the bar
const ULONGLONG SETOUCHBAR_DARK_AFTER = 2 * 60 * 1000; // ms without a touch
const ULONGLONG SETOUCHBAR_REPEAT_DELAY = 400;         // ms, for backspace
const int SETOUCHBAR_STEP = 100;                       // ms between looks at the session

void Send( WORD _wKey, wchar_t _cCharacter, bool _bDown )
{
	INPUT input{};
	input.type = INPUT_KEYBOARD;
	input.ki.wVk = _wKey;
	input.ki.wScan = _wKey ? static_cast<WORD>( MapVirtualKeyW( _wKey, MAPVK_VK_TO_VSC ) ) : _cCharacter;
	input.ki.dwFlags = ( _bDown ? 0 : KEYEVENTF_KEYUP ) | ( _wKey ? 0 : KEYEVENTF_UNICODE );
	SendInput( 1, &input, sizeof( input ) );
}

void Press( const SESignInKey& _Key )
{
	const wchar_t c = _Key.m_cCharacter;
	WORD key = 0;
	switch ( _Key.m_Kind )
	{
	case SESignInKey::Letter:
		key = static_cast<WORD>( c >= L'a' && c <= L'z' ? c - L'a' + L'A' : c );
		break;
	case SESignInKey::Space:
		key = VK_SPACE;
		break;
	case SESignInKey::Backspace:
		key = VK_BACK;
		break;
	case SESignInKey::Enter:
		key = VK_RETURN;
		break;
	case SESignInKey::Symbol:
		break;
	default:
		return;
	}
	const bool capital = c >= L'A' && c <= L'Z';
	if ( capital )
	{
		Send( VK_SHIFT, 0, true );
	}
	Send( key, c, true );
	Send( key, c, false );
	if ( capital )
	{
		Send( VK_SHIFT, 0, false );
	}
}

/// The keys while they are shown.
class SESignInBar
{
public:
	void Run( DWORD _dwSession );

private:
	void Draw( const SEColor* _pPixels ) { m_Bar.Draw( _pPixels, 0, 0, m_Bar.Width(), m_Bar.Height() ); }

	void Handle( const SETouch& _Touch );

	void Use( SESignInKey _Key );

	SETouchBar m_Bar;
	SESignInScreen m_Screen{ m_Bar.Width(), m_Bar.Height() };
	bool m_bLetters = true, m_bShift = false, m_bShiftUsed = false, m_bDark = false;
	int m_iFinger = -1, m_iHeld = -1, m_iShiftFinger = -1;
	ULONGLONG m_ullLastTouch = 0, m_ullRepeatAt = 0;
};

void SESignInBar::Run( DWORD _dwSession )
{
	m_ullLastTouch = GetTickCount64();
	Draw( m_Screen.Render( -1 ) );
	ULONGLONG lookAt = 0;
	for ( ;; )
	{
		if ( GetTickCount64() >= lookAt )
		{
			if ( !SESignInKeys::IsNeeded( _dwSession ) )
			{
				break;
			}
			lookAt = GetTickCount64() + SETOUCHBAR_STEP;
		}
		SETouch touch;
		if ( m_Bar.NextTouch( touch, SETOUCHBAR_STEP ) )
		{
			Handle( touch );
		}
		const ULONGLONG now = GetTickCount64();
		if ( m_iHeld >= 0 && now >= m_ullRepeatAt )
		{
			const SESignInKey& key = m_Screen.Keys()[static_cast<std::size_t>( m_iHeld )];
			if ( key.m_Kind == SESignInKey::Backspace )
			{
				Press( key );
			}
			m_ullRepeatAt = now + SETOUCHBAR_STEP;
		}
		if ( !m_bDark && m_iHeld < 0 && now - m_ullLastTouch > SETOUCHBAR_DARK_AFTER )
		{
			m_bDark = true;
			m_bLetters = true;
			m_bShift = false;
			m_Bar.Clear( SEColor{} );
		}
	}
	m_Bar.Clear( SEColor{} );
}

void SESignInBar::Handle( const SETouch& _Touch )
{
	m_ullLastTouch = GetTickCount64();
	if ( _Touch.m_Kind == SETouch::Down )
	{
		if ( m_bDark ) // the first touch only wakes the bar
		{
			m_bDark = false;
			m_Screen.SetPage( m_bLetters, m_bShift );
			Draw( m_Screen.Render( -1 ) );
			return;
		}
		if ( m_iHeld >= 0 ) // fast typing: the next key before the last is let go
		{
			Use( m_Screen.Keys()[static_cast<std::size_t>( m_iHeld )] );
			m_Screen.SetPage( m_bLetters, m_bShift );
			m_iHeld = -1;
		}
		const int position = m_Screen.KeyAt( _Touch.m_iX );
		const SESignInKey key = m_Screen.Keys()[static_cast<std::size_t>( position )];
		if ( key.m_Kind == SESignInKey::Shift ) // shows its keys at once
		{
			m_iShiftFinger = _Touch.m_iFinger;
			m_bShiftUsed = m_bShift; // a second tap turns it off
			m_bShift = true;
			m_Screen.SetPage( m_bLetters, m_bShift );
			Draw( m_Screen.Render( -1 ) );
			return;
		}
		m_bShiftUsed = true;
		m_iFinger = _Touch.m_iFinger;
		m_iHeld = position;
		m_ullRepeatAt = m_ullLastTouch + SETOUCHBAR_REPEAT_DELAY;
		Press( key );
		Draw( m_Screen.Render( m_iHeld ) );
	}
	else if ( _Touch.m_Kind == SETouch::Up && _Touch.m_iFinger == m_iShiftFinger )
	{
		m_iShiftFinger = -1;
		if ( m_iHeld < 0 ) // or else when that key is let go
		{
			m_bShift = !m_bShiftUsed;
			m_Screen.SetPage( m_bLetters, m_bShift );
			Draw( m_Screen.Render( -1 ) );
		}
	}
	else if ( _Touch.m_Kind == SETouch::Up && _Touch.m_iFinger == m_iFinger && m_iHeld >= 0 )
	{
		const SESignInKey key = m_Screen.Keys()[static_cast<std::size_t>( m_iHeld )];
		m_iHeld = -1;
		Use( key );
		m_Screen.SetPage( m_bLetters, m_bShift );
		Draw( m_Screen.Render( -1 ) );
	}
}

void SESignInBar::Use( SESignInKey _Key )
{
	if ( _Key.m_Kind == SESignInKey::OtherPage )
	{
		m_bLetters = !m_bLetters;
	}
	if ( _Key.m_Kind == SESignInKey::Enter )
	{
		m_bLetters = true;
	}
	m_bShift = m_iShiftFinger >= 0; // for one key only, or for as long as a finger stays on it
}

} // namespace

bool SESignInKeys::IsNeeded( DWORD _dwSession )
{
	WTSINFOEXW* info = nullptr;
	DWORD size = 0;
	if ( !WTSQuerySessionInformationW( WTS_CURRENT_SERVER_HANDLE, _dwSession, WTSSessionInfoEx, reinterpret_cast<LPWSTR*>( &info ), &size ) )
	{
		return false;
	}
	bool needed = false;
	if ( info->Level == 1 )
	{
		const WTSINFOEX_LEVEL1_W& session = info->Data.WTSInfoExLevel1;
		needed = session.UserName[0] == 0 || session.SessionFlags == WTS_SESSIONSTATE_LOCK;
	}
	WTSFreeMemory( info );
	return needed;
}

bool SESignInKeys::HasDisplay()
{
	const GUID guid = SETOUCHBAR_DISPLAY_INTERFACE_GUID;
	const HDEVINFO set = SetupDiGetClassDevsW( &guid, nullptr, nullptr, DIGCF_DEVICEINTERFACE | DIGCF_PRESENT );
	if ( set == INVALID_HANDLE_VALUE )
	{
		return false;
	}
	SP_DEVICE_INTERFACE_DATA iface{};
	iface.cbSize = sizeof( iface );
	const bool found = SetupDiEnumDeviceInterfaces( set, nullptr, &guid, 0, &iface ) != FALSE;
	SetupDiDestroyDeviceInfoList( set );
	return found;
}

int SESignInKeys::Run()
{
	DWORD session = 0;
	ProcessIdToSessionId( GetCurrentProcessId(), &session );
	const ULONGLONG until = GetTickCount64() + SETOUCHBAR_OPEN_FOR;
	while ( IsNeeded( session ) && GetTickCount64() < until )
	{
		try
		{
			SESignInBar bar;
			bar.Run( session );
			return 0;
		}
		catch ( const SETouchBarError& )
		{
			Sleep( 200 ); // the app has not let go of it yet, or the computer slept
		}
	}
	return 1;
}
