// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <string>

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>

#include <SEInstallation.h>
#include <SEInstallerDialogs.h>
#include <SEVersion.h>

namespace
{

const wchar_t SETOUCHBAR_RUN_KEY[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t SETOUCHBAR_RUN_VALUE[] = L"SETouchBar"; // written by the app
const wchar_t SETOUCHBAR_TITLE[] = L"SE TouchBar " SETOUCHBAR_VERSION_TEXT;
const int SETOUCHBAR_GO = 100; // the button that does it

struct SEQuestion
{
	const wchar_t* m_wszHeading = L"";
	const wchar_t* m_wszText = L"";
	const wchar_t* m_wszButton = L"";
	const wchar_t* m_wszCheck = L"";
	bool m_bChecked = false;
};

// Returns whether the user went ahead, and the state of the box in m_bChecked.
bool Ask( SEQuestion* _pQuestion )
{
	const TASKDIALOG_BUTTON button{ SETOUCHBAR_GO, _pQuestion->m_wszButton };
	TASKDIALOGCONFIG config{};
	config.cbSize = sizeof( config );
	config.hInstance = GetModuleHandleW( nullptr );
	config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | ( _pQuestion->m_bChecked ? TDF_VERIFICATION_FLAG_CHECKED : 0 );
	config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
	config.pszWindowTitle = SETOUCHBAR_TITLE;
	config.pszMainIcon = MAKEINTRESOURCEW( 1 );
	config.pszMainInstruction = _pQuestion->m_wszHeading;
	config.pszContent = _pQuestion->m_wszText;
	config.cButtons = 1;
	config.pButtons = &button;
	config.nDefaultButton = SETOUCHBAR_GO;
	config.pszVerificationText = _pQuestion->m_wszCheck;
	int pressed = 0;
	BOOL checked = FALSE;
	TaskDialogIndirect( &config, &pressed, nullptr, &checked );
	_pQuestion->m_bChecked = checked != FALSE;
	return pressed == SETOUCHBAR_GO;
}

void Tell( const wchar_t* _wszHeading, const std::wstring& _Text, bool _bProblem )
{
	TaskDialog( nullptr, GetModuleHandleW( nullptr ), SETOUCHBAR_TITLE, _wszHeading, _Text.c_str(), TDCBF_OK_BUTTON,
	            _bProblem ? TD_ERROR_ICON : MAKEINTRESOURCEW( 1 ), nullptr );
}

// Runs this program again as administrator, which asks the user, and waits.
DWORD RunElevated( const wchar_t* _wszArgument )
{
	const std::wstring program = SEInstallation::OwnPath();
	SHELLEXECUTEINFOW info{};
	info.cbSize = sizeof( info );
	info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
	info.lpVerb = L"runas";
	info.lpFile = program.c_str();
	info.lpParameters = _wszArgument;
	info.nShow = SW_SHOWNORMAL;
	if ( !ShellExecuteExW( &info ) )
	{
		return GetLastError();
	}
	WaitForSingleObject( info.hProcess, INFINITE );
	DWORD code = ERROR_GEN_FAILURE;
	GetExitCodeProcess( info.hProcess, &code );
	CloseHandle( info.hProcess );
	return code;
}

std::wstring Explain( DWORD _dwError )
{
	if ( _dwError == ERROR_BUSY )
	{
		return L"SE TouchBar is busy. Finish what is open in its windows, such as Customize, and try again.";
	}
	if ( _dwError == ERROR_SERVICE_NOT_ACTIVE )
	{
		return L"Windows' Task Scheduler did not respond. Restart Windows and try again.";
	}
	wchar_t text[400] = L"";
	FormatMessageW( FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, _dwError, 0, text, 400, nullptr );
	return std::wstring( text ) + L"\nIf SE TouchBar is open for someone else on this computer, close it there and try again.";
}

bool OpenApp( const wchar_t* _wszArguments )
{
	const std::wstring path = SEInstallation::AppPath();
	return reinterpret_cast<INT_PTR>( ShellExecuteW( nullptr, L"open", path.c_str(), _wszArguments, nullptr, SW_SHOWNORMAL ) ) > 32;
}

bool StartsAtSignIn()
{
	return RegGetValueW( HKEY_CURRENT_USER, SETOUCHBAR_RUN_KEY, SETOUCHBAR_RUN_VALUE, RRF_RT_REG_SZ, nullptr, nullptr, nullptr ) == ERROR_SUCCESS;
}

// To the recycle bin, so that looks somebody made can still be saved.
void RemoveSettings()
{
	wchar_t folder[MAX_PATH + 20] = L"";
	SHGetFolderPathW( nullptr, CSIDL_APPDATA, nullptr, 0, folder );
	std::wstring list = std::wstring( folder ) + L"\\SETouchBar";
	if ( GetFileAttributesW( list.c_str() ) != INVALID_FILE_ATTRIBUTES )
	{
		list += L'\0'; // a list of paths, ended by an empty one
		SHFILEOPSTRUCTW operation{};
		operation.wFunc = FO_DELETE;
		operation.pFrom = list.c_str();
		operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
		SHFileOperationW( &operation );
	}
	RegDeleteTreeW( HKEY_CURRENT_USER, L"Software\\SETouchBar" );
}

} // namespace

int SEInstallerDialogs::Install()
{
	const bool update = SEInstallation::IsInstalled();
	SEQuestion question;
	question.m_wszHeading = update ? L"Update SE TouchBar?" : L"Install SE TouchBar?";
	question.m_wszText = L"Themes for Windows that move to your music: animated keys, a border around the screen, and Windows itself in 26 looks. On "
	                     L"a MacBook, the Touch Bar too.\n\n"
	                     L"Windows asks for permission once. After that, on a Mac with a Touch Bar, the app can turn the bar on without asking.";
	question.m_wszButton = update ? L"Update" : L"Install";
	question.m_wszCheck = L"Start when I sign in to Windows";
	question.m_bChecked = !update || StartsAtSignIn();
	if ( !Ask( &question ) )
	{
		return 1;
	}
	const DWORD error = RunElevated( L"--install" );
	if ( error == ERROR_CANCELLED )
	{
		return 1;
	}
	if ( error )
	{
		if ( update )
		{
			OpenApp( L"--tray" ); // it was closed to be replaced
		}
		Tell( L"SE TouchBar could not be installed", Explain( error ), true );
		return 1;
	}
	return OpenApp( question.m_bChecked ? L"--start-at-sign-in=1" : L"--start-at-sign-in=0" ) ? 0 : 1;
}

int SEInstallerDialogs::Remove()
{
	SEQuestion question;
	question.m_wszHeading = L"Remove SE TouchBar?";
	question.m_wszText = L"If the app has turned on a Touch Bar, the bar stays dark, without Esc or function keys, until you restart Windows. "
	                     L"Then its normal keys return.";
	question.m_wszButton = L"Remove";
	question.m_wszCheck = L"Also delete my looks and settings";
	if ( !Ask( &question ) )
	{
		return 1;
	}
	const DWORD error = RunElevated( L"--remove" );
	if ( error == ERROR_CANCELLED )
	{
		return 1;
	}
	if ( error )
	{
		Tell( L"SE TouchBar could not be removed", Explain( error ), true );
		return 1;
	}
	RegDeleteKeyValueW( HKEY_CURRENT_USER, SETOUCHBAR_RUN_KEY, SETOUCHBAR_RUN_VALUE );
	if ( question.m_bChecked )
	{
		RemoveSettings();
	}
	Tell( L"SE TouchBar is removed", L"If your Touch Bar is dark, restart Windows to bring back its normal keys.", false );
	return 0;
}
