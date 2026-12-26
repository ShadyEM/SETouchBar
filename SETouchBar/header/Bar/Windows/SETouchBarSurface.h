// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <Bar/SEBarSurface.h>

/// The Touch Bar of a MacBook Pro.
class SETouchBarSurface : public SEBarSurface
{
public:
	int Width() const override { return m_Bar.Width(); }

	int Height() const override { return m_Bar.Height(); }

	void Draw( const SEColor* _pPixels ) override;
	bool NextTouch( SETouch* _pTouch, int _iTimeoutMs ) override;

	bool DarkensWhenIdle() const override { return true; }

	static bool IsAvailable(); // whether display mode is on

private:
	SETouchBar m_Bar;
};
