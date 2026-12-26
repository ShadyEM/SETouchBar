// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <chrono>
#include <cstdlib>

#include <Bar/SEBarSession.h>
#include <Bar/SEClock.h>
#include <Bar/SEComputer.h>

using namespace SEBarKeys;
using namespace SEComputer;

namespace
{

const int SETOUCHBAR_FRAMES_PER_SECOND = 50;
const long long SETOUCHBAR_NEXT_MODE_INTERVAL = 900;                                     // ms, while FN is held
const long long SETOUCHBAR_REPEAT_DELAY = 400, SETOUCHBAR_REPEAT_INTERVAL = 60;          // ms
const long long SETOUCHBAR_DIM_AFTER = 60 * 1000, SETOUCHBAR_DARK_AFTER = 5 * 60 * 1000; // ms without input

} // namespace

SEBarSession::SEBarSession( const SEBarControllerDescriptor* _pDescriptor, SEAppProfiles* _pProfiles, SENowPlaying* _pNowPlaying )
    : m_pDescriptor( _pDescriptor ), m_pProfiles( _pProfiles ), m_pNowPlaying( _pNowPlaying ), m_pBar( _pDescriptor->m_fnOpen() ),
      m_Screen( m_pBar->Width(), m_pBar->Height() ), m_Ring( m_pBar->Border() ), m_Border( m_Ring.Length(), m_pBar->Height() ),
      m_bCanChangeBrightness( CanChangeBrightness() )
{
	m_Screen.KeepTogether( m_pBar->KeepsKeysTogether() );
}

SEBarSession::~SEBarSession()
{
	for ( auto& [finger, press] : m_Presses )
	{
		Release( press.m_Key );
	}
}

void SEBarSession::Run( const std::atomic<bool>& _Stopping )
{
	using Clock = std::chrono::steady_clock;
	const auto start = Clock::now();
	m_llLastTouch = SEClock::Now();
	while ( !_Stopping )
	{
		ChooseKeys();
		const long long idle = IdleTime();
		const bool dark = idle > SETOUCHBAR_DARK_AFTER;
		if ( !dark || !m_bWasDark )
		{
			std::set<int> held;
			for ( const auto& [finger, press] : m_Presses )
			{
				if ( press.m_iView == m_iView )
				{
					held.insert( press.m_iPosition );
				}
			}
			for ( std::size_t i = 0; i < m_Keys.size() && m_bShift; ++i )
			{
				if ( m_Keys[i].m_Action == SEBarKey::Shift )
				{
					held.insert( static_cast<int>( i ) ); // lit while it is on
				}
			}
			const int hoverX = m_pBar->HoverX(), hover = hoverX < 0 ? -1 : m_Screen.KeyAt( hoverX );
			const SEMusicFrame music = m_pDescriptor->m_pMusic->GetFrame();
			const SEColor* pixels = m_Screen.Render( m_iFrame, held, &music, dark ? 0 : idle > SETOUCHBAR_DIM_AFTER ? 80 : 256, hover );
			DrawBorder( &music );
			m_pBar->Draw( JoinBorder( pixels ) );
		}
		m_bWasDark = dark;

		const auto next = start + std::chrono::milliseconds( ( m_iFrame + 1 ) * 1000LL / SETOUCHBAR_FRAMES_PER_SECOND );
		for ( ;; )
		{
			// Handle touches until the next frame is due. Rounded up: waking early
			// would draw the same frame twice.
			const auto left = std::chrono::ceil<std::chrono::milliseconds>( next - Clock::now() );
			SETouch touch;
			if ( !m_pBar->NextTouch( &touch, static_cast<int>( left.count() ) ) )
			{
				break;
			}
			Handle( touch, dark );
		}
		TurnVolume( m_pBar->TakeWheel() );
		RepeatHeldKeys();
		// Go by the clock, so a slow frame does not slow the animation.
		const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>( Clock::now() - start );
		m_iFrame = static_cast<int>( elapsed.count() * SETOUCHBAR_FRAMES_PER_SECOND / 1000 );
	}
	const std::vector<SEColor> black( static_cast<std::size_t>( m_pBar->Width() ) * m_pBar->Height() );
	m_pBar->Draw( black.data() );
}

void SEBarSession::DrawBorder( const SEMusicFrame* _pMusic )
{
	if ( m_Border.m_iWidth == 0 || m_iFrame < m_iNextBorder )
	{
		return;
	}
	m_iNextBorder = m_iFrame + 2; // half as often as the keys, as it is several times larger
	m_Border.Rect( 0, 0, m_Border.m_iWidth, m_Border.m_iHeight, SEInk::Black, 255 );
	m_Style->DrawLayers( m_Style->m_Border, m_Border, m_iFrame, _pMusic, nullptr, &m_Ring );
	m_pBar->DrawBorder( m_Border );
}

const SEColor* SEBarSession::JoinBorder( const SEColor* _pBar )
{
	if ( m_Border.m_iWidth == 0 )
	{
		return _pBar;
	}
	const int width = m_pBar->Width(), height = m_pBar->Height();
	if ( m_JoinedFrom.empty() )
	{
		for ( int i = 0; i < width * height; ++i )
		{
			const SERing::SESpot at = m_Ring.InPicture( i % width, m_Ring.m_iHeight - height + i / width );
			m_JoinedFrom.push_back( static_cast<std::size_t>( at.m_iY ) * m_Border.m_iWidth + at.m_iX );
		}
	}
	const auto [begin, end] = m_Screen.KeysSpan( m_iFrame );
	m_Joined.assign( _pBar, _pBar + static_cast<std::size_t>( width ) * height );
	for ( int y = 0; y < height; ++y )
	{
		const std::size_t row = static_cast<std::size_t>( y ) * width;
		for ( int x = 0; x < begin; ++x )
		{
			m_Joined[row + x] = m_Border.m_Pixels[m_JoinedFrom[row + x]];
		}
		for ( int x = end; x < width; ++x )
		{
			m_Joined[row + x] = m_Border.m_Pixels[m_JoinedFrom[row + x]];
		}
	}
	return m_Joined.data();
}

long long SEBarSession::IdleTime() const
{
	if ( m_pDescriptor->m_pSettings->m_StayBright || !m_pBar->DarkensWhenIdle() )
	{
		return 0;
	}
	return std::min( SEComputer::IdleTime(), SEClock::Now() - m_llLastTouch );
}

bool SEBarSession::IsPlain() const
{
	return m_pDescriptor->m_pSettings->m_Plain && !m_pDescriptor->m_bNeverPlain;
}

void SEBarSession::ChooseKeys()
{
	if ( m_iFrame >= m_iNextLook )
	{
		m_iNextLook = m_iFrame + SETOUCHBAR_FRAMES_PER_SECOND / 5;
		// Never blank the bar over windows that belong to nobody in particular.
		const std::string program = ForegroundProgram();
		if ( !program.empty() && program != m_Program )
		{
			m_Program = program;
			m_bAppHidden = false;
		}
		if ( m_pProfiles->Refresh() )
		{
			m_Shown.reset();
		}
	}
	const bool plain = IsPlain();
	if ( auto style = plain ? m_pDescriptor->m_pModes->Plain() : m_pDescriptor->m_pModes->Current(); style != m_Style )
	{
		// Not for each change made in the editor.
		const std::string id = plain ? "" : m_pDescriptor->m_pModes->CurrentId();
		m_bOtherMode = id != m_ModeId || !m_Style;
		m_Screen.SetMode( style, m_Style && m_bOtherMode && !plain, m_iFrame );
		m_Style = std::move( style );
		m_ModeId = id;
		m_Shown.reset();
	}
	const auto app = m_pDescriptor->m_pSettings->m_AppControls && !plain ? m_pProfiles->Find( m_Program ) : nullptr;
	const bool functionKeysShown = m_pDescriptor->m_pSettings->m_FunctionKeysFirst != m_bSwitched;
	const SEView wanted{ app, app && !m_bAppHidden, functionKeysShown, m_Typing, m_bShift };
	if ( !m_Shown || !( *m_Shown == wanted ) )
	{
		Show( wanted );
	}

	const bool playing = m_pNowPlaying->Playing();
	const std::string title = m_pNowPlaying->Title();
	for ( std::size_t i = 0; i < m_Keys.size(); ++i )
	{
		if ( m_Keys[i].m_bIsPlay )
		{
			m_Screen.SetLabel( static_cast<int>( i ), playing ? SEIcon::Pause : SEIcon::Play );
		}
		if ( m_Keys[i].m_Face.m_bTicker )
		{
			m_Screen.SetLabel( static_cast<int>( i ), title.empty() ? "NOTHING PLAYING" : title );
		}
	}
}

void SEBarSession::Show( const SEView& _View )
{
	std::vector<SEBarKey> keys{ PressKey( "ESC", SEInk::Red, eSEKeyCode::Escape ) };
	int keepLast = 1;
	if ( _View.m_Typing != eSETyping::Off )
	{
		const bool letters = _View.m_Typing == eSETyping::Letters;
		keys = letters ? LetterKeys( _View.m_bShift ) : NumberKeys( _View.m_bShift );
		keys.push_back( { { letters ? "123" : "ABC", SEInk::White }, letters ? SEBarKey::ShowNumbers : SEBarKey::ShowLetters, {} } );
		keys.push_back( { { "FN", SEInk::White }, SEBarKey::HideLetters, {} } );
		keepLast = 2;
	}
	else if ( _View.m_bAppShown )
	{
		for ( const SEAppKey& appKey : *_View.m_App )
		{
			SEBarKey key{ { appKey.m_Label, appKey.m_Color, appKey.m_bNowPlaying },
				          appKey.m_bNowPlaying ? SEBarKey::Nothing : SEBarKey::Press,
				          appKey.m_Shortcut };
			key.m_bIsPlay = appKey.m_Shortcut == std::vector<eSEKeyCode>{ eSEKeyCode::MediaPlay };
			keys.push_back( key );
		}
		keys.push_back( { { "KEYS", SEInk::White }, SEBarKey::HideApp, {} } );
	}
	else
	{
		for ( SEBarKey& key : _View.m_bFunctionKeys ? FunctionKeys() : MediaKeys( m_bCanChangeBrightness ) )
		{
			keys.push_back( key );
		}
		if ( _View.m_App )
		{
			keys.push_back( { { "APP", SEInk::White }, SEBarKey::ShowApp, {} } );
			++keepLast;
		}
		keys.push_back( { { "ABC", SEInk::White }, SEBarKey::ShowLetters, {} } );
		++keepLast;
		keys.push_back( { { "FN", SEInk::White }, SEBarKey::SwitchKeys, {} } );
	}
	std::vector<SEFace> faces;
	for ( const SEBarKey& key : keys )
	{
		faces.push_back( key.m_Face );
	}
	m_Keys.clear();
	// A capital should not make all the letters wipe in again.
	const bool sameKeys = m_Shown && m_Shown->m_Typing == _View.m_Typing && _View.m_Typing != eSETyping::Off;
	for ( int index : m_Screen.SetFaces( faces, keepLast, m_iFrame, m_bOtherMode && !sameKeys ) )
	{
		m_Keys.push_back( keys[index] );
	}
	m_bOtherMode = true;
	m_Shown = _View;
	++m_iView;
}

void SEBarSession::Handle( const SETouch& _Touch, bool _bDark )
{
	m_llLastTouch = SEClock::Now();
	if ( _Touch.m_Kind == SETouch::Down )
	{
		if ( _bDark )
		{
			return; // the first touch only wakes the bar
		}
		if ( UseHeldShift() )
		{
			m_bShift = true;
			ChooseKeys();
		}
		const int position = m_Screen.KeyAt( _Touch.m_iX );
		if ( position < 0 )
		{
			return; // beside the keys
		}
		const SEKeyPress press{ m_Keys[position], position, m_iView, m_llLastTouch + SETOUCHBAR_REPEAT_DELAY };
		m_Presses[_Touch.m_iFinger] = press;
		Act( press.m_Key );
	}
	else if ( _Touch.m_Kind == SETouch::Up )
	{
		const auto found = m_Presses.find( _Touch.m_iFinger );
		if ( found == m_Presses.end() )
		{
			return;
		}
		const SEKeyPress press = found->second;
		m_Presses.erase( found );
		Release( press.m_Key );
		if ( press.m_iView == m_iView && press.m_Key.m_Action != SEBarKey::Nothing )
		{
			m_Screen.Flash( press.m_iPosition, m_iFrame );
		}
		// Change the keys on lifting, so the finger is not left on another one.
		if ( !press.m_bUsedUp )
		{
			ChangeView( press.m_Key );
		}
		// Shift stays on for as long as a finger is on it.
		if ( UseHeldShift() )
		{
			m_bShift = true;
		}
		else if ( press.m_Key.m_Action == SEBarKey::Shift && press.m_bUsedUp )
		{
			m_bShift = false;
		}
	}
}

bool SEBarSession::UseHeldShift()
{
	bool held = false;
	for ( auto& [finger, press] : m_Presses )
	{
		if ( press.m_Key.m_Action == SEBarKey::Shift )
		{
			press.m_bUsedUp = held = true;
		}
	}
	return held;
}

void SEBarSession::ChangeView( const SEBarKey& _Key )
{
	const bool shift = m_bShift;
	m_bShift = false; // for one key only
	switch ( _Key.m_Action )
	{
	case SEBarKey::SwitchKeys:
		m_bSwitched = !m_bSwitched;
		break;
	case SEBarKey::HideApp:
		m_bAppHidden = true;
		break;
	case SEBarKey::ShowApp:
		m_bAppHidden = false;
		break;
	case SEBarKey::ShowLetters:
		m_Typing = eSETyping::Letters;
		break;
	case SEBarKey::ShowNumbers:
		m_Typing = eSETyping::Numbers;
		break;
	case SEBarKey::HideLetters:
		m_Typing = eSETyping::Off;
		break;
	case SEBarKey::Shift:
		m_bShift = !shift;
		break;
	default:
		break;
	}
}

void SEBarSession::Act( const SEBarKey& _Key )
{
	if ( _Key.m_Action == SEBarKey::Dimmer )
	{
		ChangeBrightness( -1 );
	}
	if ( _Key.m_Action == SEBarKey::Brighter )
	{
		ChangeBrightness( 1 );
	}
	if ( _Key.m_Action != SEBarKey::Press )
	{
		return;
	}
	for ( eSEKeyCode code : _Key.m_Shortcut )
	{
		SendKey( code, true );
	}
	if ( _Key.m_Shortcut.size() > 1 ) // a shortcut happens at once, a single key can be held
	{
		for ( auto code = _Key.m_Shortcut.rbegin(); code != _Key.m_Shortcut.rend(); ++code )
		{
			SendKey( *code, false );
		}
	}
}

void SEBarSession::Release( const SEBarKey& _Key )
{
	if ( _Key.m_Action == SEBarKey::Press && _Key.m_Shortcut.size() == 1 )
	{
		SendKey( _Key.m_Shortcut[0], false );
	}
}

void SEBarSession::TurnVolume( int _iSteps )
{
	const eSEKeyCode key = _iSteps > 0 ? eSEKeyCode::VolumeUp : eSEKeyCode::VolumeDown;
	for ( int i = 0; i < std::abs( _iSteps ); ++i )
	{
		SendKey( key, true );
		SendKey( key, false );
	}
}

bool SEBarSession::Repeats( const SEBarKey& _Key )
{
	if ( _Key.m_Action == SEBarKey::Dimmer || _Key.m_Action == SEBarKey::Brighter )
	{
		return true;
	}
	if ( _Key.m_Action != SEBarKey::Press || _Key.m_Shortcut.size() != 1 )
	{
		return false;
	}
	const eSEKeyCode code = _Key.m_Shortcut[0];
	return code != eSEKeyCode::VolumeMute && !( code >= eSEKeyCode::MediaNext && code <= eSEKeyCode::MediaPlay );
}

void SEBarSession::RepeatHeldKeys()
{
	const long long now = SEClock::Now();
	for ( auto& [finger, press] : m_Presses )
	{
		if ( now < press.m_llRepeatAt )
		{
			continue;
		}
		if ( press.m_Key.m_Action == SEBarKey::SwitchKeys && !IsPlain() )
		{
			m_pDescriptor->m_pModes->Next();
			m_pDescriptor->m_fnOnMode();
			press.m_bUsedUp = true;
			press.m_llRepeatAt = now + SETOUCHBAR_NEXT_MODE_INTERVAL;
			m_llLastTouch = now;
			continue;
		}
		if ( !Repeats( press.m_Key ) )
		{
			continue;
		}
		Act( press.m_Key );
		press.m_llRepeatAt = now + SETOUCHBAR_REPEAT_INTERVAL;
		m_llLastTouch = now; // a held finger keeps the bar awake
	}
}
