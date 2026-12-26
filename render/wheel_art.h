#pragma once

#include "../core/types.h"
#include <raylib.h>

namespace drag {

// Wheels cut from artwork, one per car, packed in a single texture.
// OwnedCar::rims_style: 0 = the car's own wheel, 1..9 = drawn designs, 9 + car number = the wheel of that car
constexpr int kFirstArtRim = 10;

inline int ArtRimForCar(int car_number) { return kFirstArtRim - 1 + car_number; }

void SetWheelAtlas(Texture2D atlas, const WheelArtSheet& sheet);
void UnloadWheelArt();
bool HasWheelAtlas();

// Draws only the rim; the tyre and the brakes are drawn by the caller. paint.a == 0 keeps the factory finish.
// Returns false when that wheel has no artwork.
bool DrawRimArt(int art_rim, Vector2 center, float rim_r, float rotation_rad, Color paint, float ambient);

// Average colour, used for the blur of a spinning wheel
Color RimArtAverage(int art_rim);

}  // namespace drag
