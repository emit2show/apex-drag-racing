#pragma once

#include <raylib.h>
#include <string>

// The look of every page: dark glass with thin edges, light where something is chosen, and arrows that point ahead
namespace drag::look {

inline constexpr Color kGlass{20, 26, 38, 242};
inline constexpr Color kEdge{56, 70, 98, 255};
inline constexpr Color kSoft{168, 184, 212, 255};
inline constexpr Color kGold{255, 200, 84, 255};
inline constexpr Color kGood{84, 214, 142, 255};
inline constexpr Color kBad{255, 98, 88, 255};
inline constexpr Color kIce{74, 206, 255, 255};
inline constexpr Color kWarn{255, 176, 72, 255};

Color Mix(Color a, Color b, float k);             // k = 0 gives a, 1 gives b
Color Faint(Color c, float alpha);                 // of the alpha it has
Color Readable(Color c);                          // the same colour, light enough to write with

void Box(Rectangle r, Color fill = kGlass, Color edge = kEdge, float edge_width = 1.4f, float corner = 7.0f);
void Glow(Rectangle r, Color c, float strength = 1.0f, float corner = 7.0f);        // light around it
void Shine(Rectangle r, Color c, float alpha);    // light that comes up from its foot

// Arrow heads in a row, brighter towards where they point. `ahead` false = pointing left
void Chevrons(float x, float y, float height, int count, Color c, bool ahead = true);
// One step of a path, with a point at the end and a notch at the start
void ArrowTab(Rectangle r, Color fill, Color edge, float edge_width);
void Stripes(Rectangle r, Color c);               // diagonal, as on what is closed
void TouchPad(Rectangle r, const char* name, Color c, bool held);   // a button under a thumb, with the race showing through

enum class Sign { WARNING, SLIPPERY, LOCK, COINS, FLAG, SUN, CLOUD, RAIN, FOG, SAND, NIGHT, KEY };
void DrawSign(Sign s, Vector2 centre, float size, Color c);

// Text where "[A]" is drawn as the button of the controller
bool HasKeys(const std::string& text);
float TextWidth(const std::string& text, int size);
void Text(const std::string& text, float x, float y, int size, Color c);

}  // namespace drag::look
