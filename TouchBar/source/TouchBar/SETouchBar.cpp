// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <chrono>
#include <cwchar>
#include <string>

#include <windows.h>
#include <setupapi.h>
#include <winusb.h>

#include <TouchBar/SETouchBar.h>
#include <TouchBar/SETouchBarInterface.h>
#include <TouchBar/SETouchBarProtocol.h>
#include <TouchBar/SETouchInput.h>

namespace
{

[[noreturn]] void Fail( const std::string& _What, DWORD _dwCode )
{
	throw SETouchBarError( _What + " (Windows error " + std::to_string( _dwCode ) + ")" );
}

// True if Windows lists the device as USB class 10h (audio/video). The same
// controller has other functions, such as the Secure Enclave, to stay away from.
bool IsDisplay( HDEVINFO _Set, SP_DEVINFO_DATA& _Device )
{
	wchar_t ids[1024] = L""; // list of strings, ended by an empty one
	SetupDiGetDeviceRegistryPropertyW( _Set, &_Device, SPDRP_COMPATIBLEIDS, nullptr, reinterpret_cast<BYTE*>( ids ),
	                                   sizeof( ids ) - 2 * sizeof( wchar_t ), nullptr );
	for ( const wchar_t* id = ids; *id; id += wcslen( id ) + 1 )
	{
		if ( _wcsicmp( id, L"USB\\Class_10" ) == 0 )
		{
			return true;
		}
	}
	return false;
}

std::wstring FindDisplayPath()
{
	HDEVINFO set = SetupDiGetClassDevsW( &SETOUCHBAR_DISPLAY_INTERFACE_GUID, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE );
	if ( set == INVALID_HANDLE_VALUE )
	{
		Fail( "Cannot enumerate devices", GetLastError() );
	}

	std::wstring path;
	SP_DEVICE_INTERFACE_DATA iface{};
	iface.cbSize = sizeof( iface );
	for ( DWORD i = 0; path.empty() && SetupDiEnumDeviceInterfaces( set, nullptr, &SETOUCHBAR_DISPLAY_INTERFACE_GUID, i, &iface ); ++i )
	{
		DWORD size = 0;
		SetupDiGetDeviceInterfaceDetailW( set, &iface, nullptr, 0, &size, nullptr );
		std::vector<std::uint64_t> buffer( size / 8 + 1 ); // 64-bit elements for alignment
		auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>( buffer.data() );
		detail->cbSize = sizeof( *detail );
		SP_DEVINFO_DATA device{};
		device.cbSize = sizeof( device );
		if ( SetupDiGetDeviceInterfaceDetailW( set, &iface, detail, size, nullptr, &device ) && IsDisplay( set, device ) )
		{
			path = detail->DevicePath;
		}
	}
	SetupDiDestroyDeviceInfoList( set );

	if ( path.empty() )
	{
		throw SETouchBarError( "Touch Bar display not found. Run 'touchbar-setup start' as administrator." );
	}
	return path;
}

} // namespace

struct SETouchBar::SEImpl
{
	HANDLE m_hFile = INVALID_HANDLE_VALUE;
	WINUSB_INTERFACE_HANDLE m_Usb = nullptr;
	UCHAR m_ucPipeIn = 0, m_ucPipeOut = 0;
	std::uint16_t m_PanelWidth = 0, m_PanelHeight = 0;
	std::unique_ptr<SETouchInput> m_Touch; // opened on first use

	~SEImpl()
	{
		if ( m_Usb )
		{
			WinUsb_Free( m_Usb );
		}
		if ( m_hFile != INVALID_HANDLE_VALUE )
		{
			CloseHandle( m_hFile );
		}
	}

	void Open()
	{
		const std::wstring path = FindDisplayPath();
		m_hFile = CreateFileW( path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
		                       FILE_FLAG_OVERLAPPED, nullptr );
		if ( m_hFile == INVALID_HANDLE_VALUE )
		{
			if ( GetLastError() == ERROR_ACCESS_DENIED )
			{
				throw SETouchBarError( "The Touch Bar is in use by another program" );
			}
			Fail( "Cannot open the Touch Bar", GetLastError() );
		}
		if ( !WinUsb_Initialize( m_hFile, &m_Usb ) )
		{
			Fail( "Cannot initialize WinUSB", GetLastError() );
		}

		USB_INTERFACE_DESCRIPTOR desc{};
		if ( !WinUsb_QueryInterfaceSettings( m_Usb, 0, &desc ) )
		{
			Fail( "Cannot query the USB interface", GetLastError() );
		}
		if ( desc.bInterfaceClass != 0x10 ) // audio/video
		{
			throw SETouchBarError( "The device set up as the Touch Bar is not a display. Run "
			                       "'touchbar-setup start' again" );
		}
		for ( UCHAR i = 0; i < desc.bNumEndpoints; ++i )
		{
			WINUSB_PIPE_INFORMATION pipe{};
			if ( !WinUsb_QueryPipe( m_Usb, 0, i, &pipe ) || pipe.PipeType != UsbdPipeTypeBulk )
			{
				continue;
			}
			( USB_ENDPOINT_DIRECTION_IN( pipe.PipeId ) ? m_ucPipeIn : m_ucPipeOut ) = pipe.PipeId;
		}
		if ( !m_ucPipeIn || !m_ucPipeOut )
		{
			throw SETouchBarError( "The Touch Bar display has no bulk endpoints" );
		}

		// Never hang on an unresponsive device.
		ULONG timeoutMs = 1000;
		for ( UCHAR pipe : { m_ucPipeIn, m_ucPipeOut } )
		{
			if ( !WinUsb_SetPipePolicy( m_Usb, pipe, PIPE_TRANSFER_TIMEOUT, sizeof( timeoutMs ), &timeoutMs ) )
			{
				Fail( "Cannot set the USB timeout", GetLastError() );
			}
		}

		// End transfers that exactly fill their last packet with an empty one.
		// Without it the device keeps waiting, and swallows the next request.
		UCHAR terminate = TRUE;
		if ( !WinUsb_SetPipePolicy( m_Usb, m_ucPipeOut, SHORT_PACKET_TERMINATE, sizeof( terminate ), &terminate ) )
		{
			Fail( "Cannot configure the USB pipe", GetLastError() );
		}
	}

	void Send( const void* _pData, std::size_t _Size )
	{
		ULONG sent = 0;
		if ( !WinUsb_WritePipe( m_Usb, m_ucPipeOut, static_cast<PUCHAR>( const_cast<void*>( _pData ) ), static_cast<ULONG>( _Size ), &sent,
		                        nullptr ) )
		{
			Fail( "Sending to the Touch Bar failed", GetLastError() );
		}
		if ( sent != _Size )
		{
			throw SETouchBarError( "Sending to the Touch Bar was cut short" );
		}
	}

	// Reads until the wanted message arrives. Others are expected: the device
	// announces its own readiness once after power-up, and an acknowledgement
	// may be left over from a program that was killed mid-update.
	template <class Response>
	Response Receive( std::uint32_t _Message )
	{
		for ( int attempt = 0; attempt < 8; ++attempt )
		{
			std::uint8_t buffer[512]; // a whole USB packet, so reads never overflow
			ULONG received = 0;
			if ( !WinUsb_ReadPipe( m_Usb, m_ucPipeIn, buffer, sizeof( buffer ), &received, nullptr ) )
			{
				Fail( "The Touch Bar did not respond", GetLastError() );
			}

			Response response{};
			if ( received < sizeof( response ) )
			{
				continue;
			}
			std::memcpy( &response, buffer, sizeof( response ) );
			if ( reinterpret_cast<const SETouchBarProtocol::SEResponseHeader&>( response ).m_Message == _Message )
			{
				return response;
			}
		}
		throw SETouchBarError( "The Touch Bar sent unexpected responses" );
	}

	SETouchBarProtocol::SEInfoResponse GetInfo()
	{
		const auto request = SETouchBarProtocol::SimpleRequest( SETouchBarProtocol::SETOUCHBAR_GET_INFO );
		Send( &request, sizeof( request ) );
		return Receive<SETouchBarProtocol::SEInfoResponse>( SETouchBarProtocol::SETOUCHBAR_GET_INFO );
	}

	void Handshake()
	{
		SETouchBarProtocol::SEInfoResponse info;
		try
		{
			info = GetInfo();
		}
		catch ( const SETouchBarError& )
		{
			// If the previous program was killed mid-update, the device takes
			// our first request for the rest of that update. Ask again.
			info = GetInfo();
		}
		if ( info.m_BitsPerPixel != 24 || info.m_PixelFormat != SETouchBarProtocol::SETOUCHBAR_PIXEL_FORMAT )
		{
			throw SETouchBarError( "The Touch Bar uses an unsupported pixel format" );
		}
		if ( !info.m_Width || !info.m_Height || info.m_Width > 4096 || info.m_Height > 4096 )
		{
			throw SETouchBarError( "The Touch Bar reported an invalid size" );
		}
		m_PanelWidth = static_cast<std::uint16_t>( info.m_Width );
		m_PanelHeight = static_cast<std::uint16_t>( info.m_Height );

		const auto ready = SETouchBarProtocol::SimpleRequest( SETouchBarProtocol::SETOUCHBAR_HOST_READY );
		Send( &ready, sizeof( ready ) );
	}
};

SETouchBar::SETouchBar() : m_pImpl( std::make_unique<SEImpl>() )
{
	m_pImpl->Open();
	m_pImpl->Handshake();
}

SETouchBar::~SETouchBar() = default;
SETouchBar::SETouchBar( SETouchBar&& ) noexcept = default;
SETouchBar& SETouchBar::operator=( SETouchBar&& ) noexcept = default;

int SETouchBar::Width() const
{
	return m_pImpl->m_PanelWidth;
}

int SETouchBar::Height() const
{
	return m_pImpl->m_PanelHeight;
}

void SETouchBar::Clear( SEColor _Color )
{
	const std::vector<SEColor> pixels( std::size_t( Width() ) * Height(), _Color );
	Draw( pixels.data(), 0, 0, Width(), Height() );
}

void SETouchBar::Draw( const SEColor* _pPixels, int _iX, int _iY, int _iW, int _iH )
{
	if ( !_pPixels || _iX < 0 || _iY < 0 || _iW <= 0 || _iH <= 0 || _iW > Width() - _iX || _iH > Height() - _iY )
	{
		throw SETouchBarError( "The image does not fit on the Touch Bar" );
	}

	const auto u16 = []( int _iValue )
	{
		return static_cast<std::uint16_t>( _iValue );
	};
	const SETouchBarProtocol::SERect rect{ u16( _iX ), u16( _iY ), u16( _iW ), u16( _iH ) };

	const auto now = std::chrono::steady_clock::now().time_since_epoch();
	const auto timestamp = static_cast<std::uint64_t>( std::chrono::duration_cast<std::chrono::nanoseconds>( now ).count() );
	const auto packet = SETouchBarProtocol::Frame( rect, _pPixels, timestamp );
	m_pImpl->Send( packet.data(), packet.size() );
	m_pImpl->Receive<SETouchBarProtocol::SEResponseHeader>( SETouchBarProtocol::SETOUCHBAR_UPDATE_COMPLETE );
}

bool SETouchBar::NextTouch( SETouch& _Touch, int _iTimeoutMs )
{
	if ( !m_pImpl->m_Touch )
	{
		m_pImpl->m_Touch = std::make_unique<SETouchInput>( Width() );
	}
	return m_pImpl->m_Touch->Next( _Touch, _iTimeoutMs );
}
