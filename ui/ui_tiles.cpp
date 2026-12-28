#include "ui_tiles.h"
#include "ui_style.h"
#include "ui_text.h"
#include "../render/icon_art.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr float kCorner = 8.0f;

Color Lit(Color c, float k) {
    auto ch = [k](unsigned char v) { return static_cast<unsigned char>(std::clamp(static_cast<float>(v) * k, 0.0f, 255.0f)); };
    return Color{ch(c.r), ch(c.g), ch(c.b), c.a};
}

}  // namespace

void DrawTileIcon(TileIcon icon, Vector2 centre, float size) {
    static constexpr const char* kPictures[] = {"",         "ui_wrench",    "ui_brush", "ui_car",       "ui_gauge",  "ui_folder", "ui_bulb",  "ui_tag",  "ui_flag",  "ui_dice", "ui_road",     "ui_calendar",
                                                "ui_clock", "internals_s2", "brakes_s2", "gearbox_s6_seq", "tires_s3", "ui_wing",   "eng_v8",   "ui_sliders", "ui_magic", "ui_disk", "ui_question", "ui_down", "ui_power",
                                                "ui_trophy", "ui_camera", "ui_moon", "ui_horn", "ui_cog", "ui_key"};
    DrawIconArt(kPictures[static_cast<size_t>(icon)], Rectangle{centre.x - size * 0.5f, centre.y - size * 0.5f, size, size});
}

void DrawSlanted(Rectangle r, float slant, Color c) {
    const Vector2 tl{r.x + slant, r.y};
    const Vector2 tr{r.x + r.width + slant, r.y};
    const Vector2 bl{r.x, r.y + r.height};
    const Vector2 br{r.x + r.width, r.y + r.height};
    DrawTriangle(tl, bl, br, c);
    DrawTriangle(tl, br, tr, c);
}

float DrawRibbon(const std::string& text, float x, float y, float height, Color color) {
    const int size = static_cast<int>(height * 0.66f);
    const float w = static_cast<float>(MeasureText(text.c_str(), size)) + height * 0.86f;
    const float slant = height * 0.30f;
    const Color ink = look::Readable(color);
    DrawSlanted(Rectangle{x, y, w, height}, slant, Color{30, 37, 54, 236});
    DrawSlanted(Rectangle{x, y + height - 2.4f, w, 2.4f}, slant * 0.07f, ink);
    DrawSlanted(Rectangle{x, y, height * 0.12f, height}, slant, ink);
    DrawText(text.c_str(), static_cast<int>(x + height * 0.50f), static_cast<int>(y + height * 0.16f), size, ink);
    look::Chevrons(x + w + slant * 0.4f, y + height * 0.10f, height * 0.80f, 2, ink);
    return w + height * 1.1f;
}

float DrawPageTitle(const std::string& text, int sw) {
    constexpr float kTall = 54.0f;
    const float width = static_cast<float>(sw);
    DrawRectangleGradientV(0, 0, sw, static_cast<int>(kTall), Color{22, 28, 41, 252}, Color{13, 17, 26, 252});
    const float w = static_cast<float>(MeasureText(text.c_str(), 26)) + 40.0f;
    // The plate leans the other way and three arrows leave it
    const float end = w + 62.0f;
    const Vector2 plate[4] = {{0.0f, 0.0f}, {0.0f, kTall}, {end, kTall}, {end + 34.0f, 0.0f}};
    DrawTriangle(plate[0], plate[1], plate[2], Color{38, 47, 68, 255});
    DrawTriangle(plate[0], plate[2], plate[3], Color{38, 47, 68, 255});
    DrawLineEx(Vector2{end, kTall}, Vector2{end + 34.0f, 0.0f}, 1.6f, Color{84, 100, 134, 255});
    DrawRectangleRec(Rectangle{0.0f, kTall, width, 1.6f}, Color{66, 80, 110, 255});
    DrawRectangleGradientH(0, static_cast<int>(kTall) - 2, static_cast<int>(end), 4, Color{255, 196, 72, 0}, Color{255, 196, 72, 235});
    DrawText(text.c_str(), 24, 15, 26, Color{0, 0, 0, 120});
    DrawText(text.c_str(), 23, 13, 26, look::kGold);
    look::Chevrons(w + 2.0f, 6.0f, kTall - 12.0f, 3, look::kGold);
    return end + 34.0f;
}

void DrawPanel(Rectangle r) { look::Box(r, look::Faint(tile::kNight, 0.98f), look::kEdge, 1.3f, std::min(8.0f, r.height * 0.2f)); }

void DrawTileBack(const Tile& t, bool focused) {
    const Rectangle r = t.rect;
    const Color c = focused ? Lit(t.color, 1.28f) : t.color;
    look::Box(r, Lit(c, 0.70f), BLANK, 0.0f, kCorner);
    DrawRectangleGradientV(static_cast<int>(r.x + 2.0f), static_cast<int>(r.y + kCorner), static_cast<int>(r.width - 4.0f), static_cast<int>(r.height - 2.0f * kCorner), Lit(c, 0.98f), Lit(c, 0.70f));
    DrawRectangleRec(Rectangle{r.x + kCorner, r.y + 1.0f, r.width - 2.0f * kCorner, kCorner}, Lit(c, 0.98f));
    // Two strokes across, like the marks of a tyre
    const float s = r.height * 0.42f;
    DrawSlanted(Rectangle{r.x + r.width * 0.52f - s * 0.5f, r.y, r.width * 0.10f, r.height}, std::min(s, r.width * 0.30f), Color{255, 255, 255, 7});
    DrawSlanted(Rectangle{r.x + r.width * 0.66f - s * 0.5f, r.y, r.width * 0.03f, r.height}, std::min(s, r.width * 0.30f), Color{255, 255, 255, 9});
    if (!t.stage) return;
    // Room for a car: wall, strip of light and polished floor
    const float floor = r.y + r.height * 0.60f;
    DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width), static_cast<int>(floor - r.y), Lit(t.color, 0.42f), Lit(t.color, 1.05f));
    DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(floor), static_cast<int>(r.width), static_cast<int>(r.y + r.height - floor), Color{38, 42, 54, 255}, Color{12, 14, 20, 255});
    DrawRectangleRec(Rectangle{r.x, floor - r.height * 0.20f, r.width, 3.0f}, focused ? Color{255, 190, 40, 120} : Color{190, 206, 232, 90});
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < 3; ++i) {
        const float x = r.x + r.width * (0.20f + 0.30f * static_cast<float>(i));
        DrawRectangleGradientV(static_cast<int>(x - r.width * 0.06f), static_cast<int>(r.y + 12.0f), static_cast<int>(r.width * 0.12f), static_cast<int>(floor - r.y - 12.0f), Color{150, 176, 226, 46}, Color{150, 176, 226, 0});
    }
    EndBlendMode();
    for (int i = 0; i < 3; ++i) DrawRectangleRec(Rectangle{r.x + r.width * (0.13f + 0.30f * static_cast<float>(i)), r.y + 9.0f, r.width * 0.14f, 5.0f}, Color{240, 246, 255, 235});
}

void DrawTileFront(const Tile& t, bool focused, float time) {
    const Rectangle r = t.rect;
    const bool big = r.height > 200.0f && r.width > 200.0f;
    const bool row = r.height < 132.0f;
    const Color ink = focused ? Color{255, 255, 255, 255} : Color{226, 232, 244, 255};

    // One title line per "\n"
    std::vector<std::string> lines;
    for (size_t at = 0; at <= t.title.size();) {
        size_t end = t.title.find('\n', at);
        if (end == std::string::npos) end = t.title.size();
        lines.push_back(t.title.substr(at, end - at));
        at = end + 1;
    }
    const float inner = r.width - 32.0f;
    if (t.stage) {
        // Title at the foot, over a shade that keeps it readable
        const int size = 44;
        const float text_h = static_cast<float>(lines.size()) * 42.0f + (t.hint.empty() ? 0.0f : 26.0f);
        DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y + r.height - text_h - 70.0f), static_cast<int>(r.width), static_cast<int>(text_h + 70.0f), Color{8, 10, 15, 0}, Color{8, 10, 15, 235});
        float y = r.y + r.height - text_h - 14.0f;
        for (const std::string& l : lines) {
            DrawTextFit(l, r.x + 20.0f, y, size, inner - 8.0f, focused ? tile::kAmber : ink);
            y += 42.0f;
        }
        if (!t.hint.empty()) DrawTextFit(t.hint, r.x + 21.0f, y + 6.0f, 17, inner - 8.0f, Color{206, 216, 234, 255});
    } else if (row) {
        float x = r.x + 16.0f;
        if (t.icon != TileIcon::NONE) {
            const float s = std::min(68.0f, r.height - 12.0f);
            DrawTileIcon(t.icon, Vector2{x + s * 0.5f, r.y + r.height * 0.5f}, s);
            x += s + 15.0f;
        }
        const float room = r.x + r.width - 14.0f - x;
        const bool two = !t.hint.empty() && r.height > 48.0f;
        DrawTextFit(lines.front(), x, r.y + r.height * 0.5f - (two ? 21.0f : 11.0f), 22, room, ink);
        if (two) DrawTextFit(t.hint, x, r.y + r.height * 0.5f + 6.0f, 14, room, Color{198, 210, 230, 255});
    } else {
        const int size = big ? 32 : 23;
        const float step = big ? 32.0f : 24.0f;
        const float hint_h = t.hint.empty() ? 0.0f : (big ? 46.0f : 22.0f);
        const float text_top = r.height - 14.0f - hint_h - step * static_cast<float>(lines.size());
        const float s = std::min(big ? 118.0f : 64.0f, text_top - 18.0f);
        const Vector2 at{r.x + 16.0f + s * 0.5f, r.y + 14.0f + s * 0.5f};
        if (t.icon != TileIcon::NONE) DrawTileIcon(t.icon, at, s);
        float y = r.y + text_top;
        for (const std::string& l : lines) {
            DrawTextFit(l, r.x + 20.0f, y, size, inner - 6.0f, ink);
            y += step;
        }
        if (!t.hint.empty()) DrawTextWrapped(t.hint, Rectangle{r.x + 21.0f, y + 6.0f, inner - 8.0f, hint_h - 4.0f}, big ? 16 : 14, Color{204, 214, 232, 255}, 12);
    }

    if (focused) {
        const float pulse = 0.5f + 0.5f * std::sin(time * 4.6f);
        const Rectangle ring{r.x - 3.0f, r.y - 3.0f, r.width + 6.0f, r.height + 6.0f};
        look::Glow(ring, tile::kAmber, 0.6f + 0.9f * pulse, kCorner + 3.0f);
        look::Box(ring, BLANK, tile::kAmber, 3.2f, kCorner + 3.0f);
    } else {
        look::Box(r, BLANK, look::Faint(look::Readable(t.color), 0.42f), 1.3f, kCorner);
    }
}

void DrawOwnedTick(Vector2 c) {
    DrawCircleV(c, 11.0f, Color{8, 12, 14, 220});
    DrawCircleV(c, 9.5f, Color{38, 176, 88, 255});
    DrawLineEx(Vector2{c.x - 4.8f, c.y + 0.2f}, Vector2{c.x - 1.2f, c.y + 4.0f}, 2.8f, RAYWHITE);
    DrawLineEx(Vector2{c.x - 1.9f, c.y + 4.2f}, Vector2{c.x + 5.2f, c.y - 4.0f}, 2.8f, RAYWHITE);
}

}  // namespace drag
