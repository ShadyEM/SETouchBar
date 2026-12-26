// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <string>
#include <vector>

#include <Modes/SEBuiltInModes.h>

namespace
{

struct SEModeFile
{
	const char* m_szId;
	std::vector<unsigned char> m_Bytes;
};

// The files of data/modes, put in by Linux.cmake.
const SEModeFile SETOUCHBAR_MODE_FILES[] = {
#include <SEModeFiles.inc>
};

} // namespace

std::string_view SEBuiltInModes::Find( const std::string& _Id )
{
	for ( const SEModeFile& file : SETOUCHBAR_MODE_FILES )
	{
		if ( _Id == file.m_szId )
		{
			return { reinterpret_cast<const char*>( file.m_Bytes.data() ), file.m_Bytes.size() };
		}
	}
	return {};
}
