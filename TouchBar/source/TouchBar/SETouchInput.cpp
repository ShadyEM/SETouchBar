// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <string>

#include <windows.h>
#include <setupapi.h>

#include <TouchBar/SETouchInput.h>

namespace
{

constexpr USAGE SETOUCHBAR_GENERIC_DESKTOP = 0x01, SETOUCHBAR_X = 0x30;
constexpr USAGE SETOUCHBAR_DIGITIZER = 0x0d, SETOUCHBAR_TOUCH_PAD = 0x05, SETOUCHBAR_TOUCHING = 0x33, SETOUCHBAR_CONTACT_ID = 0x38;
constexpr int SETOUCHBAR_MAX_X = 32768;

[[noreturn]] void Fail( const std::string& _What )
{
	throw SETouchBarError( _What + " (Windows error " + std::to_string( GetLastError() ) + ")" );
}

std::vector<std::wstring> ControllerHidPaths()
{
	GUID guid;
	HidD_GetHidGuid( &guid );
	HDEVINFO set = SetupDiGetClassDevsW( &guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE );
	if ( set == INVALID_HANDLE_VALUE )
	{
		Fail( "Cannot enumerate input devices" );
	}

	std::vector<std::wstring> paths;
	SP_DEVICE_INTERFACE_DATA iface{};
	iface.cbSize = sizeof( iface );
	for ( DWORD i = 0; SetupDiEnumDeviceInterfaces( set, nullptr, &guid, i, &iface ); ++i )
	{
		DWORD size = 0;
		SetupDiGetDeviceInterfaceDetailW( set, &iface, nullptr, 0, &size, nullptr );
		std::vector<std::uint64_t> buffer( size / 8 + 1 ); // 64-bit elements for alignment
		auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>( buffer.data() );
		detail->cbSize = sizeof( *detail );
		if ( !SetupDiGetDeviceInterfaceDetailW( set, &iface, detail, size, nullptr, nullptr ) )
		{
			continue;
		}
		if ( wcsstr( detail->DevicePath, L"vid_05ac&pid_8600" ) || // T1
		     wcsstr( detail->DevicePath, L"vid_05ac&pid_8302" ) )  // T2
		{
			paths.push_back( detail->DevicePath );
		}
	}
	SetupDiDestroyDeviceInfoList( set );
	return paths;
}

} // namespace

SETouchInput::SETouchInput( int _iBarWidth ) : m_iBarWidth( _iBarWidth )
{
	for ( const std::wstring& path : ControllerHidPaths() )
	{
		m_hFile =
		    CreateFileW( path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr );
		if ( m_hFile == INVALID_HANDLE_VALUE )
		{
			continue;
		}
		if ( HidD_GetPreparsedData( m_hFile, &m_Layout ) && HidP_GetCaps( m_Layout, &m_Caps ) == HIDP_STATUS_SUCCESS &&
		     m_Caps.UsagePage == SETOUCHBAR_DIGITIZER && m_Caps.Usage == SETOUCHBAR_TOUCH_PAD )
		{
			break;
		}
		Close();
	}
	if ( m_hFile == INVALID_HANDLE_VALUE )
	{
		throw SETouchBarError( "Touch input not found. Run 'touchbar-setup start' as administrator." );
	}

	m_Report.resize( m_Caps.InputReportByteLength );
	m_Read.hEvent = CreateEventW( nullptr, TRUE, FALSE, nullptr );
	if ( !m_Read.hEvent )
	{
		Close();
		Fail( "Cannot create an event" );
	}
}

SETouchInput::~SETouchInput()
{
	if ( m_bReading )
	{
		// Windows writes to m_Report until the read has really ended
		DWORD size = 0;
		CancelIoEx( m_hFile, &m_Read );
		GetOverlappedResult( m_hFile, &m_Read, &size, TRUE );
	}
	CloseHandle( m_Read.hEvent );
	Close();
}

void SETouchInput::Close()
{
	if ( m_Layout )
	{
		HidD_FreePreparsedData( m_Layout );
	}
	m_Layout = nullptr;
	if ( m_hFile != INVALID_HANDLE_VALUE )
	{
		CloseHandle( m_hFile );
	}
	m_hFile = INVALID_HANDLE_VALUE;
}

void SETouchInput::StartRead()
{
	if ( !ReadFile( m_hFile, m_Report.data(), static_cast<DWORD>( m_Report.size() ), nullptr, &m_Read ) && GetLastError() != ERROR_IO_PENDING )
	{
		Fail( "Reading touch input failed" );
	}
	m_bReading = true;
}

Fingers SETouchInput::ParseReport()
{
	Fingers fingers;
	const ULONG size = static_cast<ULONG>( m_Report.size() );
	// Each finger is a collection inside the report; 0 is the report itself.
	for ( USHORT slot = 1; slot < m_Caps.NumberLinkCollectionNodes; ++slot )
	{
		USAGE buttons[8];
		ULONG count = 8, id = 0, x = 0;
		if ( HidP_GetUsages( HidP_Input, SETOUCHBAR_DIGITIZER, slot, buttons, &count, m_Layout, m_Report.data(), size ) != HIDP_STATUS_SUCCESS )
		{
			continue;
		}
		bool touching = false;
		for ( ULONG i = 0; i < count; ++i )
		{
			touching |= buttons[i] == SETOUCHBAR_TOUCHING;
		}
		if ( touching &&
		     HidP_GetUsageValue( HidP_Input, SETOUCHBAR_DIGITIZER, slot, SETOUCHBAR_CONTACT_ID, &id, m_Layout, m_Report.data(), size ) ==
		         HIDP_STATUS_SUCCESS &&
		     HidP_GetUsageValue( HidP_Input, SETOUCHBAR_GENERIC_DESKTOP, slot, SETOUCHBAR_X, &x, m_Layout, m_Report.data(), size ) ==
		         HIDP_STATUS_SUCCESS )
		{
			// The largest x is just past the last pixel.
			fingers[static_cast<int>( id )] = std::min( static_cast<int>( x ) * m_iBarWidth / SETOUCHBAR_MAX_X, m_iBarWidth - 1 );
		}
	}
	return fingers;
}

bool SETouchInput::Next( SETouch& _Touch, int _iTimeoutMs )
{
	const ULONGLONG deadline = GetTickCount64() + ( _iTimeoutMs > 0 ? _iTimeoutMs : 0 );
	while ( m_Events.empty() )
	{
		if ( !m_bReading )
		{
			StartRead();
		}
		const ULONGLONG now = GetTickCount64();
		const DWORD wait = now < deadline ? static_cast<DWORD>( deadline - now ) : 0;
		if ( WaitForSingleObject( m_Read.hEvent, wait ) == WAIT_TIMEOUT )
		{
			return false;
		}

		DWORD size = 0;
		m_bReading = false;
		if ( !GetOverlappedResult( m_hFile, &m_Read, &size, FALSE ) )
		{
			Fail( "Reading touch input failed" );
		}
		Fingers current = ParseReport();
		AppendChanges( m_Fingers, current, m_Events );
		m_Fingers = std::move( current );
	}
	_Touch = m_Events.front();
	m_Events.pop_front();
	return true;
}
