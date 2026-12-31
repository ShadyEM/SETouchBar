// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>

#include <Layers/SELayerTypes.h>
#include <Modes/SEModeStyle.h>

const std::vector<const char*> SETOUCHBAR_WHEN_CHOICES = { "",           "idle",       "held", "active",    "calm",      "idle active", "first",
	                                                       "first idle", "first held", "rest", "rest idle", "rest held", "last",        "not-last" };

namespace
{

const std::size_t SETOUCHBAR_MOST_LAYERS = 40;

std::string TextOf( const SEJson& _Json, const char* _szName, const std::string& _Fallback )
{
	const SEJson* value = _Json.Find( _szName );
	if ( !value )
	{
		return _Fallback;
	}
	if ( value->m_Type != SEJson::String )
	{
		throw SEJsonError( std::string( "\"" ) + _szName + "\" should be text in quotes" );
	}
	return value->m_Text;
}

int NumberOf( const SEJson& _Json, const char* _szName, int _iFallback, int _iLow, int _iHigh )
{
	const SEJson* value = _Json.Find( _szName );
	if ( !value )
	{
		return _iFallback;
	}
	if ( value->m_Type != SEJson::Number )
	{
		throw SEJsonError( std::string( "\"" ) + _szName + "\" should be a number" );
	}
	return static_cast<int>( std::min<double>( _iHigh, std::max<double>( _iLow, value->m_dNumber ) ) );
}

bool FlagOf( const SEJson& _Json, const char* _szName )
{
	const SEJson* value = _Json.Find( _szName );
	if ( !value )
	{
		return false;
	}
	if ( value->m_Type != SEJson::Bool )
	{
		throw SEJsonError( std::string( "\"" ) + _szName + "\" should be true or false" );
	}
	return value->m_dNumber != 0;
}

SEColorSpec ReadColor( const std::string& _Text, const char* _szField )
{
	if ( _Text == "key" )
	{
		return { SEColorSpec::Key, {} };
	}
	if ( _Text == "contrast" )
	{
		return { SEColorSpec::Contrast, {} };
	}
	if ( _Text.size() == 7 && _Text[0] == '#' && _Text.find_first_not_of( "0123456789abcdefABCDEF", 1 ) == std::string::npos )
	{
		const unsigned long v = std::strtoul( _Text.c_str() + 1, nullptr, 16 );
		return { SEColorSpec::Fixed, { static_cast<std::uint8_t>( v >> 16 ), static_cast<std::uint8_t>( v >> 8 ), static_cast<std::uint8_t>( v ) } };
	}
	throw SEJsonError( "\"" + _Text + "\" is not a color for \"" + _szField + "\"; use one like \"#ff8800\", \"key\" or \"contrast\"" );
}

std::vector<SEColorSpec> ReadColors( const SEJson* _pValue, const SELayerField& _Field )
{
	std::vector<SEColorSpec> colors;
	if ( !_pValue )
	{
		std::istringstream words( _Field.m_szFallback );
		for ( std::string word; words >> word; )
		{
			colors.push_back( ReadColor( word, _Field.m_szName ) );
		}
	}
	else if ( _pValue->m_Type == SEJson::String )
	{
		if ( !_pValue->m_Text.empty() )
		{
			colors.push_back( ReadColor( _pValue->m_Text, _Field.m_szName ) );
		}
	}
	else if ( _pValue->m_Type == SEJson::Array && _pValue->m_Items.size() <= 16 )
	{
		for ( const SEJson& item : _pValue->m_Items )
		{
			colors.push_back( ReadColor( item.m_Text, _Field.m_szName ) );
		}
	}
	else
	{
		throw SEJsonError( std::string( "\"" ) + _Field.m_szName + "\" should be a color, or a list of up to 16" );
	}
	if ( colors.empty() && _Field.m_Kind != SELayerField::OptionalColor )
	{
		throw SEJsonError( std::string( "\"" ) + _Field.m_szName + "\" needs a color" );
	}
	return colors;
}

unsigned ReadWhen( const std::string& _Text )
{
	const std::pair<const char*, unsigned> words[] = { { "held", SELayer::Held }, { "idle", SELayer::Idle },       { "active", SELayer::Active },
		                                               { "calm", SELayer::Calm }, { "first", SELayer::First },     { "rest", SELayer::Rest },
		                                               { "last", SELayer::Last }, { "not-last", SELayer::NotLast } };
	unsigned when = 0;
	std::istringstream stream( _Text );
	for ( std::string word; stream >> word; )
	{
		unsigned bit = 0;
		for ( const auto& known : words )
		{
			if ( word == known.first )
			{
				bit = known.second;
			}
		}
		if ( !bit )
		{
			throw SEJsonError( "\"when\" does not know the word \"" + word + "\"" );
		}
		when |= bit;
	}
	return when;
}

std::vector<SELayer> ReadLayers( const SEJson& _Json, const char* _szName, bool _bOnKeys )
{
	std::vector<SELayer> layers;
	const SEJson* list = _Json.Find( _szName );
	if ( !list )
	{
		return layers;
	}
	if ( list->m_Type != SEJson::Array )
	{
		throw SEJsonError( std::string( "\"" ) + _szName + "\" should be a list in [ ]" );
	}
	if ( list->m_Items.size() > SETOUCHBAR_MOST_LAYERS )
	{
		throw SEJsonError( std::string( "\"" ) + _szName + "\" has more than 40 layers" );
	}
	for ( const SEJson& item : list->m_Items )
	{
		SELayer layer;
		const std::string type = TextOf( item, "type", "" );
		layer.m_pType = SELayerTypes::Find( type );
		if ( !layer.m_pType )
		{
			throw SEJsonError( std::string( "\"" ) + _szName + "\" has a layer of unknown type \"" + type + "\"" );
		}
		if ( _bOnKeys ? !layer.m_pType->m_bOnKeys : !layer.m_pType->m_bOnBar )
		{
			throw SEJsonError( "\"" + type + "\" cannot be used in \"" + _szName + "\"" );
		}
		if ( _bOnKeys )
		{
			layer.m_uiWhen = ReadWhen( TextOf( item, "when", "" ) );
		}
		for ( const SELayerField& field : layer.m_pType->m_Fields )
		{
			SELayer::SEValue value;
			if ( field.m_Kind == SELayerField::Number )
			{
				value.m_iNumber = NumberOf( item, field.m_szName, std::atoi( field.m_szFallback ), field.m_iLow, field.m_iHigh );
			}
			else
			{
				value.m_Colors = ReadColors( item.Find( field.m_szName ), field );
			}
			layer.m_Values.push_back( std::move( value ) );
		}
		layers.push_back( std::move( layer ) );
	}
	return layers;
}

std::vector<std::uint32_t> ReadIcon( const SEJson* _pJson )
{
	std::vector<std::uint32_t> icon( SETOUCHBAR_ICON_SIZE * SETOUCHBAR_ICON_SIZE, 0 );
	if ( !_pJson )
	{
		// a plain key
		for ( int y = 2; y < SETOUCHBAR_ICON_SIZE - 2; ++y )
		{
			for ( int x = 0; x < SETOUCHBAR_ICON_SIZE; ++x )
			{
				icon[static_cast<std::size_t>( y * SETOUCHBAR_ICON_SIZE + x )] =
				    y == 2 || y == SETOUCHBAR_ICON_SIZE - 3 || x == 0 || x == SETOUCHBAR_ICON_SIZE - 1 ? 0xffb0b0b0 : 0xff303030;
			}
		}
		return icon;
	}
	const SEJson *colors = _pJson->Find( "colors" ), *pixels = _pJson->Find( "pixels" );
	if ( !colors || colors->m_Type != SEJson::Object || !pixels || pixels->m_Type != SEJson::Array )
	{
		throw SEJsonError( "\"icon\" needs \"colors\" in { } and \"pixels\" in [ ]" );
	}
	std::uint32_t known[256] = {};
	for ( const auto& member : colors->m_Members )
	{
		const SEColorSpec spec = ReadColor( member.second.m_Text, "icon" );
		if ( member.first.size() != 1 || spec.m_Kind != SEColorSpec::Fixed )
		{
			throw SEJsonError( "the icon's colors should look like \"a\": \"#ff8800\"" );
		}
		known[static_cast<unsigned char>( member.first[0] )] =
		    0xff000000u | static_cast<std::uint32_t>( spec.m_Color.m_R << 16 | spec.m_Color.m_G << 8 | spec.m_Color.m_B );
	}
	for ( std::size_t y = 0; y < pixels->m_Items.size() && y < SETOUCHBAR_ICON_SIZE; ++y )
	{
		const std::string& row = pixels->m_Items[y].m_Text;
		for ( std::size_t x = 0; x < row.size() && x < SETOUCHBAR_ICON_SIZE; ++x )
		{
			const std::uint32_t color = known[static_cast<unsigned char>( row[x] )];
			if ( !color && row[x] != '.' && row[x] != ' ' )
			{
				throw SEJsonError( std::string( "the icon uses \"" ) + row[x] + "\", which is not in its colors" );
			}
			icon[y * SETOUCHBAR_ICON_SIZE + x] = color;
		}
	}
	return icon;
}

SEColor PlainColorOf( const SEJson& _Json, const char* _szName, SEColor _Fallback )
{
	const std::string text = TextOf( _Json, _szName, "" );
	if ( text.empty() )
	{
		return _Fallback;
	}
	const SEColorSpec spec = ReadColor( text, _szName );
	if ( spec.m_Kind != SEColorSpec::Fixed )
	{
		throw SEJsonError( std::string( "\"" ) + _szName + "\" should be a color like \"#ff8800\"" );
	}
	return spec.m_Color;
}

int LightOf( SEColor _Color )
{
	return ( _Color.m_R * 3 + _Color.m_G * 6 + _Color.m_B ) / 10;
}

// The color that stands out most in the icon.
SEColor AccentOf( const std::vector<std::uint32_t>& _Icon )
{
	std::map<std::uint32_t, int> weights;
	for ( const std::uint32_t color : _Icon )
	{
		const int red = color >> 16 & 255, green = color >> 8 & 255, blue = color & 255;
		weights[color] += color ? 8 + std::max( { red, green, blue } ) - std::min( { red, green, blue } ) : 0;
	}
	const auto most = std::max_element( weights.begin(), weights.end(), []( const auto& _A, const auto& _B ) { return _A.second < _B.second; } );
	return { static_cast<std::uint8_t>( most->first >> 16 ), static_cast<std::uint8_t>( most->first >> 8 ),
		     static_cast<std::uint8_t>( most->first ) };
}

SEFrameStyle ReadFrame( const SEJson& _Json, const SEWindowsStyle& _Windows )
{
	const SEJson nothing = SEJson::MakeObject(), *found = _Json.Find( "frame" ), &json = found ? *found : nothing;
	if ( json.m_Type != SEJson::Object )
	{
		throw SEJsonError( "\"frame\" should be settings in { }" );
	}
	SEFrameStyle frame;
	const std::string corners = TextOf( json, "corners", _Windows.m_bBlocky ? "square" : "round" );
	if ( corners != "square" && corners != "small" && corners != "round" )
	{
		throw SEJsonError( "\"corners\" should be \"square\", \"small\" or \"round\"" );
	}
	frame.m_Corners = corners == "square" ? SEFrameStyle::Square : corners == "small" ? SEFrameStyle::Small : SEFrameStyle::Round;
	frame.m_Border = PlainColorOf( json, "border", _Windows.m_Accent );
	frame.m_Title = PlainColorOf( json, "title", _Windows.m_Accent );
	frame.m_TitleText = PlainColorOf( json, "titleText", LightOf( frame.m_Title ) > 110 ? SEInk::Black : SEInk::White );
	return frame;
}

SEWindowsStyle ReadWindows( const SEJson& _Json, const SEModeStyle& _Style )
{
	const SEJson nothing = SEJson::MakeObject(), *found = _Json.Find( "windows" ), &json = found ? *found : nothing;
	if ( json.m_Type != SEJson::Object )
	{
		throw SEJsonError( "\"windows\" should be settings in { }" );
	}
	SEWindowsStyle windows;
	windows.m_Accent = PlainColorOf( json, "accent", AccentOf( _Style.m_Icon ) );
	windows.m_Taskbar = PlainColorOf( json, "taskbar", SEInk::Mix( windows.m_Accent, SEInk::Black, 70 ) );
	windows.m_bDark = FlagOf( json, "dark" );
	windows.m_Wallpaper = json.Find( "wallpaper" ) ? ReadLayers( json, "wallpaper", false ) : _Style.m_Background;
	windows.m_iRows = NumberOf( json, "rows", 360, 60, 4320 );
	windows.m_iMoment = NumberOf( json, "moment", 0, 0, 100000 );
	windows.m_iEmblem = NumberOf( json, "emblem", 0, 0, 100 );
	windows.m_Pointer = PlainColorOf( json, "pointer", SEInk::White );
	windows.m_PointerLine = PlainColorOf( json, "pointerLine", LightOf( windows.m_Pointer ) < 90 ? SEInk::White : SEInk::Black );
	windows.m_bBlocky = _Style.m_FontFace.empty(); // like the letters
	const std::string sound = TextOf( json, "sound", windows.m_bBlocky ? "beep" : "bell" );
	if ( sound != "bell" && sound != "beep" && sound != "soft" )
	{
		throw SEJsonError( "\"sound\" should be \"bell\", \"beep\" or \"soft\"" );
	}
	windows.m_Sound = sound == "beep" ? SEWindowsStyle::Beep : sound == "soft" ? SEWindowsStyle::Soft : SEWindowsStyle::Bell;
	windows.m_iPitch = NumberOf( json, "pitch", 100, 25, 400 );
	windows.m_Frame = ReadFrame( json, windows );
	return windows;
}

const SELayer::SEValue* ValueOf( const SELayer& _Layer, const char* _szName )
{
	for ( std::size_t i = 0; i < _Layer.m_Values.size(); ++i )
	{
		if ( std::strcmp( _Layer.m_pType->m_Fields[i].m_szName, _szName ) == 0 )
		{
			return &_Layer.m_Values[i];
		}
	}
	return nullptr;
}

} // namespace

int SELayer::Number( const char* _szName ) const
{
	const SEValue* value = ValueOf( *this, _szName );
	return value ? value->m_iNumber : 0;
}

int SELayer::ColorCount( const char* _szName ) const
{
	const SEValue* value = ValueOf( *this, _szName );
	return value ? static_cast<int>( value->m_Colors.size() ) : 0;
}

bool SELayer::Has( const char* _szColor ) const
{
	return ColorCount( _szColor ) > 0;
}

SEColor SELayer::Color( const char* _szName, const SEKeyView* _pKey, int _iTurn ) const
{
	const SEValue* value = ValueOf( *this, _szName );
	if ( !value || value->m_Colors.empty() )
	{
		return {};
	}
	const int count = static_cast<int>( value->m_Colors.size() );
	const SEColorSpec& spec = value->m_Colors[static_cast<std::size_t>( ( ( _iTurn % count ) + count ) % count )];
	if ( spec.m_Kind == SEColorSpec::Fixed )
	{
		return spec.m_Color;
	}
	const SEColor own = _pKey ? _pKey->m_Color : SEInk::White;
	if ( spec.m_Kind == SEColorSpec::Key )
	{
		return own;
	}
	return own.m_R * 3 + own.m_G * 6 + own.m_B > 1100 ? SEInk::Black : SEInk::White;
}

std::shared_ptr<const SEModeStyle> SEModeStyle::Read( const SEJson& _Json )
{
	if ( _Json.m_Type != SEJson::Object )
	{
		throw SEJsonError( "the file should start with {" );
	}
	auto style = std::make_shared<SEModeStyle>();
	style->m_Name = TextOf( _Json, "name", "Unnamed" );
	if ( style->m_Name.empty() )
	{
		style->m_Name = "Unnamed";
	}
	style->m_Icon = ReadIcon( _Json.Find( "icon" ) );
	if ( const SEJson* font = _Json.Find( "font" ) )
	{
		style->m_FontFace = TextOf( *font, "face", "" );
		if ( style->m_FontFace == "pixel" )
		{
			style->m_FontFace.clear();
		}
		style->m_iFontHeight = NumberOf( *font, "height", 32, 8, 56 );
		style->m_bBold = FlagOf( *font, "bold" );
	}
	style->m_bTitleCase = FlagOf( _Json, "titleCase" );
	style->m_iMargin = NumberOf( _Json, "margin", 48, 0, 200 );
	style->m_iTightMargin = NumberOf( _Json, "tightMargin", style->m_iMargin, 0, 200 );
	style->m_Background = ReadLayers( _Json, "background", false );
	style->m_Keys = ReadLayers( _Json, "keys", true );
	style->m_Front = ReadLayers( _Json, "front", false );
	if ( _Json.Find( "border" ) )
	{
		style->m_Border = ReadLayers( _Json, "border", false );
	}
	else
	{
		style->m_Border = style->m_Background;
		style->m_Border.insert( style->m_Border.end(), style->m_Front.begin(), style->m_Front.end() );
	}
	style->m_Windows = ReadWindows( _Json, *style );
	return style;
}

void SEModeStyle::DrawLayers( const std::vector<SELayer>& _Layers, SECanvas& _Canvas, int _iFrame, const SEMusicFrame* _pMusic,
                              const SEKeyView* _pKey, const SERing* _pRing ) const
{
	SELayerDrawing drawing{ _Canvas, _pMusic, _pKey };
	drawing.m_pRing = _pRing;
	for ( const SELayer& layer : _Layers )
	{
		if ( _pKey && layer.m_uiWhen )
		{
			const unsigned now = ( _pKey->m_bDown ? SELayer::Held : SELayer::Idle ) | ( _pKey->m_bActive ? SELayer::Active : SELayer::Calm ) |
			                     ( _pKey->m_iIndex == 0 ? SELayer::First : SELayer::Rest ) |
			                     ( _pKey->m_iIndex + 1 == _pKey->m_iCrowd ? SELayer::Last : SELayer::NotLast );
			if ( ( now & layer.m_uiWhen ) != layer.m_uiWhen )
			{
				continue;
			}
		}
		drawing.m_fReact = ValueOf( layer, "music" ) ? static_cast<float>( layer.Number( "music" ) ) / 100.0f : 0.0f;
		drawing.m_iFrame = _iFrame;
		if ( ValueOf( layer, "speed" ) )
		{
			// Bass and beats push the animation ahead.
			drawing.m_iFrame = static_cast<int>( ( _iFrame + drawing.m_fReact * _pMusic->m_dTravel ) * layer.Number( "speed" ) / 100.0 );
		}
		layer.m_pType->m_fnDraw( drawing, layer );
	}
}

SETextPicture SEModeStyle::RenderText( const std::string& _Text ) const
{
	return SEText::Render( _Text, { m_FontFace, m_iFontHeight, m_bBold } );
}
