// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include <Drawing/SECanvas.h>
#include <Modes/SEJson.h>
#include <Text/SEText.h>
#include <Layers/SELayer.h>

constexpr int SETOUCHBAR_ICON_SIZE = 16;

/// The windows of all programs: "frame" in "windows".
struct SEFrameStyle
{
	enum eSECorners
	{
		Square,
		Small, // slightly round
		Round
	};

	eSECorners m_Corners = Round;
	SEColor m_Border, m_Title, m_TitleText; // the title's are for the active window
};

/// How a look dresses Windows itself: "windows" in its file. What is left out
/// there is worked out from the rest of the look.
struct SEWindowsStyle
{
	enum eSESound
	{
		Bell,
		Beep,
		Soft
	};

	SEColor m_Accent, m_Taskbar;
	bool m_bDark = false; // programs in dark mode
	std::vector<SELayer> m_Wallpaper;
	int m_iRows = 360; // pixels from top to bottom of the wallpaper; few make large blocks
	int m_iMoment = 0; // of the animation, in frames
	int m_iEmblem = 0; // height of the icon in the middle, in percent
	SEColor m_Pointer = SEInk::White, m_PointerLine = SEInk::Black;
	bool m_bBlocky = false; // the pointer
	eSESound m_Sound = Bell;
	int m_iPitch = 100;
	SEFrameStyle m_Frame;
};

struct SEModeStyle
{
	std::string m_Name;
	std::vector<std::uint32_t> m_Icon; // SETOUCHBAR_ICON_SIZE squared, as 0xffrrggbb, or 0 for clear
	std::string m_FontFace;            // empty: the pixel font
	int m_iFontHeight = 32;
	bool m_bBold = false;
	bool m_bTitleCase = false; // Esc rather than ESC
	int m_iMargin = 48;        // room a key needs besides its text
	int m_iTightMargin = 48;   // the same when there are many keys
	std::vector<SELayer> m_Background, m_Keys, m_Front;
	std::vector<SELayer> m_Border; // around the screen; the background and front unless the look says otherwise
	SEWindowsStyle m_Windows;

	/// Throws SEJsonError with a message for people.
	static std::shared_ptr<const SEModeStyle> Read( const SEJson& _Json );

	void DrawLayers( const std::vector<SELayer>& _Layers, SECanvas& _Canvas, int _iFrame, const SEMusicFrame* _pMusic, const SEKeyView* _pKey,
	                 const SERing* _pRing = nullptr ) const;
	SETextPicture RenderText( const std::string& _Text ) const;
};

/// The words "when" can be made of, and combinations the editor offers.
extern const std::vector<const char*> SETOUCHBAR_WHEN_CHOICES;
