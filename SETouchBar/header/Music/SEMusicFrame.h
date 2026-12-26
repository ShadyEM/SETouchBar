// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <array>

/// What the music is doing right now. Everything goes from 0 to 1.
struct SEMusicFrame
{
	static constexpr int BandCount = 16;

	float m_fLevel = 0.0f;
	float m_fBass = 0.0f;
	float m_fBeat = 0.0f; // jumps to 1 on each beat, then fades
	int m_iBeatCount = 0;
	double m_dTravel = 0.0;                   // extra frames that music has pushed the animations ahead
	std::array<float, BandCount> m_afBands{}; // from low notes to high ones
};
