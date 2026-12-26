// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <windows.h>

/// Shared by the library and touchbar-setup: setup registers this interface on
/// the display function, the library finds the display by it.

/// {6F1D3C52-0B7E-4E57-9C39-5A2E8D41B7A6}
static const GUID SETOUCHBAR_DISPLAY_INTERFACE_GUID = { 0x6f1d3c52, 0x0b7e, 0x4e57, { 0x9c, 0x39, 0x5a, 0x2e, 0x8d, 0x41, 0xb7, 0xa6 } };
#define SETOUCHBAR_DISPLAY_INTERFACE_TEXT L"{6F1D3C52-0B7E-4E57-9C39-5A2E8D41B7A6}"
