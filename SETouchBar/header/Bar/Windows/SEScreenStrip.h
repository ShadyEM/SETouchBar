// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <memory>

#include <Bar/SEBarSurface.h>

/// A strip of keys docked above the taskbar of the main screen. Other windows
/// keep out of its way, and touching it never takes the focus from the program
/// in use. Use one from a single thread.
class SEScreenStrip : public SEBarSurface
{
public:
	/// _bBorder: with a border around the rest of the screen.
	explicit SEScreenStrip( bool _bBorder );
	~SEScreenStrip() override;

	int Width() const override;
	int Height() const override;

	void Draw( const SEColor* _pPixels ) override;
	bool NextTouch( SETouch* _pTouch, int _iTimeoutMs ) override;

	bool DarkensWhenIdle() const override { return false; }

	bool KeepsKeysTogether() const override { return true; }

	SERing Border() const override;
	void DrawBorder( const SECanvas& _Picture ) override;

	int HoverX() const override;
	int TakeWheel() override;

private:
	struct SEImpl;
	std::unique_ptr<SEImpl> m_pImpl;
};
