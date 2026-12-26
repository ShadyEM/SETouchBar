// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <Layers/SELayer.h>

/// Backgrounds from the screens of old computers.
namespace SEComputerLayers
{
void DrawRasterBars( SELayerDrawing& _D, const SELayer& _L );
void DrawCopperBars( SELayerDrawing& _D, const SELayer& _L );
void DrawBall( SELayerDrawing& _D, const SELayer& _L );
void DrawProgress( SELayerDrawing& _D, const SELayer& _L );
void DrawChecker( SELayerDrawing& _D, const SELayer& _L );
void DrawDiagonals( SELayerDrawing& _D, const SELayer& _L );
void DrawLoading( SELayerDrawing& _D, const SELayer& _L );
void DrawBeam( SELayerDrawing& _D, const SELayer& _L );
void DrawMosaic( SELayerDrawing& _D, const SELayer& _L );
void DrawCode( SELayerDrawing& _D, const SELayer& _L );
} // namespace SEComputerLayers
