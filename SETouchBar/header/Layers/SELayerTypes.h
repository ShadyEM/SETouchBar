// Copyright Split-E, LLC. Licensed under the MIT License, see LICENSE.
#pragma once

#include <string>
#include <vector>

#include <Layers/SELayer.h>

/// Everything a layer can be. The table drives reading files, the editor and the documentation.
namespace SELayerTypes
{
const std::vector<SELayerType>& GetAll();
const SELayerType* Find( const std::string& _Name );
} // namespace SELayerTypes
