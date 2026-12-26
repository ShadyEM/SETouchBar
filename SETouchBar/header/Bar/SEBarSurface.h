// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <Drawing/SECanvas.h>
#include <Drawing/SERing.h>
#include <TouchBar/SETouchBar.h>

/// Where the keys are shown and touched: the Touch Bar, or a strip on the
/// screen. Opening one that is not there throws SETouchBarError, as does
/// losing it later.
class SEBarSurface
{
public:
	virtual ~SEBarSurface() = default;

	/// In the bar's own pixels. SEBarScreen draws keys for a height of 60.
	virtual int Width() const = 0;
	virtual int Height() const = 0;

	/// Shows a picture of the whole bar.
	virtual void Draw( const SEColor* _pPixels ) = 0;

	/// Waits up to _iTimeoutMs for the next touch. Returns false if there was none.
	virtual bool NextTouch( SETouch* _pTouch, int _iTimeoutMs ) = 0;

	/// Whether the bar has a light of its own to save, so that it goes dark when
	/// nobody uses the computer.
	virtual bool DarkensWhenIdle() const = 0;

	/// Whether keys keep together in the middle of a wide bar, so that a mouse
	/// has less far to go.
	virtual bool KeepsKeysTogether() const { return false; }

	/// Where the mouse points without pressing, or -1.
	virtual int HoverX() const { return -1; }

	/// The border around the screen of which the bar is the lower side. Empty if
	/// there is none.
	virtual SERing Border() const { return {}; }

	/// Shows the other three sides of it. The picture is as high as the bar.
	virtual void DrawBorder( const SECanvas& /*_Picture*/ ) {}

	/// How far the wheel was turned since the last call; up is positive.
	virtual int TakeWheel() { return 0; }
};
