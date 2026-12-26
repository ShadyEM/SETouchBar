// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <Bar/SEBarKeys.h>

namespace
{

SEBarKey ShiftKey( bool _bShift )
{
	return { { SEIcon::Shift, _bShift ? SEInk::Green : SEInk::White }, SEBarKey::Shift, {} };
}

SEBarKey TypingKey( const std::string& _Label, eSEKeyCode _Key, bool _bShift )
{
	SEBarKey key{ { _Label, _bShift ? SEInk::Green : SEInk::Cyan }, SEBarKey::Press, { _Key } };
	if ( _bShift )
	{
		key.m_Shortcut = { eSEKeyCode::Shift, _Key };
	}
	return key;
}

} // namespace

namespace SEBarKeys
{

SEBarKey PressKey( const std::string& _Label, SEColor _Color, eSEKeyCode _Key )
{
	return { { _Label, _Color }, SEBarKey::Press, { _Key }, _Key == eSEKeyCode::MediaPlay };
}

std::vector<SEBarKey> MediaKeys( bool _bBrightness )
{
	const std::string sun = SEIcon::Sun, speaker = SEIcon::Speaker;
	std::vector<SEBarKey> keys;
	if ( _bBrightness )
	{
		keys.push_back( { { sun + "-", SEInk::Yellow }, SEBarKey::Dimmer, {} } );
		keys.push_back( { { sun + "+", SEInk::Yellow }, SEBarKey::Brighter, {} } );
	}
	for ( const SEBarKey& key : {
	          PressKey( SEIcon::Previous, SEInk::Magenta, eSEKeyCode::MediaPrevious ),
	          PressKey( SEIcon::Play, SEInk::Green, eSEKeyCode::MediaPlay ),
	          PressKey( SEIcon::Next, SEInk::Magenta, eSEKeyCode::MediaNext ),
	          PressKey( speaker + "X", SEInk::Cyan, eSEKeyCode::VolumeMute ),
	          PressKey( speaker + "-", SEInk::Cyan, eSEKeyCode::VolumeDown ),
	          PressKey( speaker + "+", SEInk::Cyan, eSEKeyCode::VolumeUp ),
	      } )
	{
		keys.push_back( key );
	}
	return keys;
}

std::vector<SEBarKey> FunctionKeys()
{
	const SEColor colors[] = { SEInk::Yellow, SEInk::Green, SEInk::Cyan };
	std::vector<SEBarKey> keys;
	for ( int i = 0; i < 12; ++i )
	{
		keys.push_back( PressKey( "F" + std::to_string( i + 1 ), colors[i / 4], static_cast<eSEKeyCode>( static_cast<int>( eSEKeyCode::F1 ) + i ) ) );
	}
	return keys;
}

std::vector<SEBarKey> LetterKeys( bool _bShift )
{
	std::vector<SEBarKey> keys{ ShiftKey( _bShift ) };
	for ( char letter = 'A'; letter <= 'Z'; ++letter )
	{
		const char label = static_cast<char>( _bShift ? letter : letter - 'A' + 'a' );
		keys.push_back( TypingKey( std::string( 1, label ), static_cast<eSEKeyCode>( letter ), _bShift ) );
	}
	keys.push_back( PressKey( SEIcon::Backspace, SEInk::Red, eSEKeyCode::Backspace ) );
	return keys;
}

std::vector<SEBarKey> NumberKeys( bool _bShift )
{
	std::vector<SEBarKey> keys{ ShiftKey( _bShift ) };
	for ( char digit : std::string( "1234567890" ) )
	{
		keys.push_back( TypingKey( std::string( 1, digit ), static_cast<eSEKeyCode>( digit ), _bShift ) );
	}
	keys.push_back( TypingKey( "TAB", eSEKeyCode::Tab, _bShift ) );
	keys.push_back( TypingKey( "SPACE", eSEKeyCode::Space, false ) );
	keys.push_back( TypingKey( "<", eSEKeyCode::Left, _bShift ) );
	keys.push_back( TypingKey( ">", eSEKeyCode::Right, _bShift ) );
	keys.push_back( PressKey( "DEL", SEInk::Red, eSEKeyCode::Delete ) );
	keys.push_back( PressKey( SEIcon::Backspace, SEInk::Red, eSEKeyCode::Backspace ) );
	keys.push_back( PressKey( "ENTER", SEInk::Green, eSEKeyCode::Enter ) );
	return keys;
}

} // namespace SEBarKeys
