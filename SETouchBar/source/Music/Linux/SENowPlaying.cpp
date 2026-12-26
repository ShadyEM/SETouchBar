// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <chrono>
#include <cstring>
#include <string>
#include <vector>

#include <dbus/dbus.h>

#include <Music/SENowPlaying.h>

namespace
{

const char SETOUCHBAR_MPRIS[] = "org.mpris.MediaPlayer2.";
const int SETOUCHBAR_CALL_TIMEOUT = 300; // ms; a busy player must not hold up the others

// The plain letters of U+00C0 to U+017F, as Windows' NFKD gives them; ? has none.
const char SETOUCHBAR_LATIN[] = "AAAAAA?CEEEEIIII?NOOOOO??UUUUY??aaaaaa?ceeeeiiii?nooooo??uuuuy?y"
                                "AaAaAaCcCcCcCcDd??EeEeEeEeEeGgGgGgGgHh??IiIiIiIiI???JjKk?LlLlLlLl??"
                                "NnNnNn???OoOoOo??RrRrRrSsSsSsSsTtTt??UuUuUuUuUuUuWwYyYZzZzZzs";

// The bar's font has only ASCII: turn "é" into "e" and drop what has no match.
std::string ToAscii( const std::string& _Text )
{
	std::string ascii;
	for ( std::size_t i = 0; i < _Text.size(); )
	{
		const auto first = static_cast<unsigned char>( _Text[i] );
		const int length = first < 0x80 ? 1 : ( first >> 5 ) == 0x6 ? 2 : ( first >> 4 ) == 0xE ? 3 : ( first >> 3 ) == 0x1E ? 4 : 1;
		unsigned code = length == 1 ? first : first & ( 0x7F >> length );
		for ( int j = 1; j < length && i + j < _Text.size(); ++j )
		{
			code = code << 6 | ( static_cast<unsigned char>( _Text[i + j] ) & 0x3F );
		}
		i += static_cast<std::size_t>( length );
		char c = 0;
		if ( code >= 32 && code < 127 )
		{
			c = static_cast<char>( code );
		}
		else if ( code >= 0xC0 && code < 0xC0 + sizeof( SETOUCHBAR_LATIN ) - 1 )
		{
			c = SETOUCHBAR_LATIN[code - 0xC0] == '?' ? 0 : SETOUCHBAR_LATIN[code - 0xC0];
		}
		else if ( code == 0x2018 || code == 0x2019 )
		{
			c = '\'';
		}
		else if ( code == 0x201C || code == 0x201D )
		{
			c = '"';
		}
		else if ( code == 0x2013 || code == 0x2014 )
		{
			c = '-';
		}
		else if ( code == 0xA0 )
		{
			c = ' ';
		}
		if ( c )
		{
			ascii += c;
		}
	}
	return ascii;
}

struct SEMedia
{
	std::string m_Title;
	bool m_bPlaying = false;
};

// Calls a method that takes strings only, and returns its reply, or nothing.
DBusMessage* Call( DBusConnection* _pBus, const char* _szDestination, const char* _szPath, const char* _szInterface, const char* _szMethod,
                   const std::vector<const char*>& _Arguments )
{
	DBusMessage* call = dbus_message_new_method_call( _szDestination, _szPath, _szInterface, _szMethod );
	if ( !call )
	{
		return nullptr;
	}
	DBusMessageIter arguments;
	dbus_message_iter_init_append( call, &arguments );
	for ( const char* argument : _Arguments )
	{
		dbus_message_iter_append_basic( &arguments, DBUS_TYPE_STRING, &argument );
	}
	DBusError error;
	dbus_error_init( &error );
	DBusMessage* reply = dbus_connection_send_with_reply_and_block( _pBus, call, SETOUCHBAR_CALL_TIMEOUT, &error );
	dbus_error_free( &error );
	dbus_message_unref( call );
	return reply;
}

std::vector<std::string> Players( DBusConnection* _pBus )
{
	std::vector<std::string> players;
	DBusMessage* reply = Call( _pBus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "ListNames", {} );
	DBusMessageIter top, names;
	if ( reply && dbus_message_iter_init( reply, &top ) && dbus_message_iter_get_arg_type( &top ) == DBUS_TYPE_ARRAY )
	{
		for ( dbus_message_iter_recurse( &top, &names ); dbus_message_iter_get_arg_type( &names ) == DBUS_TYPE_STRING;
		      dbus_message_iter_next( &names ) )
		{
			const char* name = nullptr;
			dbus_message_iter_get_basic( &names, &name );
			if ( std::strncmp( name, SETOUCHBAR_MPRIS, sizeof( SETOUCHBAR_MPRIS ) - 1 ) == 0 )
			{
				players.push_back( name );
			}
		}
	}
	if ( reply )
	{
		dbus_message_unref( reply );
	}
	return players;
}

// The first string in a value that is a string or a list of them.
std::string StringIn( DBusMessageIter* _pValue )
{
	DBusMessageIter inner;
	if ( dbus_message_iter_get_arg_type( _pValue ) == DBUS_TYPE_VARIANT || dbus_message_iter_get_arg_type( _pValue ) == DBUS_TYPE_ARRAY )
	{
		dbus_message_iter_recurse( _pValue, &inner );
		return StringIn( &inner );
	}
	if ( dbus_message_iter_get_arg_type( _pValue ) == DBUS_TYPE_STRING )
	{
		const char* text = nullptr;
		dbus_message_iter_get_basic( _pValue, &text );
		return text ? text : "";
	}
	return "";
}

// A property of the player, as a reply whose value _pValue points into.
DBusMessage* Property( DBusConnection* _pBus, const std::string& _Player, const char* _szName, DBusMessageIter* _pValue )
{
	DBusMessage* reply = Call( _pBus, _Player.c_str(), "/org/mpris/MediaPlayer2", "org.freedesktop.DBus.Properties", "Get",
	                           { "org.mpris.MediaPlayer2.Player", _szName } );
	DBusMessageIter top;
	if ( reply && ( !dbus_message_iter_init( reply, &top ) || dbus_message_iter_get_arg_type( &top ) != DBUS_TYPE_VARIANT ) )
	{
		dbus_message_unref( reply );
		return nullptr;
	}
	if ( reply )
	{
		dbus_message_iter_recurse( &top, _pValue );
	}
	return reply;
}

SEMedia Ask( DBusConnection* _pBus, const std::string& _Player )
{
	SEMedia media;
	DBusMessageIter value;
	if ( DBusMessage* reply = Property( _pBus, _Player, "PlaybackStatus", &value ) )
	{
		media.m_bPlaying = StringIn( &value ) == "Playing";
		dbus_message_unref( reply );
	}
	DBusMessage* reply = Property( _pBus, _Player, "Metadata", &value );
	if ( !reply )
	{
		return media;
	}
	std::string title, artist;
	if ( dbus_message_iter_get_arg_type( &value ) == DBUS_TYPE_ARRAY )
	{
		DBusMessageIter entries;
		for ( dbus_message_iter_recurse( &value, &entries ); dbus_message_iter_get_arg_type( &entries ) == DBUS_TYPE_DICT_ENTRY;
		      dbus_message_iter_next( &entries ) )
		{
			DBusMessageIter entry;
			dbus_message_iter_recurse( &entries, &entry );
			const char* key = nullptr;
			dbus_message_iter_get_basic( &entry, &key );
			dbus_message_iter_next( &entry );
			if ( std::strcmp( key, "xesam:title" ) == 0 )
			{
				title = ToAscii( StringIn( &entry ) );
			}
			else if ( std::strcmp( key, "xesam:artist" ) == 0 )
			{
				artist = ToAscii( StringIn( &entry ) );
			}
		}
	}
	dbus_message_unref( reply );
	media.m_Title = !title.empty() && !artist.empty() ? artist + " - " + title : title;
	return media;
}

} // namespace

SENowPlaying::SENowPlaying() : m_Thread( [this] { Run(); } ) {}

SENowPlaying::~SENowPlaying()
{
	m_Stopping = true;
	m_Thread.join();
}

std::string SENowPlaying::Title() const
{
	std::lock_guard<std::mutex> lock( m_Mutex );
	return m_Title;
}

void SENowPlaying::Run()
{
	DBusConnection* bus = nullptr;
	while ( !m_Stopping )
	{
		if ( bus && !dbus_connection_get_is_connected( bus ) )
		{
			dbus_connection_close( bus );
			dbus_connection_unref( bus );
			bus = nullptr;
		}
		if ( !bus )
		{
			DBusError error;
			dbus_error_init( &error );
			bus = dbus_bus_get_private( DBUS_BUS_SESSION, &error );
			dbus_error_free( &error );
			if ( bus )
			{
				dbus_connection_set_exit_on_disconnect( bus, FALSE );
			}
		}
		// The one playing, or else the first that has something loaded.
		SEMedia media;
		if ( bus )
		{
			for ( const std::string& player : Players( bus ) )
			{
				const SEMedia found = Ask( bus, player );
				if ( found.m_bPlaying && !found.m_Title.empty() )
				{
					media = found;
					break;
				}
				if ( media.m_Title.empty() || ( found.m_bPlaying && !media.m_bPlaying ) )
				{
					media = found;
				}
			}
		}
		m_Playing = media.m_bPlaying;
		{
			std::lock_guard<std::mutex> lock( m_Mutex );
			m_Title = media.m_Title;
		}
		for ( int i = 0; i < 5 && !m_Stopping; ++i )
		{
			std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
		}
	}
	if ( bus )
	{
		dbus_connection_close( bus );
		dbus_connection_unref( bus );
	}
}
