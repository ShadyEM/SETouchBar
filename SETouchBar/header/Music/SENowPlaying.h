// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

/// What is playing, from any app that tells the system. Each system has its own
/// SENowPlaying.cpp.
class SENowPlaying
{
public:
	SENowPlaying();
	~SENowPlaying();

	bool Playing() const { return m_Playing; }

	std::string Title() const; // plain ASCII; empty if nothing is loaded

private:
	void Run();

	std::atomic<bool> m_Stopping{ false }, m_Playing{ false };
	mutable std::mutex m_Mutex;
	std::string m_Title;
	std::thread m_Thread;
};
