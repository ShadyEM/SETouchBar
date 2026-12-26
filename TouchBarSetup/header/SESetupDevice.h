// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>
#include <vector>

#include <windows.h>
#include <setupapi.h>

/// One device, held in its own device information set.
class SESetupDevice
{
public:
	explicit SESetupDevice( const std::wstring& _Id );

	~SESetupDevice() { SetupDiDestroyDeviceInfoList( m_Set ); }

	SESetupDevice( const SESetupDevice& ) = delete;
	SESetupDevice& operator=( const SESetupDevice& ) = delete;

	/// Throws with what failed and the last Windows error.
	static void Check( bool _bOk, const char* _szWhat );

	std::wstring Service();

	/// The device's hardware key ("Device Parameters").
	HKEY OpenKey( REGSAM _Access );

	void SetValue( const wchar_t* _wszName, DWORD _dwType, const void* _pValue, DWORD _dwSize );

	void DeleteValue( const wchar_t* _wszName );

	bool HasValue( const wchar_t* _wszName );

	/// Lower filter drivers, as a list of strings ended by an empty one.
	std::vector<std::wstring> LowerFilters();

	void SetLowerFilters( const std::vector<std::wstring>& _Filters );

	/// Returns true if Windows needs a reboot to finish.
	bool Restart();

	/// Installs Windows' own "WinUsb Device" driver, as Device Manager's
	/// "Let me pick from a list" would. Returns true if a reboot is needed.
	bool InstallWinUsb();

	/// Forgets the device and its driver choice, so that Windows sets it up from
	/// scratch when it next appears.
	void Uninstall();

	bool IsWorking();

	const std::wstring m_Id;

private:
	SP_DEVINSTALL_PARAMS_W InstallParams();

	HDEVINFO m_Set;
	SP_DEVINFO_DATA m_Data{};
};
