// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <string>
#include <utility>

#include <windows.h>
#include <comdef.h>
#include <shlobj.h>

#include <SEInstallation.h>
#include <SEStartTask.h>
#include <SEVersion.h>

namespace
{

_COM_SMARTPTR_TYPEDEF( IShellLinkW, __uuidof( IShellLinkW ) );

const wchar_t SETOUCHBAR_APPS_KEY[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SETouchBar";
const wchar_t SETOUCHBAR_APP_FILE[] = L"SETouchBar.exe";
const wchar_t SETOUCHBAR_SETUP_FILE[] = L"touchbar-setup.exe";
const wchar_t SETOUCHBAR_SIGN_IN_FILE[] = L"touchbar-signin.exe";
const wchar_t SETOUCHBAR_REMOVE_FILE[] = L"Uninstall.exe"; // a copy of this program

// The files inside this program, under the names they are installed with.
const wchar_t* const SETOUCHBAR_FILES[] = { SETOUCHBAR_APP_FILE, SETOUCHBAR_SETUP_FILE, SETOUCHBAR_SIGN_IN_FILE, L"apps.ini", L"LICENSE.txt" };

std::wstring KnownFolder( const KNOWNFOLDERID& _Id )
{
	PWSTR path = nullptr;
	std::wstring folder;
	if ( SUCCEEDED( SHGetKnownFolderPath( _Id, 0, nullptr, &path ) ) )
	{
		folder = std::wstring( path ) + L"\\";
	}
	CoTaskMemFree( path );
	return folder;
}

std::wstring Shortcut()
{
	return KnownFolder( FOLDERID_CommonPrograms ) + L"SE TouchBar.lnk";
}

DWORD WriteResource( const wchar_t* _wszName, const std::wstring& _Path )
{
	const HRSRC resource = FindResourceW( nullptr, _wszName, L"FILE" );
	const HGLOBAL loaded = resource ? LoadResource( nullptr, resource ) : nullptr;
	if ( !loaded )
	{
		return GetLastError();
	}
	const HANDLE file = CreateFileW( _Path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
	if ( file == INVALID_HANDLE_VALUE )
	{
		return GetLastError();
	}
	const DWORD size = SizeofResource( nullptr, resource );
	DWORD written = 0;
	DWORD error = WriteFile( file, LockResource( loaded ), size, &written, nullptr ) ? ERROR_SUCCESS : GetLastError();
	CloseHandle( file );
	if ( error == ERROR_SUCCESS && written != size )
	{
		error = ERROR_DISK_FULL;
	}
	return error;
}

// A program that has just been closed can hold its file for a moment longer.
DWORD Replace( const std::wstring& _From, const std::wstring& _To )
{
	for ( int i = 0; i < 20; ++i )
	{
		if ( MoveFileExW( _From.c_str(), _To.c_str(), MOVEFILE_REPLACE_EXISTING ) )
		{
			return ERROR_SUCCESS;
		}
		Sleep( 250 );
	}
	return GetLastError();
}

DWORD Delete( const std::wstring& _Path )
{
	for ( int i = 0; i < 20; ++i )
	{
		if ( DeleteFileW( _Path.c_str() ) || GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND )
		{
			return ERROR_SUCCESS;
		}
		Sleep( 250 );
	}
	return GetLastError();
}

// The app does not close while someone is busy in one of its windows.
bool CloseApp()
{
	const UINT close = RegisterWindowMessageW( L"SETouchBarClose" );
	for ( int i = 0; i < 40; ++i )
	{
		const HWND window = FindWindowW( L"SETouchBar", nullptr );
		if ( !window )
		{
			return true;
		}
		if ( i % 8 == 0 )
		{
			PostMessageW( window, close, 0, 0 );
		}
		Sleep( 250 );
	}
	return false;
}

// Runs one of the installed programs without a window, and returns its exit code.
DWORD RunInstalled( const std::wstring& _Path, const wchar_t* _wszArgument )
{
	std::wstring command = L"\"" + _Path + L"\" " + _wszArgument;
	STARTUPINFOW startup{};
	startup.cb = sizeof( startup );
	PROCESS_INFORMATION process{};
	if ( !CreateProcessW( _Path.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process ) )
	{
		return GetLastError();
	}
	DWORD code = ERROR_TIMEOUT;
	if ( WaitForSingleObject( process.hProcess, 120000 ) == WAIT_OBJECT_0 )
	{
		GetExitCodeProcess( process.hProcess, &code );
	}
	CloseHandle( process.hThread );
	CloseHandle( process.hProcess );
	return code;
}

// The service for the sign-in screen, if the user has turned it on.
DWORD TellSignInKeys( const wchar_t* _wszCommand )
{
	const std::wstring path = SEInstallation::Folder() + SETOUCHBAR_SIGN_IN_FILE;
	return GetFileAttributesW( path.c_str() ) == INVALID_FILE_ATTRIBUTES ? ERROR_SUCCESS : RunInstalled( path, _wszCommand );
}

HRESULT AddShortcut( const std::wstring& _Folder )
{
	IShellLinkWPtr link;
	HRESULT result = link.CreateInstance( CLSID_ShellLink );
	if ( FAILED( result ) )
	{
		return result;
	}
	link->SetPath( ( _Folder + SETOUCHBAR_APP_FILE ).c_str() );
	link->SetWorkingDirectory( _Folder.c_str() );
	link->SetDescription( L"Colorful keys for the Touch Bar and the screen" );
	const IPersistFilePtr file = link;
	return file ? file->Save( Shortcut().c_str(), TRUE ) : E_NOINTERFACE;
}

DWORD SetText( const wchar_t* _wszName, const std::wstring& _Text )
{
	return RegSetKeyValueW( HKEY_LOCAL_MACHINE, SETOUCHBAR_APPS_KEY, _wszName, REG_SZ, _Text.c_str(),
	                        static_cast<DWORD>( ( _Text.size() + 1 ) * sizeof( wchar_t ) ) );
}

// The line under Settings > Apps, with its Uninstall button.
DWORD ListApp( const std::wstring& _Folder )
{
	const std::pair<const wchar_t*, std::wstring> texts[] = {
		{ L"DisplayName", L"SE TouchBar" },
		{ L"DisplayVersion", SETOUCHBAR_VERSION_TEXT },
		{ L"Publisher", L"Split-E, LLC" },
		{ L"InstallLocation", _Folder },
		{ L"DisplayIcon", _Folder + SETOUCHBAR_APP_FILE },
		{ L"UninstallString", L"\"" + _Folder + SETOUCHBAR_REMOVE_FILE + L"\"" },
	};
	for ( const auto& [name, text] : texts )
	{
		if ( const DWORD error = SetText( name, text ) )
		{
			return error;
		}
	}
	const DWORD yes = 1;
	RegSetKeyValueW( HKEY_LOCAL_MACHINE, SETOUCHBAR_APPS_KEY, L"NoModify", REG_DWORD, &yes, sizeof( yes ) );
	RegSetKeyValueW( HKEY_LOCAL_MACHINE, SETOUCHBAR_APPS_KEY, L"NoRepair", REG_DWORD, &yes, sizeof( yes ) );
	return ERROR_SUCCESS;
}

// A running program cannot delete its file, but can move it out of the way.
void RemoveOwnFile( const std::wstring& _Path )
{
	wchar_t windows[MAX_PATH] = L"";
	GetSystemWindowsDirectoryW( windows, MAX_PATH );
	const std::wstring away = std::wstring( windows ) + L"\\Temp\\SETouchBar-" + std::to_wstring( GetTickCount64() ) + L".tmp";
	const bool moved = MoveFileExW( _Path.c_str(), away.c_str(), 0 ) != 0;
	MoveFileExW( moved ? away.c_str() : _Path.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT );
}

} // namespace

std::wstring SEInstallation::Folder()
{
	return KnownFolder( FOLDERID_ProgramFiles ) + L"SE TouchBar\\";
}

std::wstring SEInstallation::AppPath()
{
	return Folder() + SETOUCHBAR_APP_FILE;
}

std::wstring SEInstallation::OwnPath()
{
	wchar_t path[MAX_PATH * 2] = L"";
	GetModuleFileNameW( nullptr, path, MAX_PATH * 2 );
	return path;
}

bool SEInstallation::IsInstalled()
{
	return RegGetValueW( HKEY_LOCAL_MACHINE, SETOUCHBAR_APPS_KEY, L"UninstallString", RRF_RT_REG_SZ, nullptr, nullptr, nullptr ) == ERROR_SUCCESS;
}

DWORD SEInstallation::CopyFiles( const std::wstring& _Folder )
{
	if ( !CreateDirectoryW( _Folder.c_str(), nullptr ) && GetLastError() != ERROR_ALREADY_EXISTS )
	{
		return GetLastError();
	}
	// Everything beside the old files first, so that a full disk changes nothing.
	const std::wstring fresh = L".new";
	DWORD error = CopyFileW( OwnPath().c_str(), ( _Folder + SETOUCHBAR_REMOVE_FILE + fresh ).c_str(), FALSE ) ? ERROR_SUCCESS : GetLastError();
	for ( const wchar_t* name : SETOUCHBAR_FILES )
	{
		error = error ? error : WriteResource( name, _Folder + name + fresh );
	}
	for ( const wchar_t* name : SETOUCHBAR_FILES )
	{
		error = error ? error : Replace( _Folder + name + fresh, _Folder + name );
	}
	error = error ? error : Replace( _Folder + SETOUCHBAR_REMOVE_FILE + fresh, _Folder + SETOUCHBAR_REMOVE_FILE );
	if ( error )
	{
		for ( const wchar_t* name : SETOUCHBAR_FILES )
		{
			DeleteFileW( ( _Folder + name + fresh ).c_str() );
		}
		DeleteFileW( ( _Folder + SETOUCHBAR_REMOVE_FILE + fresh ).c_str() );
	}
	return error;
}

DWORD SEInstallation::RemoveFiles( const std::wstring& _Folder )
{
	for ( const wchar_t* name : SETOUCHBAR_FILES )
	{
		if ( const DWORD error = Delete( _Folder + name ) )
		{
			return error;
		}
	}
	RemoveOwnFile( _Folder + SETOUCHBAR_REMOVE_FILE );
	const std::wstring folder = _Folder.substr( 0, _Folder.size() - 1 );
	if ( !RemoveDirectoryW( folder.c_str() ) )
	{
		MoveFileExW( folder.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT ); // only if it is empty then
	}
	return ERROR_SUCCESS;
}

DWORD SEInstallation::Install()
{
	if ( !CloseApp() )
	{
		return ERROR_BUSY;
	}
	const std::wstring folder = Folder();
	TellSignInKeys( L"pause" );
	const DWORD copied = CopyFiles( folder );
	TellSignInKeys( L"resume" );
	if ( copied )
	{
		return copied;
	}
	if ( const DWORD error = ListApp( folder ) )
	{
		return error;
	}
	if ( FAILED( AddShortcut( folder ) ) )
	{
		return ERROR_CANNOT_MAKE;
	}
	if ( RunInstalled( folder + SETOUCHBAR_SETUP_FILE, L"status" ) == 0 && !SEStartTask::Register( folder + SETOUCHBAR_SETUP_FILE ) )
	{
		return ERROR_SERVICE_NOT_ACTIVE;
	}
	return ERROR_SUCCESS;
}

DWORD SEInstallation::Remove()
{
	if ( !CloseApp() )
	{
		return ERROR_BUSY;
	}
	// The task and the service go first: they must never point at a missing program.
	if ( !SEStartTask::Unregister() )
	{
		return ERROR_SERVICE_NOT_ACTIVE;
	}
	if ( const DWORD error = TellSignInKeys( L"remove" ) )
	{
		return error;
	}
	// Windows may wear one of the looks; without the app nobody could take it off.
	RunInstalled( AppPath(), L"--restore-windows" );
	if ( const DWORD error = RemoveFiles( Folder() ) )
	{
		return error;
	}
	DeleteFileW( Shortcut().c_str() );
	RegDeleteTreeW( HKEY_LOCAL_MACHINE, SETOUCHBAR_APPS_KEY );
	return ERROR_SUCCESS;
}
