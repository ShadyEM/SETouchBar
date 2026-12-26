// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <deque>
#include <map>
#include <vector>

#include <windows.h>
#include <hidsdi.h>

#include <TouchBar/SETouchBar.h>

/// Reads fingers from the Touch Bar, which Windows exposes as a HID touch pad.

using Fingers = std::map<int, int>; // finger number -> x

/// Appends the events that lead from one set of fingers to the next.
inline void AppendChanges( const Fingers& _Before, const Fingers& _After, std::deque<SETouch>& _Events )
{
	for ( const auto& [finger, x] : _Before )
	{
		if ( !_After.count( finger ) )
		{
			_Events.push_back( { SETouch::Up, finger, x } );
		}
	}
	for ( const auto& [finger, x] : _After )
	{
		const auto old = _Before.find( finger );
		if ( old == _Before.end() )
		{
			_Events.push_back( { SETouch::Down, finger, x } );
		}
		else if ( old->second != x )
		{
			_Events.push_back( { SETouch::Move, finger, x } );
		}
	}
}

class SETouchInput
{
public:
	explicit SETouchInput( int _iBarWidth );
	~SETouchInput();
	SETouchInput( const SETouchInput& ) = delete;
	SETouchInput& operator=( const SETouchInput& ) = delete;

	bool Next( SETouch& _Touch, int _iTimeoutMs );

private:
	void Close();
	void StartRead();
	Fingers ParseReport();

	const int m_iBarWidth;
	HANDLE m_hFile = INVALID_HANDLE_VALUE;
	PHIDP_PREPARSED_DATA m_Layout = nullptr;
	HIDP_CAPS m_Caps{};
	std::vector<char> m_Report;
	OVERLAPPED m_Read{};
	bool m_bReading = false;
	Fingers m_Fingers;
	std::deque<SETouch> m_Events;
};
