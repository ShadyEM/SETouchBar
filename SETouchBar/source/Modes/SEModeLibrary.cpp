// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cctype>
#include <fstream>

#include <Modes/SEBuiltInModes.h>
#include <Modes/SEModeLibrary.h>

namespace
{

// Earlier versions saved a mode as its place here, so add new ones at the end.
const char* const SETOUCHBAR_BUILT_IN[] = { "spectrum",
	                                        "winamp",
	                                        "icq",
	                                        "windows-messenger",
	                                        "commodore-64",
	                                        "amiga",
	                                        "ms-dos",
	                                        "windows-95",
	                                        "windows-xp",
	                                        "classic-mac",
	                                        "game-boy",
	                                        "cga",
	                                        "amber-terminal",
	                                        "teletext",
	                                        "matrix",
	                                        "synthwave",
	                                        "arcade-maze",
	                                        "invaders",
	                                        "falling-blocks",
	                                        "snake-phone",
	                                        "fire",
	                                        "plasma",
	                                        "starfield",
	                                        "lava-lamp",
	                                        "shadow-arena",
	                                        "arcade-brawl" };
const std::uintmax_t SETOUCHBAR_LARGEST_FILE = 1 << 20;

bool IsBuiltIn( const std::string& _Id )
{
	return std::find( std::begin( SETOUCHBAR_BUILT_IN ), std::end( SETOUCHBAR_BUILT_IN ), _Id ) != std::end( SETOUCHBAR_BUILT_IN );
}

std::string Lower( std::string _Text )
{
	for ( char& c : _Text )
	{
		c = static_cast<char>( std::tolower( static_cast<unsigned char>( c ) ) );
	}
	return _Text;
}

std::string ReadText( const std::filesystem::path& _Path )
{
	std::ifstream file( _Path, std::ios::binary );
	if ( !file )
	{
		throw SEJsonError( "the file could not be opened" );
	}
	std::error_code error;
	const std::uintmax_t size = std::filesystem::file_size( _Path, error );
	if ( !error && size > SETOUCHBAR_LARGEST_FILE )
	{
		throw SEJsonError( "the file is too large" );
	}
	std::string text( error ? 0 : static_cast<std::size_t>( size ), '\0' );
	file.read( text.data(), static_cast<std::streamsize>( text.size() ) );
	if ( error || file.bad() )
	{
		throw SEJsonError( "the file could not be read" );
	}
	text.resize( static_cast<std::size_t>( file.gcount() ) );
	return text;
}

// Never leaves half a file behind.
bool WriteText( const std::filesystem::path& _Path, const std::string& _Text )
{
	std::filesystem::path temporary = _Path;
	temporary += ".tmp";
	std::error_code error;
	{
		std::ofstream file( temporary, std::ios::binary | std::ios::trunc );
		file.write( _Text.data(), static_cast<std::streamsize>( _Text.size() ) );
		file.close();
		if ( !file )
		{
			std::filesystem::remove( temporary, error );
			return false;
		}
	}
	std::filesystem::rename( temporary, _Path, error ); // replaces the old one
	if ( !error )
	{
		return true;
	}
	std::filesystem::remove( temporary, error );
	return false;
}

// The modes in a folder, in order of name.
std::vector<std::filesystem::path> FilesIn( const std::filesystem::path& _Folder )
{
	std::vector<std::filesystem::path> files;
	std::error_code error;
	for ( std::filesystem::directory_iterator it( _Folder, error ), end; !error && it != end; it.increment( error ) )
	{
		std::error_code ignored;
		if ( !it->is_directory( ignored ) && Lower( it->path().extension().u8string() ) == ".json" )
		{
			files.push_back( it->path() );
		}
	}
	std::sort( files.begin(), files.end() );
	return files;
}

} // namespace

SEModeLibrary::SEModeLibrary( std::filesystem::path _Folder ) : m_Folder( std::move( _Folder ) ), m_Current( SETOUCHBAR_BUILT_IN[0] )
{
	m_Plain = SEModeStyle::Read( Original( "plain" ) );
	m_Signature = Signature();
	Load();
}

SEJson SEModeLibrary::Original( const std::string& _Id )
{
	const std::string_view text = SEBuiltInModes::Find( _Id );
	if ( text.empty() )
	{
		throw SEJsonError( "no built-in mode " + _Id );
	}
	return SEJson::Parse( std::string( text ) );
}

std::string SEModeLibrary::BuiltInId( int _iIndex )
{
	return _iIndex >= 0 && _iIndex < static_cast<int>( std::size( SETOUCHBAR_BUILT_IN ) ) ? SETOUCHBAR_BUILT_IN[_iIndex] : SETOUCHBAR_BUILT_IN[0];
}

std::filesystem::path SEModeLibrary::FileOf( const std::string& _Id ) const
{
	return m_Folder / std::filesystem::u8path( _Id + ".json" );
}

std::string SEModeLibrary::Signature() const
{
	std::string all;
	for ( const std::filesystem::path& file : FilesIn( m_Folder ) )
	{
		std::error_code error;
		all += file.stem().u8string() + ":" + std::to_string( std::filesystem::last_write_time( file, error ).time_since_epoch().count() ) + "." +
		       std::to_string( std::filesystem::file_size( file, error ) ) + "|";
	}
	return all;
}

void SEModeLibrary::Load()
{
	std::vector<SEModeEntry> entries;
	for ( const char* id : SETOUCHBAR_BUILT_IN )
	{
		SEModeEntry entry;
		entry.m_Id = id;
		entry.m_bBuiltIn = true;
		entry.m_Json = Original( id );
		entry.m_Style = SEModeStyle::Read( entry.m_Json );
		entries.push_back( std::move( entry ) );
	}
	for ( const std::filesystem::path& file : FilesIn( m_Folder ) )
	{
		std::string id = file.stem().u8string();
		const std::string lower = Lower( id ); // Windows does not tell Fire.json from fire.json
		if ( lower == "plain" )
		{
			continue; // what Stop shows has to stay dependable
		}
		if ( IsBuiltIn( lower ) )
		{
			id = lower;
		}
		auto entry = std::find_if( entries.begin(), entries.end(), [&]( const SEModeEntry& _E ) { return _E.m_Id == id; } );
		if ( entry == entries.end() )
		{
			SEModeEntry custom;
			custom.m_Id = id;
			entry = entries.insert( entries.end(), std::move( custom ) );
		}
		entry->m_bChanged = true;
		try
		{
			SEJson json = SEJson::Parse( ReadText( file ) );
			entry->m_Style = SEModeStyle::Read( json );
			entry->m_Json = std::move( json );
		}
		catch ( const std::exception& error )
		{
			entry->m_Error = id + ".json, " + error.what();
			for ( const SEModeEntry& before : m_Entries ) // the last version that worked
			{
				if ( before.m_Id == id )
				{
					entry->m_Style = before.m_Style;
					entry->m_Json = before.m_Json;
				}
			}
			if ( !entry->m_Style )
			{
				auto stand_in = std::make_shared<SEModeStyle>( *m_Plain );
				stand_in->m_Name = id;
				entry->m_Style = stand_in;
			}
		}
	}
	std::stable_sort( entries.begin(), entries.end(),
	                  []( const SEModeEntry& _A, const SEModeEntry& _B ) { return Lower( _A.m_Style->m_Name ) < Lower( _B.m_Style->m_Name ); } );
	const std::lock_guard<std::mutex> lock( m_Mutex );
	m_Entries = std::move( entries );
	if ( std::none_of( m_Entries.begin(), m_Entries.end(), [&]( const SEModeEntry& _E ) { return _E.m_Id == m_Current; } ) )
	{
		m_Current = m_Entries.front().m_Id;
	}
}

bool SEModeLibrary::Refresh()
{
	std::string now = Signature();
	if ( now == m_Signature )
	{
		return false;
	}
	m_Signature = std::move( now );
	Load();
	return true;
}

std::vector<SEModeEntry> SEModeLibrary::List() const
{
	const std::lock_guard<std::mutex> lock( m_Mutex );
	return m_Entries;
}

SEModeEntry SEModeLibrary::Find( const std::string& _Id ) const
{
	const std::lock_guard<std::mutex> lock( m_Mutex );
	for ( const SEModeEntry& entry : m_Entries )
	{
		if ( entry.m_Id == _Id )
		{
			return entry;
		}
	}
	return {};
}

std::string SEModeLibrary::CurrentId() const
{
	const std::lock_guard<std::mutex> lock( m_Mutex );
	return m_Current;
}

void SEModeLibrary::Select( const std::string& _Id )
{
	const std::lock_guard<std::mutex> lock( m_Mutex );
	for ( const SEModeEntry& entry : m_Entries )
	{
		if ( entry.m_Id == _Id )
		{
			m_Current = _Id;
		}
	}
}

void SEModeLibrary::Next()
{
	const std::lock_guard<std::mutex> lock( m_Mutex );
	if ( m_Draft )
	{
		return;
	}
	for ( std::size_t i = 0; i < m_Entries.size(); ++i )
	{
		if ( m_Entries[i].m_Id == m_Current )
		{
			m_Current = m_Entries[( i + 1 ) % m_Entries.size()].m_Id;
			return;
		}
	}
}

std::shared_ptr<const SEModeStyle> SEModeLibrary::Current() const
{
	const std::lock_guard<std::mutex> lock( m_Mutex );
	if ( m_Draft )
	{
		return m_Draft;
	}
	for ( const SEModeEntry& entry : m_Entries )
	{
		if ( entry.m_Id == m_Current )
		{
			return entry.m_Style;
		}
	}
	return m_Plain;
}

void SEModeLibrary::SetDraft( std::shared_ptr<const SEModeStyle> _Style )
{
	const std::lock_guard<std::mutex> lock( m_Mutex );
	m_Draft = std::move( _Style );
}

bool SEModeLibrary::Save( const std::string& _Id, const SEJson& _Json )
{
	if ( IsBuiltIn( _Id ) && _Json.Dump() == Original( _Id ).Dump() )
	{
		return RemoveFile( _Id );
	}
	std::error_code error;
	std::filesystem::create_directories( m_Folder, error );
	const bool ok = WriteText( FileOf( _Id ), _Json.Dump() );
	Refresh();
	return ok;
}

std::string SEModeLibrary::SaveNew( const SEJson& _Json )
{
	const SEJson* name = _Json.Find( "name" );
	std::string base;
	for ( char c : name ? name->m_Text : "" )
	{
		if ( std::isalnum( static_cast<unsigned char>( c ) ) && static_cast<unsigned char>( c ) < 128 )
		{
			base += static_cast<char>( std::tolower( c ) );
		}
		else if ( !base.empty() && base.back() != '-' )
		{
			base += '-';
		}
	}
	while ( !base.empty() && base.back() == '-' )
	{
		base.pop_back();
	}
	base = base.substr( 0, 40 );
	// Also steers clear of names that Windows reserves, such as con and com1.
	if ( base.size() < 5 )
	{
		base = "mode" + ( base.empty() ? "" : "-" + base );
	}
	std::error_code error;
	std::string id = base;
	for ( int i = 2; id == "plain" || IsBuiltIn( id ) || std::filesystem::exists( FileOf( id ), error ); ++i )
	{
		id = base + "-" + std::to_string( i );
	}
	return Save( id, _Json ) ? id : "";
}

bool SEModeLibrary::RemoveFile( const std::string& _Id )
{
	std::error_code error; // not set if there is no such file
	std::filesystem::remove( FileOf( _Id ), error );
	Refresh();
	return !error;
}
