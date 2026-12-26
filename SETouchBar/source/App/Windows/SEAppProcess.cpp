// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <windows.h>
#include <cfgmgr32.h>
#include <comdef.h>
#include <setupapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <taskschd.h>
#include <wtsapi32.h>
#include <tlhelp32.h>

#include <App/Windows/SEAppProcess.h>

namespace
{

_COM_SMARTPTR_TYPEDEF( ITaskService, __uuidof( ITaskService ) );
_COM_SMARTPTR_TYPEDEF( ITaskFolder, __uuidof( ITaskFolder ) );
_COM_SMARTPTR_TYPEDEF( IRegisteredTask, __uuidof( IRegisteredTask ) );
_COM_SMARTPTR_TYPEDEF( IRunningTask, __uuidof( IRunningTask ) );

const wchar_t SETOUCHBAR_TASK[] = L"SE TouchBar"; // made by the installer
const wchar_t SETOUCHBAR_RUN_KEY[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
// Task Manager's own switch for the same thing: an odd first byte means off.
const wchar_t SETOUCHBAR_APPROVED_KEY[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
const wchar_t SETOUCHBAR_SIGN_IN_FILE[] = L"touchbar-signin.exe";
const wchar_t SETOUCHBAR_RUN_VALUE[] = L"SETouchBar";
const int SETOUCHBAR_TASK_SECONDS = 90, SETOUCHBAR_HELPER_SECONDS = 20;

std::wstring OwnPath()
{
	wchar_t path[MAX_PATH * 2];
	GetModuleFileNameW( nullptr, path, MAX_PATH * 2 );
	return path;
}

std::wstring UserFolder()
{
	wchar_t path[MAX_PATH] = L"";
	SHGetFolderPathW( nullptr, CSIDL_APPDATA, nullptr, 0, path );
	return std::wstring( path ) + L"\\SETouchBar\\";
}

std::wstring BootCampHelper()
{
	wchar_t path[MAX_PATH];
	if ( ExpandEnvironmentStringsW( L"%ProgramW6432%\\Boot Camp\\Bootcamp.exe", path, MAX_PATH ) &&
	     GetFileAttributesW( path ) != INVALID_FILE_ATTRIBUTES )
	{
		return path;
	}
	return L"";
}

bool IsProgramRunning( const wchar_t* _wszName )
{
	HANDLE snapshot = CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 );
	if ( snapshot == INVALID_HANDLE_VALUE )
	{
		return false;
	}
	bool found = false;
	PROCESSENTRY32W entry{};
	entry.dwSize = sizeof( entry );
	for ( BOOL more = Process32FirstW( snapshot, &entry ); more && !found; more = Process32NextW( snapshot, &entry ) )
	{
		found = _wcsicmp( entry.szExeFile, _wszName ) == 0;
	}
	CloseHandle( snapshot );
	return found;
}

// Runs the installer's task and waits. Returns false if there is none.
bool RunTask( DWORD* _pdwCode )
{
	ITaskServicePtr service;
	ITaskFolderPtr folder;
	IRegisteredTaskPtr task;
	IRunningTaskPtr running;
	if ( FAILED( service.CreateInstance( __uuidof( TaskScheduler ) ) ) ||
	     FAILED( service->Connect( _variant_t(), _variant_t(), _variant_t(), _variant_t() ) ) ||
	     FAILED( service->GetFolder( _bstr_t( L"\\" ), &folder ) ) || FAILED( folder->GetTask( _bstr_t( SETOUCHBAR_TASK ), &task ) ) ||
	     FAILED( task->Run( _variant_t(), &running ) ) )
	{
		return false;
	}
	*_pdwCode = 1;
	for ( int i = 0; i < SETOUCHBAR_TASK_SECONDS * 5; ++i )
	{
		Sleep( 200 );
		TASK_STATE state = TASK_STATE_UNKNOWN;
		if ( FAILED( task->get_State( &state ) ) )
		{
			break;
		}
		if ( state != TASK_STATE_RUNNING && state != TASK_STATE_QUEUED )
		{
			LONG result = 1;
			task->get_LastTaskResult( &result );
			*_pdwCode = static_cast<DWORD>( result );
			break;
		}
	}
	return true;
}

DWORD RunAsAdministrator( const wchar_t* _wszProgram, const wchar_t* _wszArguments )
{
	const std::wstring program = SEAppProcess::Folder() + _wszProgram;
	SHELLEXECUTEINFOW info{};
	info.cbSize = sizeof( info );
	info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
	info.lpVerb = L"runas";
	info.lpFile = program.c_str();
	info.lpParameters = _wszArguments;
	info.nShow = SW_HIDE;
	if ( !ShellExecuteExW( &info ) )
	{
		return GetLastError() == ERROR_CANCELLED ? SEAppProcess::Cancelled : 1;
	}
	WaitForSingleObject( info.hProcess, INFINITE );
	DWORD code = 1;
	GetExitCodeProcess( info.hProcess, &code );
	CloseHandle( info.hProcess );
	return code;
}

} // namespace

namespace SEAppProcess
{

std::wstring Folder()
{
	const std::wstring full = OwnPath();
	return full.substr( 0, full.find_last_of( L'\\' ) + 1 );
}

std::wstring ModesFolder()
{
	return UserFolder() + L"modes\\";
}

std::wstring WindowsLookFolder()
{
	return UserFolder() + L"windows\\";
}

std::wstring AppsFile()
{
	const std::wstring file = UserFolder() + L"apps.ini";
	SHCreateDirectoryExW( nullptr, UserFolder().c_str(), nullptr );
	CopyFileW( ( Folder() + L"apps.ini" ).c_str(), file.c_str(), TRUE ); // never over the user's own
	return file;
}

bool HasTouchBar()
{
	HDEVINFO devices = SetupDiGetClassDevsW( nullptr, L"USB", nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT );
	if ( devices == INVALID_HANDLE_VALUE )
	{
		return false;
	}
	bool found = false;
	SP_DEVINFO_DATA device{};
	device.cbSize = sizeof( device );
	for ( DWORD i = 0; !found && SetupDiEnumDeviceInfo( devices, i, &device ); ++i )
	{
		wchar_t id[MAX_DEVICE_ID_LEN] = L"";
		SetupDiGetDeviceInstanceIdW( devices, &device, id, MAX_DEVICE_ID_LEN, nullptr );
		found = _wcsnicmp( id, L"USB\\VID_05AC&PID_8600", 21 ) == 0 || // T1
		        _wcsnicmp( id, L"USB\\VID_05AC&PID_8302", 21 ) == 0;   // T2
	}
	SetupDiDestroyDeviceInfoList( devices );
	return found;
}

DWORD TurnOnDisplay()
{
	const bool com = SUCCEEDED( CoInitializeEx( nullptr, COINIT_MULTITHREADED ) );
	DWORD code = 1;
	const bool done = RunTask( &code );
	if ( com )
	{
		CoUninitialize();
	}
	return done ? code : RunAsAdministrator( L"touchbar-setup.exe", L"start --gui" );
}

void WaitForBootCampHelper()
{
	if ( BootCampHelper().empty() )
	{
		return;
	}
	for ( int i = 0; i < SETOUCHBAR_HELPER_SECONDS && !IsProgramRunning( L"Bootcamp.exe" ); ++i )
	{
		Sleep( 1000 );
	}
	Sleep( 2000 ); // to open the controller, so that setup closes it in an orderly way
}

bool StartsAtSignIn()
{
	BYTE approved[12] = {};
	DWORD size = sizeof( approved );
	RegGetValueW( HKEY_CURRENT_USER, SETOUCHBAR_APPROVED_KEY, SETOUCHBAR_RUN_VALUE, RRF_RT_REG_BINARY, nullptr, approved, &size );
	return ( approved[0] & 1 ) == 0 &&
	       RegGetValueW( HKEY_CURRENT_USER, SETOUCHBAR_RUN_KEY, SETOUCHBAR_RUN_VALUE, RRF_RT_REG_SZ, nullptr, nullptr, nullptr ) == ERROR_SUCCESS;
}

void SetStartsAtSignIn( bool _bStarts )
{
	RegDeleteKeyValueW( HKEY_CURRENT_USER, SETOUCHBAR_APPROVED_KEY, SETOUCHBAR_RUN_VALUE );
	if ( !_bStarts )
	{
		RegDeleteKeyValueW( HKEY_CURRENT_USER, SETOUCHBAR_RUN_KEY, SETOUCHBAR_RUN_VALUE );
		return;
	}
	const std::wstring command = L"\"" + OwnPath() + L"\" --at-sign-in";
	RegSetKeyValueW( HKEY_CURRENT_USER, SETOUCHBAR_RUN_KEY, SETOUCHBAR_RUN_VALUE, REG_SZ, command.c_str(),
	                 static_cast<DWORD>( ( command.size() + 1 ) * sizeof( wchar_t ) ) );
}

bool CanHaveSignInKeys()
{
	wchar_t folder[MAX_PATH] = L"";
	SHGetFolderPathW( nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, folder );
	const std::wstring own = Folder();
	return folder[0] && _wcsnicmp( own.c_str(), folder, wcslen( folder ) ) == 0 &&
	       GetFileAttributesW( ( own + SETOUCHBAR_SIGN_IN_FILE ).c_str() ) != INVALID_FILE_ATTRIBUTES;
}

bool HasSignInKeys()
{
	const SC_HANDLE manager = OpenSCManagerW( nullptr, nullptr, SC_MANAGER_CONNECT );
	const SC_HANDLE service = manager ? OpenServiceW( manager, L"SETouchBarSignIn", SERVICE_QUERY_STATUS ) : nullptr;
	SERVICE_STATUS status{};
	const bool running = service && QueryServiceStatus( service, &status ) && status.dwCurrentState != SERVICE_STOPPED;
	if ( service )
	{
		CloseServiceHandle( service );
	}
	if ( manager )
	{
		CloseServiceHandle( manager );
	}
	return running;
}

DWORD SetSignInKeys( bool _bOn )
{
	return RunAsAdministrator( SETOUCHBAR_SIGN_IN_FILE, _bOn ? L"install" : L"remove" );
}

bool IsLocked()
{
	WTSINFOEXW* info = nullptr;
	DWORD size = 0;
	if ( !WTSQuerySessionInformationW( WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSSessionInfoEx, reinterpret_cast<LPWSTR*>( &info ), &size ) )
	{
		return false;
	}
	const bool locked = info->Level == 1 && info->Data.WTSInfoExLevel1.SessionFlags == WTS_SESSIONSTATE_LOCK;
	WTSFreeMemory( info );
	return locked;
}

bool IsBootCampHelperMissing()
{
	return !BootCampHelper().empty() && !IsProgramRunning( L"Bootcamp.exe" );
}

void StartBootCampHelper()
{
	const std::wstring path = BootCampHelper();
	if ( !path.empty() )
	{
		ShellExecuteW( nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL );
	}
}

HANDLE LaunchSelf( const std::wstring& _Arguments )
{
	const std::wstring path = OwnPath();
	std::wstring command = L"\"" + path + L"\" " + _Arguments;
	STARTUPINFOW startup{};
	startup.cb = sizeof( startup );
	PROCESS_INFORMATION process{};
	if ( !CreateProcessW( path.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process ) )
	{
		return nullptr;
	}
	CloseHandle( process.hThread );
	return process.hProcess;
}

int Guard( DWORD _dwId )
{
	HANDLE app = OpenProcess( SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, _dwId );
	if ( !app )
	{
		return 1;
	}
	const ULONGLONG since = GetTickCount64();
	WaitForSingleObject( app, INFINITE );
	DWORD code = 0;
	GetExitCodeProcess( app, &code );
	CloseHandle( app );
	const bool crashing = GetTickCount64() - since < 10000; // again and again: give up
	if ( code != 0 && !crashing )
	{
		if ( HANDLE again = LaunchSelf( L"--tray" ) )
		{
			CloseHandle( again );
		}
	}
	return 0;
}

} // namespace SEAppProcess
