// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <string>

#include <windows.h>
#include <audioclient.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <mmreg.h>
#include <winrt/base.h>

#include <Music/SESoundCapture.h>

namespace
{

winrt::com_ptr<IMMDevice> DefaultOutput()
{
	const auto devices = winrt::create_instance<IMMDeviceEnumerator>( __uuidof( MMDeviceEnumerator ), CLSCTX_ALL );
	winrt::com_ptr<IMMDevice> device;
	winrt::check_hresult( devices->GetDefaultAudioEndpoint( eRender, eMultimedia, device.put() ) );
	return device;
}

std::wstring DeviceId( IMMDevice* _pDevice )
{
	wchar_t* pId = nullptr;
	winrt::check_hresult( _pDevice->GetId( &pId ) );
	const std::wstring id = pId;
	CoTaskMemFree( pId );
	return id;
}

// Runs something that uses Windows' sound, and turns its errors into ours.
template <class Work>
auto Try( Work _Work )
{
	try
	{
		return _Work();
	}
	catch ( const winrt::hresult_error& error )
	{
		throw SESoundError( winrt::to_string( error.message() ) );
	}
}

} // namespace

struct SESoundCapture::SEImpl
{
	~SEImpl()
	{
		if ( m_pClient )
		{
			m_pClient->Stop();
		}
		CoTaskMemFree( m_pFormat );
	}

	void Add( const BYTE* _pData, UINT32 _uiFrames, bool _bSilent, std::vector<float>* _pSamples ) const;

	winrt::com_ptr<IMMDevice> m_pDevice;
	winrt::com_ptr<IAudioClient> m_pClient;
	winrt::com_ptr<IAudioCaptureClient> m_pCapture;
	std::wstring m_Id;
	WAVEFORMATEX* m_pFormat = nullptr;
	ULONGLONG m_ullLastCheck = 0;
};

SESoundCapture::SESoundCapture() : m_pImpl( std::make_unique<SEImpl>() )
{
	static thread_local bool ready = false;
	Try(
	    [&]
	    {
		    if ( !ready )
		    {
			    winrt::init_apartment();
			    ready = true;
		    }
		    m_pImpl->m_pDevice = DefaultOutput();
		    m_pImpl->m_Id = DeviceId( m_pImpl->m_pDevice.get() );
	    } );
}

SESoundCapture::~SESoundCapture() = default;

bool SESoundCapture::Start()
{
	return Try(
	    [&]
	    {
		    SEImpl& impl = *m_pImpl;
		    // An open stream can keep the computer awake, so wait for sound first.
		    winrt::com_ptr<IAudioMeterInformation> meter;
		    winrt::check_hresult( impl.m_pDevice->Activate( __uuidof( IAudioMeterInformation ), CLSCTX_ALL, nullptr, meter.put_void() ) );
		    float peak = 0.0f;
		    winrt::check_hresult( meter->GetPeakValue( &peak ) );
		    if ( peak < Quiet )
		    {
			    return false;
		    }
		    winrt::com_ptr<IAudioClient> client;
		    winrt::check_hresult( impl.m_pDevice->Activate( __uuidof( IAudioClient ), CLSCTX_ALL, nullptr, client.put_void() ) );
		    winrt::check_hresult( client->GetMixFormat( &impl.m_pFormat ) );
		    const REFERENCE_TIME buffer = 2000000; // 200 ms, in units of 100 ns
		    winrt::check_hresult( client->Initialize( AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, buffer, 0, impl.m_pFormat, nullptr ) );
		    winrt::check_hresult( client->GetService( __uuidof( IAudioCaptureClient ), impl.m_pCapture.put_void() ) );
		    winrt::check_hresult( client->Start() );
		    impl.m_pClient = client;
		    impl.m_ullLastCheck = GetTickCount64();
		    return true;
	    } );
}

bool SESoundCapture::Read( std::vector<float>* _pSamples )
{
	return Try(
	    [&]
	    {
		    SEImpl& impl = *m_pImpl;
		    UINT32 waiting = 0;
		    winrt::check_hresult( impl.m_pCapture->GetNextPacketSize( &waiting ) );
		    while ( waiting > 0 )
		    {
			    BYTE* pData = nullptr;
			    UINT32 frames = 0;
			    DWORD flags = 0;
			    winrt::check_hresult( impl.m_pCapture->GetBuffer( &pData, &frames, &flags, nullptr, nullptr ) );
			    impl.Add( pData, frames, ( flags & AUDCLNT_BUFFERFLAGS_SILENT ) != 0, _pSamples );
			    winrt::check_hresult( impl.m_pCapture->ReleaseBuffer( frames ) );
			    winrt::check_hresult( impl.m_pCapture->GetNextPacketSize( &waiting ) );
		    }
		    const ULONGLONG now = GetTickCount64();
		    if ( now - impl.m_ullLastCheck < 1000 )
		    {
			    return true;
		    }
		    impl.m_ullLastCheck = now;
		    return DeviceId( DefaultOutput().get() ) == impl.m_Id;
	    } );
}

int SESoundCapture::SampleRate() const
{
	return static_cast<int>( m_pImpl->m_pFormat->nSamplesPerSec );
}

void SESoundCapture::SEImpl::Add( const BYTE* _pData, UINT32 _uiFrames, bool _bSilent, std::vector<float>* _pSamples ) const
{
	const unsigned channels = m_pFormat->nChannels;
	const bool isWide = m_pFormat->wBitsPerSample == 32; // shared mode mixes in 32-bit floats
	const bool isShort = m_pFormat->wBitsPerSample == 16;
	for ( unsigned i = 0; i < _uiFrames; ++i )
	{
		float sum = 0.0f;
		for ( unsigned channel = 0; channel < channels && !_bSilent; ++channel )
		{
			const unsigned at = i * channels + channel;
			if ( isWide )
			{
				sum += reinterpret_cast<const float*>( _pData )[at];
			}
			else if ( isShort )
			{
				sum += static_cast<float>( reinterpret_cast<const short*>( _pData )[at] ) / 32768.0f;
			}
		}
		_pSamples->push_back( sum / static_cast<float>( std::max( 1u, channels ) ) );
	}
}
