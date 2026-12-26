// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <Layers/SELayer.h>

/// What only keys can have: their text and the extras around it.
namespace SEKeyLayers
{
void DrawLabel( SELayerDrawing& _D, const SELayer& _L );
void DrawTapeBorder( SELayerDrawing& _D, const SELayer& _L );
void DrawSlashes( SELayerDrawing& _D, const SELayer& _L );
void DrawAnalyzer( SELayerDrawing& _D, const SELayer& _L );
void DrawFlower( SELayerDrawing& _D, const SELayer& _L );
void DrawBuddy( SELayerDrawing& _D, const SELayer& _L );
void DrawCursor( SELayerDrawing& _D, const SELayer& _L );
void DrawUnderline( SELayerDrawing& _D, const SELayer& _L );
void DrawFocus( SELayerDrawing& _D, const SELayer& _L );
void DrawShine( SELayerDrawing& _D, const SELayer& _L );
void DrawAnts( SELayerDrawing& _D, const SELayer& _L );
} // namespace SEKeyLayers
