// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <map>
#include <vector>

#include <windows.h>
#include <TouchBar/SETouchBar.h>

// touchbar-buttons - Esc, media and volume buttons on the Touch Bar, in the
// spirit of the ZX Spectrum. Runs until Ctrl+C.

namespace
{

const SEColor SETOUCHBAR_BLACK{ 0, 0, 0 }, SETOUCHBAR_BLUE{ 0, 0, 255 }, SETOUCHBAR_RED{ 255, 0, 0 }, SETOUCHBAR_MAGENTA{ 255, 0, 255 },
    SETOUCHBAR_GREEN{ 0, 255, 0 }, SETOUCHBAR_CYAN{ 0, 255, 255 }, SETOUCHBAR_YELLOW{ 255, 255, 0 }, SETOUCHBAR_WHITE{ 255, 255, 255 };
const SEColor SETOUCHBAR_RAINBOW[] = { SETOUCHBAR_RED, SETOUCHBAR_YELLOW, SETOUCHBAR_GREEN, SETOUCHBAR_CYAN };

struct SEButton
{
	const char* m_szLabel;
	WORD m_wKey;
	SEColor m_Ink;
};

const SEButton SETOUCHBAR_BUTTONS[] = {
	{ "ESC", VK_ESCAPE, SETOUCHBAR_RED },
	{ "PREV", VK_MEDIA_PREV_TRACK, SETOUCHBAR_MAGENTA },
	{ "PLAY", VK_MEDIA_PLAY_PAUSE, SETOUCHBAR_GREEN },
	{ "NEXT", VK_MEDIA_NEXT_TRACK, SETOUCHBAR_MAGENTA },
	{ "MUTE", VK_VOLUME_MUTE, SETOUCHBAR_YELLOW },
	{ "VOL-", VK_VOLUME_DOWN, SETOUCHBAR_CYAN },
	{ "VOL+", VK_VOLUME_UP, SETOUCHBAR_CYAN },
};
const int SETOUCHBAR_COUNT = static_cast<int>( sizeof( SETOUCHBAR_BUTTONS ) / sizeof( SETOUCHBAR_BUTTONS[0] ) );

// 8 pixels wide, 7 tall; the highest bit is the leftmost pixel.
struct SEGlyph
{
	char m_cLetter;
	std::uint8_t m_aRows[7];
};

const SEGlyph SETOUCHBAR_FONT[] = {
	{ 'A', { 0x3c, 0x42, 0x42, 0x7e, 0x42, 0x42, 0x42 } }, { 'C', { 0x3c, 0x42, 0x40, 0x40, 0x40, 0x42, 0x3c } },
	{ 'E', { 0x7e, 0x40, 0x40, 0x7c, 0x40, 0x40, 0x7e } }, { 'L', { 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x7e } },
	{ 'M', { 0x42, 0x66, 0x5a, 0x42, 0x42, 0x42, 0x42 } }, { 'N', { 0x42, 0x62, 0x52, 0x4a, 0x46, 0x42, 0x42 } },
	{ 'O', { 0x3c, 0x42, 0x42, 0x42, 0x42, 0x42, 0x3c } }, { 'P', { 0x7c, 0x42, 0x42, 0x7c, 0x40, 0x40, 0x40 } },
	{ 'R', { 0x7c, 0x42, 0x42, 0x7c, 0x48, 0x44, 0x42 } }, { 'S', { 0x3c, 0x42, 0x40, 0x3c, 0x02, 0x42, 0x3c } },
	{ 'T', { 0x7e, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18 } }, { 'U', { 0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x3c } },
	{ 'V', { 0x42, 0x42, 0x42, 0x42, 0x42, 0x24, 0x18 } }, { 'X', { 0x42, 0x24, 0x18, 0x18, 0x18, 0x24, 0x42 } },
	{ 'Y', { 0x42, 0x42, 0x24, 0x18, 0x18, 0x18, 0x18 } }, { '-', { 0x00, 0x00, 0x00, 0x7e, 0x00, 0x00, 0x00 } },
	{ '+', { 0x00, 0x18, 0x18, 0x7e, 0x18, 0x18, 0x00 } },
};

bool GlyphPixel( char _cLetter, int _iX, int _iY )
{
	for ( const SEGlyph& glyph : SETOUCHBAR_FONT )
	{
		if ( glyph.m_cLetter == _cLetter )
		{
			return ( glyph.m_aRows[_iY] >> ( 7 - _iX ) ) & 1;
		}
	}
	return false;
}

const int SETOUCHBAR_FRAMES_PER_SECOND = 50; // like the original
const int SETOUCHBAR_INTRO_FRAMES = 90;
const int SETOUCHBAR_FLASH_FRAMES = 48; // after a press
const int SETOUCHBAR_SCALE = 4;         // one chunky pixel is 4x4 real ones

// Draws in chunky pixels: 542x15 on a 2170x60 bar.
class SEBarScreen
{
public:
	SEBarScreen( int _iBarWidth, int _iBarHeight )
	    : m_iBarWidth( _iBarWidth ), m_iBarHeight( _iBarHeight ), m_iWidth( ( _iBarWidth + SETOUCHBAR_SCALE - 1 ) / SETOUCHBAR_SCALE ),
	      m_iHeight( ( _iBarHeight + SETOUCHBAR_SCALE - 1 ) / SETOUCHBAR_SCALE ), m_iSlot( m_iWidth / SETOUCHBAR_COUNT ),
	      m_Chunky( static_cast<std::size_t>( m_iWidth ) * m_iHeight ), m_Pixels( static_cast<std::size_t>( _iBarWidth ) * _iBarHeight )
	{
	}

	int ButtonAt( int _iBarX ) const
	{
		const int index = _iBarX / SETOUCHBAR_SCALE / m_iSlot;
		return index < SETOUCHBAR_COUNT ? index : SETOUCHBAR_COUNT - 1;
	}

	// _bHeld: which buttons are down. _iFlashUntil: frame until which each flashes.
	const SEColor* Render( int _iFrame, const bool ( &_bHeld )[SETOUCHBAR_COUNT], const int ( &_iFlashUntil )[SETOUCHBAR_COUNT] )
	{
		const bool loading = _iFrame < SETOUCHBAR_INTRO_FRAMES;
		for ( int x = 0; x < m_iWidth; ++x )
		{
			const int button = x / m_iSlot < SETOUCHBAR_COUNT ? x / m_iSlot : SETOUCHBAR_COUNT - 1;
			const bool active = _bHeld[button] || _iFrame < _iFlashUntil[button];
			const SEColor edge = loading  ? LoadingStripe( x, _iFrame, _iFrame < SETOUCHBAR_INTRO_FRAMES / 3 )
			                     : active ? LoadingStripe( x, _iFrame, false )
			                              : SETOUCHBAR_RAINBOW[( ( x + _iFrame / 2 ) / 12 ) % 4];
			for ( int y = 0; y < m_iHeight; ++y )
			{
				At( x, y ) = y < SETOUCHBAR_BORDER || y >= m_iHeight - SETOUCHBAR_BORDER ? edge : SETOUCHBAR_BLACK;
			}
		}
		// While "loading", the buttons appear one after another.
		const int visible =
		    loading ? ( _iFrame - SETOUCHBAR_INTRO_FRAMES / 3 ) * ( SETOUCHBAR_COUNT + 1 ) / SETOUCHBAR_INTRO_FRAMES * 3 / 2 : SETOUCHBAR_COUNT;
		for ( int i = 0; i < SETOUCHBAR_COUNT && i < visible; ++i )
		{
			DrawButton( i, _iFrame, _bHeld[i], _iFrame < _iFlashUntil[i] );
		}

		for ( int y = 0; y < m_iBarHeight; ++y )
		{
			for ( int x = 0; x < m_iBarWidth; ++x )
			{
				m_Pixels[static_cast<std::size_t>( y ) * m_iBarWidth + x] = At( x / SETOUCHBAR_SCALE, y / SETOUCHBAR_SCALE );
			}
		}
		return m_Pixels.data();
	}

private:
	static const int SETOUCHBAR_BORDER = 2;

	SEColor& At( int _iX, int _iY ) { return m_Chunky[static_cast<std::size_t>( _iY ) * m_iWidth + _iX]; }

	// The tape loading border: steady red and cyan bands for the lead-in tone,
	// then ragged blue and yellow ones for the data.
	static SEColor LoadingStripe( int _iX, int _iFrame, bool _bLeadIn )
	{
		if ( _bLeadIn )
		{
			return ( ( _iX + _iFrame * 2 ) / 10 ) % 2 ? SETOUCHBAR_RED : SETOUCHBAR_CYAN;
		}
		const std::uint32_t band = static_cast<std::uint32_t>( ( _iX + _iFrame * 3 ) / 4 );
		return ( ( band * 2654435761u ) >> 30 ) & 1 ? SETOUCHBAR_BLUE : SETOUCHBAR_YELLOW;
	}

	void DrawButton( int _iIndex, int _iFrame, bool _bHeld, bool _bFlashing )
	{
		const SEButton& button = SETOUCHBAR_BUTTONS[_iIndex];
		const int left = _iIndex * m_iSlot, top = SETOUCHBAR_BORDER, bottom = m_iHeight - SETOUCHBAR_BORDER;
		const int slant = bottom - top, stripe = 3;
		const int faceWidth = m_iSlot - slant - 4 * stripe; // the rest is the rainbow

		// Held shows inverted; just pressed swaps ink and paper, like FLASH 1.
		const bool inverted = _bHeld || ( _bFlashing && ( _iFrame / 8 ) % 2 == 0 );
		const SEColor paper = inverted ? button.m_Ink : SETOUCHBAR_BLACK;
		const SEColor ink = inverted ? SETOUCHBAR_BLACK : button.m_Ink;

		int length = 0;
		while ( button.m_szLabel[length] )
		{
			++length;
		}
		const int textLeft = left + ( faceWidth + slant / 2 - length * 8 ) / 2 + 1;
		const int textTop = top + ( bottom - top - 7 ) / 2;
		const int glint = ( _iFrame * 4 ) % ( m_iWidth * 2 ); // a white sweep now and then

		for ( int y = top; y < bottom; ++y )
		{
			const int edge = left + faceWidth + ( bottom - 1 - y ); // leans like a slash
			for ( int x = _iIndex == 0 ? left : left + ( bottom - 1 - y ); x < edge; ++x )
			{
				At( x, y ) = paper;
			}
			for ( int s = 0; s < 4 * stripe; ++s )
			{
				if ( edge + s < m_iWidth )
				{
					At( edge + s, y ) = SETOUCHBAR_RAINBOW[s / stripe];
				}
			}

			const int row = y - textTop;
			if ( row < 0 || row >= 7 )
			{
				continue;
			}
			for ( int x = 0; x < length * 8; ++x )
			{
				if ( !GlyphPixel( button.m_szLabel[x / 8], x % 8, row ) )
				{
					continue;
				}
				const int column = textLeft + x;
				const int distance = column + ( bottom - y ) - glint;
				const bool shining = !inverted && distance >= 0 && distance < 8;
				At( column, y ) = shining ? SETOUCHBAR_WHITE : ink;
			}
		}
	}

	const int m_iBarWidth, m_iBarHeight, m_iWidth, m_iHeight, m_iSlot;
	std::vector<SEColor> m_Chunky, m_Pixels;
};

void Press( WORD _wKey )
{
	INPUT input[2]{};
	input[0].type = input[1].type = INPUT_KEYBOARD;
	input[0].ki.wVk = input[1].ki.wVk = _wKey;
	input[1].ki.dwFlags = KEYEVENTF_KEYUP;
	SendInput( 2, input, sizeof( INPUT ) );
}

std::atomic<bool> running{ true };

BOOL WINAPI OnCtrlC( DWORD )
{
	running = false;
	return TRUE;
}

} // namespace

int main()
{
	try
	{
		SETouchBar bar;
		SEBarScreen screen( bar.Width(), bar.Height() );
		SetConsoleCtrlHandler( OnCtrlC, TRUE );
		std::printf( "Touch the buttons. Press Ctrl+C to stop.\n" );

		std::map<int, int> fingers; // finger -> button it went down on
		int flashUntil[SETOUCHBAR_COUNT]{};
		using Clock = std::chrono::steady_clock;
		const auto start = Clock::now();
		int frame = 0;
		while ( running )
		{
			bool held[SETOUCHBAR_COUNT]{};
			for ( const auto& finger : fingers )
			{
				held[finger.second] = true;
			}
			bar.Draw( screen.Render( frame, held, flashUntil ), 0, 0, bar.Width(), bar.Height() );

			// Handle touches until the next frame is due.
			const auto next = start + std::chrono::milliseconds( ( frame + 1 ) * 1000LL / SETOUCHBAR_FRAMES_PER_SECOND );
			for ( ;; )
			{
				const auto left = std::chrono::duration_cast<std::chrono::milliseconds>( next - Clock::now() );
				SETouch touch;
				if ( !bar.NextTouch( touch, static_cast<int>( left.count() ) ) )
				{
					break;
				}
				if ( touch.m_Kind == SETouch::Down )
				{
					fingers[touch.m_iFinger] = screen.ButtonAt( touch.m_iX );
				}
				else if ( touch.m_Kind == SETouch::Up && fingers.count( touch.m_iFinger ) )
				{
					const int button = fingers[touch.m_iFinger];
					fingers.erase( touch.m_iFinger );
					// Sliding off a button before lifting cancels it.
					if ( screen.ButtonAt( touch.m_iX ) == button )
					{
						Press( SETOUCHBAR_BUTTONS[button].m_wKey );
						flashUntil[button] = frame + SETOUCHBAR_FLASH_FRAMES;
					}
				}
			}
			// Go by the clock, so a slow frame does not slow the animation.
			const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>( Clock::now() - start );
			frame = static_cast<int>( elapsed.count() * SETOUCHBAR_FRAMES_PER_SECOND / 1000 );
		}
		bar.Clear( SEColor() );
	}
	catch ( const SETouchBarError& e )
	{
		std::fprintf( stderr, "error: %s\n", e.what() );
		return 1;
	}
}
