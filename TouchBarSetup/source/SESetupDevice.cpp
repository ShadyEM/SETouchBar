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

#include <SESetupDevice.h>

void SESetupDevice::Check( bool _bOk, const char* _szWhat )
{
	if ( _bOk )
	{
		return;
	}
	const DWORD code = GetLastError();
	char text[160];
	std::snprintf( text, sizeof( text ), "%s failed (Windows error 0x%lX)", _szWhat, code );
	throw std::runtime_error( text );
}

SESetupDevice::SESetupDevice( const std::wstring& _Id ) : m_Id( _Id )
{
	m_Set = SetupDiCreateDeviceInfoList( nullptr, nullptr );
	Check( m_Set != INVALID_HANDLE_VALUE, "SetupDiCreateDeviceInfoList" );
	m_Data.cbSize = sizeof( m_Data );
	if ( !SetupDiOpenDeviceInfoW( m_Set, _Id.c_str(), nullptr, 0, &m_Data ) )
	{
		const DWORD code = GetLastError();
		SetupDiDestroyDeviceInfoList( m_Set );
		SetLastError( code );
		Check( false, "SetupDiOpenDeviceInfo" );
	}
}

std::wstring SESetupDevice::Service()
{
	wchar_t name[256] = L"";
	SetupDiGetDeviceRegistryPropertyW( m_Set, &m_Data, SPDRP_SERVICE, nullptr, reinterpret_cast<BYTE*>( name ), sizeof( name ) - sizeof( wchar_t ),
	                                   nullptr );
	return name;
}

HKEY SESetupDevice::OpenKey( REGSAM _Access )
{
	HKEY key = SetupDiOpenDevRegKey( m_Set, &m_Data, DICS_FLAG_GLOBAL, 0, DIREG_DEV, _Access );
	if ( key == INVALID_HANDLE_VALUE && ( _Access & KEY_SET_VALUE ) )
	{
		key = SetupDiCreateDevRegKeyW( m_Set, &m_Data, DICS_FLAG_GLOBAL, 0, DIREG_DEV, nullptr, nullptr );
	}
	return key;
}

void SESetupDevice::SetValue( const wchar_t* _wszName, DWORD _dwType, const void* _pValue, DWORD _dwSize )
{
	HKEY key = OpenKey( KEY_SET_VALUE );
	Check( key != INVALID_HANDLE_VALUE, "Opening the device registry key" );
	const LSTATUS status = RegSetValueExW( key, _wszName, 0, _dwType, static_cast<const BYTE*>( _pValue ), _dwSize );
	RegCloseKey( key );
	SetLastError( status );
	Check( status == ERROR_SUCCESS, "Writing the device registry key" );
}

void SESetupDevice::DeleteValue( const wchar_t* _wszName )
{
	HKEY key = OpenKey( KEY_SET_VALUE );
	Check( key != INVALID_HANDLE_VALUE, "Opening the device registry key" );
	const LSTATUS status = RegDeleteValueW( key, _wszName );
	RegCloseKey( key );
	SetLastError( status );
	Check( status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND, "Deleting the device registry value" );
}

bool SESetupDevice::HasValue( const wchar_t* _wszName )
{
	HKEY key = OpenKey( KEY_QUERY_VALUE );
	if ( key == INVALID_HANDLE_VALUE )
	{
		return false;
	}
	const LSTATUS status = RegQueryValueExW( key, _wszName, nullptr, nullptr, nullptr, nullptr );
	RegCloseKey( key );
	return status == ERROR_SUCCESS;
}

std::vector<std::wstring> SESetupDevice::LowerFilters()
{
	wchar_t list[1024] = L"";
	SetupDiGetDeviceRegistryPropertyW( m_Set, &m_Data, SPDRP_LOWERFILTERS, nullptr, reinterpret_cast<BYTE*>( list ),
	                                   sizeof( list ) - 2 * sizeof( wchar_t ), nullptr );
	std::vector<std::wstring> filters;
	for ( const wchar_t* p = list; *p; p += wcslen( p ) + 1 )
	{
		filters.push_back( p );
	}
	return filters;
}

void SESetupDevice::SetLowerFilters( const std::vector<std::wstring>& _Filters )
{
	std::wstring list;
	for ( const std::wstring& filter : _Filters )
	{
		list += filter + L'\0';
	}
	list += L'\0';
	const BYTE* value = _Filters.empty() ? nullptr : reinterpret_cast<const BYTE*>( list.data() );
	const DWORD size = _Filters.empty() ? 0 : static_cast<DWORD>( list.size() * sizeof( wchar_t ) );
	Check( SetupDiSetDeviceRegistryPropertyW( m_Set, &m_Data, SPDRP_LOWERFILTERS, value, size ), "Changing the filter drivers" );
}

bool SESetupDevice::Restart()
{
	SP_PROPCHANGE_PARAMS change{};
	change.ClassInstallHeader.cbSize = sizeof( change.ClassInstallHeader );
	change.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
	change.StateChange = DICS_PROPCHANGE;
	change.Scope = DICS_FLAG_CONFIGSPECIFIC;
	Check( SetupDiSetClassInstallParamsW( m_Set, &m_Data, &change.ClassInstallHeader, sizeof( change ) ), "SetupDiSetClassInstallParams" );
	Check( SetupDiCallClassInstaller( DIF_PROPERTYCHANGE, m_Set, &m_Data ), "Restarting the device" );
	SP_DEVINSTALL_PARAMS_W params = InstallParams();
	return ( params.Flags & ( DI_NEEDREBOOT | DI_NEEDRESTART ) ) != 0;
}

bool SESetupDevice::InstallWinUsb()
{
	SP_DEVINSTALL_PARAMS_W params = InstallParams();
	params.Flags |= DI_ENUMSINGLEINF;
	params.FlagsEx |= DI_FLAGSEX_ALLOWEXCLUDEDDRVS;
	Check( GetWindowsDirectoryW( params.DriverPath, MAX_PATH ) != 0, "GetWindowsDirectory" );
	wcscat_s( params.DriverPath, L"\\INF\\winusb.inf" );
	Check( SetupDiSetDeviceInstallParamsW( m_Set, &m_Data, &params ), "SetupDiSetDeviceInstallParams" );
	Check( SetupDiBuildDriverInfoList( m_Set, &m_Data, SPDIT_CLASSDRIVER ), "Listing drivers" );

	SP_DRVINFO_DATA_W driver{};
	driver.cbSize = sizeof( driver );
	for ( DWORD i = 0; SetupDiEnumDriverInfoW( m_Set, &m_Data, SPDIT_CLASSDRIVER, i, &driver ); ++i )
	{
		std::vector<DWORD_PTR> buffer( 1024 );
		auto* detail = reinterpret_cast<SP_DRVINFO_DETAIL_DATA_W*>( buffer.data() );
		detail->cbSize = sizeof( *detail );
		if ( !SetupDiGetDriverInfoDetailW( m_Set, &m_Data, &driver, detail, static_cast<DWORD>( buffer.size() * sizeof( DWORD_PTR ) ), nullptr ) ||
		     _wcsicmp( detail->HardwareID, L"USB\\MS_COMP_WINUSB" ) != 0 )
		{
			continue;
		}
		Check( SetupDiSetSelectedDriverW( m_Set, &m_Data, &driver ), "Selecting WinUSB" );
		BOOL reboot = FALSE;
		Check( DiInstallDevice( nullptr, m_Set, &m_Data, &driver, 0, &reboot ), "Installing WinUSB" );
		return reboot != FALSE;
	}
	throw std::runtime_error( "Windows' built-in WinUSB driver was not offered for the display" );
}

void SESetupDevice::Uninstall()
{
	BOOL reboot = FALSE;
	Check( DiUninstallDevice( nullptr, m_Set, &m_Data, 0, &reboot ), "Removing the display" );
}

bool SESetupDevice::IsWorking()
{
	ULONG status = 0, problem = 0;
	return CM_Get_DevNode_Status( &status, &problem, m_Data.DevInst, 0 ) == CR_SUCCESS && ( status & DN_STARTED ) && !( status & DN_HAS_PROBLEM );
}

SP_DEVINSTALL_PARAMS_W SESetupDevice::InstallParams()
{
	SP_DEVINSTALL_PARAMS_W params{};
	params.cbSize = sizeof( params );
	Check( SetupDiGetDeviceInstallParamsW( m_Set, &m_Data, &params ), "SetupDiGetDeviceInstallParams" );
	return params;
}
