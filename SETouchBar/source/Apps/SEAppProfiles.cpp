// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <cctype>
#include <fstream>
#include <iterator>
#include <sstream>

#include <Apps/SEAppProfiles.h>
#include <Bar/SEBarScreen.h>

namespace
{

std::string Trim( const std::string& _S )
{
	const auto from = _S.find_first_not_of( " \t\r\n" ), to = _S.find_last_not_of( " \t\r\n" );
	return from == std::string::npos ? "" : _S.substr( from, to - from + 1 );
}

std::string Lower( std::string _S )
{
	for ( char& c : _S )
	{
		c = static_cast<char>( std::tolower( static_cast<unsigned char>( c ) ) );
	}
	return _S;
}

// In lower case, and without the .exe that only Windows has.
std::string ProgramName( const std::string& _Name )
{
	const std::string name = Lower( _Name );
	const std::size_t length = name.size();
	return length > 4 && name.compare( length - 4, 4, ".exe" ) == 0 ? name.substr( 0, length - 4 ) : name;
}

std::vector<std::string> Split( const std::string& _S, char _cSeparator )
{
	std::vector<std::string> parts;
	std::istringstream stream( _S );
	for ( std::string part; std::getline( stream, part, _cSeparator ); )
	{
		parts.push_back( Trim( part ) );
	}
	return parts;
}

eSEKeyCode KeyByName( const std::string& _Name )
{
	static const std::map<std::string, eSEKeyCode> names = {
		{ "ctrl", eSEKeyCode::Control },
		{ "shift", eSEKeyCode::Shift },
		{ "alt", eSEKeyCode::Alt },
		{ "win", eSEKeyCode::System },
		{ "esc", eSEKeyCode::Escape },
		{ "enter", eSEKeyCode::Enter },
		{ "tab", eSEKeyCode::Tab },
		{ "space", eSEKeyCode::Space },
		{ "backspace", eSEKeyCode::Backspace },
		{ "delete", eSEKeyCode::Delete },
		{ "insert", eSEKeyCode::Insert },
		{ "home", eSEKeyCode::Home },
		{ "end", eSEKeyCode::End },
		{ "page_up", eSEKeyCode::PageUp },
		{ "page_down", eSEKeyCode::PageDown },
		{ "left", eSEKeyCode::Left },
		{ "right", eSEKeyCode::Right },
		{ "up", eSEKeyCode::Up },
		{ "down", eSEKeyCode::Down },
		{ "media_play", eSEKeyCode::MediaPlay },
		{ "media_next", eSEKeyCode::MediaNext },
		{ "media_previous", eSEKeyCode::MediaPrevious },
		{ "volume_up", eSEKeyCode::VolumeUp },
		{ "volume_down", eSEKeyCode::VolumeDown },
		{ "volume_mute", eSEKeyCode::VolumeMute },
		{ "plus", eSEKeyCode::Plus },
		{ "minus", eSEKeyCode::Minus },
		{ "`", eSEKeyCode::Backquote },
		{ "/", eSEKeyCode::Slash },
		{ "[", eSEKeyCode::LeftBracket },
		{ "]", eSEKeyCode::RightBracket },
	};
	const std::string key = Lower( _Name );
	const auto found = names.find( key );
	if ( found != names.end() )
	{
		return found->second;
	}
	if ( key.size() == 1 && std::isalnum( static_cast<unsigned char>( key[0] ) ) )
	{
		return static_cast<eSEKeyCode>( std::toupper( static_cast<unsigned char>( key[0] ) ) );
	}
	if ( key.size() >= 2 && key.size() <= 3 && key[0] == 'f' )
	{
		const int number = std::atoi( key.c_str() + 1 );
		if ( number >= 1 && number <= 24 )
		{
			return static_cast<eSEKeyCode>( static_cast<int>( eSEKeyCode::F1 ) + number - 1 );
		}
	}
	return eSEKeyCode::None;
}

SEColor ColorByName( const std::string& _Name )
{
	static const std::map<std::string, SEColor> names = {
		{ "red", SEInk::Red },   { "yellow", SEInk::Yellow },   { "green", SEInk::Green }, { "cyan", SEInk::Cyan },
		{ "blue", SEInk::Blue }, { "magenta", SEInk::Magenta }, { "white", SEInk::White },
	};
	const auto found = names.find( Lower( _Name ) );
	return found == names.end() ? SEInk::White : found->second;
}

std::string WithIcons( std::string _Label )
{
	const std::pair<const char*, const char*> icons[] = {
		{ "{previous}", SEIcon::Previous }, { "{next}", SEIcon::Next }, { "{play}", SEIcon::Play },
		{ "{speaker}", SEIcon::Speaker },   { "{sun}", SEIcon::Sun },
	};
	for ( const auto& [name, letter] : icons )
	{
		for ( auto at = _Label.find( name ); at != std::string::npos; at = _Label.find( name ) )
		{
			_Label.replace( at, std::string( name ).size(), letter );
		}
	}
	return _Label;
}

} // namespace

bool SEAppProfiles::Refresh()
{
	std::error_code error;
	const auto modified = std::filesystem::last_write_time( m_Path, error );
	if ( error || modified == m_Modified )
	{
		return false; // perhaps being saved: keep what we have
	}
	std::ifstream file( m_Path, std::ios::binary );
	if ( !file )
	{
		return false;
	}
	Parse( { std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() } );
	m_Modified = modified;
	return true;
}

void SEAppProfiles::Parse( const std::string& _Text )
{
	m_Programs.clear();
	std::shared_ptr<SEAppKeys> keys;
	std::istringstream lines( _Text );
	for ( std::string line; std::getline( lines, line ); )
	{
		line = Trim( line );
		if ( line.empty() || line[0] == ';' )
		{
			continue;
		}
		if ( line.front() == '[' && line.back() == ']' )
		{
			keys = std::make_shared<SEAppKeys>();
			for ( const std::string& program : Split( line.substr( 1, line.size() - 2 ), ',' ) )
			{
				if ( !program.empty() )
				{
					m_Programs[ProgramName( program )] = keys;
				}
			}
			continue;
		}
		const auto equals = line.find( '=' );
		if ( !keys || equals == std::string::npos || equals == 0 )
		{
			continue;
		}

		const std::string value = line.substr( equals + 1 );
		const auto comma = value.rfind( ',' );
		const std::string action = Trim( value.substr( 0, comma ) );
		SEAppKey key;
		key.m_Label = WithIcons( Trim( line.substr( 0, equals ) ) );
		key.m_Color = ColorByName( comma == std::string::npos ? "white" : Trim( value.substr( comma + 1 ) ) );
		key.m_bNowPlaying = Lower( action ) == "now playing";
		bool valid = !key.m_Label.empty();
		if ( !key.m_bNowPlaying )
		{
			for ( const std::string& name : Split( action, '+' ) )
			{
				key.m_Shortcut.push_back( KeyByName( name ) );
				valid &= key.m_Shortcut.back() != eSEKeyCode::None;
			}
			valid &= !key.m_Shortcut.empty();
		}
		if ( valid )
		{
			keys->push_back( key );
		}
	}
}

std::shared_ptr<const SEAppKeys> SEAppProfiles::Find( const std::string& _Program ) const
{
	const auto found = m_Programs.find( ProgramName( _Program ) );
	return found == m_Programs.end() || found->second->empty() ? nullptr : found->second;
}
