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

// Chassis-matched 2.5D PNG spoilers atlas (data/assets/spoilers.png + data/spoilers.json)
void SetSpoilerAtlas(Texture2D atlas, const SpoilerSheet& sheet);
void UnloadSpoilerArt();
bool HasSpoilerArt();
bool DrawSpoilerArt(const std::string& group, int style, Vector2 anchor_pos, float width_px, float rot_deg, Color tint, bool flipped_y = false);
// Whether it lies along the bodywork
bool SpoilerIsFlush(const std::string& group, int style);
// Whether it comes in the colour of the car
bool SpoilerIsPainted(const std::string& group, int style);
bool DrawSpoilerThumb(const std::string& group, int style, Rectangle box, Color tint = WHITE);

// Modular 2.5D PNG front/rear aero & exhausts atlas (data/assets/aero_parts.png + data/aero_parts.json)
void SetAeroAtlas(Texture2D atlas, const SpoilerSheet& sheet);
void UnloadAeroArt();
bool HasAeroArt(const std::string& group);
bool DrawAeroArt(const std::string& group, int style, Vector2 anchor_pos, float width_px, float rot_deg, Color tint, bool flipped_y = false);
bool DrawAeroThumb(const std::string& group, int style, Rectangle box, Color tint = WHITE);

}  // namespace drag
