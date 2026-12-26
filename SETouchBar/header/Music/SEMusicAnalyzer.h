// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <array>
#include <atomic>
#include <mutex>
#include <thread>

#include <Music/SEMusicFrame.h>

/// Listens to what the computer is playing and finds its level, bands and beat.
/// Nothing is recorded: each piece of sound is dropped once it is measured.
class SEMusicAnalyzer
{
public:
	SEMusicAnalyzer();
	~SEMusicAnalyzer();

	SEMusicFrame GetFrame() const;

private:
	static constexpr int SampleCount = 2048;

	void Run();

	/// Listens while there is sound and the output device stays the same.
	void Listen();

	void Analyze( float _fSampleRate );

	std::atomic<bool> m_bStopping{ false };
	mutable std::mutex m_Mutex;
	SEMusicFrame m_Frame;                         // guarded by m_Mutex
	std::array<float, SampleCount> m_afSamples{}; // the newest, as a ring
	int m_iNextSample = 0;
	float m_fLoudest = 0.0f;     // of late, so that a low volume also moves things
	float m_fAverageBass = 0.0f; // of about the last second
	int m_iSinceBeat = 0;
	std::thread m_Thread;
};
