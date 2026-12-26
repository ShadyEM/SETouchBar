// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <chrono>

namespace SEClock
{
/// Milliseconds that only ever go up.
inline long long Now()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>( std::chrono::steady_clock::now().time_since_epoch() ).count();
}
} // namespace SEClock
