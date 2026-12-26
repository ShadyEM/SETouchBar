// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <memory>

#include <Bar/SEBarSurface.h>

/// A strip of keys docked along the bottom of the main screen, for X11. Other
/// windows keep out of its way, and touching it never takes the focus from the
/// program in use. On a screen at 200% each pixel of the bar is 2x2 pixels.
class SEScreenStrip : public SEBarSurface
{
public:
	/// _bBorder: with a border up the left side, along the top and down the right
	/// side of the room the desktop leaves free. Other windows stay inside it.
	explicit SEScreenStrip( bool _bBorder );
	~SEScreenStrip() override;

	int Width() const override;
	int Height() const override;

	void Draw( const SEColor* _pPixels ) override;
	bool NextTouch( SETouch* _pTouch, int _iTimeoutMs ) override;

	bool DarkensWhenIdle() const override { return false; }

	SERing Border() const override;
	void DrawBorder( const SECanvas& _Picture ) override;

	/// Lets X be used from several threads. Call first, before any thread starts.
	static void AllowThreads();

private:
	struct SEImpl;
	std::unique_ptr<SEImpl> m_pImpl;
};
