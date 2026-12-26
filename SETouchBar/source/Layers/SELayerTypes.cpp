// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <Layers/SELayerTypes.h>
#include <Layers/SEShapeLayers.h>
#include <Layers/SEKeyLayers.h>
#include <Layers/SEComputerLayers.h>
#include <Layers/SESceneryLayers.h>
#include <Layers/SEGameLayers.h>

namespace
{

using F = SELayerField;
constexpr int SETOUCHBAR_MANY = 1000;

F Color( const char* _szName, const char* _szFallback, const char* _szHelp )
{
	return { _szName, F::OneColor, _szFallback, 0, 0, _szHelp };
}

F Colors( const char* _szName, const char* _szFallback, const char* _szHelp )
{
	return { _szName, F::Colors, _szFallback, 0, 0, _szHelp };
}

F Maybe( const char* _szName, const char* _szHelp )
{
	return { _szName, F::OptionalColor, "", 0, 0, _szHelp };
}

F Number( const char* _szName, const char* _szFallback, int _iLow, int _iHigh, const char* _szHelp )
{
	return { _szName, F::Number, _szFallback, _iLow, _iHigh, _szHelp };
}

F Opacity( const char* _szFallback )
{
	return Number( "opacity", _szFallback, 0, 100, "0 is invisible, 100 is solid" );
}

F Speed()
{
	return Number( "speed", "100", 0, 400, "100 is normal, 0 stands still" );
}

F Music( const char* _szFallback )
{
	return Number( "music", _szFallback, 0, 200, "How much it follows the music, 0 for not at all" );
}

std::vector<F> With( std::vector<F> _Fields, std::vector<F> _More )
{
	_Fields.insert( _Fields.end(), _More.begin(), _More.end() );
	return _Fields;
}

std::vector<F> Insets( const char* _szSides, const char* _szEnds )
{
	return { Number( "left", _szSides, 0, 200, "Gap at the left" ), Number( "right", _szSides, 0, 200, "Gap at the right" ),
		     Number( "top", _szEnds, 0, 59, "Gap at the top" ), Number( "bottom", _szEnds, 0, 59, "Gap at the bottom" ) };
}

} // namespace

const std::vector<SELayerType>& SELayerTypes::GetAll()
{
	static const std::vector<SELayerType> types = {
		{ "box", true, true, "A filled box: plain, a gradient, rounded or see-through",
		  With( { Colors( "color", "#303030", "Fill" ), Maybe( "to", "Fades to this color at the bottom" ),
		          Number( "radius", "0", 0, 30, "Roundness of the corners" ) },
		        With( Insets( "0", "0" ), { Opacity( "100" ), Music( "0" ) } ) ),
		  SEShapeLayers::DrawBox },
		{ "outline", true, true, "A frame",
		  With( { Colors( "color", "#ffffff", "Line" ), Number( "thickness", "2", 1, 12, "Thickness of the line" ) },
		        With( Insets( "4", "4" ), { Opacity( "100" ), Music( "0" ) } ) ),
		  SEShapeLayers::DrawOutline },
		{ "bevel", true, true, "A raised edge; swap the colors for a pressed look",
		  With( { Colors( "light", "#ffffff", "Top and left" ), Colors( "dark", "#404040", "Bottom and right" ),
		          Number( "thickness", "3", 1, 12, "Thickness of the edge" ) },
		        Insets( "2", "4" ) ),
		  SEShapeLayers::DrawBevel },
		{ "label",
		  true,
		  false,
		  "The key's text or icon",
		  { Colors( "color", "#ffffff", "Text" ), Maybe( "to", "Fades to this color at the bottom" ), Maybe( "glint", "A gleam that sweeps across" ),
		    Number( "down", "0", -30, 30, "Moves it down, or up if negative" ), Number( "left", "12", 0, 200, "Gap at the left" ),
		    Number( "right", "12", 0, 200, "Gap at the right" ), Music( "0" ) },
		  SEKeyLayers::DrawLabel },
		{ "divider",
		  true,
		  false,
		  "A line at the right end of the key",
		  { Colors( "color", "#606060", "Line" ), Number( "thickness", "2", 1, 12, "Thickness of the line" ),
		    Number( "top", "12", 0, 59, "Gap at the top" ), Number( "bottom", "12", 0, 59, "Gap at the bottom" ),
		    Number( "dotted", "0", 0, 1, "1 for dots" ) },
		  SEShapeLayers::DrawDivider },
		{ "slashes",
		  true,
		  false,
		  "Leaning rainbow stripes between keys",
		  { Colors( "colors", "#ff0000 #ffff00 #00ff00 #00ffff", "Stripes" ), Colors( "paper", "#000000", "The key itself" ),
		    Number( "thickness", "12", 4, 20, "Thickness of a stripe" ), Number( "inset", "8", 0, 24, "Gap at the top and bottom" ), Music( "0" ) },
		  SEKeyLayers::DrawSlashes },
		{ "tape-border",
		  true,
		  false,
		  "A drifting border that races while the key is held",
		  { Colors( "colors", "#ff0000 #ffff00 #00ff00 #00ffff", "At rest" ), Colors( "loading", "#ffff00 #0000ff", "While held" ),
		    Number( "thickness", "8", 2, 20, "Thickness of the border" ), Speed(), Music( "0" ) },
		  SEKeyLayers::DrawTapeBorder },
		{ "analyzer", true, false, "Bars that follow the sound",
		  With( { Color( "low", "#00c800", "Bottom" ), Color( "middle", "#e6dc00", "Middle" ), Color( "high", "#f01e00", "Top" ) },
		        With( Insets( "4", "6" ), { Opacity( "51" ), Speed(), Music( "100" ) } ) ),
		  SEKeyLayers::DrawAnalyzer },
		{ "flower",
		  true,
		  false,
		  "A flower with a color going around",
		  { Colors( "petals", "#00c828", "Petals" ), Colors( "turning", "#ff281e", "The petal going around" ),
		    Colors( "center", "#ffe100", "Middle" ), Number( "left", "26", 0, 200, "Gap at the left" ), Speed(), Music( "0" ) },
		  SEKeyLayers::DrawFlower },
		{ "buddy",
		  true,
		  false,
		  "A little person, bobbing",
		  { Colors( "colors", "#46b432 #3c82e6", "Taking turns along the keys" ), Number( "left", "27", 0, 200, "Gap at the left" ), Speed(),
		    Music( "0" ) },
		  SEKeyLayers::DrawBuddy },
		{ "cursor",
		  true,
		  false,
		  "A blinking block after the text",
		  { Colors( "color", "#ffffff", "Block" ), Speed(), Music( "0" ) },
		  SEKeyLayers::DrawCursor },
		{ "underline",
		  true,
		  false,
		  "A line that visits each key",
		  { Colors( "color", "#ffffff", "Line" ), Number( "top", "46", 0, 57, "Gap at the top" ), Speed(), Music( "0" ) },
		  SEKeyLayers::DrawUnderline },
		{ "focus", true, false, "Dotted lines at the top and bottom", With( { Colors( "color", "#000000", "Dots" ) }, Insets( "10", "12" ) ),
		  SEKeyLayers::DrawFocus },
		{ "shine", true, false, "Light that sweeps across",
		  With( { Colors( "color", "#ffffff", "Light" ), Number( "width", "60", 10, 300, "Width of the light" ) },
		        With( Insets( "10", "8" ), { Opacity( "27" ), Speed(), Music( "0" ) } ) ),
		  SEKeyLayers::DrawShine },
		{ "ants", true, false, "Marching dashes that visit each key",
		  With( { Colors( "color", "#000000", "Dashes" ) }, With( Insets( "18", "12" ), { Speed(), Music( "0" ) } ) ), SEKeyLayers::DrawAnts },
		{ "scanlines", true, true, "Fine lines, like an old screen",
		  With( { Colors( "color", "#000000", "Lines" ), Number( "step", "3", 2, 12, "Distance between lines" ) },
		        With( Insets( "0", "0" ), { Opacity( "43" ), Music( "0" ) } ) ),
		  SEShapeLayers::DrawScanlines },

		{ "equalizer", true, true, "Bars that show the notes, low at the left and high at the right",
		  With( { Color( "color", "#00c878", "Bottom" ), Color( "to", "#ffff50", "Top" ), Number( "width", "12", 2, 100, "Width of a bar" ),
		          Number( "step", "4", 1, 20, "Height of the blocks" ) },
		        With( Insets( "0", "0" ), { Opacity( "100" ), Music( "100" ) } ) ),
		  SEShapeLayers::DrawEqualizer },
		{ "drift",
		  false,
		  true,
		  "Soft light drifting by",
		  { Color( "color", "#ffffff", "Light" ), Opacity( "35" ), Speed(), Music( "0" ) },
		  SESceneryLayers::DrawDrift },
		{ "raster-bars",
		  false,
		  true,
		  "Stripes rolling down",
		  { Colors( "colors", "#68372b #6f4f25 #b8c76f #9ad284 #70a4b2 #6f3d86", "Stripes" ), Speed(), Music( "0" ) },
		  SEComputerLayers::DrawRasterBars },
		{ "copper-bars",
		  false,
		  true,
		  "Glowing bars that swing up and down",
		  { Number( "count", "3", 1, 8, "How many" ), Speed(), Music( "0" ) },
		  SEComputerLayers::DrawCopperBars },
		{ "ball",
		  false,
		  true,
		  "A bouncing checkered ball",
		  { Colors( "colors", "#ffffff #e61414", "Checks" ), Speed(), Music( "0" ) },
		  SEComputerLayers::DrawBall },
		{ "progress",
		  false,
		  true,
		  "Blocks running along the edges",
		  { Color( "color", "#0000a0", "Blocks" ), Number( "thickness", "3", 1, 20, "Thickness" ), Speed(), Music( "0" ) },
		  SEComputerLayers::DrawProgress },
		{ "checker",
		  false,
		  true,
		  "A fine checkerboard",
		  { Colors( "colors", "#ffffff #000000", "Squares" ), Number( "size", "2", 1, 30, "Size of a square" ), Music( "0" ) },
		  SEComputerLayers::DrawChecker },
		{ "diagonals",
		  false,
		  true,
		  "Moving diagonal stripes",
		  { Colors( "colors", "#55ffff #ff55ff", "Stripes" ), Number( "size", "8", 1, 60, "Width of a stripe" ), Speed(), Music( "0" ) },
		  SEComputerLayers::DrawDiagonals },
		{ "meadow", false, true, "Green hills under a blue sky", { Speed() }, SESceneryLayers::DrawMeadow },
		{ "loading",
		  false,
		  true,
		  "Bands rolling by, like a border while a tape loads",
		  { Colors( "tone", "#ff0000 #00ffff", "During the tone at the start" ), Colors( "data", "#0000ff #ffff00", "After that" ),
		    Number( "size", "30", 5, 200, "Height of a band during the tone" ), Speed(), Music( "0" ) },
		  SEComputerLayers::DrawLoading },
		{ "hills",
		  false,
		  true,
		  "Hills going by",
		  { Color( "color", "#8bac0f", "Hills" ), Number( "height", "44", 4, 60, "Height" ), Speed(), Music( "0" ) },
		  SESceneryLayers::DrawHills },
		{ "clouds",
		  false,
		  true,
		  "Clouds going by",
		  { Color( "color", "#ffffff", "Clouds" ), Opacity( "35" ), Speed(), Music( "0" ) },
		  SESceneryLayers::DrawClouds },
		{ "ground",
		  false,
		  true,
		  "Ground going by",
		  { Color( "color", "#0f380f", "Ground" ), Color( "marks", "#306230", "Marks" ), Speed(), Music( "0" ) },
		  SESceneryLayers::DrawGround },
		{ "beam",
		  false,
		  true,
		  "A glow that rolls down the screen",
		  { Color( "color", "#1a0d00", "Background" ), Color( "beam", "#6e3e00", "Glow" ), Speed(), Music( "0" ) },
		  SEComputerLayers::DrawBeam },
		{ "mosaic",
		  false,
		  true,
		  "Flickering blocks at the top and bottom",
		  { Colors( "colors", "#ff0000 #00ff00 #ffff00 #0000ff #ff00ff #00ffff", "Blocks" ), Speed(), Music( "0" ) },
		  SEComputerLayers::DrawMosaic },
		{ "code-rain",
		  false,
		  true,
		  "Falling symbols",
		  { Color( "color", "#00e63c", "Symbols" ), Color( "head", "#c8ffc8", "The first of each column" ), Speed(), Music( "0" ) },
		  SEComputerLayers::DrawCode },
		{ "sunset",
		  false,
		  true,
		  "Suns on the horizon",
		  { Color( "sky", "#1e0046", "Top of the sky" ), Color( "glow", "#ff4682", "The horizon" ), Color( "sun", "#ffe650", "Top of the sun" ),
		    Color( "sunset", "#ff3c8c", "Bottom of the sun" ), Number( "size", "34", 5, 80, "Size of the sun" ), Speed(), Music( "0" ) },
		  SESceneryLayers::DrawSunset },
		{ "grid",
		  false,
		  true,
		  "A floor of lines rushing closer",
		  { Color( "floor", "#140032", "Floor" ), Color( "across", "#00e6ff", "Lines across" ), Color( "along", "#c800dc", "Lines ahead" ), Speed(),
		    Music( "0" ) },
		  SESceneryLayers::DrawGrid },
		{ "chase",
		  false,
		  true,
		  "A robot collecting gems, with beetles after it",
		  { Color( "runner", "#28dcc8", "The robot in front" ), Colors( "chasers", "#ff7828 #c85aff #b4e632", "The beetles" ),
		    Color( "gems", "#ffe678", "Gems" ), Speed(), Music( "0" ) },
		  SEGameLayers::DrawChase },
		{ "twinkle",
		  false,
		  true,
		  "Twinkling stars",
		  { Color( "color", "#ffffff", "Stars" ), Number( "count", "160", 1, SETOUCHBAR_MANY, "How many" ), Speed(), Music( "0" ) },
		  SESceneryLayers::DrawTwinkle },
		{ "saucers",
		  false,
		  true,
		  "Flying saucers and a small rocket",
		  { Colors( "colors", "#ff00ff #00ffff", "Rows" ), Color( "ship", "#00ff00", "Ship" ), Color( "shot", "#ffff00", "Shot" ), Speed(),
		    Music( "0" ) },
		  SEGameLayers::DrawSaucers },
		{ "falling-blocks",
		  false,
		  true,
		  "Puzzle pieces falling",
		  { Colors( "colors", "#00f0f0 #f0f000 #aa00f0 #f0a000 #1e3cf0 #00e600 #f00000", "Pieces" ), Speed(), Music( "0" ) },
		  SEGameLayers::DrawBlocks },
		{ "maze",
		  false,
		  true,
		  "A maze with gems in it",
		  { Color( "wall", "#283cff", "Walls" ), Color( "gems", "#ffe678", "Gems" ), Number( "size", "20", 8, 60, "Width of a path" ), Music( "0" ) },
		  SEGameLayers::DrawMaze },
		{ "snakes",
		  false,
		  true,
		  "Snakes going around the edge",
		  { Color( "color", "#223014", "Snakes" ), Number( "count", "3", 1, 10, "How many" ), Number( "length", "34", 2, 120, "Length" ), Speed(),
		    Music( "0" ) },
		  SEGameLayers::DrawSnakes },
		{ "fire",
		  false,
		  true,
		  "Flames that rise with the sound",
		  { Color( "smoke", "#000000", "Above the flames" ), Color( "ember", "#be1400", "Outer flames" ), Color( "flame", "#ffaa00", "Flames" ),
		    Color( "core", "#ffffc8", "Hottest" ), Number( "height", "25", -60, 100, "Height of the flames" ), Speed(), Music( "100" ) },
		  SESceneryLayers::DrawFire },
		{ "plasma",
		  false,
		  true,
		  "Flowing rainbow colors",
		  { Number( "detail", "100", 10, 400, "Fineness" ), Opacity( "100" ), Speed(), Music( "0" ) },
		  SESceneryLayers::DrawPlasma },
		{ "warp",
		  false,
		  true,
		  "Stars rushing past",
		  { Color( "far", "#5a5aa0", "Far away" ), Color( "near", "#ffffff", "Close" ), Number( "count", "260", 1, SETOUCHBAR_MANY, "How many" ),
		    Speed(), Music( "0" ) },
		  SESceneryLayers::DrawWarp },
		{ "lava",
		  false,
		  true,
		  "Blobs rising and sinking",
		  { Color( "top", "#3c005a", "Liquid at the top" ), Color( "bottom", "#82005a", "Liquid at the bottom" ),
		    Color( "edge", "#ff3c14", "Edge of a blob" ), Color( "core", "#ffd23c", "Middle of a blob" ), Speed(), Music( "0" ) },
		  SESceneryLayers::DrawLava },
		{ "fighters",
		  false,
		  true,
		  "Pairs of fighters trading blows",
		  { Colors( "colors", "#ff7828 #28c8b4", "Fighters" ), Color( "spark", "#fff0a0", "Where a blow lands" ),
		    Number( "spacing", "270", 90, 1100, "Distance between pairs" ), Number( "bottom", "2", 0, 20, "Gap at the bottom" ), Speed(),
		    Music( "0" ) },
		  SEGameLayers::DrawFighters },
		{ "health-bars",
		  false,
		  true,
		  "Two bars that run down, round after round",
		  { Color( "color", "#50dc3c", "What is left" ), Color( "low", "#ff5028", "Blinks when nearly empty" ),
		    Color( "lost", "#501428", "What is gone" ), Color( "frame", "#ffffff", "Frame" ), Number( "thickness", "6", 2, 30, "Thickness" ),
		    Number( "top", "3", 2, 50, "Gap at the top" ), Speed(), Music( "0" ) },
		  SEGameLayers::DrawHealth },
		{ "energy",
		  false,
		  true,
		  "Balls of energy that fly in and collide",
		  { Colors( "colors", "#a050ff #ffb428", "From the left and the right" ), Number( "size", "14", 3, 28, "Size of a ball" ), Speed(),
		    Music( "0" ) },
		  SEGameLayers::DrawEnergy },
		{ "lightning",
		  false,
		  true,
		  "Lightning now and then",
		  { Color( "color", "#78dcd2", "Lightning" ), Number( "count", "5", 1, 30, "How many bolts" ), Speed(), Music( "0" ) },
		  SESceneryLayers::DrawLightning },
		{ "embers",
		  false,
		  true,
		  "Sparks drifting up",
		  { Colors( "colors", "#ff8c32 #ffd278", "Sparks" ), Number( "count", "120", 1, 1000, "How many" ), Speed(), Music( "0" ) },
		  SESceneryLayers::DrawEmbers },
	};
	return types;
}

const SELayerType* SELayerTypes::Find( const std::string& _Name )
{
	for ( const SELayerType& type : GetAll() )
	{
		if ( _Name == type.m_szName )
		{
			return &type;
		}
	}
	return nullptr;
}
