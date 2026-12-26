// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>

#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>

#include <Music/SENowPlaying.h>

namespace
{

// The bar's font has only ASCII: turn "é" into "e" and drop what has no match.
std::string ToAscii( const std::wstring& _Text )
{
	if ( _Text.empty() )
	{
		return "";
	}
	std::wstring split( _Text.size() * 4 + 16, L'\0' ); // letters and accents apart
	const int size =
	    NormalizeString( NormalizationKD, _Text.data(), static_cast<int>( _Text.size() ), split.data(), static_cast<int>( split.size() ) );
	split.resize( size > 0 ? size : 0 );
	std::string ascii;
	for ( wchar_t c : split )
	{
		if ( c == 0x2018 || c == 0x2019 )
		{
			c = L'\'';
		}
		if ( c == 0x201c || c == 0x201d )
		{
			c = L'"';
		}
		if ( c == 0x2013 || c == 0x2014 )
		{
			c = L'-';
		}
		if ( c >= 32 && c < 127 )
		{
			ascii += static_cast<char>( c );
		}
	}
	return ascii;
}

struct SEMedia
{
	std::string m_Title;
	bool m_bPlaying = false;
};

// Players that show "Song - Player" in their title bar but do not tell Windows.
const wchar_t* const SETOUCHBAR_PLAYERS[] = { L"vlc.exe", L"foobar2000.exe", L"mpc-hc64.exe", L"mpc-hc.exe", L"mpc-be64.exe" };

bool IsPlayer( DWORD _dwId )
{
	HANDLE process = OpenProcess( PROCESS_QUERY_LIMITED_INFORMATION, FALSE, _dwId );
	if ( !process )
	{
		return false;
	}
	wchar_t path[MAX_PATH * 2];
	DWORD size = MAX_PATH * 2;
	const bool known = QueryFullProcessImageNameW( process, 0, path, &size ) != 0;
	CloseHandle( process );
	if ( !known )
	{
		return false;
	}
	const wchar_t* slash = wcsrchr( path, L'\\' );
	for ( const wchar_t* player : SETOUCHBAR_PLAYERS )
	{
		if ( _wcsicmp( slash ? slash + 1 : path, player ) == 0 )
		{
			return true;
		}
	}
	return false;
}

winrt::com_ptr<IMMDevice> DefaultOutput()
{
	const auto devices = winrt::create_instance<IMMDeviceEnumerator>( __uuidof( MMDeviceEnumerator ), CLSCTX_ALL );
	winrt::com_ptr<IMMDevice> device;
	winrt::check_hresult( devices->GetDefaultAudioEndpoint( eRender, eMultimedia, device.put() ) );
	return device;
}

// Whether a program has sound running on the default output.
bool IsSounding( DWORD _dwId )
{
	const auto device = DefaultOutput();
	winrt::com_ptr<IAudioSessionManager2> manager;
	winrt::check_hresult( device->Activate( __uuidof( IAudioSessionManager2 ), CLSCTX_ALL, nullptr, manager.put_void() ) );
	winrt::com_ptr<IAudioSessionEnumerator> sessions;
	winrt::check_hresult( manager->GetSessionEnumerator( sessions.put() ) );
	int count = 0;
	sessions->GetCount( &count );
	for ( int i = 0; i < count; ++i )
	{
		winrt::com_ptr<IAudioSessionControl> session;
		if ( FAILED( sessions->GetSession( i, session.put() ) ) )
		{
			continue;
		}
		AudioSessionState state;
		DWORD owner = 0;
		const auto details = session.try_as<IAudioSessionControl2>();
		if ( details && SUCCEEDED( details->GetProcessId( &owner ) ) && owner == _dwId && SUCCEEDED( session->GetState( &state ) ) &&
		     state == AudioSessionStateActive )
		{
			return true;
		}
	}
	return false;
}

SEMedia FromPlayerWindow()
{
	struct SEFound
	{
		std::wstring m_Title;
		DWORD m_dwProcess = 0;
	} found;

	EnumWindows(
	    []( HWND _Window, LPARAM _Result ) -> BOOL
	    {
		    wchar_t caption[512];
		    if ( !IsWindowVisible( _Window ) || !GetWindowTextW( _Window, caption, 512 ) )
		    {
			    return TRUE;
		    }
		    const std::wstring text = caption;
		    const auto dash = text.rfind( L" - " ); // without one, nothing is loaded
		    if ( dash == std::wstring::npos || dash == 0 )
		    {
			    return TRUE;
		    }
		    DWORD id = 0;
		    GetWindowThreadProcessId( _Window, &id );
		    if ( !IsPlayer( id ) )
		    {
			    return TRUE;
		    }
		    *reinterpret_cast<SEFound*>( _Result ) = { text.substr( 0, dash ), id };
		    return FALSE;
	    },
	    reinterpret_cast<LPARAM>( &found ) );
	if ( !found.m_dwProcess )
	{
		return {};
	}

	// A file name rather than a song title: drop the extension.
	const auto dot = found.m_Title.rfind( L'.' );
	if ( dot != std::wstring::npos && dot > 0 && found.m_Title.size() - dot <= 5 && found.m_Title.find( L' ', dot ) == std::wstring::npos )
	{
		found.m_Title.resize( dot );
	}
	return { ToAscii( found.m_Title ), IsSounding( found.m_dwProcess ) };
}

} // namespace

SENowPlaying::SENowPlaying() : m_Thread( [this] { Run(); } ) {}

SENowPlaying::~SENowPlaying()
{
	m_Stopping = true;
	m_Thread.join();
}

std::string SENowPlaying::Title() const
{
	std::lock_guard<std::mutex> lock( m_Mutex );
	return m_Title;
}

void SENowPlaying::Run()
{
	using namespace winrt::Windows::Media::Control;
	winrt::init_apartment();
	GlobalSystemMediaTransportControlsSessionManager manager{ nullptr };
	while ( !m_Stopping )
	{
		SEMedia media;
		try
		{
			if ( !manager )
			{
				manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
			}
			if ( const auto session = manager.GetCurrentSession() )
			{
				media.m_bPlaying = session.GetPlaybackInfo().PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
				const auto details = session.TryGetMediaPropertiesAsync().get();
				media.m_Title = ToAscii( std::wstring( details.Title() ) );
				const std::string artist = ToAscii( std::wstring( details.Artist() ) );
				if ( !media.m_Title.empty() && !artist.empty() )
				{
					media.m_Title = artist + " - " + media.m_Title;
				}
			}
		}
		catch ( const winrt::hresult_error& )
		{
			// Nothing to show this time; players come and go.
		}
		try
		{
			if ( !media.m_bPlaying )
			{
				const SEMedia player = FromPlayerWindow();
				if ( player.m_bPlaying || media.m_Title.empty() )
				{
					media = player;
				}
			}
		}
		catch ( const winrt::hresult_error& )
		{
			// No sound output, perhaps.
		}
		m_Playing = media.m_bPlaying;
		{
			std::lock_guard<std::mutex> lock( m_Mutex );
			m_Title = media.m_Title;
		}
		for ( int i = 0; i < 5 && !m_Stopping; ++i )
		{
			Sleep( 100 );
		}
	}
}
