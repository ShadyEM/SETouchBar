// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include <Bar/SEBarController.h>
#include <Modes/SEModeLibrary.h>

enum class eSETrayCommand
{
	Toggle,     // start or stop the strip
	ChooseMode, // the one named
	NextMode,
	Demo,         // play it, or stop it
	FunctionKeys, // flip "function keys first"
	AppControls,  // flip "app controls"
	Border,       // flip "border around the screen"
	EditApps,
	OpenModes,
	Quit
};

struct SETrayState
{
	bool m_bRunning = false;
	bool m_bDemo = false;
};

struct SETrayIconDescriptor
{
	const SEModeLibrary* m_pModes = nullptr;
	const SEBarSettings* m_pSettings = nullptr;
	/// Both are called on the tray's own thread.
	std::function<SETrayState()> m_fnState;
	std::function<void( eSETrayCommand, const std::string& )> m_fnCommand; // the mode id, for ChooseMode
};

/// The icon and menu in the top bar, for desktops that show StatusNotifierItems,
/// such as Ubuntu's GNOME. Talks D-Bus on a thread of its own.
class SETrayIcon
{
public:
	explicit SETrayIcon( const SETrayIconDescriptor* _pDescriptor );
	~SETrayIcon();

	/// Shows the mode, settings and state as they are now. Safe from any thread.
	void Refresh() { m_bChanged = true; }

private:
	struct SEImpl;

	void Run();

	SETrayIconDescriptor m_Descriptor;
	std::atomic<bool> m_bStopping{ false }, m_bChanged{ true };
	std::unique_ptr<SEImpl> m_pImpl;
	std::thread m_Thread;
};
