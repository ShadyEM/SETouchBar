// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <thread>
#include <vector>

#include <windows.h>
#include <TouchBar/SETouchBar.h>
#include <mmsystem.h>

#include <SERenderText.h>

// touchbar-marquee ["text"] - scroll rainbow text across the Touch Bar.
// Runs until Ctrl+C.

namespace
{

std::atomic<bool> running{ true };

BOOL WINAPI OnCtrlC( DWORD )
{
	running = false;
	return TRUE;
}

SEColor Rainbow( double _dTurn )
{
	const auto channel = [_dTurn]( double _dOffset )
	{
		const double wave = std::cos( ( _dTurn + _dOffset ) * 2 * 3.14159265358979 );
		return static_cast<std::uint8_t>( std::lround( 127.5 + 127.5 * wave ) );
	};
	return { channel( 0 ), channel( -1.0 / 3 ), channel( 1.0 / 3 ) };
}

} // namespace

int wmain( int _iArgc, wchar_t** _pwszArgv )
{
	const wchar_t* text = _iArgc > 1 ? _pwszArgv[1] : L"Sorry Apple, we can use the touchbar on windows now.";
	const double pixelsPerSecond = 300;
	const double colorTurnsPerSecond = 0.4;
	const int rainbowWidth = 900; // pixels per full run of colors

	try
	{
		SETouchBar bar;
		const int width = bar.Width(), height = bar.Height();
		const SEMask mask = RenderText( text, height, height * 7 / 10 );
		const int loop = width + mask.m_iWidth; // enters at the right, leaves at the left
		std::vector<SEColor> pixels( static_cast<std::size_t>( width ) * height );

		SetConsoleCtrlHandler( OnCtrlC, TRUE );
		std::printf( "Scrolling. Press Ctrl+C to stop.\n" );
		timeBeginPeriod( 1 ); // precise sleeps, for smooth motion

		using Clock = std::chrono::steady_clock;
		const auto start = Clock::now();
		auto next = start;
		while ( running )
		{
			const double t = std::chrono::duration<double>( Clock::now() - start ).count();
			const int left = width - static_cast<int>( std::fmod( t * pixelsPerSecond, loop ) );
			for ( int x = 0; x < width; ++x )
			{
				const int column = x - left;
				const bool inside = column >= 0 && column < mask.m_iWidth;
				const auto color = Rainbow( static_cast<double>( x ) / rainbowWidth + t * colorTurnsPerSecond );
				for ( int y = 0; y < height; ++y )
				{
					const int a = inside ? mask.m_Coverage[static_cast<std::size_t>( y ) * mask.m_iWidth + column] : 0;
					pixels[static_cast<std::size_t>( y ) * width + x] = { static_cast<std::uint8_t>( color.m_R * a / 255 ),
						                                                  static_cast<std::uint8_t>( color.m_G * a / 255 ),
						                                                  static_cast<std::uint8_t>( color.m_B * a / 255 ) };
				}
			}
			bar.Draw( pixels.data(), 0, 0, width, height );

			next += std::chrono::microseconds( 16667 ); // 60 frames per second
			if ( next < Clock::now() )
			{
				next = Clock::now();
			}
			std::this_thread::sleep_until( next );
		}
		timeEndPeriod( 1 );
		bar.Clear( SEColor() );
	}
	catch ( const SETouchBarError& e )
	{
		std::fprintf( stderr, "error: %s\n", e.what() );
		return 1;
	}
}
