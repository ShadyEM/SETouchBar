// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include <windows.h>
#include <shellapi.h>

#include <App/Windows/SEWindowFrames.h>
#include <Bar/SEBarController.h>
#include <Bar/SEBarScreen.h>
#include <Modes/SEModeLibrary.h>
#include <Music/SEMusicAnalyzer.h>

/// Once turned on, the controller cannot show its built-in keys again until
/// Windows restarts. So Stop goes to Plain, where the app draws ordinary keys.

enum class eSEState
{
	Off,
	Starting,
	Running,
	Plain
};

/// The window and tray icon that start and stop the keys and choose their look.
/// They show on the Touch Bar, on a strip on the screen, or both. A computer
/// without a Touch Bar has only the strip: then Start and Stop are about that,
/// and the state is never Starting or Plain.
class SEMainWindow
{
public:
	static constexpr wchar_t WindowClass[] = L"SETouchBar";
	/// Sent when the look was taken off Windows by another copy of the app.
	static constexpr wchar_t WindowsLookMessage[] = L"SETouchBarWindowsLook";

	/// _bScreenOnly: leave the Touch Bar alone, if there is one.
	explicit SEMainWindow( bool _bScreenOnly );

	/// _bSignIn: Windows opened the app at sign-in. Stay in the tray, and carry on
	/// as the user left it.
	int Run( HINSTANCE _Instance, bool _bInTray, bool _bSignIn );

private:
	static constexpr int PreviewWidth = 1100, PreviewHeight = 60; // of the bar's pixels

	static LRESULT CALLBACK Procedure( HWND _Window, UINT _uiMessage, WPARAM _W, LPARAM _L );

	LRESULT Handle( UINT _uiMessage, WPARAM _W, LPARAM _L );

	HWND Control( const wchar_t* _wszType, const wchar_t* _wszText, DWORD _dwStyle, int _iId );

	void CreateControls();

	int Scaled( int _iSize ) const { return MulDiv( _iSize, GetDpiForWindow( m_Window ), 96 ); }

	HFONT Font( int _iSize, int _iWeight ) const;

	void LayOut();

	void PaintBanner();

	/// The start of the bar as the chosen mode draws it.
	void PaintPreview( HDC _Dc );

	void FillModes();

	void DrawMode( const DRAWITEMSTRUCT& _Item );

	void ModeChanged();

	/// Shows every built-in mode once, then goes back to the one before.
	void StartDemo();

	void StepDemo();

	void EndDemo( bool _bGoBack );

	void SetState( eSEState _State, const wchar_t* _wszDetail );

	void Command( int _iId );

	void Start( bool _bSignIn );

	void Started( DWORD _dwCode );

	void LoadIcons();

	/// Shows the keys if the bar is in display mode, or turns that on at sign-in.
	void OpenBar( bool _bSignIn );

	/// Takes the bar back once the user is signed in, or lets the sign-in keys have it.
	void SetLocked( bool _bLocked );

	void ToggleSignInKeys();

	/// Puts the chosen look on Windows itself, or takes it off.
	void ToggleWindowsLook();
	void FollowWithWindows();
	void DressWindows( bool _bOn, bool _bFollowing );

	void ShowWindowsLook();

	/// Puts the chosen look on the frames of all windows, or takes it off.
	void ShowFrames();

	void ShowStrip( bool _bShow );

	void StopStrip();

	void ShowBorder( bool _bShow );

	/// Whether the chosen look can be seen anywhere outside this window.
	bool IsShowing() const { return m_State == eSEState::Running || m_pStrip->IsRunning(); }

	/// Draws on a bar that is in display mode, in color or plain.
	void Show( eSEState _State );

	NOTIFYICONDATAW TrayIcon() const;

	void AddTrayIcon();

	void TrayMenu();

	void ShowWindow();

	SEBarSettings m_Settings;
	SEModeLibrary m_Modes;
	std::vector<std::string> m_Ids; // of the lines in the list
	SEBarScreen m_Preview{ PreviewWidth, PreviewHeight };
	SEMusicAnalyzer m_Music;
	const bool m_bHasTouchBar, m_bCanHaveSignInKeys;
	bool m_bLentBar = false;                                 // to the sign-in keys
	bool m_bOpenBarLater = false, m_bOpenedAtSignIn = false; // opened behind the lock screen
	std::unique_ptr<SEBarController> m_pBar, m_pStrip;
	eSEState m_State = eSEState::Off;
	HANDLE m_hGuard = nullptr;
	UINT m_uiTaskbarCreated = 0, m_uiClose = 0, m_uiWindowsLook = 0;
	HICON m_SmallIcon = nullptr, m_BannerIcon = nullptr;
	HFONT m_Normal = nullptr, m_Large = nullptr;
	HWND m_Window = nullptr, m_Status = nullptr, m_Toggle = nullptr, m_FunctionKeys = nullptr, m_AppControls = nullptr, m_EditApps = nullptr,
	     m_ModeLabel = nullptr, m_Mode = nullptr, m_Customize = nullptr, m_Demo = nullptr, m_ShowStrip = nullptr, m_SignIn = nullptr,
	     m_SignInKeys = nullptr, m_WindowsLook = nullptr, m_Border = nullptr, m_FramesBox = nullptr;
	SEWindowFrames m_Frames;
	bool m_bFrames = false;   // whether the user wants them
	bool m_bDressing = false; // Windows, on another thread
	int m_iDemoStep = -1;     // -1: not playing
	std::string m_BeforeDemo;
	std::vector<std::string> m_DemoModes;
};
