// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <chrono>
#include <cstring>
#include <mutex>
#include <string>

#include <pulse/pulseaudio.h>

#include <Music/SESoundCapture.h>

namespace
{

const int SETOUCHBAR_CONNECT_FOR = 2000; // ms
const int SETOUCHBAR_FRAGMENT = 10;      // ms of sound in each piece that arrives

struct SESink
{
	bool m_bDone = false, m_bFound = false, m_bRunning = false;
	std::string m_Monitor;
	int m_iRate = 0;
};

struct SEConnection
{
	pa_mainloop* m_pLoop = nullptr;
	pa_context* m_pContext = nullptr;
};

void Close( SEConnection* _pConnection )
{
	if ( _pConnection->m_pContext )
	{
		pa_context_disconnect( _pConnection->m_pContext );
		pa_context_unref( _pConnection->m_pContext );
	}
	if ( _pConnection->m_pLoop )
	{
		pa_mainloop_free( _pConnection->m_pLoop );
	}
	*_pConnection = {};
}

// While nothing plays, the analyzer makes a capture every few hundred ms. They
// share one connection to the sound server rather than each making its own.
struct SESpareConnection
{
	~SESpareConnection() { Close( &m_Connection ); }

	std::mutex m_Mutex;
	SEConnection m_Connection;
};

SESpareConnection& Spare()
{
	static SESpareConnection spare;
	return spare;
}

} // namespace

struct SESoundCapture::SEImpl
{
	~SEImpl();

	/// Runs PulseAudio's loop until _fnDone says so, or throws after a while.
	template <class Done>
	void RunUntil( Done _fnDone );

	void Connect(); // to the spare connection, or a new one
	void ReadDefault(); // into m_DefaultSink
	SESink Sink();
	void Check();

	/// Throws, and makes sure the connection is not used again.
	[[noreturn]] void Fail( const char* _szWhat );

	pa_mainloop* m_pLoop = nullptr;
	pa_context* m_pContext = nullptr;
	pa_stream* m_pStream = nullptr;
	std::string m_Sink, m_DefaultSink; // the one listened to, and the one in use now
	bool m_bDefaultKnown = false, m_bServerChanged = false, m_bBroken = false;
	int m_iRate = 48000;
};

SESoundCapture::SEImpl::~SEImpl()
{
	if ( m_pStream )
	{
		pa_stream_disconnect( m_pStream );
		pa_stream_unref( m_pStream );
	}
	SEConnection connection{ m_pLoop, m_pContext };
	if ( m_bBroken || !m_pContext || pa_context_get_state( m_pContext ) != PA_CONTEXT_READY )
	{
		Close( &connection );
		return;
	}
	pa_context_set_subscribe_callback( m_pContext, nullptr, nullptr ); // it pointed at us
	SESpareConnection& spare = Spare();
	std::lock_guard<std::mutex> lock( spare.m_Mutex );
	if ( spare.m_Connection.m_pContext )
	{
		Close( &connection ); // another capture already left one
	}
	else
	{
		spare.m_Connection = connection;
	}
}

void SESoundCapture::SEImpl::Fail( const char* _szWhat )
{
	m_bBroken = true;
	throw SESoundError( _szWhat );
}

void SESoundCapture::SEImpl::Connect()
{
	{
		SESpareConnection& spare = Spare();
		std::lock_guard<std::mutex> lock( spare.m_Mutex );
		m_pLoop = spare.m_Connection.m_pLoop;
		m_pContext = spare.m_Connection.m_pContext;
		spare.m_Connection = {};
	}
	if ( m_pContext && pa_context_get_state( m_pContext ) == PA_CONTEXT_READY )
	{
		return;
	}
	SEConnection old{ m_pLoop, m_pContext }; // the server went away meanwhile
	Close( &old );
	m_pLoop = pa_mainloop_new();
	pa_proplist* properties = pa_proplist_new();
	pa_proplist_sets( properties, PA_PROP_APPLICATION_NAME, "SE TouchBar" );
	pa_proplist_sets( properties, PA_PROP_APPLICATION_ID, "setouchbar" );
	m_pContext = pa_context_new_with_proplist( pa_mainloop_get_api( m_pLoop ), "SE TouchBar", properties );
	pa_proplist_free( properties );
	if ( !m_pContext || pa_context_connect( m_pContext, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr ) < 0 )
	{
		Fail( "there is no sound server" );
	}
	RunUntil( [this] { return pa_context_get_state( m_pContext ) == PA_CONTEXT_READY; } );
}

template <class Done>
void SESoundCapture::SEImpl::RunUntil( Done _fnDone )
{
	const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds( SETOUCHBAR_CONNECT_FOR );
	while ( !_fnDone() )
	{
		Check();
		if ( std::chrono::steady_clock::now() > until )
		{
			Fail( "the sound server does not answer" );
		}
		// Waits up to 10 ms for news.
		if ( pa_mainloop_prepare( m_pLoop, 10 * 1000 ) < 0 || pa_mainloop_poll( m_pLoop ) < 0 || pa_mainloop_dispatch( m_pLoop ) < 0 )
		{
			Fail( "the sound server went away" );
		}
	}
}

void SESoundCapture::SEImpl::Check()
{
	const pa_context_state_t state = pa_context_get_state( m_pContext );
	if ( state == PA_CONTEXT_FAILED || state == PA_CONTEXT_TERMINATED )
	{
		Fail( pa_strerror( pa_context_errno( m_pContext ) ) );
	}
}

void SESoundCapture::SEImpl::ReadDefault()
{
	m_bDefaultKnown = false;
	pa_operation* operation = pa_context_get_server_info(
	    m_pContext,
	    []( pa_context*, const pa_server_info* _pInfo, void* _pImpl )
	    {
		    auto* impl = static_cast<SEImpl*>( _pImpl );
		    impl->m_DefaultSink = _pInfo && _pInfo->default_sink_name ? _pInfo->default_sink_name : "";
		    impl->m_bDefaultKnown = true;
	    },
	    this );
	if ( operation )
	{
		pa_operation_unref( operation );
	}
	RunUntil( [this] { return m_bDefaultKnown; } );
}

SESink SESoundCapture::SEImpl::Sink()
{
	SESink sink;
	pa_operation* operation = pa_context_get_sink_info_by_name(
	    m_pContext, m_Sink.c_str(),
	    []( pa_context*, const pa_sink_info* _pInfo, int _iEnd, void* _pSink )
	    {
		    auto* found = static_cast<SESink*>( _pSink );
		    if ( _iEnd || !_pInfo )
		    {
			    found->m_bDone = true;
			    return;
		    }
		    found->m_bFound = true;
		    found->m_bRunning = _pInfo->state == PA_SINK_RUNNING;
		    found->m_Monitor = _pInfo->monitor_source_name ? _pInfo->monitor_source_name : "";
		    found->m_iRate = static_cast<int>( _pInfo->sample_spec.rate );
	    },
	    &sink );
	if ( operation )
	{
		pa_operation_unref( operation );
	}
	RunUntil( [&] { return sink.m_bDone; } );
	return sink;
}

SESoundCapture::SESoundCapture() : m_pImpl( std::make_unique<SEImpl>() )
{
	SEImpl& impl = *m_pImpl;
	impl.Connect();

	// Hear when the user picks another output.
	pa_context_set_subscribe_callback(
	    impl.m_pContext,
	    []( pa_context*, pa_subscription_event_type_t _Type, uint32_t, void* _pImpl )
	    {
		    if ( ( _Type & PA_SUBSCRIPTION_EVENT_FACILITY_MASK ) == PA_SUBSCRIPTION_EVENT_SERVER )
		    {
			    static_cast<SEImpl*>( _pImpl )->m_bServerChanged = true;
		    }
	    },
	    &impl );
	if ( pa_operation* operation = pa_context_subscribe( impl.m_pContext, PA_SUBSCRIPTION_MASK_SERVER, nullptr, nullptr ) )
	{
		pa_operation_unref( operation );
	}
	impl.ReadDefault();
	impl.m_Sink = impl.m_DefaultSink;
	if ( impl.m_Sink.empty() )
	{
		impl.Fail( "there is no sound output" );
	}
}

SESoundCapture::~SESoundCapture() = default;

bool SESoundCapture::Start()
{
	SEImpl& impl = *m_pImpl;
	// An open stream can keep the computer awake, so wait for sound first.
	const SESink sink = impl.Sink();
	if ( !sink.m_bFound || sink.m_Monitor.empty() )
	{
		impl.Fail( "the sound output went away" );
	}
	if ( !sink.m_bRunning )
	{
		return false;
	}
	impl.m_iRate = sink.m_iRate > 0 ? sink.m_iRate : 48000;

	// The server mixes the channels into one, as floats.
	const pa_sample_spec format{ PA_SAMPLE_FLOAT32NE, static_cast<uint32_t>( impl.m_iRate ), 1 };
	pa_proplist* properties = pa_proplist_new();
	pa_proplist_sets( properties, PA_PROP_MEDIA_ROLE, "music" );
	impl.m_pStream = pa_stream_new_with_proplist( impl.m_pContext, "Music for the bar", &format, nullptr, properties );
	pa_proplist_free( properties );
	if ( !impl.m_pStream )
	{
		impl.Fail( "could not make a stream" );
	}
	pa_buffer_attr buffer{};
	buffer.maxlength = static_cast<uint32_t>( -1 );
	buffer.fragsize = static_cast<uint32_t>( pa_usec_to_bytes( SETOUCHBAR_FRAGMENT * 1000, &format ) );
	// Only ever the monitor of this output: never moved to a microphone, and the
	// output may still go to sleep.
	const auto flags = static_cast<pa_stream_flags_t>( PA_STREAM_ADJUST_LATENCY | PA_STREAM_DONT_MOVE | PA_STREAM_DONT_INHIBIT_AUTO_SUSPEND );
	if ( pa_stream_connect_record( impl.m_pStream, sink.m_Monitor.c_str(), &buffer, flags ) < 0 )
	{
		impl.Fail( "could not listen to the output" );
	}
	impl.RunUntil(
	    [&]
	    {
		    const pa_stream_state_t state = pa_stream_get_state( impl.m_pStream );
		    if ( state == PA_STREAM_FAILED || state == PA_STREAM_TERMINATED )
		    {
			    impl.Fail( "the output could not be heard" );
		    }
		    return state == PA_STREAM_READY;
	    } );
	return true;
}

bool SESoundCapture::Read( std::vector<float>* _pSamples )
{
	SEImpl& impl = *m_pImpl;
	while ( pa_mainloop_iterate( impl.m_pLoop, 0, nullptr ) > 0 )
	{
	}
	impl.Check();
	const pa_stream_state_t state = pa_stream_get_state( impl.m_pStream );
	if ( state != PA_STREAM_READY )
	{
		return false; // the output went away
	}
	const void* data = nullptr;
	std::size_t size = 0;
	while ( pa_stream_readable_size( impl.m_pStream ) > 0 && pa_stream_peek( impl.m_pStream, &data, &size ) == 0 && size > 0 )
	{
		const std::size_t count = size / sizeof( float );
		if ( data )
		{
			const auto* samples = static_cast<const float*>( data );
			_pSamples->insert( _pSamples->end(), samples, samples + count );
		}
		else
		{
			_pSamples->insert( _pSamples->end(), count, 0.0f ); // a gap
		}
		pa_stream_drop( impl.m_pStream );
	}
	if ( impl.m_bServerChanged )
	{
		impl.m_bServerChanged = false;
		impl.ReadDefault();
		return impl.m_DefaultSink == impl.m_Sink;
	}
	return true;
}

int SESoundCapture::SampleRate() const
{
	return m_pImpl->m_iRate;
}
