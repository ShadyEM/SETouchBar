// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <windows.h>
#include <TouchBar/SETouchBar.h>

// touchbar-clear [RRGGBB] - fill the Touch Bar with a color (default: black).

int main( int argc, char** argv )
{
	const char* hex = argc > 1 ? argv[1] : "000000";
	if ( argc > 2 || std::strlen( hex ) != 6 || std::strspn( hex, "0123456789abcdefABCDEF" ) != 6 )
	{
		std::fprintf( stderr, "usage: touchbar-clear [RRGGBB]\n" );
		return 2;
	}
	const unsigned long rgb = std::strtoul( hex, nullptr, 16 );

	try
	{
		SETouchBar bar;
		bar.Clear( { static_cast<std::uint8_t>( rgb >> 16 ), static_cast<std::uint8_t>( rgb >> 8 ), static_cast<std::uint8_t>( rgb ) } );
		std::printf( "Filled %dx%d with #%06lX\n", bar.Width(), bar.Height(), rgb );
	}
	catch ( const SETouchBarError& e )
	{
		std::fprintf( stderr, "error: %s\n", e.what() );
		return 1;
	}
}
