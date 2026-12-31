#pragma once

#include "../core/types.h"
#include <raylib.h>

namespace drag {

// The vinyl catalogue: one distance field per shape (data/assets/vinyls.png + data/vinyls.json), sharp at any size
void SetVinylAtlas(Texture2D atlas, const VinylCatalog& catalog);
void UnloadVinylArt();
bool HasVinylAtlas();
Texture2D GetVinylAtlasTexture();

// Raw quad centred on the origin of the current matrix; the caller's shader turns the distance field into an edge
void DrawVinylQuad(const std::string& shape, float width, float height, bool mirrored, Color color, const VinylCorners& corners = VinylCorners{});
// The same for a layer, that may be painted by hand
void DrawVinylLayer(const VinylLayer& layer, float width, float height, Color color);

// Where the shape lives in the atlas (0..1) and how much larger than the shape its cell is
struct VinylCell {
    Rectangle uv{0.0f, 0.0f, 0.0f, 0.0f};
    float grow = 1.0f;
};
VinylCell FindVinylCell(const std::string& shape);

// The same with its own shader, for flat drawing
void DrawVinylFlat(const std::string& shape, float width, float height, bool mirrored, Color color, const VinylCorners& corners = VinylCorners{});

void DrawVinylLayerFlat(const VinylLayer& layer, float width, float height, Color color);
// Turns the distance fields into edges until EndShaderMode()
void BeginVinylShader();

// Flat picture for menus, fitted inside a box with the proportions the shape has on a car
void DrawVinylIcon(const std::string& shape, Rectangle box, Color color, const VinylCorners& corners = VinylCorners{});

void DrawVinylLayerIcon(const VinylLayer& layer, Rectangle box, Color color);

// Shared by every shader that reads the atlas: coverage from the distance field, using screen derivatives when available
extern const char* const kVinylEdgeGlsl;

}  // namespace drag
