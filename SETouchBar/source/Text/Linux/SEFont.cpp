// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cstring>
#include <mutex>
#include <string>

#include <strings.h>
#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H

#include <Text/SEFont.h>

namespace
{

const int SETOUCHBAR_TALLEST_LINE = 60; // the height of the bar

// What fontconfig cannot tell from the name of a Windows font it does not have.
struct SEFaceHint
{
	const char* m_szFace;
	bool m_bFixed;
	int m_iWeight; // FC_WEIGHT_*, or -1 to leave it to the mode
	int m_iWidth;  // FC_WIDTH_*
};

const SEFaceHint SETOUCHBAR_FACE_HINTS[] = {
	{ "Consolas", true, -1, FC_WIDTH_NORMAL },
	{ "Courier New", true, -1, FC_WIDTH_NORMAL },
	{ "Lucida Console", true, -1, FC_WIDTH_NORMAL },
	{ "Cascadia Mono", true, -1, FC_WIDTH_NORMAL },
	{ "Arial Black", false, FC_WEIGHT_BLACK, FC_WIDTH_NORMAL },
	{ "Impact", false, FC_WEIGHT_BLACK, FC_WIDTH_CONDENSED },
	{ "Arial Narrow", false, -1, FC_WIDTH_CONDENSED },
	{ "Franklin Gothic Medium", false, FC_WEIGHT_MEDIUM, FC_WIDTH_NORMAL },
};

// FreeType and fontconfig, set up once for the whole program.
std::mutex& Lock()
{
	static std::mutex lock;
	return lock;
}

FT_Library Library()
{
	static FT_Library library = []
	{
		FT_Library made = nullptr;
		FT_Init_FreeType( &made );
		FcInit();
		return made;
	}();
	return library;
}

const SEFaceHint* HintFor( const std::string& _Face )
{
	for ( const SEFaceHint& hint : SETOUCHBAR_FACE_HINTS )
	{
		if ( strcasecmp( hint.m_szFace, _Face.c_str() ) == 0 )
		{
			return &hint;
		}
	}
	return nullptr;
}

// The file and face index of the nearest installed font. Fails if it slants,
// as a cursive one put in for Comic Sans does.
bool Match( const char* _szFamily, int _iWeight, int _iWidth, bool _bFixed, std::string* _pFile, int* _pIndex, bool* _pFixed )
{
	FcPattern* pattern = FcPatternCreate();
	FcPatternAddString( pattern, FC_FAMILY, reinterpret_cast<const FcChar8*>( _szFamily ) );
	FcPatternAddInteger( pattern, FC_WEIGHT, _iWeight );
	FcPatternAddInteger( pattern, FC_WIDTH, _iWidth );
	FcPatternAddInteger( pattern, FC_SLANT, FC_SLANT_ROMAN );
	FcPatternAddBool( pattern, FC_SCALABLE, FcTrue );
	if ( _bFixed )
	{
		FcPatternAddInteger( pattern, FC_SPACING, FC_MONO );
	}
	FcConfigSubstitute( nullptr, pattern, FcMatchPattern );
	FcDefaultSubstitute( pattern );
	FcResult result = FcResultNoMatch;
	FcPattern* found = FcFontMatch( nullptr, pattern, &result );
	FcPatternDestroy( pattern );
	if ( !found )
	{
		return false;
	}
	FcChar8* file = nullptr;
	int index = 0, spacing = FC_PROPORTIONAL, slant = FC_SLANT_ROMAN;
	FcPatternGetInteger( found, FC_INDEX, 0, &index );
	FcPatternGetInteger( found, FC_SPACING, 0, &spacing );
	FcPatternGetInteger( found, FC_SLANT, 0, &slant );
	const bool ok = FcPatternGetString( found, FC_FILE, 0, &file ) == FcResultMatch && slant == FC_SLANT_ROMAN;
	if ( ok )
	{
		*_pFile = reinterpret_cast<const char*>( file );
		*_pIndex = index;
		*_pFixed = spacing == FC_MONO || spacing == FC_DUAL || spacing == FC_CHARCELL;
	}
	FcPatternDestroy( found );
	return ok;
}

} // namespace

struct SEFont::SEImpl
{
	FT_Face m_Face = nullptr;
	int m_iHeight = 0, m_iAscent = 0;
	bool m_bFakeBold = false; // the font has no bold of its own
};

SEFont::SEFont( const SETextFont* _pFont ) : m_pImpl( std::make_unique<SEImpl>() )
{
	std::lock_guard<std::mutex> lock( Lock() );
	const SEFaceHint* hint = HintFor( _pFont->m_Face );
	const bool fixed = hint && hint->m_bFixed;
	int weight = _pFont->m_bBold ? FC_WEIGHT_BOLD : FC_WEIGHT_REGULAR;
	if ( hint && hint->m_iWeight >= 0 )
	{
		weight = std::max( weight, hint->m_iWeight );
	}
	const int width = hint ? hint->m_iWidth : FC_WIDTH_NORMAL;
	std::string file;
	int index = 0;
	bool foundFixed = false;
	if ( !Match( _pFont->m_Face.c_str(), weight, width, fixed, &file, &index, &foundFixed ) ||
	     ( fixed && !foundFixed && !Match( "monospace", weight, width, true, &file, &index, &foundFixed ) ) )
	{
		Match( "sans-serif", weight, width, false, &file, &index, &foundFixed );
	}
	if ( file.empty() || FT_New_Face( Library(), file.c_str(), index, &m_pImpl->m_Face ) != 0 )
	{
		m_pImpl->m_Face = nullptr;
		return;
	}
	FT_Face face = m_pImpl->m_Face;
	m_pImpl->m_bFakeBold = _pFont->m_bBold && !( face->style_flags & FT_STYLE_FLAG_BOLD );

	// As on Windows, the height is that of the letters; the line is a little taller.
	for ( int size = std::max( 1, _pFont->m_iHeight ); size >= 1; --size )
	{
		FT_Set_Pixel_Sizes( face, 0, static_cast<FT_UInt>( size ) );
		m_pImpl->m_iAscent = static_cast<int>( ( face->size->metrics.ascender + 63 ) >> 6 );
		m_pImpl->m_iHeight = m_pImpl->m_iAscent + static_cast<int>( ( -face->size->metrics.descender + 63 ) >> 6 );
		if ( m_pImpl->m_iHeight <= SETOUCHBAR_TALLEST_LINE )
		{
			break;
		}
	}
}

SEFont::~SEFont()
{
	if ( m_pImpl->m_Face )
	{
		std::lock_guard<std::mutex> lock( Lock() );
		FT_Done_Face( m_pImpl->m_Face );
	}
}

int SEFont::Height() const
{
	return m_pImpl->m_iHeight;
}

int SEFont::WidthOf( char _cLetter ) const
{
	FT_Face face = m_pImpl->m_Face;
	if ( !face || FT_Load_Char( face, static_cast<unsigned char>( _cLetter ), FT_LOAD_DEFAULT ) != 0 )
	{
		return 0;
	}
	const int extra = m_pImpl->m_bFakeBold ? 1 : 0;
	return static_cast<int>( ( face->glyph->advance.x + 32 ) >> 6 ) + extra;
}

void SEFont::Draw( const std::vector<SELetter>& _Letters, int _iTop, SETextPicture* _pPicture ) const
{
	FT_Face face = m_pImpl->m_Face;
	if ( !face || _pPicture->m_iWidth == 0 )
	{
		return;
	}
	const int baseline = _iTop + m_pImpl->m_iAscent;
	for ( const SELetter& letter : _Letters )
	{
		if ( FT_Load_Char( face, static_cast<unsigned char>( letter.m_cLetter ), FT_LOAD_DEFAULT ) != 0 )
		{
			continue;
		}
		if ( m_pImpl->m_bFakeBold && face->glyph->format == FT_GLYPH_FORMAT_OUTLINE )
		{
			FT_Outline_Embolden( &face->glyph->outline, 64 ); // a pixel wider
		}
		if ( FT_Render_Glyph( face->glyph, FT_RENDER_MODE_NORMAL ) != 0 )
		{
			continue;
		}
		const FT_Bitmap& bitmap = face->glyph->bitmap;
		const int left = letter.m_iLeft + face->glyph->bitmap_left, top = baseline - face->glyph->bitmap_top;
		for ( unsigned row = 0; row < bitmap.rows; ++row )
		{
			const int y = top + static_cast<int>( row );
			if ( y < 0 || y >= _pPicture->m_iHeight )
			{
				continue;
			}
			for ( unsigned column = 0; column < bitmap.width; ++column )
			{
				const int x = left + static_cast<int>( column );
				if ( x < 0 || x >= _pPicture->m_iWidth )
				{
					continue;
				}
				std::uint8_t& at = _pPicture->m_Coverage[static_cast<std::size_t>( y ) * _pPicture->m_iWidth + x];
				at = std::max( at, bitmap.buffer[row * static_cast<unsigned>( bitmap.pitch ) + column] );
			}
		}
	}
}
