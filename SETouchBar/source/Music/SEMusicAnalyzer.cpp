// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <vector>

#include <Bar/SEClock.h>
#include <Music/SEMusicAnalyzer.h>
#include <Music/SESoundCapture.h>

namespace
{

const int SETOUCHBAR_ANALYZE_INTERVAL = 20;      // ms
const long long SETOUCHBAR_SILENCE_LIMIT = 5000; // ms, then stop listening
const float SETOUCHBAR_QUIET = SESoundCapture::Quiet;
const float SETOUCHBAR_PI = 3.14159265f;

// Fast Fourier transform, in place. The size must be a power of two.
void Transform( std::vector<std::complex<float>>* _pValues )
{
	std::vector<std::complex<float>>& values = *_pValues;
	const std::size_t size = values.size();
	for ( std::size_t i = 1, j = 0; i < size; ++i )
	{
		std::size_t bit = size >> 1;
		for ( ; j & bit; bit >>= 1 )
		{
			j ^= bit;
		}
		j ^= bit;
		if ( i < j )
		{
			std::swap( values[i], values[j] );
		}
	}
	for ( std::size_t length = 2; length <= size; length <<= 1 )
	{
		const std::complex<float> step = std::polar( 1.0f, -2.0f * SETOUCHBAR_PI / static_cast<float>( length ) );
		for ( std::size_t start = 0; start < size; start += length )
		{
			std::complex<float> turn( 1.0f, 0.0f );
			for ( std::size_t i = start; i < start + length / 2; ++i )
			{
				const std::complex<float> odd = values[i + length / 2] * turn;
				values[i + length / 2] = values[i] - odd;
				values[i] += odd;
				turn *= step;
			}
		}
	}
}

} // namespace

SEMusicAnalyzer::SEMusicAnalyzer()
{
	m_Thread = std::thread( [this] { Run(); } );
}

SEMusicAnalyzer::~SEMusicAnalyzer()
{
	m_bStopping = true;
	m_Thread.join();
}

SEMusicFrame SEMusicAnalyzer::GetFrame() const
{
	const std::lock_guard<std::mutex> lock( m_Mutex );
	return m_Frame;
}

void SEMusicAnalyzer::Run()
{
	while ( !m_bStopping )
	{
		try
		{
			Listen();
		}
		catch ( const SESoundError& )
		{
			// No output, or it went away. Look again shortly.
		}
		{
			const std::lock_guard<std::mutex> lock( m_Mutex );
			SEMusicFrame silent;
			silent.m_iBeatCount = m_Frame.m_iBeatCount;
			silent.m_dTravel = m_Frame.m_dTravel;
			m_Frame = silent;
		}
		for ( int i = 0; i < 3 && !m_bStopping; ++i )
		{
			std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
		}
	}
}

void SEMusicAnalyzer::Listen()
{
	SESoundCapture capture;
	if ( !capture.Start() )
	{
		return;
	}
	long long lastSamples = SEClock::Now(), lastSound = lastSamples;
	std::vector<float> samples;
	while ( !m_bStopping )
	{
		std::this_thread::sleep_for( std::chrono::milliseconds( SETOUCHBAR_ANALYZE_INTERVAL ) );
		samples.clear();
		if ( !capture.Read( &samples ) )
		{
			break;
		}
		const long long now = SEClock::Now();
		if ( !samples.empty() )
		{
			lastSamples = now;
		}
		for ( float sample : samples )
		{
			m_afSamples[static_cast<std::size_t>( m_iNextSample )] = sample;
			m_iNextSample = ( m_iNextSample + 1 ) % SampleCount;
		}
		if ( now - lastSamples > 100 )
		{
			m_afSamples.fill( 0.0f ); // some systems send nothing at all when no app plays
		}
		Analyze( static_cast<float>( capture.SampleRate() ) );
		if ( GetFrame().m_fLevel > 0.01f )
		{
			lastSound = now;
		}
		if ( now - lastSound > SETOUCHBAR_SILENCE_LIMIT )
		{
			break;
		}
	}
}

void SEMusicAnalyzer::Analyze( float _fSampleRate )
{
	std::vector<std::complex<float>> values( SampleCount );
	float peak = 0.0f;
	for ( int i = 0; i < SampleCount; ++i )
	{
		const float sample = m_afSamples[static_cast<std::size_t>( ( m_iNextSample + i ) % SampleCount )];
		const float window = 0.5f - 0.5f * std::cos( 2.0f * SETOUCHBAR_PI * static_cast<float>( i ) / SampleCount );
		values[static_cast<std::size_t>( i )] = sample * window;
		if ( i >= SampleCount / 2 )
		{
			peak = std::max( peak, std::abs( sample ) );
		}
	}
	Transform( &values );
	m_fLoudest = std::max( { peak, m_fLoudest * 0.998f, SETOUCHBAR_QUIET * 4.0f } );

	SEMusicFrame next = GetFrame();
	const bool quiet = peak < SETOUCHBAR_QUIET;
	next.m_fLevel = quiet ? next.m_fLevel * 0.85f : std::max( peak / m_fLoudest, next.m_fLevel * 0.9f );

	// Bands that are equally wide to the ear, from 40 Hz to 14 kHz.
	const float ratio = std::pow( 14000.0f / 40.0f, 1.0f / SEMusicFrame::BandCount );
	float from = 40.0f;
	float bass = 0.0f;
	for ( int band = 0; band < SEMusicFrame::BandCount; ++band )
	{
		const float to = from * ratio;
		const int first = std::max( 1, static_cast<int>( from * SampleCount / _fSampleRate ) );
		const int last = std::clamp( static_cast<int>( to * SampleCount / _fSampleRate ), first, SampleCount / 2 - 1 );
		float loudest = 0.0f;
		for ( int i = first; i <= last; ++i )
		{
			loudest = std::max( loudest, std::abs( values[static_cast<std::size_t>( i )] ) );
		}
		const float strength = loudest * 4.0f / SampleCount;
		if ( band < 4 )
		{
			bass += strength * strength;
		}
		// High notes are naturally weaker, so lift them.
		const float decibels = 20.0f * std::log10( strength / m_fLoudest + 1e-6f ) + static_cast<float>( band ) * 1.6f;
		const float height = quiet ? 0.0f : std::clamp( ( decibels + 42.0f ) / 42.0f, 0.0f, 1.0f );
		float& shown = next.m_afBands[static_cast<std::size_t>( band )];
		shown = std::max( height, shown * 0.86f );
		from = to;
	}
	next.m_fBass = ( next.m_afBands[0] + next.m_afBands[1] + next.m_afBands[2] + next.m_afBands[3] ) / 4.0f;

	// A beat is bass well above its average of late.
	++m_iSinceBeat;
	next.m_fBeat *= 0.88f;
	const bool enough = bass > m_fLoudest * m_fLoudest * 0.004f;
	if ( !quiet && enough && bass > m_fAverageBass * 1.5f && m_iSinceBeat > 11 )
	{
		next.m_fBeat = 1.0f;
		++next.m_iBeatCount;
		m_iSinceBeat = 0;
	}
	next.m_dTravel += 0.5 * next.m_fBass + 1.5 * next.m_fBeat;
	m_fAverageBass += ( bass - m_fAverageBass ) * 0.025f;

	const std::lock_guard<std::mutex> lock( m_Mutex );
	m_Frame = next;
}
