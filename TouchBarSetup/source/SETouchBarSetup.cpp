// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <cstdio>
#include <cwchar>
#include <stdexcept>
#include <string>
#include <vector>

#include <windows.h>
#include <cfgmgr32.h>
#include <newdev.h>
#include <setupapi.h>
#include <tlhelp32.h>

#include <SESetupDevice.h>
#include <SETouchBarSetup.h>
#include <TouchBar/SETouchBarInterface.h>

// The Touch Bar controller is a composite USB device with several
// configurations. Windows picks the first: built-in keys, no display. To start
// display mode we make the composite driver (usbccgp) pick the second, put
// Microsoft's WinUSB driver on the display function that appears, and keep Boot
// Camp's filter driver away from the touch function.
//
// Windows reads those settings only while a device starts, so they are put back
// as soon as the switch is done. Whatever happens later, a reboot brings the
// built-in keys back.

namespace
{

struct SETouchBarModel
{
	const wchar_t* m_wszName;
	const wchar_t* m_wszDevice; // USB ID of the controller
	const wchar_t* m_wszTouch;  // its touch input function, if known
};

const SETouchBarModel SETOUCHBAR_MODELS[] = {
	{ L"T1 (2016-2017)", L"USB\\VID_05AC&PID_8600", L"&MI_02" },
	{ L"T2 (2018-2020, untested)", L"USB\\VID_05AC&PID_8302", nullptr },
};

// Compatible ID of the display function: USB class 10h, audio/video. Match on
// nothing looser: the T1 also exposes its Secure Enclave as a USB function.
const wchar_t SETOUCHBAR_DISPLAY_CLASS[] = L"USB\\Class_10";

// Documented usbccgp setting. It is a zero-based index: 1 = second configuration.
const wchar_t SETOUCHBAR_CONFIG_VALUE[] = L"OriginalConfigurationValue";
const DWORD SETOUCHBAR_DISPLAY_CONFIG_INDEX = 1;

// Boot Camp's filter driver for the built-in keys. It keeps touch input from
// starting in the display configuration. The marker is left only if we are
// interrupted while it is detached.
const wchar_t SETOUCHBAR_KEYS_FILTER[] = L"AppleDFR";
const wchar_t SETOUCHBAR_FILTER_DETACHED[] = L"TouchbarDetachedAppleDFR";

const int SETOUCHBAR_NEEDS_REBOOT = 3;        // exit code
const DWORD SETOUCHBAR_TURN_WAIT = 60 * 1000; // ms

bool StartsWith( const std::wstring& _S, const std::wstring& _Prefix )
{
	return _wcsnicmp( _S.c_str(), _Prefix.c_str(), _Prefix.size() ) == 0;
}

// Instance ID of the first USB device whose instance ID starts with _IdPrefix
// and, if given, has a compatible ID starting with _wszCompatiblePrefix. Devices
// Windows remembers but that are not connected count only if !_bPresentOnly.
std::wstring Find( const std::wstring& _IdPrefix, const wchar_t* _wszCompatiblePrefix, bool _bPresentOnly )
{
	HDEVINFO set = SetupDiGetClassDevsW( nullptr, L"USB", nullptr, DIGCF_ALLCLASSES | ( _bPresentOnly ? DIGCF_PRESENT : 0 ) );
	SESetupDevice::Check( set != INVALID_HANDLE_VALUE, "SetupDiGetClassDevs" );

	std::wstring found;
	SP_DEVINFO_DATA data{};
	data.cbSize = sizeof( data );
	for ( DWORD i = 0; found.empty() && SetupDiEnumDeviceInfo( set, i, &data ); ++i )
	{
		wchar_t id[MAX_DEVICE_ID_LEN];
		if ( !SetupDiGetDeviceInstanceIdW( set, &data, id, MAX_DEVICE_ID_LEN, nullptr ) || !StartsWith( id, _IdPrefix ) )
		{
			continue;
		}
		if ( !_wszCompatiblePrefix )
		{
			found = id;
			continue;
		}
		wchar_t ids[1024] = L""; // list of strings, ended by an empty one
		SetupDiGetDeviceRegistryPropertyW( set, &data, SPDRP_COMPATIBLEIDS, nullptr, reinterpret_cast<BYTE*>( ids ),
		                                   sizeof( ids ) - 2 * sizeof( wchar_t ), nullptr );
		for ( const wchar_t* p = ids; *p; p += wcslen( p ) + 1 )
		{
			if ( StartsWith( p, _wszCompatiblePrefix ) )
			{
				found = id;
			}
		}
	}
	SetupDiDestroyDeviceInfoList( set );
	return found;
}

std::wstring FindDisplay( const SETouchBarModel& _Model )
{
	return Find( std::wstring( _Model.m_wszDevice ) + L"&MI_", SETOUCHBAR_DISPLAY_CLASS, true );
}

std::wstring FindTouch( const SETouchBarModel& _Model, bool _bPresentOnly )
{
	return _Model.m_wszTouch ? Find( std::wstring( _Model.m_wszDevice ) + _Model.m_wszTouch, nullptr, _bPresentOnly ) : L"";
}

const char SETOUCHBAR_NOT_RESPONDING[] = "The Touch Bar controller is not responding on USB. Shut the Mac down fully "
                                         "(hold Shift while clicking Shut down), then reset the SMC. See README.md.";

// Boot Camp's helper holds the controller open, which blocks switching.
void CloseBootCampHelper()
{
	HANDLE snapshot = CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 );
	if ( snapshot == INVALID_HANDLE_VALUE )
	{
		return;
	}
	PROCESSENTRY32W entry{};
	entry.dwSize = sizeof( entry );
	for ( BOOL more = Process32FirstW( snapshot, &entry ); more; more = Process32NextW( snapshot, &entry ) )
	{
		if ( _wcsicmp( entry.szExeFile, L"Bootcamp.exe" ) != 0 )
		{
			continue;
		}
		HANDLE process = OpenProcess( PROCESS_TERMINATE | SYNCHRONIZE, FALSE, entry.th32ProcessID );
		if ( !process )
		{
			continue;
		}
		TerminateProcess( process, 0 );
		WaitForSingleObject( process, 5000 );
		CloseHandle( process );
	}
	CloseHandle( snapshot );
}

// Puts back anything an interrupted run may have left behind.
void RestoreSettings( const SETouchBarModel& _Model, SESetupDevice& _Controller )
{
	_Controller.DeleteValue( SETOUCHBAR_CONFIG_VALUE );
	const std::wstring id = FindTouch( _Model, false );
	if ( id.empty() )
	{
		return;
	}
	SESetupDevice touch( id );
	if ( !touch.HasValue( SETOUCHBAR_FILTER_DETACHED ) )
	{
		return;
	}
	std::vector<std::wstring> filters = touch.LowerFilters();
	filters.push_back( SETOUCHBAR_KEYS_FILTER );
	touch.SetLowerFilters( filters );
	touch.DeleteValue( SETOUCHBAR_FILTER_DETACHED );
}

// Runs RestoreSettings however Start() ends.
struct SESettingsGuard
{
	const SETouchBarModel& m_Model;
	SESetupDevice& m_Controller;

	~SESettingsGuard()
	{
		try
		{
			RestoreSettings( m_Model, m_Controller );
		}
		catch ( const std::exception& e )
		{
			std::fprintf( stderr, "warning: %s\n", e.what() );
		}
	}
};

const char SETOUCHBAR_IN_USE[] = "Another program is using the Touch Bar controller, so it could not be switched. Close apps "
                                 "that use the camera and try again. The System event log (Kernel-PnP, event 225) names the "
                                 "program.";

void StartTouch( const SETouchBarModel& _Model )
{
	const std::wstring id = FindTouch( _Model, true );
	if ( id.empty() )
	{
		return;
	}
	SESetupDevice touch( id );
	std::vector<std::wstring> kept;
	const std::vector<std::wstring> filters = touch.LowerFilters();
	for ( const std::wstring& filter : filters )
	{
		if ( _wcsicmp( filter.c_str(), SETOUCHBAR_KEYS_FILTER ) != 0 )
		{
			kept.push_back( filter );
		}
	}
	if ( kept.size() == filters.size() )
	{
		return;
	}

	const DWORD yes = 1;
	touch.SetValue( SETOUCHBAR_FILTER_DETACHED, REG_DWORD, &yes, sizeof( yes ) );
	touch.SetLowerFilters( kept );
	if ( touch.Restart() )
	{
		throw std::runtime_error( SETOUCHBAR_IN_USE );
	}
}

int Start( const SETouchBarModel& _Model, SESetupDevice& _Controller )
{
	CloseBootCampHelper();
	RestoreSettings( _Model, _Controller );
	SESettingsGuard guard{ _Model, _Controller };

	std::wstring displayId = FindDisplay( _Model );
	if ( displayId.empty() )
	{
		std::printf( "Switching the Touch Bar to display mode...\n" );
		_Controller.SetValue( SETOUCHBAR_CONFIG_VALUE, REG_DWORD, &SETOUCHBAR_DISPLAY_CONFIG_INDEX, sizeof( SETOUCHBAR_DISPLAY_CONFIG_INDEX ) );
		if ( _Controller.Restart() )
		{
			throw std::runtime_error( SETOUCHBAR_IN_USE );
		}
		for ( int i = 0; i < 40 && displayId.empty(); ++i )
		{
			Sleep( 250 );
			displayId = FindDisplay( _Model );
		}
		if ( displayId.empty() )
		{
			throw std::runtime_error( "The display did not appear" );
		}
		CMP_WaitNoPendingInstallEvents( 30000 ); // let Windows finish with the new devices
	}

	SESetupDevice display( displayId );
	const bool hasDriver = _wcsicmp( display.Service().c_str(), L"WinUSB" ) == 0;
	if ( !hasDriver || !display.HasValue( L"DeviceInterfaceGUIDs" ) )
	{
		const wchar_t guids[] = SETOUCHBAR_DISPLAY_INTERFACE_TEXT L"\0"; // REG_MULTI_SZ
		display.SetValue( L"DeviceInterfaceGUIDs", REG_MULTI_SZ, guids, sizeof( guids ) );
		if ( hasDriver ? display.Restart() : display.InstallWinUsb() )
		{
			throw std::runtime_error( "Windows could not start the display" );
		}
	}
	StartTouch( _Model );
	std::printf( "Display mode is on.\n" );
	return 0;
}

int Stop( const SETouchBarModel& _Model, SESetupDevice& _Controller )
{
	CloseBootCampHelper();
	RestoreSettings( _Model, _Controller );

	const std::wstring displayId = FindDisplay( _Model );
	if ( displayId.empty() )
	{
		std::printf( "Display mode is already off.\n" );
		return 0;
	}
	std::printf( "Turning display mode off...\n" );
	SESetupDevice( displayId ).Uninstall();
	if ( _Controller.Restart() )
	{
		std::printf( "Restart Windows to finish.\n" );
		return SETOUCHBAR_NEEDS_REBOOT;
	}
	for ( int i = 0; i < 60; ++i )
	{
		const std::wstring keysId = FindTouch( _Model, true );
		if ( FindDisplay( _Model ).empty() && ( !_Model.m_wszTouch || ( !keysId.empty() && SESetupDevice( keysId ).IsWorking() ) ) )
		{
			// The controller has them back, but draws them only after a restart.
			std::printf( "Display mode is off. Restart Windows to light up the built-in keys.\n" );
			return SETOUCHBAR_NEEDS_REBOOT;
		}
		Sleep( 250 );
	}
	std::printf( "The built-in keys did not start. Restart Windows to bring them back.\n" );
	return SETOUCHBAR_NEEDS_REBOOT;
}

void Status( const SETouchBarModel& _Model, SESetupDevice& _Controller, bool _bPresent )
{
	const std::wstring displayId = FindDisplay( _Model );
	const std::wstring touchId = FindTouch( _Model, true );
	std::printf( "Model:    %ls\nMode:     %s\n", _Model.m_wszName, !_bPresent ? "not responding" : displayId.empty() ? "built-in keys" : "display" );
	if ( !displayId.empty() )
	{
		std::printf( "Display:  %s\n", SESetupDevice( displayId ).IsWorking() ? "working" : "not working" );
	}
	if ( !touchId.empty() )
	{
		std::printf( "%s %s\n", displayId.empty() ? "Keys:    " : "Touch:   ", SESetupDevice( touchId ).IsWorking() ? "working" : "not working" );
	}
	if ( _Controller.HasValue( SETOUCHBAR_CONFIG_VALUE ) )
	{
		std::printf( "Warning:  display mode is set to persist across reboots; run start or stop\n" );
	}
}

} // namespace

bool SETouchBarSetup::IsElevated()
{
	HANDLE token = nullptr;
	TOKEN_ELEVATION elevation{};
	DWORD size = 0;
	if ( !OpenProcessToken( GetCurrentProcess(), TOKEN_QUERY, &token ) )
	{
		return false;
	}
	GetTokenInformation( token, TokenElevation, &elevation, sizeof( elevation ), &size );
	CloseHandle( token );
	return elevation.TokenIsElevated != 0;
}

int SETouchBarSetup::Run( const std::wstring& _strCommand, bool _bGui )
{
	// The app and the sign-in keys can both ask for this. One after the other.
	const HANDLE turn = _strCommand == L"status" ? nullptr : CreateMutexW( nullptr, FALSE, L"Global\\SETouchBarSetup" );
	if ( turn )
	{
		WaitForSingleObject( turn, SETOUCHBAR_TURN_WAIT ); // Windows ends it with the program
	}
	try
	{
		for ( const SETouchBarModel& model : SETOUCHBAR_MODELS )
		{
			const std::wstring prefix = std::wstring( model.m_wszDevice ) + L"\\";
			std::wstring id = Find( prefix, nullptr, true );
			const bool present = !id.empty();
			if ( !present )
			{
				id = Find( prefix, nullptr, false );
			}
			if ( id.empty() )
			{
				continue;
			}

			SESetupDevice controller( id );
			if ( _strCommand == L"status" )
			{
				Status( model, controller, present );
				return 0;
			}
			if ( !present )
			{
				RestoreSettings( model, controller );
				throw std::runtime_error( SETOUCHBAR_NOT_RESPONDING );
			}
			return _strCommand == L"start" ? Start( model, controller ) : Stop( model, controller );
		}
		throw std::runtime_error( "No Touch Bar found" );
	}
	catch ( const std::exception& e )
	{
		std::fprintf( stderr, "error: %s\n", e.what() );
		if ( _bGui )
		{
			MessageBoxA( nullptr, e.what(), "Touch Bar", MB_ICONERROR | MB_SETFOREGROUND );
		}
		return 1;
	}
}
