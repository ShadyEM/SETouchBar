// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <windows.h>

#include <Modes/SEBuiltInModes.h>
#include <Text/Windows/SEUnicode.h>

std::string_view SEBuiltInModes::Find( const std::string& _Id )
{
	HRSRC found = FindResourceW( nullptr, SEUnicode::Wide( _Id ).c_str(), L"MODE" );
	if ( !found )
	{
		return {};
	}
	HGLOBAL loaded = LoadResource( nullptr, found );
	return { static_cast<const char*>( LockResource( loaded ) ), SizeofResource( nullptr, found ) };
}
