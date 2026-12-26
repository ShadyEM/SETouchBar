// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <atomic>
#include <filesystem>
#include <functional>
#include <memory>
#include <thread>

#include <Bar/SEBarSurface.h>
#include <Modes/SEModeLibrary.h>
#include <Music/SEMusicAnalyzer.h>

struct SEBarSettings
{
	std::atomic<bool> m_FunctionKeysFirst{ false }; // F1-F12 rather than media keys
	std::atomic<bool> m_AppControls{ true };
	std::atomic<bool> m_StayBright{ false }; // even when nobody touches anything
	std::atomic<bool> m_Border{ false };     // the strip goes on around the whole screen
	std::atomic<bool> m_Plain{ false };      // only the ordinary keys, in black and white
};

struct SEBarControllerDescriptor
{
	SEBarSettings* m_pSettings = nullptr;
	SEModeLibrary* m_pModes = nullptr;
	SEMusicAnalyzer* m_pMusic = nullptr;
	std::filesystem::path m_AppsFile;
	std::function<std::unique_ptr<SEBarSurface>()> m_fnOpen; // called on the bar's own thread
	bool m_bNeverPlain = false;                              // keeps its look when m_Plain is set
	/// Both are called on the bar's own thread.
	std::function<void()> m_fnOnLost; // the display went away
	std::function<void()> m_fnOnMode; // the mode was changed from the bar
};

/// Runs the bar on a thread of its own, and connects again after sleep.
class SEBarController
{
public:
	explicit SEBarController( const SEBarControllerDescriptor* _pDescriptor );
	~SEBarController();

	void Start();
	void Stop(); // leaves the bar dark and releases it

	/// The two halves of Stop, for a thread that must not simply wait: ask,
	/// carry on until HasEnded, then call Stop.
	void AskToStop() { m_Stopping = true; }

	bool HasEnded() const { return m_bEnded; }

	bool IsRunning() const { return m_Thread.joinable(); }

private:
	void Run();

	SEBarControllerDescriptor m_Descriptor;
	std::atomic<bool> m_Stopping{ false }, m_bEnded{ true };
	std::thread m_Thread;
};
