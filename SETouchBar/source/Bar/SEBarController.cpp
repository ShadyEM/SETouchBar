// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <chrono>

#include <Bar/SEBarController.h>
#include <Bar/SEBarSession.h>
#include <Bar/SEClock.h>

namespace
{

const long long SETOUCHBAR_RECONNECT_FOR = 15 * 1000; // ms, for example after sleep

} // namespace

SEBarController::SEBarController( const SEBarControllerDescriptor* _pDescriptor )
{
	m_Descriptor = *_pDescriptor;
}

SEBarController::~SEBarController()
{
	Stop();
}

void SEBarController::Start()
{
	Stop();
	m_Stopping = false;
	m_bEnded = false;
	m_Thread = std::thread(
	    [this]
	    {
		    Run();
		    m_bEnded = true;
	    } );
}

void SEBarController::Stop()
{
	m_Stopping = true;
	if ( m_Thread.joinable() )
	{
		m_Thread.join();
	}
}

void SEBarController::Run()
{
	SEAppProfiles profiles( m_Descriptor.m_AppsFile );
	SENowPlaying nowPlaying;
	long long lostAt = SEClock::Now();
	while ( !m_Stopping && SEClock::Now() - lostAt < SETOUCHBAR_RECONNECT_FOR )
	{
		bool connected = false;
		try
		{
			SEBarSession session( &m_Descriptor, &profiles, &nowPlaying );
			connected = true;
			session.Run( m_Stopping );
			return;
		}
		catch ( const SETouchBarError& )
		{
			// Not there yet, or gone, perhaps because the computer slept.
		}
		if ( connected )
		{
			lostAt = SEClock::Now();
		}
		for ( int i = 0; i < 5 && !m_Stopping; ++i )
		{
			std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
		}
	}
	if ( !m_Stopping )
	{
		m_Descriptor.m_fnOnLost();
	}
}
