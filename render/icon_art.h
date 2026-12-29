#pragma once

#include "../core/types.h"
#include <raylib.h>
#include <string>

namespace drag {

// Parts and menu icons, modelled and photographed by tools/icons (data/assets/icons.png + data/icons.json)
void SetIconAtlas(Texture2D atlas, const IconSheet& sheet);
void UnloadIconArt();

// Fitted in the middle of the box. Draws nothing if there is no picture with that name
void DrawIconArt(const std::string& name, Rectangle box, Color tint = WHITE);

// Manufacturer emblems atlas (data/assets/brands.png + data/brands.json)
void SetBrandAtlas(Texture2D atlas, const BrandSheet& sheet);
void UnloadBrandArt();
bool HasBrandArt(const std::string& brand);
void DrawBrandArt(const std::string& brand, Rectangle box, Color tint = WHITE);

}  // namespace drag
