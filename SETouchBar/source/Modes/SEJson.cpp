// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <Modes/SEJson.h>

namespace
{

class SEJsonParser
{
public:
	explicit SEJsonParser( const std::string& _Text ) : m_Text( _Text )
	{
		if ( m_Text.compare( 0, 3, "\xef\xbb\xbf" ) == 0 )
		{
			m_At = 3; // Notepad's marker
		}
	}

	SEJson Document()
	{
		SEJson value = ParseValue( 0 );
		Skip();
		if ( m_At < m_Text.size() )
		{
			Fail( "unexpected text after the end" );
		}
		return value;
	}

private:
	[[noreturn]] void Fail( const std::string& _What ) const
	{
		int line = 1;
		for ( std::size_t i = 0; i < m_At && i < m_Text.size(); ++i )
		{
			line += m_Text[i] == '\n';
		}
		throw SEJsonError( "line " + std::to_string( line ) + ": " + _What );
	}

	void Skip()
	{
		while ( m_At < m_Text.size() && ( m_Text[m_At] == ' ' || m_Text[m_At] == '\t' || m_Text[m_At] == '\r' || m_Text[m_At] == '\n' ) )
		{
			++m_At;
		}
	}

	char Peek()
	{
		Skip();
		return m_At < m_Text.size() ? m_Text[m_At] : '\0';
	}

	void Expect( char _cC, const char* _szWhere )
	{
		if ( Peek() != _cC )
		{
			Fail( std::string( "expected " ) + _cC + " " + _szWhere );
		}
		++m_At;
	}

	bool Word( const char* _szName )
	{
		const std::string w = _szName;
		if ( m_Text.compare( m_At, w.size(), w ) != 0 )
		{
			return false;
		}
		m_At += w.size();
		return true;
	}

	SEJson ParseValue( int _iDepth )
	{
		if ( _iDepth > 16 )
		{
			Fail( "nested too deeply" );
		}
		const char c = Peek();
		if ( c == '{' )
		{
			SEJson object = SEJson::MakeObject();
			++m_At;
			if ( Peek() == '}' )
			{
				++m_At;
				return object;
			}
			for ( ;; )
			{
				if ( Peek() != '"' )
				{
					Fail( m_At < m_Text.size() ? "expected a name in quotes" : "the file ends too early" );
				}
				std::string name = ParseString();
				Expect( ':', ( "after \"" + name + "\"" ).c_str() );
				object[name] = ParseValue( _iDepth + 1 );
				if ( Peek() != ',' )
				{
					break;
				}
				++m_At;
			}
			Expect( '}', "or a comma" );
			return object;
		}
		if ( c == '[' )
		{
			SEJson array = SEJson::MakeArray();
			++m_At;
			if ( Peek() == ']' )
			{
				++m_At;
				return array;
			}
			for ( ;; )
			{
				array.m_Items.push_back( ParseValue( _iDepth + 1 ) );
				if ( Peek() != ',' )
				{
					break;
				}
				++m_At;
			}
			Expect( ']', "or a comma" );
			return array;
		}
		if ( c == '"' )
		{
			return ParseString();
		}
		if ( Word( "true" ) )
		{
			return true;
		}
		if ( Word( "false" ) )
		{
			return false;
		}
		if ( Word( "null" ) )
		{
			return {};
		}
		if ( c == '-' || ( c >= '0' && c <= '9' ) )
		{
			char* end = nullptr;
			const double number = std::strtod( m_Text.c_str() + m_At, &end );
			m_At = static_cast<std::size_t>( end - m_Text.c_str() );
			if ( !std::isfinite( number ) )
			{
				Fail( "the number is too large" );
			}
			return number;
		}
		Fail( c ? "expected a value" : "the file ends too early" );
	}

	std::string ParseString()
	{
		std::string value;
		++m_At;
		for ( ;; ++m_At )
		{
			if ( m_At >= m_Text.size() || m_Text[m_At] == '\n' )
			{
				Fail( "a closing quote is missing" );
			}
			char c = m_Text[m_At];
			if ( c == '"' )
			{
				break;
			}
			if ( c == '\\' )
			{
				c = ++m_At < m_Text.size() ? m_Text[m_At] : '\0';
				if ( c == 'n' )
				{
					c = '\n';
				}
				else if ( c == 't' )
				{
					c = '\t';
				}
				else if ( c == 'u' )
				{
					const unsigned code = static_cast<unsigned>( std::strtoul( m_Text.substr( m_At + 1, 4 ).c_str(), nullptr, 16 ) );
					m_At += 4;
					if ( code >= 0x800 )
					{
						value += static_cast<char>( 0xe0 | ( code >> 12 ) );
					}
					if ( code >= 0x800 )
					{
						value += static_cast<char>( 0x80 | ( ( code >> 6 ) & 63 ) );
					}
					else if ( code >= 0x80 )
					{
						value += static_cast<char>( 0xc0 | ( code >> 6 ) );
					}
					c = static_cast<char>( code >= 0x80 ? 0x80 | ( code & 63 ) : code );
				}
				else if ( c != '"' && c != '\\' && c != '/' )
				{
					Fail( "unknown \\ sequence" );
				}
			}
			value += c;
		}
		++m_At;
		return value;
	}

	const std::string& m_Text;
	std::size_t m_At = 0;
};

std::string Quoted( const std::string& _Text )
{
	std::string out = "\"";
	for ( char c : _Text )
	{
		if ( c == '"' || c == '\\' )
		{
			out += '\\';
		}
		if ( c == '\n' )
		{
			out += "\\n";
		}
		else if ( static_cast<unsigned char>( c ) < 32 )
		{
			out += ' ';
		}
		else
		{
			out += c;
		}
	}
	return out + "\"";
}

bool IsSimple( const SEJson& _J )
{
	return _J.m_Type != SEJson::Array && _J.m_Type != SEJson::Object;
}

void Write( const SEJson& _J, int _iIndent, std::string& _Out, bool _bTall )
{
	if ( _J.m_Type == SEJson::Null )
	{
		_Out += "null";
	}
	if ( _J.m_Type == SEJson::Bool )
	{
		_Out += _J.m_dNumber != 0 ? "true" : "false";
	}
	if ( _J.m_Type == SEJson::String )
	{
		_Out += Quoted( _J.m_Text );
	}
	if ( _J.m_Type == SEJson::Number )
	{
		char buffer[40];
		std::snprintf( buffer, sizeof( buffer ), "%.10g", _J.m_dNumber );
		_Out += buffer;
	}
	if ( IsSimple( _J ) )
	{
		return;
	}

	const bool isArray = _J.m_Type == SEJson::Array;
	const std::size_t count = isArray ? _J.m_Items.size() : _J.m_Members.size();
	// Lists of plain values, and the objects inside others, go on one line.
	bool oneLine = !_bTall && ( isArray || _iIndent > 0 );
	for ( std::size_t i = 0; i < count && oneLine; ++i )
	{
		const SEJson& child = isArray ? _J.m_Items[i] : _J.m_Members[i].second;
		if ( isArray )
		{
			oneLine = IsSimple( child );
		}
		else
		{
			for ( const SEJson& item : child.m_Items )
			{
				oneLine &= IsSimple( item );
			}
			oneLine &= _J.m_Members[i].first != "pixels"; // a picture, one row to a line
		}
	}
	const std::string separator = oneLine ? " " : "\n" + std::string( static_cast<std::size_t>( _iIndent + 1 ) * 2, ' ' );
	_Out += isArray ? '[' : '{';
	for ( std::size_t i = 0; i < count; ++i )
	{
		if ( i )
		{
			_Out += ',';
		}
		if ( !( oneLine && isArray && i == 0 ) )
		{
			_Out += separator;
		}
		if ( !isArray )
		{
			_Out += Quoted( _J.m_Members[i].first ) + ": ";
		}
		Write( isArray ? _J.m_Items[i] : _J.m_Members[i].second, _iIndent + 1, _Out, !isArray && _J.m_Members[i].first == "pixels" );
	}
	if ( count && !oneLine )
	{
		_Out += "\n" + std::string( static_cast<std::size_t>( _iIndent ) * 2, ' ' );
	}
	else if ( count && !isArray )
	{
		_Out += ' ';
	}
	_Out += isArray ? ']' : '}';
}

} // namespace

const SEJson* SEJson::Find( const std::string& _Name ) const
{
	for ( const auto& member : m_Members )
	{
		if ( member.first == _Name )
		{
			return &member.second;
		}
	}
	return nullptr;
}

SEJson& SEJson::operator[]( const std::string& _Name )
{
	for ( auto& member : m_Members )
	{
		if ( member.first == _Name )
		{
			return member.second;
		}
	}
	m_Type = Object;
	m_Members.emplace_back( _Name, SEJson() );
	return m_Members.back().second;
}

void SEJson::Remove( const std::string& _Name )
{
	for ( std::size_t i = 0; i < m_Members.size(); ++i )
	{
		if ( m_Members[i].first == _Name )
		{
			m_Members.erase( m_Members.begin() + static_cast<std::ptrdiff_t>( i ) );
			return;
		}
	}
}

SEJson SEJson::Parse( const std::string& _Text )
{
	return SEJsonParser( _Text ).Document();
}

std::string SEJson::Dump() const
{
	std::string out;
	Write( *this, 0, out, false );
	return out + "\n";
}
