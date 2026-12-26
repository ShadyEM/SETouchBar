// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <set>
#include <string>
#include <vector>

#include <windows.h>

#include <Bar/SEBarScreen.h>

/// Small things the windows share.
namespace SEWindowsHelpers
{
std::wstring WindowText( HWND _Window );
/// Keys to try a mode on.
std::vector<SEFace> SampleFaces();
void DrawPixels( HDC _Dc, const RECT& _To, const std::uint32_t* _pPixels, int _iWidth, int _iHeight, int _iQuality );
void DrawScreen( HDC _Dc, const RECT& _To, SEBarScreen& _Screen, int _iWidth, int _iHeight, const std::set<int>& _Held, const SEMusicFrame* _pMusic );
void DrawModeIcon( HDC _Dc, int _iX, int _iY, int _iSize, const SEModeStyle& _Style, COLORREF _Background );
} // namespace SEWindowsHelpers
