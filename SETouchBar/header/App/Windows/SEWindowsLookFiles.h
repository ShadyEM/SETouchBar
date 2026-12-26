// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>
#include <vector>

#include <Modes/SEModeStyle.h>

/// Makes the files a look for Windows needs. They are all computed here; none is
/// a copy of Microsoft's. Each returns false if the file could not be written.
namespace SEWindowsLookFiles
{
/// What the look draws for a wallpaper. Returns where it is, with .jpg or .png added,
/// or nothing if it failed. Needs COM.
std::wstring MakeWallpaper( const std::wstring& _PathWithoutEnd, const SEModeStyle& _Style, int _iWidth, int _iHeight );

enum class eSEPointer
{
	Arrow,
	ArrowAndHourglass,
	Hourglass
};

/// A .cur file with the sizes for all usual scales.
bool MakePointer( const std::wstring& _Path, eSEPointer _Pointer, const SEWindowsStyle& _Style );

struct SENote
{
	float m_fStart, m_fLength; // seconds
	float m_fPitch;            // Hz
};

/// A .wav file, with the kind of sound the look has.
bool MakeSound( const std::wstring& _Path, const std::vector<SENote>& _Notes, const SEWindowsStyle& _Style );
} // namespace SEWindowsLookFiles
