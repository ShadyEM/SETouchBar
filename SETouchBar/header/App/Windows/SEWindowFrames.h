// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <map>

#include <windows.h>

#include <Modes/SEModeStyle.h>

/// Gives the windows of all programs the corners, border and title bar of a look,
/// also those that open later. Needs Windows 11, and a message loop on the thread
/// that uses it. Programs that draw their own title bar keep its color.
class SEWindowFrames
{
public:
	SEWindowFrames() = default;
	~SEWindowFrames();
	SEWindowFrames( const SEWindowFrames& ) = delete;
	SEWindowFrames& operator=( const SEWindowFrames& ) = delete;

	/// Whether this Windows can do it. Any window of our own will do to find out.
	static bool IsAvailable( HWND _Window );

	/// Instead of the look they wear now, if any. With high contrast they wear none.
	void Wear( const SEFrameStyle& _Style );

	/// Corners become what they were. Windows does not tell which colors a program
	/// had chosen for itself, so all go back to the normal ones.
	void TakeOff();

private:
	static void CALLBACK OnEvent( HWINEVENTHOOK _Hook, DWORD _dwEvent, HWND _Window, LONG _lObject, LONG _lChild, DWORD _dwThread, DWORD _dwTime );

	void Dress( HWND _Window );
	void Activate( HWND _Window );

	static SEWindowFrames* s_pWorn; // Windows passes nothing of ours to OnEvent

	SEFrameStyle m_Style;
	std::map<HWND, DWORD> m_Corners; // of each window we dressed, from before
	HWND m_Active = nullptr;
	HWINEVENTHOOK m_hOpened = nullptr, m_hActivated = nullptr;
};
