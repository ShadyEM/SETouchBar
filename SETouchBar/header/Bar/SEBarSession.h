// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <atomic>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <Apps/SEAppProfiles.h>
#include <Bar/SEBarController.h>
#include <Bar/SEBarKeys.h>
#include <Bar/SEBarScreen.h>
#include <Bar/SEBarSurface.h>
#include <Music/SENowPlaying.h>

/// One connection to the bar, from opening it to losing it or being stopped.
class SEBarSession
{
public:
	SEBarSession( const SEBarControllerDescriptor* _pDescriptor, SEAppProfiles* _pProfiles, SENowPlaying* _pNowPlaying );

	~SEBarSession();

	void Run( const std::atomic<bool>& _Stopping );

private:
	struct SEKeyPress
	{
		SEBarKey m_Key;
		int m_iPosition, m_iView;
		long long m_llRepeatAt;
		bool m_bUsedUp = false; // held FN: already changed the mode
	};

	long long IdleTime() const;

	bool IsPlain() const;

	void ChooseKeys();

	/// The keys for typing, which take the place of all others.
	enum class eSETyping
	{
		Off,
		Letters,
		Numbers
	};

	struct SEView
	{
		std::shared_ptr<const SEAppKeys> m_App;
		bool m_bAppShown, m_bFunctionKeys;
		eSETyping m_Typing;
		bool m_bShift;

		bool operator==( const SEView& _O ) const
		{
			if ( m_Typing != _O.m_Typing || m_Typing != eSETyping::Off )
			{
				return m_Typing == _O.m_Typing && m_bShift == _O.m_bShift;
			}
			return m_App == _O.m_App && m_bAppShown == _O.m_bAppShown && ( m_bAppShown || m_bFunctionKeys == _O.m_bFunctionKeys );
		}
	};

	void Show( const SEView& _View );

	void Handle( const SETouch& _Touch, bool _bDark );

	/// Whether a finger is on Shift. If so, notes that it is used for another key.
	bool UseHeldShift();

	void Act( const SEBarKey& _Key );

	void Release( const SEBarKey& _Key );

	/// Changes which keys are shown, if that is what the key is for.
	void ChangeView( const SEBarKey& _Key );

	/// Turning the wheel over the bar changes the volume.
	void TurnVolume( int _iSteps );

	void DrawBorder( const SEMusicFrame* _pMusic );

	/// Carries the border on beside the keys.
	const SEColor* JoinBorder( const SEColor* _pBar );

	static bool Repeats( const SEBarKey& _Key );

	void RepeatHeldKeys();

	const SEBarControllerDescriptor* m_pDescriptor;
	SEAppProfiles* m_pProfiles;
	SENowPlaying* m_pNowPlaying;
	std::unique_ptr<SEBarSurface> m_pBar;
	SEBarScreen m_Screen;
	const SERing m_Ring; // around the screen, if the bar has that
	SECanvas m_Border;
	std::vector<SEColor> m_Joined;         // the bar with the border beside its keys
	std::vector<std::size_t> m_JoinedFrom; // where each pixel of that is in the border
	bool m_bCanChangeBrightness = true;
	std::vector<SEBarKey> m_Keys; // as shown, left to right
	std::optional<SEView> m_Shown;
	std::map<int, SEKeyPress> m_Presses; // by finger
	std::string m_Program;
	long long m_llLastTouch = 0;
	int m_iFrame = 0, m_iNextLook = 0, m_iNextBorder = 0, m_iView = 0;
	std::shared_ptr<const SEModeStyle> m_Style;
	std::string m_ModeId;
	bool m_bOtherMode = true; // rather than a change to the same one
	bool m_bSwitched = false, m_bAppHidden = false, m_bWasDark = false, m_bShift = false;
	eSETyping m_Typing = eSETyping::Off;
};
