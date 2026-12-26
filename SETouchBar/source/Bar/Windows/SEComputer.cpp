// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <vector>

#include <windows.h>
#include <winioctl.h>
#include <powrprof.h>
#include <ntddvdeo.h>
#include <highlevelmonitorconfigurationapi.h>
#include <physicalmonitorenumerationapi.h>

#include <Bar/SEComputer.h>
#include <Text/Windows/SEUnicode.h>

namespace
{

const int SETOUCHBAR_BRIGHTNESS_STEPS = 16; // as on a Mac

// In Windows' power settings.
const GUID SETOUCHBAR_SCREEN = { 0x7516b95f, 0xf776, 0x4464, { 0x8c, 0x53, 0x06, 0x16, 0x7f, 0x40, 0xcc, 0x99 } };
const GUID SETOUCHBAR_SCREEN_BRIGHTNESS = { 0xaded5e82, 0xb909, 0x4619, { 0x99, 0x49, 0xf5, 0xd7, 0x1d, 0xac, 0x0b, 0xcb } };
const GUID SETOUCHBAR_ADAPTIVE_BRIGHTNESS = { 0xfbd9aa66, 0x9553, 0x4097, { 0xba, 0x44, 0xed, 0x6e, 0x9d, 0x65, 0xea, 0xb8 } };

// While Windows adapts the brightness to the room, the screen only tells the
// result, for example 25 for a setting of 100. So this changes the setting itself.
// Returns false if Windows does not adapt it.
bool ChangeAdaptiveBrightness( int _iStep )
{
	SYSTEM_POWER_STATUS power{};
	GUID* plan = nullptr;
	if ( !GetSystemPowerStatus( &power ) || PowerGetActiveScheme( nullptr, &plan ) != ERROR_SUCCESS )
	{
		return false;
	}
	const auto read = power.ACLineStatus == 0 ? PowerReadDCValueIndex : PowerReadACValueIndex;
	DWORD adaptive = 0, now = 0;
	const bool found = read( nullptr, plan, &SETOUCHBAR_SCREEN, &SETOUCHBAR_ADAPTIVE_BRIGHTNESS, &adaptive ) == ERROR_SUCCESS && adaptive &&
	                   read( nullptr, plan, &SETOUCHBAR_SCREEN, &SETOUCHBAR_SCREEN_BRIGHTNESS, &now ) == ERROR_SUCCESS;
	if ( found )
	{
		const DWORD wanted = static_cast<DWORD>( std::clamp( static_cast<int>( now ) + _iStep * ( 100 / SETOUCHBAR_BRIGHTNESS_STEPS ), 0, 100 ) );
		PowerWriteACValueIndex( nullptr, plan, &SETOUCHBAR_SCREEN, &SETOUCHBAR_SCREEN_BRIGHTNESS, wanted );
		PowerWriteDCValueIndex( nullptr, plan, &SETOUCHBAR_SCREEN, &SETOUCHBAR_SCREEN_BRIGHTNESS, wanted );
		PowerSetActiveScheme( nullptr, plan ); // makes it so
	}
	LocalFree( plan );
	return found;
}

// Both return whether there is such a screen. A step of 0 only looks.

bool ChangeBuiltInScreen( int _iStep )
{
	HANDLE screen =
	    CreateFileW( L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr );
	if ( screen == INVALID_HANDLE_VALUE )
	{
		return false;
	}
	DISPLAY_BRIGHTNESS value{};
	BYTE levels[256];
	DWORD size = 0, count = 0;
	const bool found = DeviceIoControl( screen, IOCTL_VIDEO_QUERY_DISPLAY_BRIGHTNESS, nullptr, 0, &value, sizeof( value ), &size, nullptr ) &&
	                   DeviceIoControl( screen, IOCTL_VIDEO_QUERY_SUPPORTED_BRIGHTNESS, nullptr, 0, levels, sizeof( levels ), &count, nullptr ) &&
	                   count > 0;
	if ( found && _iStep && !ChangeAdaptiveBrightness( _iStep ) )
	{
		const BYTE current = value.ucDisplayPolicy == DISPLAYPOLICY_AC ? value.ucACBrightness : value.ucDCBrightness;
		int index = static_cast<int>( std::lower_bound( levels, levels + count, current ) - levels );
		const int last = static_cast<int>( count ) - 1;
		index = std::clamp( index + _iStep * std::max( 1, last / SETOUCHBAR_BRIGHTNESS_STEPS ), 0, last );
		value.ucDisplayPolicy = DISPLAYPOLICY_BOTH;
		value.ucACBrightness = value.ucDCBrightness = levels[index];
		DeviceIoControl( screen, IOCTL_VIDEO_SET_DISPLAY_BRIGHTNESS, &value, sizeof( value ), nullptr, 0, &size, nullptr );
	}
	CloseHandle( screen );
	return found;
}

// A monitor on a cable, if it listens to the computer (DDC/CI).
bool ChangeMonitor( int _iStep )
{
	const HMONITOR main = MonitorFromPoint( POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY );
	DWORD count = 0;
	if ( !GetNumberOfPhysicalMonitorsFromHMONITOR( main, &count ) || count == 0 )
	{
		return false;
	}
	std::vector<PHYSICAL_MONITOR> monitors( count );
	if ( !GetPhysicalMonitorsFromHMONITOR( main, count, monitors.data() ) )
	{
		return false;
	}
	bool found = false;
	for ( const PHYSICAL_MONITOR& monitor : monitors )
	{
		DWORD low = 0, now = 0, high = 0;
		if ( !GetMonitorBrightness( monitor.hPhysicalMonitor, &low, &now, &high ) || high <= low )
		{
			continue;
		}
		found = true;
		if ( _iStep )
		{
			const int step = std::max( 1, static_cast<int>( high - low ) / SETOUCHBAR_BRIGHTNESS_STEPS );
			const int wanted = std::clamp( static_cast<int>( now ) + _iStep * step, static_cast<int>( low ), static_cast<int>( high ) );
			SetMonitorBrightness( monitor.hPhysicalMonitor, static_cast<DWORD>( wanted ) );
		}
	}
	DestroyPhysicalMonitors( count, monitors.data() );
	return found;
}

} // namespace

namespace SEComputer
{

void SendKey( eSEKeyCode _Key, bool _bDown )
{
	const WORD key = static_cast<WORD>( _Key );
	INPUT input{};
	input.type = INPUT_KEYBOARD;
	input.ki.wVk = key;
	input.ki.wScan = static_cast<WORD>( MapVirtualKeyW( key, MAPVK_VK_TO_VSC ) );
	input.ki.dwFlags = _bDown ? 0 : KEYEVENTF_KEYUP;
	const bool extended = ( key >= VK_PRIOR && key <= VK_DOWN ) || key == VK_INSERT || key == VK_DELETE || key == VK_LWIN ||
	                      ( key >= VK_VOLUME_MUTE && key <= VK_MEDIA_PLAY_PAUSE );
	if ( extended )
	{
		input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
	}
	SendInput( 1, &input, sizeof( input ) );
}

void ChangeBrightness( int _iStep )
{
	if ( !ChangeBuiltInScreen( _iStep ) )
	{
		ChangeMonitor( _iStep );
	}
}

bool CanChangeBrightness()
{
	return ChangeBuiltInScreen( 0 ) || ChangeMonitor( 0 );
}

std::string ForegroundProgram()
{
	DWORD id = 0;
	GetWindowThreadProcessId( GetForegroundWindow(), &id );
	HANDLE process = id ? OpenProcess( PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id ) : nullptr;
	if ( !process )
	{
		return "";
	}
	wchar_t path[MAX_PATH * 2];
	DWORD size = MAX_PATH * 2;
	std::wstring name;
	if ( QueryFullProcessImageNameW( process, 0, path, &size ) )
	{
		name = path;
	}
	CloseHandle( process );
	return SEUnicode::Narrow( name.substr( name.find_last_of( L'\\' ) + 1 ) );
}

long long IdleTime()
{
	LASTINPUTINFO input{ sizeof( input ), 0 };
	GetLastInputInfo( &input );
	return static_cast<DWORD>( GetTickCount() - input.dwTime ); // wraps correctly
}

} // namespace SEComputer
