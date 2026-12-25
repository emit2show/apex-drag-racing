#pragma once

#include <raylib.h>

namespace drag {

// Small procedurally generated textures shared by lights, shadows, smoke and flames.
const Texture2D& GlowTexture();
const Texture2D& SmokeTexture();
const Texture2D& BeamTexture();
void UnloadFxTextures();

// Soft elliptical glow centred on `c` (use inside BLEND_ADDITIVE for light, BLEND_ALPHA + black for shadows).
void DrawGlow(Vector2 c, float half_w, float half_h, Color col);

}  // namespace drag
