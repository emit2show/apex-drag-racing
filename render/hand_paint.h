#pragma once

#include "../core/types.h"
#include <raylib.h>

namespace drag {

// Brushes of the layers painted by hand: a shape of the vinyl catalogue stamped along the path. New ones go at the end, the
// paintings that are saved know them by their place.
struct Brush {
    enum class Turn { NONE, ALONG, ANY };  // how the shape lies: always the same way, along the path, or any way at each stamp

    const char* name;
    const char* shape;
    float tall;      // height of the shape, as a share of its width
    float step;      // from one stamp to the next, as a share of the width
    Turn turn;
    float angle;     // on top of that, in degrees
    float scatter;   // how far a stamp may fall from the path, as a share of the width
};

constexpr int kBrushCount = 12;
const Brush& BrushAt(int i);

// The picture of a painting, white where there is paint: the red of its texture is read like the distance fields of the
// catalogue. It is 0 until PaintByHand() has been through it.
Texture2D HandPaintingTexture(const std::shared_ptr<const HandPainting>& painting);
// Brings the pictures that were asked for up to date. Between frames only: it draws somewhere else than the screen
void PaintByHand();
void UnloadHandPaintings();

}  // namespace drag
