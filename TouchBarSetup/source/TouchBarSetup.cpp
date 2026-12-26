// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <cstdio>
#include <string>

#include <windows.h>

#include <SETouchBarSetup.h>

int wmain( int _iArgc, wchar_t** _pwszArgv )
{
	const std::wstring command = _iArgc >= 2 ? _pwszArgv[1] : L"";
	// For the app: report problems in a message box instead of on the console.
	const bool gui = _iArgc == 3 && std::wstring( _pwszArgv[2] ) == L"--gui";
	if ( ( _iArgc != 2 && !gui ) || ( command != L"start" && command != L"stop" && command != L"status" ) )
	{
		std::fprintf( stderr, "usage: touchbar-setup start | stop | status\n\n"
		                      "start   switch to display mode: the bar shows only what programs draw\n"
		                      "stop    turn display mode off; the built-in keys light up after a restart\n"
		                      "status  show the current mode\n" );
		return 2;
	}
	if ( command != L"status" && !SETouchBarSetup::IsElevated() )
	{
		std::fprintf( stderr, "error: run this from an administrator prompt\n" );
		return 1;
	}
	return SETouchBarSetup::Run( command, gui );
}
