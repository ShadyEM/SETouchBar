// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <Layers/SELayer.h>

/// Boxes, frames and lines, for keys and for the whole bar.
namespace SEShapeLayers
{
void DrawBox( SELayerDrawing& _D, const SELayer& _L );
void DrawOutline( SELayerDrawing& _D, const SELayer& _L );
void DrawBevel( SELayerDrawing& _D, const SELayer& _L );
void DrawDivider( SELayerDrawing& _D, const SELayer& _L );
void DrawScanlines( SELayerDrawing& _D, const SELayer& _L );
void DrawEqualizer( SELayerDrawing& _D, const SELayer& _L );
} // namespace SEShapeLayers
