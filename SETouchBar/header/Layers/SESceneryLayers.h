// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <Layers/SELayer.h>

/// Skies, land, light and fire.
namespace SESceneryLayers
{
void DrawDrift( SELayerDrawing& _D, const SELayer& _L );
void DrawHills( SELayerDrawing& _D, const SELayer& _L );
void DrawClouds( SELayerDrawing& _D, const SELayer& _L );
void DrawGround( SELayerDrawing& _D, const SELayer& _L );
void DrawSunset( SELayerDrawing& _D, const SELayer& _L );
void DrawGrid( SELayerDrawing& _D, const SELayer& _L );
void DrawTwinkle( SELayerDrawing& _D, const SELayer& _L );
void DrawFire( SELayerDrawing& _D, const SELayer& _L );
void DrawPlasma( SELayerDrawing& _D, const SELayer& _L );
void DrawWarp( SELayerDrawing& _D, const SELayer& _L );
void DrawLava( SELayerDrawing& _D, const SELayer& _L );
void DrawLightning( SELayerDrawing& _D, const SELayer& _L );
void DrawEmbers( SELayerDrawing& _D, const SELayer& _L );
void DrawMeadow( SELayerDrawing& _D, const SELayer& _L );
} // namespace SESceneryLayers
