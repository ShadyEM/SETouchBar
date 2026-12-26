// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <windows.h>

#include <Text/Windows/SEUnicode.h>

namespace SEUnicode
{

std::wstring Wide( const std::string& _Text )
{
	std::wstring out( static_cast<std::size_t>( MultiByteToWideChar( CP_UTF8, 0, _Text.data(), static_cast<int>( _Text.size() ), nullptr, 0 ) ),
	                  L'\0' );
	MultiByteToWideChar( CP_UTF8, 0, _Text.data(), static_cast<int>( _Text.size() ), out.data(), static_cast<int>( out.size() ) );
	return out;
}

std::string Narrow( const std::wstring& _Text )
{
	std::string out(
	    static_cast<std::size_t>( WideCharToMultiByte( CP_UTF8, 0, _Text.data(), static_cast<int>( _Text.size() ), nullptr, 0, nullptr, nullptr ) ),
	    '\0' );
	WideCharToMultiByte( CP_UTF8, 0, _Text.data(), static_cast<int>( _Text.size() ), out.data(), static_cast<int>( out.size() ), nullptr, nullptr );
	return out;
}

} // namespace SEUnicode
