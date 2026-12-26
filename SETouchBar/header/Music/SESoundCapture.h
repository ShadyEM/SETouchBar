// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <memory>
#include <stdexcept>
#include <vector>

/// Thrown when there is no sound output, or it went away.
class SESoundError : public std::runtime_error
{
public:
	using std::runtime_error::runtime_error;
};

/// Hears what the computer is playing, never the microphone. Each system has
/// its own SESoundCapture.cpp. Use one from a single thread.
class SESoundCapture
{
public:
	static constexpr float Quiet = 0.0015f; // samples below this are silence

	SESoundCapture();
	~SESoundCapture();

	/// Starts listening if anything is playing. If not, returns false.
	bool Start();

	/// Adds the samples since the last call, from -1 to 1, mixed to one channel.
	/// Does not wait. Returns false once the sound goes to another output.
	bool Read( std::vector<float>* _pSamples );

	int SampleRate() const;

private:
	struct SEImpl;
	std::unique_ptr<SEImpl> m_pImpl;
};
