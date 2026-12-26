// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <memory>
#include <vector>

#include <windows.h>

#include <Drawing/SECanvas.h>
#include <Drawing/SERing.h>

/// Carries the strip on around the rest of the main screen: up the left side,
/// along the top and down the right side. Other windows stay inside. Only for
/// looking at; the keys are on the strip.
class SEScreenBorder
{
public:
	/// _Strip: where the strip is. _iThickness: in the bar's pixels, each of which
	/// takes _iScale pixels of the screen across and down.
	SEScreenBorder( const RECT& _Strip, int _iThickness, int _iScale );
	~SEScreenBorder();

	/// The whole border with the strip, in the bar's pixels.
	SERing Ring() const;

	void Draw( const SECanvas& _Picture );

	/// Over other windows, or behind them.
	void Raise( bool _bOver );

	/// Whether it belongs somewhere else now, for instance because the taskbar moved.
	bool IsMisplaced() const;

private:
	struct SESide;

	std::vector<RECT> FindPlaces() const;

	const RECT m_Strip;
	const int m_iThickness, m_iScale;
	std::vector<std::unique_ptr<SESide>> m_Sides; // left, top, right
};
