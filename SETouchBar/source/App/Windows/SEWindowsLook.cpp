// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cstdint>
#include <vector>

#include <windows.h>
#include <comdef.h>
#include <shlobj.h>

#include <App/Windows/SEAppProcess.h>
#include <App/Windows/SEWindowsLook.h>
#include <App/Windows/SEWindowsLookFiles.h>
#include <Text/Windows/SEUnicode.h>

using namespace SEWindowsLookFiles;

namespace
{

_COM_SMARTPTR_TYPEDEF( IDesktopWallpaper, __uuidof( IDesktopWallpaper ) );

// Everything from before is kept here until Restore: a numbered key for each
// setting, one for the wallpaper of each screen (and ours), and the look's id.
const std::wstring SETOUCHBAR_BEFORE = L"Software\\SETouchBar\\WindowsLook";
const std::wstring SETOUCHBAR_WALLPAPERS = SETOUCHBAR_BEFORE + L"\\Wallpapers";

const wchar_t SETOUCHBAR_DWM[] = L"Software\\Microsoft\\Windows\\DWM";
const wchar_t SETOUCHBAR_ACCENT[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent";
const wchar_t SETOUCHBAR_PERSONALIZE[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
const wchar_t SETOUCHBAR_POINTERS[] = L"Control Panel\\Cursors";
const wchar_t SETOUCHBAR_SOUNDS[] = L"AppEvents\\Schemes\\Apps\\.Default\\";

struct SEValue
{
	DWORD m_dwType = REG_NONE;
	std::vector<BYTE> m_Bytes;

	bool operator==( const SEValue& _Other ) const { return m_dwType == _Other.m_dwType && m_Bytes == _Other.m_Bytes; }
};

struct SESetting
{
	std::wstring m_Key, m_Name;
	SEValue m_Value;
	bool m_bFollowsAccent = false; // Windows may work it out again from the accent color
};

SEValue Number( DWORD _dwValue )
{
	const auto* bytes = reinterpret_cast<const BYTE*>( &_dwValue );
	return { REG_DWORD, { bytes, bytes + sizeof( _dwValue ) } };
}

SEValue Text( const std::wstring& _Text )
{
	const auto* bytes = reinterpret_cast<const BYTE*>( _Text.c_str() );
	return { REG_SZ, { bytes, bytes + ( _Text.size() + 1 ) * sizeof( wchar_t ) } };
}

// REG_NONE if it is not there.
SEValue Read( const std::wstring& _Key, const std::wstring& _Name )
{
	SEValue value;
	DWORD size = 0;
	const DWORD flags = RRF_RT_ANY | RRF_NOEXPAND;
	if ( RegGetValueW( HKEY_CURRENT_USER, _Key.c_str(), _Name.c_str(), flags, nullptr, nullptr, &size ) != ERROR_SUCCESS )
	{
		return {};
	}
	value.m_Bytes.resize( size );
	if ( RegGetValueW( HKEY_CURRENT_USER, _Key.c_str(), _Name.c_str(), flags, &value.m_dwType, value.m_Bytes.data(), &size ) != ERROR_SUCCESS )
	{
		return {};
	}
	value.m_Bytes.resize( size );
	return value;
}

std::wstring ReadText( const std::wstring& _Key, const std::wstring& _Name )
{
	const SEValue value = Read( _Key, _Name );
	return value.m_dwType == REG_SZ && value.m_Bytes.size() >= sizeof( wchar_t ) ? reinterpret_cast<const wchar_t*>( value.m_Bytes.data() ) : L"";
}

bool Write( const std::wstring& _Key, const std::wstring& _Name, const SEValue& _Value )
{
	return RegSetKeyValueW( HKEY_CURRENT_USER, _Key.c_str(), _Name.c_str(), _Value.m_dwType, _Value.m_Bytes.data(),
	                        static_cast<DWORD>( _Value.m_Bytes.size() ) ) == ERROR_SUCCESS;
}

DWORD ReadNumber( const std::wstring& _Key, const std::wstring& _Name )
{
	const SEValue value = Read( _Key, _Name );
	return value.m_dwType == REG_DWORD && value.m_Bytes.size() == sizeof( DWORD ) ? *reinterpret_cast<const DWORD*>( value.m_Bytes.data() ) : 0;
}

// Writes down what is there and what comes instead, and only then changes it.
bool Change( const SESetting& _Setting, int _iIndex )
{
	const std::wstring note = SETOUCHBAR_BEFORE + L"\\" + std::to_wstring( _iIndex );
	const SEValue before = Read( _Setting.m_Key, _Setting.m_Name );
	const bool noted = Write( note, L"Key", Text( _Setting.m_Key ) ) && Write( note, L"Name", Text( _Setting.m_Name ) ) &&
	                   Write( note, L"FollowsAccent", Number( _Setting.m_bFollowsAccent ) ) && Write( note, L"Ours", _Setting.m_Value ) &&
	                   ( before.m_dwType == REG_NONE || Write( note, L"Before", before ) );
	return noted && Write( _Setting.m_Key, _Setting.m_Name, _Setting.m_Value );
}

// Also forgets them.
void RestoreSettings()
{
	const bool ourAccent = Read( SETOUCHBAR_DWM, L"AccentColor" ) == Read( SETOUCHBAR_BEFORE + L"\\0", L"Ours" );
	for ( int i = 0;; ++i )
	{
		const std::wstring note = SETOUCHBAR_BEFORE + L"\\" + std::to_wstring( i );
		const std::wstring key = ReadText( note, L"Key" ), name = ReadText( note, L"Name" );
		if ( key.empty() )
		{
			break;
		}
		const bool ours = ReadNumber( note, L"FollowsAccent" ) ? ourAccent : Read( key, name ) == Read( note, L"Ours" );
		if ( !ours )
		{
			continue; // the user has chosen something else since
		}
		const SEValue before = Read( note, L"Before" );
		if ( before.m_dwType == REG_NONE )
		{
			RegDeleteKeyValueW( HKEY_CURRENT_USER, key.c_str(), name.c_str() );
		}
		else
		{
			Write( key, name, before );
		}
	}
	for ( int i = 0; RegDeleteTreeW( HKEY_CURRENT_USER, ( SETOUCHBAR_BEFORE + L"\\" + std::to_wstring( i ) ).c_str() ) == ERROR_SUCCESS; ++i )
	{
	}
}

// Tells every program, as the Settings app does.
void Announce()
{
	SystemParametersInfoW( SPI_SETCURSORS, 0, nullptr, SPIF_SENDCHANGE );
	SendMessageTimeoutW( HWND_BROADCAST, WM_SETTINGCHANGE, 0, reinterpret_cast<LPARAM>( L"ImmersiveColorSet" ), SMTO_ABORTIFHUNG, 1000, nullptr );
}

std::vector<std::wstring> Screens( const IDesktopWallpaperPtr& _pDesktop )
{
	std::vector<std::wstring> screens;
	UINT count = 0;
	_pDesktop->GetMonitorDevicePathCount( &count );
	for ( UINT i = 0; i < count; ++i )
	{
		LPWSTR id = nullptr;
		RECT area;
		// Also lists screens that are not connected now.
		if ( SUCCEEDED( _pDesktop->GetMonitorDevicePathAt( i, &id ) ) && _pDesktop->GetMonitorRECT( id, &area ) == S_OK )
		{
			screens.push_back( id );
		}
		CoTaskMemFree( id );
	}
	return screens;
}

std::wstring WallpaperOf( const IDesktopWallpaperPtr& _pDesktop, const std::wstring& _Screen )
{
	LPWSTR path = nullptr;
	const std::wstring found = SUCCEEDED( _pDesktop->GetWallpaper( _Screen.c_str(), &path ) ) && path ? path : L"";
	CoTaskMemFree( path );
	return found;
}

// A slide show or Windows Spotlight could not be put back as it was.
bool WallpaperChanges( const IDesktopWallpaperPtr& _pDesktop )
{
	const DWORD picture = 0, color = 1;
	const DWORD type = ReadNumber( L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Wallpapers", L"BackgroundType" );
	DESKTOP_SLIDESHOW_STATE state{};
	return FAILED( _pDesktop->GetStatus( &state ) ) || ( state & DSS_SLIDESHOW ) || ( type != picture && type != color );
}

// If Windows already wears a look, what came before that one stays written down.
void ApplyWallpaper( const std::wstring& _Folder, const std::string& _ModeId, const SEModeStyle& _Style )
{
	IDesktopWallpaperPtr desktop;
	if ( FAILED( desktop.CreateInstance( __uuidof( DesktopWallpaper ) ) ) || WallpaperChanges( desktop ) )
	{
		return;
	}
	const std::vector<std::wstring> screens = Screens( desktop );
	SIZE size{ 0, 0 };
	for ( const std::wstring& screen : screens )
	{
		RECT area{};
		desktop->GetMonitorRECT( screen.c_str(), &area );
		size.cx = std::max( size.cx, area.right - area.left );
		size.cy = std::max( size.cy, area.bottom - area.top );
	}
	if ( size.cx <= 0 || size.cy <= 0 )
	{
		return;
	}
	const std::wstring path = MakeWallpaper( _Folder + L"wallpaper-" + SEUnicode::Wide( _ModeId ), _Style, size.cx, size.cy );
	if ( path.empty() )
	{
		return;
	}
	const std::wstring worn = ReadText( SETOUCHBAR_WALLPAPERS, L"Ours" );
	const auto isWorn = [&]( const std::wstring& _Screen )
	{
		return !worn.empty() && _wcsicmp( WallpaperOf( desktop, _Screen ).c_str(), worn.c_str() ) == 0;
	};
	bool noted = true;
	if ( std::none_of( screens.begin(), screens.end(), isWorn ) )
	{
		DESKTOP_WALLPAPER_POSITION position = DWPOS_FILL;
		desktop->GetPosition( &position );
		noted = Write( SETOUCHBAR_WALLPAPERS, L"", Number( static_cast<DWORD>( position ) ) );
	}
	for ( std::size_t i = 0; i < screens.size(); ++i )
	{
		if ( isWorn( screens[i] ) && Read( SETOUCHBAR_WALLPAPERS, screens[i] ).m_dwType != REG_NONE )
		{
			continue;
		}
		std::wstring before = WallpaperOf( desktop, screens[i] );
		if ( !before.empty() && GetFileAttributesW( before.c_str() ) == INVALID_FILE_ATTRIBUTES )
		{
			// Windows still shows a picture that has been deleted, from a copy of its own.
			const std::wstring own = _Folder + L"before-" + std::to_wstring( i ) + L".jpg";
			wchar_t folder[MAX_PATH] = L"";
			SHGetFolderPathW( nullptr, CSIDL_APPDATA, nullptr, 0, folder );
			if ( CopyFileW( ( std::wstring( folder ) + L"\\Microsoft\\Windows\\Themes\\TranscodedWallpaper" ).c_str(), own.c_str(), FALSE ) )
			{
				before = own;
			}
		}
		noted = noted && Write( SETOUCHBAR_WALLPAPERS, screens[i], Text( before ) );
	}
	if ( noted && Write( SETOUCHBAR_WALLPAPERS, L"Ours", Text( path ) ) )
	{
		desktop->SetPosition( DWPOS_FILL );
		desktop->SetWallpaper( nullptr, path.c_str() );
	}
}

void RestoreWallpaper()
{
	const std::wstring ours = ReadText( SETOUCHBAR_WALLPAPERS, L"Ours" );
	IDesktopWallpaperPtr desktop;
	if ( ours.empty() || FAILED( desktop.CreateInstance( __uuidof( DesktopWallpaper ) ) ) )
	{
		return;
	}
	bool positioned = false, plain = false;
	for ( const std::wstring& screen : Screens( desktop ) )
	{
		if ( _wcsicmp( WallpaperOf( desktop, screen ).c_str(), ours.c_str() ) != 0 )
		{
			continue; // the user has chosen another
		}
		if ( !positioned )
		{
			desktop->SetPosition( static_cast<DESKTOP_WALLPAPER_POSITION>( ReadNumber( SETOUCHBAR_WALLPAPERS, L"" ) ) );
			positioned = true;
		}
		const std::wstring before = ReadText( SETOUCHBAR_WALLPAPERS, screen );
		plain |= before.empty();
		if ( !before.empty() )
		{
			desktop->SetWallpaper( screen.c_str(), before.c_str() );
		}
	}
	if ( plain ) // a color instead of a picture, which is for all screens and only works this way
	{
		wchar_t none[] = L"";
		SystemParametersInfoW( SPI_SETDESKWALLPAPER, 0, none, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE );
	}
}

// As Windows writes them, with blue first in the bytes for ARGB.
DWORD Abgr( SEColor _Color )
{
	return 0xff000000u | RGB( _Color.m_R, _Color.m_G, _Color.m_B );
}

DWORD Argb( SEColor _Color )
{
	return 0xc4000000u | RGB( _Color.m_B, _Color.m_G, _Color.m_R );
}

std::vector<SESetting> SettingsOf( const SEWindowsStyle& _Style, const std::wstring& _Folder )
{
	const SEColor accent = _Style.m_Accent, bar = _Style.m_Taskbar;
	// Windows writes in white on a taskbar that has a color, so a light one gets the light mode instead.
	const bool lightBar = bar.m_R * 3 + bar.m_G * 6 + bar.m_B > 1500;
	const auto lighter = [&]( int _iAmount )
	{
		return SEInk::Mix( accent, SEInk::White, _iAmount );
	};
	const auto darker = [&]( int _iAmount )
	{
		return SEInk::Mix( accent, SEInk::Black, _iAmount );
	};
	// Light to dark with the accent fourth and the taskbar fifth, as red, green, blue and nothing.
	std::vector<BYTE> shades;
	for ( const SEColor& shade :
	      { lighter( 170 ), lighter( 110 ), lighter( 60 ), accent, lightBar ? darker( 40 ) : bar, darker( 90 ), darker( 150 ), accent } )
	{
		shades.insert( shades.end(), { shade.m_R, shade.m_G, shade.m_B, 0 } );
	}
	std::vector<SESetting> settings = {
		{ SETOUCHBAR_DWM, L"AccentColor", Number( Abgr( accent ) ) }, // first, see RestoreSettings
		{ SETOUCHBAR_DWM, L"ColorizationColor", Number( Argb( accent ) ), true },
		{ SETOUCHBAR_DWM, L"ColorizationAfterglow", Number( Argb( accent ) ), true },
		{ SETOUCHBAR_ACCENT, L"AccentPalette", { REG_BINARY, shades }, true },
		{ SETOUCHBAR_ACCENT, L"AccentColorMenu", Number( Abgr( accent ) ), true },
		{ SETOUCHBAR_ACCENT, L"StartColorMenu", Number( Abgr( lightBar ? darker( 40 ) : bar ) ), true },
		{ SETOUCHBAR_DWM, L"ColorPrevalence", Number( 1 ) },                 // on title bars
		{ SETOUCHBAR_PERSONALIZE, L"ColorPrevalence", Number( !lightBar ) }, // on the taskbar
		{ SETOUCHBAR_PERSONALIZE, L"SystemUsesLightTheme", Number( lightBar ) },
		{ SETOUCHBAR_PERSONALIZE, L"AppsUseLightTheme", Number( !_Style.m_bDark ) },
		{ L"Control Panel\\Desktop", L"AutoColorization", Number( 0 ) }, // or the wallpaper would choose the color
	};

	const struct
	{
		const wchar_t* m_wszName;
		eSEPointer m_Pointer;
	} pointers[] = { { L"Arrow", eSEPointer::Arrow }, { L"AppStarting", eSEPointer::ArrowAndHourglass }, { L"Wait", eSEPointer::Hourglass } };

	for ( const auto& pointer : pointers )
	{
		const std::wstring path = _Folder + pointer.m_wszName + L".cur";
		if ( MakePointer( path, pointer.m_Pointer, _Style ) )
		{
			settings.push_back( { SETOUCHBAR_POINTERS, pointer.m_wszName, Text( path ) } );
		}
	}

	const struct
	{
		const wchar_t* m_wszFile;
		std::vector<SENote> m_Notes;
		std::vector<const wchar_t*> m_Events;
	} sounds[] = {
		{ L"notice.wav",
		  { { 0, 0.9f, 659.3f }, { 0.11f, 1.0f, 987.8f } },
		  { L".Default", L"SystemAsterisk", L"SystemNotification", L"Notification.Default" } },
		{ L"careful.wav", { { 0, 0.7f, 784.0f }, { 0.13f, 0.9f, 587.3f } }, { L"SystemExclamation" } },
		{ L"stop.wav", { { 0, 1.0f, 261.6f }, { 0, 1.0f, 311.1f }, { 0.16f, 1.0f, 207.7f } }, { L"SystemHand" } },
		{ L"connect.wav", { { 0, 0.5f, 523.3f }, { 0.12f, 0.8f, 784.0f } }, { L"DeviceConnect" } },
		{ L"disconnect.wav", { { 0, 0.5f, 784.0f }, { 0.12f, 0.8f, 523.3f } }, { L"DeviceDisconnect" } },
		{ L"fail.wav", { { 0, 0.3f, 392.0f }, { 0.17f, 0.3f, 392.0f }, { 0.34f, 0.6f, 392.0f } }, { L"DeviceFail" } },
	};

	for ( const auto& sound : sounds )
	{
		if ( !MakeSound( _Folder + sound.m_wszFile, sound.m_Notes, _Style ) )
		{
			continue;
		}
		for ( const wchar_t* event : sound.m_Events )
		{
			settings.push_back( { SETOUCHBAR_SOUNDS + std::wstring( event ) + L"\\.Current", L"", Text( _Folder + sound.m_wszFile ) } );
		}
	}
	return settings;
}

} // namespace

std::string SEWindowsLook::Current()
{
	return SEUnicode::Narrow( ReadText( SETOUCHBAR_BEFORE, L"Look" ) );
}

bool SEWindowsLook::Apply( const std::string& _ModeId, const SEModeStyle& _Style )
{
	HIGHCONTRASTW contrast{};
	contrast.cbSize = sizeof( contrast );
	SystemParametersInfoW( SPI_GETHIGHCONTRAST, sizeof( contrast ), &contrast, 0 );
	if ( contrast.dwFlags & HCF_HIGHCONTRASTON ) // someone needs those colors
	{
		return false;
	}
	RestoreSettings(); // of the look it wears now, quietly
	const std::wstring folder = SEAppProcess::WindowsLookFolder();
	SHCreateDirectoryExW( nullptr, folder.c_str(), nullptr );
	const std::vector<SESetting> settings = SettingsOf( _Style.m_Windows, folder );
	bool done = Write( SETOUCHBAR_BEFORE, L"Look", Text( SEUnicode::Wide( _ModeId ) ) );
	for ( std::size_t i = 0; i < settings.size() && done; ++i )
	{
		done = Change( settings[i], static_cast<int>( i ) );
	}
	if ( !done )
	{
		Restore();
		return false;
	}
	ApplyWallpaper( folder, _ModeId, _Style );
	Announce();
	return true;
}

void SEWindowsLook::Restore()
{
	if ( Current().empty() )
	{
		return;
	}
	RestoreWallpaper();
	RestoreSettings();
	Announce();
	RegDeleteTreeW( HKEY_CURRENT_USER, SETOUCHBAR_BEFORE.c_str() );
}
