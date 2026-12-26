// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <cstdio>
#include <cstdlib>
#include <sstream>

#include <App/Windows/SEModeEditorTools.h>

namespace SEModeEditorTools
{

std::vector<std::string> WordsOf( const std::string& _Text )
{
	std::istringstream stream( _Text );
	std::vector<std::string> words;
	for ( std::string word; stream >> word; )
	{
		words.push_back( word );
	}
	return words;
}

std::vector<std::string> ColorsOf( const SEJson& _Layer, const SELayerField& _Field )
{
	const SEJson* value = _Layer.Find( _Field.m_szName );
	if ( !value )
	{
		return WordsOf( _Field.m_szFallback );
	}
	if ( value->m_Type == SEJson::String )
	{
		return WordsOf( value->m_Text );
	}
	std::vector<std::string> colors;
	for ( const SEJson& item : value->m_Items )
	{
		colors.push_back( item.m_Text );
	}
	return colors;
}

COLORREF ToColorRef( const std::string& _Text )
{
	const unsigned long v = _Text.size() == 7 ? std::strtoul( _Text.c_str() + 1, nullptr, 16 ) : 0x808080;
	return RGB( v >> 16 & 255, v >> 8 & 255, v & 255 );
}

std::string FromColorRef( COLORREF _Color )
{
	char text[8];
	std::snprintf( text, sizeof( text ), "#%02x%02x%02x", GetRValue( _Color ), GetGValue( _Color ), GetBValue( _Color ) );
	return text;
}

} // namespace SEModeEditorTools
