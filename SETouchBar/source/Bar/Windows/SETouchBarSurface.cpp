// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#include <Bar/Windows/SETouchBarSurface.h>

void SETouchBarSurface::Draw( const SEColor* _pPixels )
{
	m_Bar.Draw( _pPixels, 0, 0, m_Bar.Width(), m_Bar.Height() );
}

bool SETouchBarSurface::NextTouch( SETouch* _pTouch, int _iTimeoutMs )
{
	return m_Bar.NextTouch( *_pTouch, _iTimeoutMs );
}

bool SETouchBarSurface::IsAvailable()
{
	try
	{
		SETouchBar bar;
		return true;
	}
	catch ( const SETouchBarError& )
	{
		return false;
	}
}
