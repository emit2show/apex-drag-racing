#pragma once

#include <raylib.h>
#include <string>

// Kinetic Street / Brutalist Graphic AAA design system (Concept B):
// Pitch Asphalt Black, Stark White, Acid Volt Lime (#D4FF00), Electric Magenta (#FF1F6E) & razor-sharp skewed blades.
namespace drag::look {

inline constexpr Color kGlass{9, 10, 13, 236};
inline constexpr Color kSurface{18, 20, 26, 244};
inline constexpr Color kEdge{82, 86, 98, 255};
inline constexpr Color kSoft{158, 164, 176, 255};
inline constexpr Color kGold{212, 255, 0, 255};      // Acid Volt Lime (#D4FF00) — hero active accent
inline constexpr Color kVolt{212, 255, 0, 255};      // Alias for Acid Volt Lime
inline constexpr Color kGood{54, 240, 134, 255};     // High-contrast positive emerald
inline constexpr Color kBad{255, 42, 92, 255};       // Sharp hazard red-magenta
inline constexpr Color kIce{0, 229, 255, 255};       // Electric Cyan
inline constexpr Color kWarn{255, 200, 0, 255};      // Hazard Amber
inline constexpr Color kCrimson{255, 31, 110, 255};  // Electric Magenta (#FF1F6E)
inline constexpr Color kInk{9, 10, 13, 255};         // Pitch-black inverted ink on bright solid blades

Color Mix(Color a, Color b, float k);
Color Faint(Color c, float alpha);
Color Readable(Color c);

// Kinetic condensed extra-bold italic display typography
void SetDisplayFont(Font font);
float DisplayTextWidth(const std::string& text, int size);
void DisplayText(const std::string& text, float x, float y, int size, Color c, bool shadow = true);
void DisplayFit(const std::string& text, float x, float y, int size, float max_w, Color c, int min_size = 11, bool shadow = true);
void DisplayCentered(const std::string& text, float cx, float y, int size, float max_w, Color c, bool shadow = true);

// Sharp brutalist elevation & skewed parallelogram blades
void Shadow(Rectangle r, float corner = 0.0f, float strength = 1.0f);
void Box(Rectangle r, Color fill = kGlass, Color edge = kEdge, float edge_width = 1.3f, float corner = 0.0f);
void ChamferBox(Rectangle r, float cut, Color fill, Color edge = BLANK, float edge_width = 1.5f);
// Razor-sharp skewed parallelogram blade (Concept B signature) with optional offset drop shadow
void SkewBlade(Rectangle r, float slant, Color fill, Color edge = BLANK, float edge_width = 1.6f, Color offset_shadow = BLANK);
// Brutalist diagonal hash marks (///////)
void SlashTicks(float x, float y, float height, int count, Color c);
void CarbonSheen(Rectangle r, float alpha = 0.035f);
void Glow(Rectangle r, Color c, float strength = 1.0f, float corner = 0.0f);
void Shine(Rectangle r, Color c, float alpha);
void CornerBrackets(Rectangle r, Color c, float len = 12.0f, float thick = 2.0f);

void Chevrons(float x, float y, float height, int count, Color c, bool ahead = true);
void ArrowTab(Rectangle r, Color fill, Color edge, float edge_width);
void Stripes(Rectangle r, Color c);
void TouchPad(Rectangle r, const char* name, Color c, bool held);
void SlideHints(Rectangle r, bool shifting, bool nitro);

enum class Sign { WARNING, SLIPPERY, LOCK, COINS, FLAG, SUN, CLOUD, RAIN, FOG, SAND, NIGHT, KEY };
void DrawSign(Sign s, Vector2 centre, float size, Color c);

bool HasKeys(const std::string& text);
float TextWidth(const std::string& text, int size);
void Text(const std::string& text, float x, float y, int size, Color c);

}  // namespace drag::look
