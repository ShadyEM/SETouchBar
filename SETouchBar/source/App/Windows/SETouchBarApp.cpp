// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <windows.h>
#include <objbase.h>

#include <App/Windows/SEAppProcess.h>
#include <App/Windows/SEMainWindow.h>
#include <App/Windows/SEWindowsLook.h>

// SE TouchBar: draws colorful keys on the Touch Bar of Intel MacBooks, and on a
// strip on the screen of any computer.
//   --tray         opens without showing the window
//   --screen-only  leaves the Touch Bar alone
//   --at-sign-in   how Windows opens it at sign-in: in the tray, and turned on
//   --restore-windows  takes the look off Windows, for the installer, and ends
//   --start-at-sign-in=1 or 0  what the installer was told about that

#pragma comment( linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' "                                              \
                         "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"" )

int WINAPI wWinMain( HINSTANCE _Instance, HINSTANCE, PWSTR _Arguments, int )
{
	if ( wcsncmp( _Arguments, L"--guard ", 8 ) == 0 )
	{
		return SEAppProcess::Guard( wcstoul( _Arguments + 8, nullptr, 10 ) );
	}
	if ( wcsncmp( _Arguments, L"--restore-windows", 17 ) == 0 ) // some programs add a space
	{
		const HRESULT com = CoInitializeEx( nullptr, COINIT_APARTMENTTHREADED );
		SEWindowsLook::Restore();
		if ( const HWND app = FindWindowW( SEMainWindow::WindowClass, nullptr ) ) // its checkbox shows the look
		{
			PostMessageW( app, RegisterWindowMessageW( SEMainWindow::WindowsLookMessage ), 0, 0 );
		}
		if ( SUCCEEDED( com ) )
		{
			CoUninitialize();
		}
		return 0;
	}
	CreateMutexW( nullptr, FALSE, SEMainWindow::WindowClass );
	if ( GetLastError() == ERROR_ALREADY_EXISTS )
	{
		// bring up the one that is running
		if ( HWND other = FindWindowW( SEMainWindow::WindowClass, nullptr ) )
		{
			ShowWindow( other, SW_SHOWNORMAL );
			SetForegroundWindow( other );
		}
		return 0;
	}
	SetProcessDpiAwarenessContext( DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 );
	if ( wcsstr( _Arguments, L"--start-at-sign-in=" ) )
	{
		SEAppProcess::SetStartsAtSignIn( wcsstr( _Arguments, L"--start-at-sign-in=1" ) != nullptr );
	}
	SEMainWindow app( wcsstr( _Arguments, L"--screen-only" ) != nullptr );
	return app.Run( _Instance, wcsstr( _Arguments, L"--tray" ) != nullptr, wcsstr( _Arguments, L"--at-sign-in" ) != nullptr );
}
