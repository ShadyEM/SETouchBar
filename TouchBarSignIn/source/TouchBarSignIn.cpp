// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <string>

#include <windows.h>

#include <SESignInKeys.h>
#include <SESignInService.h>

// touchbar-signin - letter keys on the Touch Bar while Windows asks for a password.
//   install, remove   add or take away the service, as administrator
//   pause, resume     stop and start it, for the installer
//   service, keys     how Windows and the service open this program

int WINAPI wWinMain( HINSTANCE, HINSTANCE, PWSTR _Arguments, int )
{
	const struct
	{
		const wchar_t* m_wszName;
		int ( *m_fnRun )();
	} commands[] = {
		{ L"install", SESignInService::Install }, { L"remove", SESignInService::Remove }, { L"pause", SESignInService::Pause },
		{ L"resume", SESignInService::Resume },   { L"service", SESignInService::Run },   { L"keys", SESignInKeys::Run },
	};

	for ( const auto& command : commands )
	{
		if ( std::wstring( _Arguments ) == command.m_wszName )
		{
			return command.m_fnRun();
		}
	}
	return ERROR_INVALID_PARAMETER;
}
