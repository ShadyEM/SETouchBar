// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cctype>

#include <Bar/SEBarScreen.h>

namespace
{

const int SETOUCHBAR_FLASH_FRAMES = 32;
const int SETOUCHBAR_REVEAL_FRAMES = 14; // a new set of keys wipes in
const int SETOUCHBAR_ANNOUNCE_FRAMES = 50;
const int SETOUCHBAR_TICKER_WIDTH = 320;     // at least
const std::size_t SETOUCHBAR_MANY_KEYS = 18; // more than this is a page of letters
const int SETOUCHBAR_STEP = 4;               // widths are multiples of this, for the blocky modes

std::string TitleCase( std::string _Text )
{
	bool first = true;
	for ( char& c : _Text )
	{
		const unsigned char letter = static_cast<unsigned char>( c );
		if ( !first )
		{
			c = static_cast<char>( std::tolower( letter ) );
		}
		first = !std::isalpha( letter );
	}
	return _Text;
}

} // namespace

SETextPicture SEBarScreen::Picture( const SEFace& _Face ) const
{
	return m_Style->RenderText( m_Style->m_bTitleCase && !_Face.m_bTicker ? TitleCase( _Face.m_Label ) : _Face.m_Label );
}

void SEBarScreen::SetMode( std::shared_ptr<const SEModeStyle> _Style, bool _bAnnounce, int _iFrame )
{
	m_Style = std::move( _Style );
	m_Slots.clear();
	m_Name = m_Style->RenderText( m_Style->m_Name );
	m_iAnnounceUntil = _bAnnounce ? _iFrame + SETOUCHBAR_ANNOUNCE_FRAMES : _iFrame;
}

std::vector<int> SEBarScreen::SetFaces( const std::vector<SEFace>& _Faces, int _iKeepLast, int _iFrame, bool _bWipeIn )
{
	const int total = static_cast<int>( _Faces.size() );
	int margin = total > 10 ? m_Style->m_iTightMargin : total > 8 ? ( m_Style->m_iMargin + m_Style->m_iTightMargin ) / 2 : m_Style->m_iMargin;

	const bool tight = _Faces.size() > SETOUCHBAR_MANY_KEYS;
	std::vector<SETextPicture> texts( total );
	std::vector<int> widths( total );
	int written = 0;
	for ( int i = 0; i < total; ++i )
	{
		texts[i] = Picture( _Faces[i] );
		widths[i] = texts[i].m_iWidth;
		if ( tight && _Faces[i].m_Label.size() == 1 )
		{
			// As wide as its capital, so that keys stay put under the finger with Shift.
			SEFace capital = _Faces[i];
			capital.m_Label[0] = static_cast<char>( std::toupper( static_cast<unsigned char>( capital.m_Label[0] ) ) );
			SEFace small = _Faces[i];
			small.m_Label[0] = static_cast<char>( std::tolower( static_cast<unsigned char>( small.m_Label[0] ) ) );
			widths[i] = std::max( Picture( capital ).m_iWidth, Picture( small ).m_iWidth );
		}
		written += widths[i];
	}
	if ( tight )
	{
		// None may be left out, so they move closer together instead.
		margin = std::clamp( ( m_Canvas.m_iWidth - written ) / total - SETOUCHBAR_STEP, 0, margin );
	}
	std::vector<int> needed( total ), shown( total );
	int used = 0;
	for ( int i = 0; i < total; ++i )
	{
		needed[i] = ( _Faces[i].m_bTicker ? SETOUCHBAR_TICKER_WIDTH : widths[i] ) + margin;
		needed[i] = ( needed[i] + SETOUCHBAR_STEP - 1 ) / SETOUCHBAR_STEP * SETOUCHBAR_STEP;
		used += needed[i];
		shown[i] = i;
	}
	while ( used > m_Canvas.m_iWidth && static_cast<int>( shown.size() ) > _iKeepLast )
	{
		const auto victim = shown.end() - _iKeepLast - 1;
		used -= needed[*victim];
		shown.erase( victim );
	}

	m_Slots.clear();
	const int count = static_cast<int>( shown.size() );
	bool hasTicker = false;
	for ( int i : shown )
	{
		hasTicker |= _Faces[i].m_bTicker;
	}
	const int comfortable = 56;     // extra room per key when a ticker takes the rest
	int across = m_Canvas.m_iWidth; // the room that the keys fill
	if ( m_bTogether )
	{
		const int wanted = used + count * comfortable + ( hasTicker ? SETOUCHBAR_TICKER_WIDTH / 2 : 0 );
		if ( wanted < across * 2 / 3 ) // otherwise they are close enough
		{
			across = wanted / SETOUCHBAR_STEP * SETOUCHBAR_STEP;
		}
	}
	const int begin = ( m_Canvas.m_iWidth - across ) / 2 / SETOUCHBAR_STEP * SETOUCHBAR_STEP;
	const int spare = std::max( 0, across - used );
	const int share = count ? spare / count / SETOUCHBAR_STEP * SETOUCHBAR_STEP : 0;
	const int each = hasTicker ? std::min( share, comfortable ) : share;
	int rest = spare - each * count, left = begin;
	for ( int i : shown )
	{
		int extra = 0;
		if ( hasTicker )
		{
			extra = _Faces[i].m_bTicker ? rest : 0;
		}
		else if ( rest > 0 )
		{
			extra = i == shown.back() ? rest : std::min( rest, SETOUCHBAR_STEP );
		}
		extra = extra == rest && i != shown.back() ? extra / SETOUCHBAR_STEP * SETOUCHBAR_STEP : extra;
		rest -= extra;
		int width = needed[i] + each + extra;
		if ( i == shown.back() )
		{
			width = std::max( width, begin + across - left );
		}
		m_Slots.push_back( { _Faces[i], std::move( texts[i] ), left, width, 0 } );
		left += width;
	}
	m_iShownAt = _bWipeIn ? std::max( _iFrame, m_iAnnounceUntil ) : _iFrame - SETOUCHBAR_REVEAL_FRAMES;
	return shown;
}

void SEBarScreen::SetLabel( int _iPosition, const std::string& _Label )
{
	SEKeySlot& slot = m_Slots[_iPosition];
	if ( slot.m_Face.m_Label == _Label )
	{
		return;
	}
	slot.m_Face.m_Label = _Label;
	slot.m_Text = Picture( slot.m_Face );
}

int SEBarScreen::KeyAt( int _iX ) const
{
	for ( std::size_t i = 0; i < m_Slots.size(); ++i )
	{
		if ( _iX >= m_Slots[i].m_iLeft && _iX < m_Slots[i].m_iLeft + m_Slots[i].m_iWidth )
		{
			return static_cast<int>( i );
		}
	}
	return -1;
}

std::pair<int, int> SEBarScreen::KeysSpan( int _iFrame ) const
{
	if ( _iFrame < m_iAnnounceUntil || m_Slots.empty() ) // the name of the look is all over the bar
	{
		return { 0, m_Canvas.m_iWidth };
	}
	return { m_Slots.front().m_iLeft, m_Slots.back().m_iLeft + m_Slots.back().m_iWidth };
}

void SEBarScreen::Flash( int _iPosition, int _iFrame )
{
	m_Slots[_iPosition].m_iFlashUntil = _iFrame + SETOUCHBAR_FLASH_FRAMES;
}

// Lighter, or darker in looks with light keys, so that it shows in all of them.
void SEBarScreen::Highlight( const SEKeySlot& _Slot )
{
	const int from = std::max( _Slot.m_iLeft, 0 ), to = std::min( _Slot.m_iLeft + _Slot.m_iWidth, m_Canvas.m_iWidth );
	if ( from >= to )
	{
		return;
	}
	long long light = 0;
	for ( int y = 0; y < m_Canvas.m_iHeight; ++y )
	{
		for ( int x = from; x < to; ++x )
		{
			const SEColor c = m_Canvas.At( x, y );
			light += ( c.m_R * 3 + c.m_G * 6 + c.m_B ) / 10;
		}
	}
	const bool bright = light / ( static_cast<long long>( to - from ) * m_Canvas.m_iHeight ) > 150;
	m_Canvas.Rect( from, 0, to - from, m_Canvas.m_iHeight, bright ? SEInk::Black : SEInk::White, bright ? 40 : 60 );
}

const SEColor* SEBarScreen::Render( int _iFrame, const std::set<int>& _Held, const SEMusicFrame* _pMusic, int _iBrightness, int _iHover )
{
	if ( _iBrightness == 0 )
	{
		m_Canvas.Rect( 0, 0, m_Canvas.m_iWidth, m_Canvas.m_iHeight, SEInk::Black, 255 );
		return m_Canvas.m_Pixels.data();
	}
	m_Canvas.Rect( 0, 0, m_Canvas.m_iWidth, m_Canvas.m_iHeight, SEInk::Black, 255 );
	m_Style->DrawLayers( m_Style->m_Background, m_Canvas, _iFrame, _pMusic, nullptr );
	const auto drawKey = [&]( const SEKeyView& _Key )
	{
		m_Style->DrawLayers( m_Style->m_Keys, m_Canvas, _iFrame, _pMusic, &_Key );
	};
	if ( _iFrame < m_iAnnounceUntil )
	{
		drawKey( { 0, 0, m_Canvas.m_iWidth, SEInk::Yellow, &m_Name, false, false, true, 1, false } );
		const int size = 3, top = ( m_Canvas.m_iHeight - SETOUCHBAR_ICON_SIZE * size ) / 2;
		for ( int i = 0; i < SETOUCHBAR_ICON_SIZE * SETOUCHBAR_ICON_SIZE; ++i )
		{
			if ( const std::uint32_t p = m_Style->m_Icon[static_cast<std::size_t>( i )] )
			{
				m_Canvas.Rect( m_Canvas.m_iWidth / 2 - m_Name.m_iWidth / 2 - 100 + i % SETOUCHBAR_ICON_SIZE * size,
				               top + i / SETOUCHBAR_ICON_SIZE * size, size, size,
				               { static_cast<std::uint8_t>( p >> 16 ), static_cast<std::uint8_t>( p >> 8 ), static_cast<std::uint8_t>( p ) }, 255 );
			}
		}
	}
	else
	{
		const int step = _iFrame - m_iShownAt + 1;
		const int begin = m_Slots.empty() ? 0 : m_Slots.front().m_iLeft, end = m_Slots.empty() ? 0 : m_Slots.back().m_iLeft + m_Slots.back().m_iWidth;
		const int visible = step < SETOUCHBAR_REVEAL_FRAMES ? begin + ( end - begin ) * step / SETOUCHBAR_REVEAL_FRAMES : end;
		for ( std::size_t i = 0; i < m_Slots.size(); ++i )
		{
			const SEKeySlot& slot = m_Slots[i];
			if ( slot.m_iLeft >= visible )
			{
				break;
			}
			const bool holding = _Held.count( static_cast<int>( i ) ) != 0, flashing = _iFrame < slot.m_iFlashUntil;
			drawKey(
			    { static_cast<int>( i ), slot.m_iLeft, slot.m_iWidth, slot.m_Face.m_Color, &slot.m_Text, slot.m_Face.m_bTicker,
			      holding || ( flashing && ( _iFrame / 8 ) % 2 == 0 ),
			      holding || flashing || step<SETOUCHBAR_REVEAL_FRAMES, static_cast<int>( m_Slots.size() ), m_Slots.size()> SETOUCHBAR_MANY_KEYS } );
		}
		if ( _iHover >= 0 && _iHover < static_cast<int>( m_Slots.size() ) && !_Held.count( _iHover ) )
		{
			Highlight( m_Slots[static_cast<std::size_t>( _iHover )] );
		}
	}
	m_Style->DrawLayers( m_Style->m_Front, m_Canvas, _iFrame, _pMusic, nullptr );
	if ( _iBrightness < 256 )
	{
		for ( SEColor& c : m_Canvas.m_Pixels )
		{
			c = SEInk::Mix( SEInk::Black, c, _iBrightness * 255 / 256 );
		}
	}
	return m_Canvas.m_Pixels.data();
}
