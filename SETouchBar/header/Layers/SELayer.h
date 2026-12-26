// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include <Drawing/SECanvas.h>
#include <Drawing/SERing.h>
#include <Text/SEText.h>
#include <Music/SEMusicFrame.h>

struct SEKeyView
{
	int m_iIndex; // from the left
	int m_iX, m_iWidth;
	SEColor m_Color;
	const SETextPicture* m_pText;
	bool m_bScrolls; // text that moves if it does not fit
	bool m_bDown;    // held, or in the lit half of a flash
	bool m_bActive;  // held, flashing or appearing
	int m_iCrowd;    // how many keys share the bar
	bool m_bTight;   // a page of letters: room for the text only
};

struct SELayerField
{
	enum eSEKind
	{
		Number,
		OneColor,
		Colors,
		OptionalColor
	};

	const char* m_szName;
	eSEKind m_Kind;
	const char* m_szFallback;
	int m_iLow, m_iHigh;
	const char* m_szHelp;
};

struct SEColorSpec
{
	enum eSEKind
	{
		Fixed,
		Key,
		Contrast
	} m_Kind = Fixed; // Contrast: readable on the key's color

	SEColor m_Color;
};

struct SELayerDrawing;
struct SELayer;

struct SELayerType
{
	const char* m_szName;
	bool m_bOnKeys, m_bOnBar; // where it can be used
	const char* m_szHelp;
	std::vector<SELayerField> m_Fields;
	void ( *m_fnDraw )( SELayerDrawing&, const SELayer& );
};

struct SELayer
{
	enum eSEWhen : unsigned
	{
		Held = 1,
		Idle = 2,
		Active = 4,
		Calm = 8,
		First = 16,
		Rest = 32,
		Last = 64,
		NotLast = 128
	};

	int Number( const char* _szName ) const;
	bool Has( const char* _szColor ) const;
	int ColorCount( const char* _szName ) const;
	/// Lists of colors take turns along the keys.
	SEColor Color( const char* _szName, const SEKeyView* _pKey, int _iTurn ) const;

	int Amount() const { return Number( "opacity" ) * 255 / 100; }

	struct SEValue
	{
		int m_iNumber = 0;
		std::vector<SEColorSpec> m_Colors;
	};

	const SELayerType* m_pType = nullptr;
	unsigned m_uiWhen = 0;
	std::vector<SEValue> m_Values; // like type->fields
};

struct SELayerDrawing
{
	SECanvas& m_Canvas;
	const SEMusicFrame* m_pMusic;
	const SEKeyView* m_pKey;         // null for layers over the whole bar
	const SERing* m_pRing = nullptr; // if the picture is a border around the screen
	int m_iFrame = 0;                // 50 a second, adjusted by the layer's speed and the music
	float m_fReact = 0.0f;           // the layer's music setting: 0 ignores the music, 1 follows it
	int m_iTaken = 0;                // room at the right end of the key used up by slashes

	float Beat() const { return m_fReact * m_pMusic->m_fBeat; }

	float Bass() const { return m_fReact * m_pMusic->m_fBass; }

	float Level() const { return m_fReact * m_pMusic->m_fLevel; }

	/// How strong the notes are for a place along the bar: low at the left, high at the right.
	float BandAt( int _iX ) const;
};
