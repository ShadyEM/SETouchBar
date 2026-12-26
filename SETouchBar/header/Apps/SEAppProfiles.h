// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <Bar/SEKeyCode.h>
#include <TouchBar/SEColor.h>

/// Reads apps.ini: which controls to show for which program.
struct SEAppKey
{
	std::string m_Label;
	SEColor m_Color;
	std::vector<eSEKeyCode> m_Shortcut; // pressed in order
	bool m_bNowPlaying = false;
};

using SEAppKeys = std::vector<SEAppKey>;

class SEAppProfiles
{
public:
	explicit SEAppProfiles( std::filesystem::path _Path ) : m_Path( std::move( _Path ) ) {}

	/// Rereads the file if it has changed. Returns true if it did.
	bool Refresh();
	/// The keys for a program such as "chrome.exe", or null. The .exe makes no difference.
	std::shared_ptr<const SEAppKeys> Find( const std::string& _Program ) const;

private:
	void Parse( const std::string& _Text );

	const std::filesystem::path m_Path;
	std::filesystem::file_time_type m_Modified{};
	std::map<std::string, std::shared_ptr<SEAppKeys>> m_Programs; // by ProgramName
};
