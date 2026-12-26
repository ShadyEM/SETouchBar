// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>

#include <Text/SEFont.h>
#include <Text/SEPixelFont.h>
#include <Text/SEText.h>

namespace
{

const int SETOUCHBAR_SCALE = 4;

bool IsIcon( char _cC )
{
	return _cC > 0 && _cC < 32;
}

void DrawGlyph( SETextPicture& _Picture, char _cLetter, int _iLeft, int _iTop )
{
	for ( int y = 0; y < SETOUCHBAR_GLYPH_HEIGHT * SETOUCHBAR_SCALE; ++y )
	{
		for ( int x = 0; x < SETOUCHBAR_GLYPH_WIDTH * SETOUCHBAR_SCALE; ++x )
		{
			if ( GlyphPixel( _cLetter, x / SETOUCHBAR_SCALE, y / SETOUCHBAR_SCALE ) )
			{
				_Picture.m_Coverage[static_cast<std::size_t>( _iTop + y ) * _Picture.m_iWidth + _iLeft + x] = 255;
			}
		}
	}
}

} // namespace

SETextPicture SEText::Render( const std::string& _Text, const SETextFont& _Font )
{
	SETextPicture picture;
	const int glyph = SETOUCHBAR_GLYPH_WIDTH * SETOUCHBAR_SCALE;
	if ( _Font.m_Face.empty() )
	{
		picture.m_iWidth = static_cast<int>( _Text.size() ) * glyph;
		picture.m_iHeight = SETOUCHBAR_GLYPH_HEIGHT * SETOUCHBAR_SCALE;
		picture.m_Coverage.resize( static_cast<std::size_t>( picture.m_iWidth ) * picture.m_iHeight );
		for ( std::size_t i = 0; i < _Text.size(); ++i )
		{
			DrawGlyph( picture, _Text[i], static_cast<int>( i ) * glyph, 0 );
		}
		return picture;
	}

	const SEFont font( &_Font );
	const auto widthOf = [&]( char _cC )
	{
		return IsIcon( _cC ) ? glyph : font.WidthOf( _cC );
	};
	picture.m_iHeight = std::max( font.Height(), SETOUCHBAR_GLYPH_HEIGHT * SETOUCHBAR_SCALE );
	for ( char c : _Text )
	{
		picture.m_iWidth += widthOf( c );
	}
	picture.m_Coverage.resize( static_cast<std::size_t>( picture.m_iWidth ) * picture.m_iHeight );

	std::vector<SELetter> letters;
	int x = 0;
	for ( char c : _Text )
	{
		if ( !IsIcon( c ) )
		{
			letters.push_back( { c, x } );
		}
		x += widthOf( c );
	}
	font.Draw( letters, ( picture.m_iHeight - font.Height() ) / 2, &picture );

	x = 0;
	for ( char c : _Text )
	{
		if ( IsIcon( c ) )
		{
			DrawGlyph( picture, c, x, ( picture.m_iHeight - SETOUCHBAR_GLYPH_HEIGHT * SETOUCHBAR_SCALE ) / 2 );
		}
		x += widthOf( c );
	}
	return picture;
}
