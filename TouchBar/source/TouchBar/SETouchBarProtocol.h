// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include <TouchBar/SETouchBar.h>

/// Touch Bar display wire format (little-endian, over two bulk pipes).
//
/// The host sends a request; the device answers with a message whose FourCC
/// sits at offset 16. Fields named "unknown" carry the values Apple's software
/// sends. The layout is documented by two independent drivers: Linux's
/// appletbdrm and imbushuo/DFRDisplayKm.
namespace SETouchBarProtocol
{

constexpr std::uint32_t SETOUCHBAR_GET_INFO = 0x47494e46;        // 'GINF'
constexpr std::uint32_t SETOUCHBAR_HOST_READY = 0x52454459;      // 'REDY'
constexpr std::uint32_t SETOUCHBAR_UPDATE_COMPLETE = 0x5544434c; // 'UDCL'
constexpr std::uint32_t SETOUCHBAR_PIXEL_FORMAT = 0x52474241;    // 'RGBA', but really 24-bit R,G,B

#pragma pack( push, 1 )

struct SERequestHeader
{
	std::uint32_t m_Type;
	std::uint32_t m_Unknown4;
	std::uint32_t m_Unknown8;
	std::uint32_t m_PayloadSize; // bytes following this header
};

struct SESimpleRequest
{
	SERequestHeader m_Header;
	std::uint32_t m_Message;
	std::uint8_t m_aUnknown20[8];
	std::uint32_t m_Size;
};

static_assert( sizeof( SESimpleRequest ) == 32 );

struct SEResponseHeader
{
	std::uint8_t m_aUnknown0[16];
	std::uint32_t m_Message;
};

struct SEInfoResponse
{
	SEResponseHeader m_Header;
	std::uint8_t m_aUnknown20[12];
	std::uint32_t m_Width; // as the user sees it, e.g. 2170x60
	std::uint32_t m_Height;
	std::uint8_t m_BitsPerPixel;
	std::uint32_t m_BytesPerRow;
	std::uint32_t m_Orientation;
	std::uint32_t m_BitmapInfo;
	std::uint32_t m_PixelFormat;
	float m_fWidthInches;
	float m_fHeightInches;
};

static_assert( sizeof( SEInfoResponse ) == 65 );

/// Followed by the pixels, a FrameFooter, and padding to a multiple of 16.
struct SEFrameRequest
{
	SERequestHeader m_Header;
	std::uint16_t m_Unknown16;
	std::uint8_t m_FrameId;
	std::uint8_t m_aUnknown19[29];
	std::uint16_t m_X, m_Y, m_Width, m_Height; // from the top left, as the user sees it
	std::uint32_t m_PixelBytes;
};

static_assert( sizeof( SEFrameRequest ) == 60 );

struct SEFrameFooter
{
	std::uint8_t m_aUnknown0[12];
	std::uint32_t m_Unknown12;
	std::uint8_t m_aUnknown16[12];
	std::uint32_t m_Unknown28;
	std::uint64_t m_Timestamp;
	std::uint8_t m_aUnknown40[12];
	std::uint32_t m_Unknown52;
	std::uint8_t m_aUnknown56[20];
	std::uint32_t m_Unknown76;
};

static_assert( sizeof( SEFrameFooter ) == 80 );

#pragma pack( pop )

inline SESimpleRequest SimpleRequest( std::uint32_t _Message )
{
	SESimpleRequest r{};
	r.m_Header.m_Type = 0x15120002;
	r.m_Header.m_PayloadSize = sizeof( r ) - sizeof( r.m_Header );
	r.m_Message = _Message;
	r.m_Size = r.m_Header.m_PayloadSize;
	return r;
}

struct SERect
{
	std::uint16_t m_X, m_Y, m_Width, m_Height;
};

/// A request that replaces one rectangle of the panel. `pixels` is row by row from
/// the top. The device wants column by column from the left, each bottom to top.
inline std::vector<std::uint8_t> Frame( SERect _Rect, const SEColor* _pPixels, std::uint64_t _Timestamp )
{
	static_assert( sizeof( SEColor ) == 3, "Color must match the wire format" );
	const std::size_t pixelBytes = std::size_t{ _Rect.m_Width } * _Rect.m_Height * 3;
	const std::size_t total = ( sizeof( SEFrameRequest ) + pixelBytes + sizeof( SEFrameFooter ) + 15 ) / 16 * 16;
	std::vector<std::uint8_t> packet( total );

	SEFrameRequest head{};
	head.m_Header.m_Type = 0x00120002;
	head.m_Header.m_Unknown4 = 9;
	head.m_Header.m_PayloadSize = static_cast<std::uint32_t>( total - sizeof( head.m_Header ) );
	head.m_Unknown16 = 1;
	head.m_FrameId = static_cast<std::uint8_t>( _Timestamp );
	head.m_X = _Rect.m_X;
	head.m_Y = _Rect.m_Y;
	head.m_Width = _Rect.m_Width;
	head.m_Height = _Rect.m_Height;
	head.m_PixelBytes = static_cast<std::uint32_t>( pixelBytes );
	std::memcpy( packet.data(), &head, sizeof( head ) );

	std::uint8_t* out = packet.data() + sizeof( head );
	for ( int x = 0; x < _Rect.m_Width; ++x )
	{
		for ( int y = _Rect.m_Height - 1; y >= 0; --y, out += sizeof( SEColor ) )
		{
			std::memcpy( out, &_pPixels[std::size_t( y ) * _Rect.m_Width + x], sizeof( SEColor ) );
		}
	}

	SEFrameFooter foot{};
	foot.m_Unknown12 = 0xfffe;
	foot.m_Unknown28 = 0x80001;
	foot.m_Timestamp = _Timestamp;
	foot.m_Unknown52 = 0x80002;
	foot.m_Unknown76 = 0xffff;
	std::memcpy( packet.data() + sizeof( head ) + pixelBytes, &foot, sizeof( foot ) );
	return packet;
}

} // namespace SETouchBarProtocol
