#pragma once

#include "ui_widgets.h"
#include <raylib.h>
#include <string>
#include <vector>

// Pages made of big tiles: the main menu, the workshop and the parts
namespace drag {

namespace tile {
inline constexpr Color kAmber{255, 190, 40, 255};
inline constexpr Color kRed{204, 38, 46, 255};
inline constexpr Color kSteel{34, 74, 124, 255};
inline constexpr Color kCoal{29, 34, 46, 255};
inline constexpr Color kNight{13, 16, 24, 246};
inline constexpr Color kGreen{34, 138, 88, 255};
inline constexpr Color kInk{14, 16, 22, 255};
}  // namespace tile

enum class TileIcon : int {
    NONE, WRENCH, BRUSH, CAR, GAUGE, FOLDER, BULB, TAG, FLAG, DICE, ROAD, CALENDAR, CLOCK,
    PISTON, BRAKE, AXLE, TYRE, WING, GEARS, SLIDERS, MAGIC, DISK, QUESTION, ARROW_DOWN, POWER,
    TROPHY, CAMERA, MOON, HORN, COG, KEY
};

void DrawTileIcon(TileIcon icon, Vector2 centre, float size);

// Box with one slanted side, the mark of every title in the game
void DrawSlanted(Rectangle r, float slant, Color c);
// Returns the room it takes
float DrawRibbon(const std::string& text, float x, float y, float height, Color color = tile::kAmber);

// The bar at the top of a page, with its name. Returns where the name ends
float DrawPageTitle(const std::string& text, int sw);

// Flat panel of the tile pages
void DrawPanel(Rectangle r);

struct Tile {
    Rectangle rect{};
    std::string title;           // "\n" breaks the line
    std::string hint;
    TileIcon icon = TileIcon::NONE;
    Color color = tile::kCoal;
    int action = 0;
    bool stage = false;          // the page draws a car or something else over it
};

// Back of a tile and, once its content is drawn, its frame and text
void DrawTileBack(const Tile& t, bool focused);
void DrawTileFront(const Tile& t, bool focused, float time);

// Green tick for what has already been bought
void DrawOwnedTick(Vector2 centre);

}  // namespace drag
