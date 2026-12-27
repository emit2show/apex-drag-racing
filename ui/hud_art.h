#pragma once

#include "../core/types.h"
#include <raylib.h>
#include <string>

namespace drag {

// The pictures the gauges are made of, by tools/hud/build_hud.py (data/assets/hud_*.png and data/hud.json)
void SetHudArt(Texture2D cases, Texture2D parts, Texture2D second_cases, const HudSheet& sheet);
void UnloadHudArt();

// Everything is drawn on a canvas of 480 x 270, placed and scaled by the caller
namespace hud {

inline constexpr float kWidth = 480.0f;
inline constexpr float kHeight = 270.0f;

Color Dim(Color c, float alpha);
Color Mix(Color a, Color b, float t);
Color Scale(Color c, float k);
Vector2 Polar(Vector2 c, float deg, float rad);

void Case(const char* name);
void Part(const char* name, Rectangle to, Color tint = WHITE);
void Part(const char* name, Vector2 centre, float size, Color tint = WHITE);
// Stretched in the middle, with the corners left alone
void Panel(const char* name, Rectangle to, float corner, Color tint = WHITE);
// Only a slice of it, from one share of its length to another: upwards, or from the left if `sideways`
void Slice(const char* name, Rectangle to, float from, float until, bool sideways, Color tint);
void Spin(const char* name, Vector2 centre, float size, float deg, Color tint);
void Bloom(Vector2 centre, float radius, Color c);

void Line(Vector2 a, Vector2 b, float width, Color c);
void Arc(Vector2 c, float r0, float r1, float from_deg, float to_deg, Color a, Color b);
inline void Arc(Vector2 c, float r0, float r1, float from_deg, float to_deg, Color col) { Arc(c, r0, r1, from_deg, to_deg, col, col); }
// A lit block with any four corners, in order round it
void Block(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col);
// The same with hard edges, for pieces that touch each other
void Flat(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col);
void Bar(Rectangle box, Color c);
void Frame(Rectangle box, float width, Color c);
void Path(const Vector2* pts, int count, bool closed, float width, Color c, float glow = 0.0f);

void Needle(Vector2 c, float deg, float length, float tail, float width, Color col, bool shadow = true);

// `y` is the middle of the capitals and `tall` their height. `align` -1 starts at x, 0 is centred, 1 ends there. Digits keep the same width, so numbers do not jump
float Text(const char* font, const std::string& text, float x, float y, float tall, Color c, int align = 0, float glow = 0.0f);
float TextWidth(const char* font, const std::string& text, float tall);

}  // namespace hud

}  // namespace drag
