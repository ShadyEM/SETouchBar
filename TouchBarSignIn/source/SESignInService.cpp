// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <string>

#include <windows.h>
#include <shlobj.h>
#include <wtsapi32.h>

#include <SESignInKeys.h>
#include <SESignInService.h>

namespace
{

const wchar_t SETOUCHBAR_SERVICE[] = L"SETouchBarSignIn";              // the app looks for this name
const DWORD SETOUCHBAR_LOOK_EVERY = 5000, SETOUCHBAR_TRY_AGAIN = 1000; // ms
const ULONGLONG SETOUCHBAR_SETUP_EVERY = 60 * 1000;                    // ms
const DWORD SETOUCHBAR_SETUP_FOR = 90 * 1000;                          // ms

SERVICE_STATUS_HANDLE g_hStatus = nullptr;
HANDLE g_hStop = nullptr, g_hChanged = nullptr;

std::wstring OwnPath()
{
	wchar_t path[MAX_PATH * 2] = L"";
	GetModuleFileNameW( nullptr, path, MAX_PATH * 2 );
	return path;
}

// The service runs as the system. From a folder that anyone can write to, it
// would let any program do the same.
bool IsInProgramFiles()
{
	wchar_t folder[MAX_PATH] = L"";
	SHGetFolderPathW( nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, folder );
	const std::wstring start = std::wstring( folder ) + L"\\";
	return folder[0] && _wcsnicmp( OwnPath().c_str(), start.c_str(), start.size() ) == 0;
}

void Report( DWORD _dwState )
{
	SERVICE_STATUS status{};
	status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
	status.dwCurrentState = _dwState;
	status.dwControlsAccepted = _dwState == SERVICE_RUNNING ? SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN | SERVICE_ACCEPT_SESSIONCHANGE : 0;
	status.dwWaitHint = _dwState == SERVICE_RUNNING || _dwState == SERVICE_STOPPED ? 0 : 10000;
	SetServiceStatus( g_hStatus, &status );
}

DWORD WINAPI Control( DWORD _dwControl, DWORD, LPVOID, LPVOID )
{
	switch ( _dwControl )
	{
	case SERVICE_CONTROL_STOP:
	case SERVICE_CONTROL_SHUTDOWN:
		Report( SERVICE_STOP_PENDING );
		SetEvent( g_hStop );
		return NO_ERROR;
	case SERVICE_CONTROL_SESSIONCHANGE:
		SetEvent( g_hChanged );
		return NO_ERROR;
	case SERVICE_CONTROL_INTERROGATE:
		return NO_ERROR;
	}
	return ERROR_CALL_NOT_IMPLEMENTED;
}

// Switches the bar to display mode, as the app does.
void TurnOnDisplay()
{
	const std::wstring own = OwnPath();
	const std::wstring program = own.substr( 0, own.find_last_of( L'\\' ) + 1 ) + L"touchbar-setup.exe";
	std::wstring command = L"\"" + program + L"\" start";
	STARTUPINFOW startup{};
	startup.cb = sizeof( startup );
	PROCESS_INFORMATION process{};
	if ( !CreateProcessW( program.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process ) )
	{
		return;
	}
	// Let it finish even when stopping: it puts settings back at the end.
	WaitForSingleObject( process.hProcess, SETOUCHBAR_SETUP_FOR );
	CloseHandle( process.hThread );
	CloseHandle( process.hProcess );
}

// Opens the keys on the screen where the password is asked for.
HANDLE OpenKeys( DWORD _dwSession, HANDLE _hJob )
{
	HANDLE own = nullptr, token = nullptr;
	if ( !OpenProcessToken( GetCurrentProcess(), TOKEN_DUPLICATE, &own ) )
	{
		return nullptr;
	}
	const bool copied = DuplicateTokenEx( own, MAXIMUM_ALLOWED, nullptr, SecurityIdentification, TokenPrimary, &token ) != FALSE;
	CloseHandle( own );
	if ( !copied )
	{
		return nullptr;
	}
	const std::wstring program = OwnPath();
	std::wstring command = L"\"" + program + L"\" keys", desktop = L"winsta0\\Winlogon";
	STARTUPINFOW startup{};
	startup.cb = sizeof( startup );
	startup.lpDesktop = desktop.data();
	PROCESS_INFORMATION process{};
	const bool opened = SetTokenInformation( token, TokenSessionId, &_dwSession, sizeof( _dwSession ) ) &&
	                    CreateProcessAsUserW( token, program.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
	                                          nullptr, nullptr, &startup, &process );
	CloseHandle( token );
	if ( !opened )
	{
		return nullptr;
	}
	AssignProcessToJobObject( _hJob, process.hProcess );
	ResumeThread( process.hThread );
	CloseHandle( process.hThread );
	return process.hProcess;
}

void Watch()
{
	// Whatever happens to the service, the keys end with it.
	const HANDLE job = CreateJobObjectW( nullptr, nullptr );
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	SetInformationJobObject( job, JobObjectExtendedLimitInformation, &limits, sizeof( limits ) );

	HANDLE keys = nullptr;
	ULONGLONG setupAt = 0;
	for ( ;; )
	{
		if ( keys && WaitForSingleObject( keys, 0 ) == WAIT_OBJECT_0 )
		{
			CloseHandle( keys );
			keys = nullptr;
		}
		const DWORD session = WTSGetActiveConsoleSessionId();
		const bool wanted = session != 0xffffffff && SESignInKeys::IsNeeded( session );
		if ( wanted && !keys )
		{
			if ( !SESignInKeys::HasDisplay() && GetTickCount64() >= setupAt )
			{
				TurnOnDisplay();
				setupAt = GetTickCount64() + SETOUCHBAR_SETUP_EVERY;
			}
			if ( SESignInKeys::HasDisplay() )
			{
				keys = OpenKeys( session, job );
			}
		}
		const HANDLE events[] = { g_hStop, g_hChanged };
		if ( WaitForMultipleObjects( 2, events, FALSE, wanted ? SETOUCHBAR_TRY_AGAIN : SETOUCHBAR_LOOK_EVERY ) == WAIT_OBJECT_0 )
		{
			break;
		}
	}
	if ( keys )
	{
		CloseHandle( keys );
	}
	CloseHandle( job );
}

void WINAPI Main( DWORD, LPWSTR* )
{
	g_hStatus = RegisterServiceCtrlHandlerExW( SETOUCHBAR_SERVICE, Control, nullptr );
	if ( !g_hStatus )
	{
		return;
	}
	g_hStop = CreateEventW( nullptr, TRUE, FALSE, nullptr );
	g_hChanged = CreateEventW( nullptr, FALSE, FALSE, nullptr );
	Report( SERVICE_RUNNING );
	Watch();
	Report( SERVICE_STOPPED );
}

/// The service as Windows' service manager knows it.
class SEServiceHandle
{
public:
	SEServiceHandle( DWORD _dwManagerAccess, DWORD _dwAccess )
	{
		m_hManager = OpenSCManagerW( nullptr, nullptr, _dwManagerAccess );
		m_hService = m_hManager ? OpenServiceW( m_hManager, SETOUCHBAR_SERVICE, _dwAccess ) : nullptr;
		m_dwError = m_hService ? ERROR_SUCCESS : GetLastError();
	}

	~SEServiceHandle()
	{
		if ( m_hService )
		{
			CloseServiceHandle( m_hService );
		}
		if ( m_hManager )
		{
			CloseServiceHandle( m_hManager );
		}
	}

	SEServiceHandle( const SEServiceHandle& ) = delete;
	SEServiceHandle& operator=( const SEServiceHandle& ) = delete;

	int Start()
	{
		if ( !StartServiceW( m_hService, 0, nullptr ) && GetLastError() != ERROR_SERVICE_ALREADY_RUNNING )
		{
			return static_cast<int>( GetLastError() );
		}
		return ERROR_SUCCESS;
	}

	int Stop()
	{
		SERVICE_STATUS status{};
		ControlService( m_hService, SERVICE_CONTROL_STOP, &status );
		for ( DWORD waited = 0; waited < SETOUCHBAR_SETUP_FOR; waited += 250 )
		{
			if ( !QueryServiceStatus( m_hService, &status ) )
			{
				return static_cast<int>( GetLastError() );
			}
			if ( status.dwCurrentState == SERVICE_STOPPED )
			{
				return ERROR_SUCCESS;
			}
			Sleep( 250 );
		}
		return ERROR_SERVICE_REQUEST_TIMEOUT;
	}

	SC_HANDLE m_hManager = nullptr, m_hService = nullptr;
	DWORD m_dwError = ERROR_SUCCESS;
};

const DWORD SETOUCHBAR_CONTROL = SERVICE_START | SERVICE_STOP | SERVICE_QUERY_STATUS;

} // namespace

int SESignInService::Run()
{
	wchar_t name[] = L"SETouchBarSignIn";
	const SERVICE_TABLE_ENTRYW table[] = { { name, Main }, { nullptr, nullptr } };
	return StartServiceCtrlDispatcherW( table ) ? 0 : static_cast<int>( GetLastError() );
}

int SESignInService::Install()
{
	if ( !IsInProgramFiles() )
	{
		return ERROR_BAD_PATHNAME;
	}
	SEServiceHandle service( SC_MANAGER_CREATE_SERVICE, SERVICE_ALL_ACCESS );
	if ( service.m_dwError == ERROR_SERVICE_DOES_NOT_EXIST )
	{
		const std::wstring command = L"\"" + OwnPath() + L"\" service";
		service.m_hService =
		    CreateServiceW( service.m_hManager, SETOUCHBAR_SERVICE, L"SE TouchBar sign-in keys", SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS,
		                    SERVICE_AUTO_START, SERVICE_ERROR_NORMAL, command.c_str(), nullptr, nullptr, nullptr, nullptr, nullptr );
		service.m_dwError = service.m_hService ? ERROR_SUCCESS : GetLastError();
	}
	if ( service.m_dwError )
	{
		return static_cast<int>( service.m_dwError );
	}
	wchar_t text[] = L"Shows letter keys on the Touch Bar while Windows asks for a password.";
	SERVICE_DESCRIPTIONW description{ text };
	ChangeServiceConfig2W( service.m_hService, SERVICE_CONFIG_DESCRIPTION, &description );
	SC_ACTION again[] = { { SC_ACTION_RESTART, 5000 }, { SC_ACTION_RESTART, 5000 }, { SC_ACTION_NONE, 0 } };
	SERVICE_FAILURE_ACTIONSW failure{};
	failure.dwResetPeriod = 24 * 60 * 60;
	failure.cActions = 3;
	failure.lpsaActions = again;
	ChangeServiceConfig2W( service.m_hService, SERVICE_CONFIG_FAILURE_ACTIONS, &failure );
	return service.Start();
}

int SESignInService::Remove()
{
	SEServiceHandle service( SC_MANAGER_CONNECT, SETOUCHBAR_CONTROL | DELETE );
	if ( service.m_dwError )
	{
		return service.m_dwError == ERROR_SERVICE_DOES_NOT_EXIST ? 0 : static_cast<int>( service.m_dwError );
	}
	if ( const int error = service.Stop() )
	{
		return error;
	}
	return DeleteService( service.m_hService ) ? 0 : static_cast<int>( GetLastError() );
}

int SESignInService::Pause()
{
	SEServiceHandle service( SC_MANAGER_CONNECT, SETOUCHBAR_CONTROL );
	return service.m_dwError == ERROR_SERVICE_DOES_NOT_EXIST ? 0 : service.m_dwError ? static_cast<int>( service.m_dwError ) : service.Stop();
}

int SESignInService::Resume()
{
	SEServiceHandle service( SC_MANAGER_CONNECT, SETOUCHBAR_CONTROL );
	return service.m_dwError == ERROR_SERVICE_DOES_NOT_EXIST ? 0 : service.m_dwError ? static_cast<int>( service.m_dwError ) : service.Start();
}
