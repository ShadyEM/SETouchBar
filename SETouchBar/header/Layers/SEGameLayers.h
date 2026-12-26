// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <Layers/SELayer.h>

/// Little scenes from an arcade. All characters here are our own.
namespace SEGameLayers
{
void DrawChase( SELayerDrawing& _D, const SELayer& _L );
void DrawSaucers( SELayerDrawing& _D, const SELayer& _L );
void DrawBlocks( SELayerDrawing& _D, const SELayer& _L );
void DrawMaze( SELayerDrawing& _D, const SELayer& _L );
void DrawSnakes( SELayerDrawing& _D, const SELayer& _L );
void DrawFighters( SELayerDrawing& _D, const SELayer& _L );
void DrawHealth( SELayerDrawing& _D, const SELayer& _L );
void DrawEnergy( SELayerDrawing& _D, const SELayer& _L );
} // namespace SEGameLayers
