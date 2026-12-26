// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include <windows.h>
#include <comdef.h>
#include <wincodec.h>

#include <App/Windows/SEWindowsLookFiles.h>

namespace
{

_COM_SMARTPTR_TYPEDEF( IWICImagingFactory, __uuidof( IWICImagingFactory ) );
_COM_SMARTPTR_TYPEDEF( IWICStream, __uuidof( IWICStream ) );
_COM_SMARTPTR_TYPEDEF( IWICBitmapEncoder, __uuidof( IWICBitmapEncoder ) );
_COM_SMARTPTR_TYPEDEF( IWICBitmapFrameEncode, __uuidof( IWICBitmapFrameEncode ) );

const float SETOUCHBAR_TAU = 6.2831853f;
const float SETOUCHBAR_BLOCK = 1.3334f; // of a blocky pointer, on a square of 32 by 32

bool WriteAll( const std::wstring& _Path, const std::vector<std::uint8_t>& _Bytes )
{
	const HANDLE file = CreateFileW( _Path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
	if ( file == INVALID_HANDLE_VALUE )
	{
		return false;
	}
	DWORD written = 0;
	const bool done = WriteFile( file, _Bytes.data(), static_cast<DWORD>( _Bytes.size() ), &written, nullptr ) && written == _Bytes.size();
	CloseHandle( file );
	return done;
}

template <class T>
void Append( std::vector<std::uint8_t>* _pBytes, const T& _Value )
{
	const auto* from = reinterpret_cast<const std::uint8_t*>( &_Value );
	_pBytes->insert( _pBytes->end(), from, from + sizeof( T ) );
}

// Large blocks of color as PNG, which keeps their edges; anything finer as JPEG.
HRESULT WritePicture( const std::wstring& _Path, int _iWidth, int _iHeight, bool _bJpeg, std::vector<std::uint8_t>* _pBgr )
{
	IWICImagingFactoryPtr factory;
	IWICStreamPtr stream;
	IWICBitmapEncoderPtr encoder;
	IWICBitmapFrameEncodePtr frame;
	IPropertyBag2Ptr options;
	WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
	PROPBAG2 name{};
	name.pstrName = const_cast<LPOLESTR>( L"ImageQuality" );
	_variant_t quality( 0.95f );
	const UINT width = static_cast<UINT>( _iWidth ), height = static_cast<UINT>( _iHeight );
	HRESULT result = factory.CreateInstance( CLSID_WICImagingFactory );
	result = FAILED( result ) ? result : factory->CreateStream( &stream );
	result = FAILED( result ) ? result : stream->InitializeFromFilename( _Path.c_str(), GENERIC_WRITE );
	result = FAILED( result ) ? result : factory->CreateEncoder( _bJpeg ? GUID_ContainerFormatJpeg : GUID_ContainerFormatPng, nullptr, &encoder );
	result = FAILED( result ) ? result : encoder->Initialize( stream, WICBitmapEncoderNoCache );
	result = FAILED( result ) ? result : encoder->CreateNewFrame( &frame, &options );
	result = FAILED( result ) || !_bJpeg ? result : options->Write( 1, &name, &quality );
	result = FAILED( result ) ? result : frame->Initialize( options );
	result = FAILED( result ) ? result : frame->SetSize( width, height );
	result = FAILED( result ) ? result : frame->SetPixelFormat( &format );
	result = FAILED( result ) ? result : frame->WritePixels( height, width * 3, static_cast<UINT>( _pBgr->size() ), _pBgr->data() );
	result = FAILED( result ) ? result : frame->Commit();
	return FAILED( result ) ? result : encoder->Commit();
}

// ---- Pointers, drawn as shapes on a square of 32 by 32

struct SEPoint
{
	float m_fX, m_fY;
};

struct SEShape
{
	std::vector<SEPoint> m_Points;
	SEColor m_Fill;
	float m_fOutline; // of black, inside the shape
};

bool IsInside( const std::vector<SEPoint>& _Points, SEPoint _At )
{
	bool inside = false;
	for ( std::size_t i = 0, j = _Points.size() - 1; i < _Points.size(); j = i++ )
	{
		const SEPoint a = _Points[i], b = _Points[j];
		if ( ( a.m_fY > _At.m_fY ) != ( b.m_fY > _At.m_fY ) && _At.m_fX < ( b.m_fX - a.m_fX ) * ( _At.m_fY - a.m_fY ) / ( b.m_fY - a.m_fY ) + a.m_fX )
		{
			inside = !inside;
		}
	}
	return inside;
}

float DistanceTo( const std::vector<SEPoint>& _Points, SEPoint _At )
{
	float least = 1000.0f;
	for ( std::size_t i = 0, j = _Points.size() - 1; i < _Points.size(); j = i++ )
	{
		const SEPoint a = _Points[j], b = _Points[i];
		const float dx = b.m_fX - a.m_fX, dy = b.m_fY - a.m_fY;
		const float along = std::clamp( ( ( _At.m_fX - a.m_fX ) * dx + ( _At.m_fY - a.m_fY ) * dy ) / ( dx * dx + dy * dy ), 0.0f, 1.0f );
		least = std::min( least, std::hypot( _At.m_fX - a.m_fX - along * dx, _At.m_fY - a.m_fY - along * dy ) );
	}
	return least;
}

std::vector<SEShape> ArrowShapes( SEColor _Fill )
{
	return { { { { 0, 0 }, { 0, 17.4f }, { 4, 13.6f }, { 6.7f, 19.8f }, { 9.5f, 18.6f }, { 6.8f, 12.5f }, { 12.3f, 12.3f } }, _Fill, 1 } };
}

std::vector<SEShape> HourglassShapes( float _fX, float _fY, float _fSize, const SEWindowsStyle& _Style )
{
	const SEColor glass = SEInk::Mix( _Style.m_Pointer, _Style.m_Accent, 30 ), sand = _Style.m_Accent, frame = _Style.m_Pointer;
	std::vector<SEShape> shapes{
		{ { { 3, 3 }, { 15, 3 }, { 15, 7 }, { 10.4f, 12 }, { 15, 17 }, { 15, 21 }, { 3, 21 }, { 3, 17 }, { 7.6f, 12 }, { 3, 7 } }, glass, 1 },
		{ { { 5.4f, 7 }, { 12.6f, 7 }, { 9, 11 } }, sand, 0 },
		{ { { 5, 20 }, { 5, 18.6f }, { 9, 14.6f }, { 13, 18.6f }, { 13, 20 } }, sand, 0 },
		{ { { 1.5f, 0.5f }, { 16.5f, 0.5f }, { 16.5f, 4 }, { 1.5f, 4 } }, frame, 1 },
		{ { { 1.5f, 20 }, { 16.5f, 20 }, { 16.5f, 23.5f }, { 1.5f, 23.5f } }, frame, 1 },
	};
	for ( SEShape& shape : shapes )
	{
		for ( SEPoint& point : shape.m_Points )
		{
			point = { _fX + point.m_fX * _fSize, _fY + point.m_fY * _fSize };
		}
		shape.m_fOutline *= std::max( _fSize, 0.7f );
	}
	return shapes;
}

// 0xAARRGGBB for one pixel, smoothed by looking at 16 places in it.
std::uint32_t PointerPixel( const std::vector<SEShape>& _Shapes, SEColor _Line, bool _bBlocky, int _iX, int _iY, float _fScale )
{
	const int across = 4;
	float red = 0, green = 0, blue = 0, covered = 0;
	for ( int i = 0; i < across * across; ++i )
	{
		SEPoint at{ ( _iX + ( i % across + 0.5f ) / across ) / _fScale, ( _iY + ( i / across + 0.5f ) / across ) / _fScale };
		if ( _bBlocky )
		{
			at = { ( std::floor( at.m_fX / SETOUCHBAR_BLOCK ) + 0.5f ) * SETOUCHBAR_BLOCK,
				   ( std::floor( at.m_fY / SETOUCHBAR_BLOCK ) + 0.5f ) * SETOUCHBAR_BLOCK };
		}
		const SEShape* top = nullptr;
		for ( const SEShape& shape : _Shapes )
		{
			top = IsInside( shape.m_Points, at ) ? &shape : top;
		}
		if ( top ) // Windows adds the shadow, if the user has that on
		{
			const bool line = top->m_fOutline > 0 && DistanceTo( top->m_Points, at ) < ( _bBlocky ? 0.95f : top->m_fOutline );
			const SEColor color = line ? _Line : top->m_Fill;
			red += color.m_R;
			green += color.m_G;
			blue += color.m_B;
			++covered;
		}
	}
	if ( covered <= 0 )
	{
		return 0;
	}
	const auto part = [&]( float _fSum )
	{
		return static_cast<std::uint32_t>( std::clamp( _fSum / covered, 0.0f, 255.0f ) );
	};
	return static_cast<std::uint32_t>( covered * 255.0f / ( across * across ) ) << 24 | part( red ) << 16 | part( green ) << 8 | part( blue );
}

} // namespace

std::wstring SEWindowsLookFiles::MakeWallpaper( const std::wstring& _PathWithoutEnd, const SEModeStyle& _Style, int _iWidth, int _iHeight )
{
	const SEWindowsStyle& windows = _Style.m_Windows;
	const int block = std::max( 1, static_cast<int>( std::lround( static_cast<float>( _iHeight ) / windows.m_iRows ) ) );
	SECanvas canvas( ( _iWidth + block - 1 ) / block, ( _iHeight + block - 1 ) / block );

	SEMusicFrame music; // a chord, so that layers that show sound have something to show
	for ( int i = 0; i < SEMusicFrame::BandCount; ++i )
	{
		music.m_afBands[static_cast<std::size_t>( i )] = 0.38f + 0.22f * std::sin( i * 1.7f + 0.8f ) - 0.012f * i;
	}
	_Style.DrawLayers( windows.m_Wallpaper, canvas, windows.m_iMoment, &music, nullptr );

	if ( windows.m_iEmblem > 0 )
	{
		const int size = std::max( 1, canvas.m_iHeight * windows.m_iEmblem / 100 / SETOUCHBAR_ICON_SIZE );
		const int left = ( canvas.m_iWidth - size * SETOUCHBAR_ICON_SIZE ) / 2, top = ( canvas.m_iHeight - size * SETOUCHBAR_ICON_SIZE ) / 2;
		for ( int i = 0; i < SETOUCHBAR_ICON_SIZE * SETOUCHBAR_ICON_SIZE; ++i )
		{
			if ( const std::uint32_t p = _Style.m_Icon[static_cast<std::size_t>( i )] )
			{
				canvas.Rect( left + i % SETOUCHBAR_ICON_SIZE * size, top + i / SETOUCHBAR_ICON_SIZE * size, size, size,
				             { static_cast<std::uint8_t>( p >> 16 ), static_cast<std::uint8_t>( p >> 8 ), static_cast<std::uint8_t>( p ) }, 255 );
			}
		}
	}

	std::vector<std::uint8_t> pixels( static_cast<std::size_t>( _iWidth ) * _iHeight * 3 );
	std::uint8_t* to = pixels.data();
	for ( int y = 0; y < _iHeight; ++y )
	{
		for ( int x = 0; x < _iWidth; ++x, to += 3 )
		{
			const SEColor color = canvas.At( x / block, y / block );
			to[0] = color.m_B;
			to[1] = color.m_G;
			to[2] = color.m_R;
		}
	}
	const std::wstring path = _PathWithoutEnd + ( block == 1 ? L".jpg" : L".png" );
	return SUCCEEDED( WritePicture( path, _iWidth, _iHeight, block == 1, &pixels ) ) ? path : L"";
}

bool SEWindowsLookFiles::MakePointer( const std::wstring& _Path, eSEPointer _Pointer, const SEWindowsStyle& _Style )
{
	std::vector<SEShape> shapes;
	POINT hot{ 0, 0 }; // on the square of 32 by 32
	if ( _Pointer == eSEPointer::Hourglass )
	{
		shapes = HourglassShapes( 1, 1, 1, _Style );
		hot = { 10, 13 };
	}
	else
	{
		shapes = ArrowShapes( _Style.m_Pointer );
		if ( _Pointer == eSEPointer::ArrowAndHourglass )
		{
			for ( SEShape& shape : HourglassShapes( 13.5f, 6, 0.62f, _Style ) )
			{
				shapes.push_back( std::move( shape ) );
			}
		}
	}

	const int sizes[] = { 32, 48, 64, 96, 128 };
	std::vector<std::uint8_t> file, images;
	Append( &file, WORD{ 0 } );
	Append( &file, WORD{ 2 } ); // pointers rather than icons
	Append( &file, static_cast<WORD>( std::size( sizes ) ) );
	for ( const int size : sizes )
	{
		const std::size_t start = images.size();
		BITMAPINFOHEADER header{};
		header.biSize = sizeof( header );
		header.biWidth = size;
		header.biHeight = size * 2; // with the mask
		header.biPlanes = 1;
		header.biBitCount = 32;
		Append( &images, header );
		for ( int y = size - 1; y >= 0; --y )
		{
			for ( int x = 0; x < size; ++x )
			{
				Append( &images, PointerPixel( shapes, _Style.m_PointerLine, _Style.m_bBlocky, x, y, size / 32.0f ) );
			}
		}
		images.resize( images.size() + static_cast<std::size_t>( ( size + 31 ) / 32 * 4 ) * size ); // the mask, which 32 bits do not need

		Append( &file, static_cast<BYTE>( size ) );
		Append( &file, static_cast<BYTE>( size ) );
		Append( &file, WORD{ 0 } );
		Append( &file, static_cast<WORD>( hot.x * size / 32 ) );
		Append( &file, static_cast<WORD>( hot.y * size / 32 ) );
		Append( &file, static_cast<DWORD>( images.size() - start ) );
		Append( &file, static_cast<DWORD>( 6 + 16 * std::size( sizes ) + start ) );
	}
	file.insert( file.end(), images.begin(), images.end() );
	return WriteAll( _Path, file );
}

bool SEWindowsLookFiles::MakeSound( const std::wstring& _Path, const std::vector<SENote>& _Notes, const SEWindowsStyle& _Style )
{
	const int rate = 44100;
	float length = 0;
	for ( const SENote& note : _Notes )
	{
		length = std::max( length, note.m_fStart + note.m_fLength );
	}
	std::vector<float> wave( static_cast<std::size_t>( length * rate ) );
	for ( const SENote& note : _Notes )
	{
		const auto first = static_cast<std::size_t>( note.m_fStart * rate );
		for ( std::size_t i = first; i < wave.size() && i < first + static_cast<std::size_t>( note.m_fLength * rate ); ++i )
		{
			const float t = static_cast<float>( i - first ) / rate, turn = SETOUCHBAR_TAU * note.m_fPitch * _Style.m_iPitch / 100.0f * t;
			const float fade = std::min( t / 0.006f, 1.0f ) * std::min( ( note.m_fLength - t ) / 0.03f, 1.0f );
			switch ( _Style.m_Sound )
			{
			case SEWindowsStyle::Bell: // the higher parts die away sooner
				wave[i] += fade * ( std::sin( turn ) * std::exp( -4.5f * t ) + 0.35f * std::sin( turn * 2 ) * std::exp( -7.0f * t ) +
				                    0.12f * std::sin( turn * 3.01f ) * std::exp( -12.0f * t ) );
				break;
			case SEWindowsStyle::Beep: // an old computer: on or off, and short
				wave[i] += t < 0.16f ? ( std::sin( turn ) >= 0 ? 0.5f : -0.5f ) * std::min( ( 0.16f - t ) / 0.004f, 1.0f ) : 0.0f;
				break;
			case SEWindowsStyle::Soft: // swells and fades
				wave[i] += fade * std::min( t / 0.09f, 1.0f ) * std::exp( -3.0f * t ) *
				           ( std::sin( turn ) + 0.3f * std::sin( turn * 1.006f ) + 0.2f * std::sin( turn * 0.5f ) );
				break;
			}
		}
	}
	float loudest = 0.001f;
	for ( const float value : wave )
	{
		loudest = std::max( loudest, std::abs( value ) );
	}

	const auto bytes = static_cast<DWORD>( wave.size() * 2 );
	std::vector<std::uint8_t> file;
	const auto text = [&]( const char* _szText )
	{
		file.insert( file.end(), _szText, _szText + std::strlen( _szText ) );
	};
	text( "RIFF" );
	Append( &file, static_cast<DWORD>( 36 + bytes ) );
	text( "WAVEfmt " );
	Append( &file, DWORD{ 16 } );
	Append( &file, WORD{ 1 } ); // plain samples
	Append( &file, WORD{ 1 } ); // one channel
	Append( &file, static_cast<DWORD>( rate ) );
	Append( &file, static_cast<DWORD>( rate * 2 ) );
	Append( &file, WORD{ 2 } );
	Append( &file, WORD{ 16 } );
	text( "data" );
	Append( &file, bytes );
	for ( const float value : wave )
	{
		Append( &file, static_cast<std::int16_t>( value / loudest * ( _Style.m_Sound == SEWindowsStyle::Beep ? 0.12f : 0.4f ) * 32767.0f ) );
	}
	return WriteAll( _Path, file );
}
