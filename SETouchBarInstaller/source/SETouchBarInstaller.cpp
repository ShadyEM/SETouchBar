// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <cwchar>

#include <windows.h>
#include <objbase.h>

#include <SEInstallation.h>
#include <SEInstallerDialogs.h>

// Installs SE TouchBar. The copy of this program in the app's folder removes it.
//   --install, --remove  do the work without questions, as administrator

#pragma comment( linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' "                                              \
                         "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"" )

int WINAPI wWinMain( HINSTANCE, HINSTANCE, PWSTR _Arguments, int )
{
	SetProcessDpiAwarenessContext( DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 );
	if ( FAILED( CoInitializeEx( nullptr, COINIT_APARTMENTTHREADED ) ) )
	{
		return 1;
	}
	if ( wcscmp( _Arguments, L"--install" ) == 0 )
	{
		return static_cast<int>( SEInstallation::Install() );
	}
	if ( wcscmp( _Arguments, L"--remove" ) == 0 )
	{
		return static_cast<int>( SEInstallation::Remove() );
	}
	const std::wstring folder = SEInstallation::Folder();
	const bool installed = _wcsnicmp( SEInstallation::OwnPath().c_str(), folder.c_str(), folder.size() ) == 0;
	return installed ? SEInstallerDialogs::Remove() : SEInstallerDialogs::Install();
}
