// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>

#include <TouchBar/SEColor.h>

/// Draws on the Touch Bar of Intel MacBook Pros from Windows.

/// One change to one finger. There is no y: the bar does not report it.
struct SETouch
{
	enum eSEKind
	{
		Down,
		Move,
		Up
	};

	eSEKind m_Kind = Down;
	int m_iFinger = 0; // stays the same from Down to Up
	int m_iX = 0;      // in pixels, like Draw()
};

/// Thrown on any failure; what() says what went wrong.
class SETouchBarError : public std::runtime_error
{
public:
	using std::runtime_error::runtime_error;
};

/// An open connection to the Touch Bar. Only one can exist at a time,
/// system-wide. Not thread-safe. What was drawn stays visible after closing.
class SETouchBar
{
public:
	SETouchBar();
	~SETouchBar();
	SETouchBar( SETouchBar&& ) noexcept;
	SETouchBar& operator=( SETouchBar&& ) noexcept;

	/// Size in pixels, as seen by the user (wide and short).
	int Width() const;
	int Height() const;

	/// Fill the whole bar with one color.
	void Clear( SEColor _Color );

	/// Draw a width x height image with its top-left corner at (x, y). Pixels
	/// are given row by row from the top, without padding. The image must fit
	/// on the bar. Like Clear(), returns once it has been displayed.
	void Draw( const SEColor* _pPixels, int _iX, int _iY, int _iWidth, int _iHeight );

	/// Get the next touch event, waiting up to _iTimeoutMs milliseconds for one. Returns false
	/// if there was none. Touches are recorded from the first call on.
	bool NextTouch( SETouch& _Touch, int _iTimeoutMs );

private:
	struct SEImpl;
	std::unique_ptr<SEImpl> m_pImpl;
};
