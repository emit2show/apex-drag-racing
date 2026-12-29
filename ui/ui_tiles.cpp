#include "ui_tiles.h"
#include "../core/video.h"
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

float DrawPageTitle(const std::string& text) {
    constexpr float kTall = 54.0f;
    const float from = Video::Left();
    DrawRectangleGradientV(static_cast<int>(Video::Left()), 0, static_cast<int>(Video::Width()), static_cast<int>(kTall), Color{16, 21, 32, 246}, Color{9, 12, 20, 248});
    const float w = static_cast<float>(MeasureText(text.c_str(), 26)) + 40.0f;
    const float end = w + 62.0f;
    const Vector2 plate[4] = {{from, 0.0f}, {from, kTall}, {end, kTall}, {end + 34.0f, 0.0f}};
    DrawTriangle(plate[0], plate[1], plate[2], Color{28, 36, 54, 248});
    DrawTriangle(plate[0], plate[2], plate[3], Color{28, 36, 54, 248});
    DrawRectangleRec(Rectangle{from, 0.0f, 4.0f, kTall}, look::kGold);
    DrawLineEx(Vector2{end, kTall}, Vector2{end + 34.0f, 0.0f}, 1.8f, Color{102, 122, 162, 255});
    DrawRectangleRec(Video::Across(kTall, 1.4f), Color{68, 84, 118, 220});
    DrawRectangleGradientH(static_cast<int>(from), static_cast<int>(kTall) - 2, static_cast<int>(end + 24.0f - from), 3, Color{255, 202, 78, 245}, Color{255, 202, 78, 0});
    DrawText(text.c_str(), 24, 15, 26, Color{0, 0, 0, 150});
    DrawText(text.c_str(), 23, 13, 26, look::kGold);
    look::Chevrons(w + 2.0f, 8.0f, kTall - 16.0f, 3, look::kGold);
    return end + 34.0f;
}

void DrawPanel(Rectangle r) { look::Box(r, Color{12, 16, 25, 224}, look::kEdge, 1.3f, std::min(8.0f, r.height * 0.2f)); }

void DrawTileBack(const Tile& t, bool focused) {
    const Rectangle r = t.rect;
    if (t.stage) {
        // Frosted glass showroom viewport: lets the photorealistic workshop breathe behind the car
        const Color rim = focused ? look::Faint(look::kGold, 0.22f) : look::Faint(t.color, 0.22f);
        look::Box(r, Color{10, 14, 22, 116}, BLANK, 0.0f, kCorner);
        DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width), static_cast<int>(r.height * 0.34f), Color{8, 11, 18, 186}, Color{8, 11, 18, 0});
        DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y + r.height * 0.62f), static_cast<int>(r.width), static_cast<int>(r.height * 0.38f), Color{8, 10, 16, 24}, Color{6, 8, 13, 228});
        DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y + r.height * 0.42f), static_cast<int>(r.width), static_cast<int>(r.height * 0.24f), Color{0, 0, 0, 0}, rim);
        // Subtle overhead light cone
        BeginBlendMode(BLEND_ADDITIVE);
        DrawRectangleGradientV(static_cast<int>(r.x + r.width * 0.16f), static_cast<int>(r.y + 8.0f), static_cast<int>(r.width * 0.68f), static_cast<int>(r.height * 0.56f),
                               focused ? Color{255, 206, 110, 28} : Color{150, 186, 240, 22}, Color{120, 160, 220, 0});
        EndBlendMode();
        DrawRectangleRec(Rectangle{r.x + 18.0f, r.y + 2.0f, r.width - 36.0f, 2.0f}, focused ? look::kGold : Color{210, 224, 248, 110});
        return;
    }

    // Frosted dark-glass tile tinted with its category color
    const Color accent = focused ? Lit(t.color, 1.32f) : t.color;
    const Color base_glass = look::Mix(Color{13, 17, 26, 220}, Color{accent.r, accent.g, accent.b, 232}, focused ? 0.46f : 0.26f);
    const Color top_tint = look::Mix(Color{22, 28, 42, 224}, Color{accent.r, accent.g, accent.b, 236}, focused ? 0.54f : 0.34f);
    look::Box(r, base_glass, BLANK, 0.0f, kCorner);
    DrawRectangleGradientV(static_cast<int>(r.x + 2.0f), static_cast<int>(r.y + 2.0f),
                           std::max(1, static_cast<int>(r.width - 4.0f)), std::max(1, static_cast<int>(r.height - 4.0f)),
                           top_tint, base_glass);
    // Accent bar along left edge
    DrawRectangleRec(Rectangle{r.x + 2.0f, r.y + kCorner, 3.2f, std::max(4.0f, r.height - 2.0f * kCorner)},
                     focused ? look::kGold : look::Faint(look::Readable(t.color), 0.78f));
    // Two diagonal speed strokes
    const float s = r.height * 0.42f;
    DrawSlanted(Rectangle{r.x + r.width * 0.54f - s * 0.5f, r.y, r.width * 0.09f, r.height}, std::min(s, r.width * 0.30f), Color{255, 255, 255, static_cast<unsigned char>(focused ? 13 : 7)});
    DrawSlanted(Rectangle{r.x + r.width * 0.68f - s * 0.5f, r.y, r.width * 0.028f, r.height}, std::min(s, r.width * 0.30f), Color{255, 255, 255, static_cast<unsigned char>(focused ? 16 : 9)});
    if (focused) look::Shine(r, look::kGold, 0.16f);
}

void DrawTileFront(const Tile& t, bool focused, float time) {
    const Rectangle r = t.rect;
    const bool big = r.height > 200.0f && r.width > 200.0f;
    const bool row = r.height < 132.0f;
    const Color ink = focused ? Color{255, 255, 255, 255} : Color{230, 236, 248, 255};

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
        DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y + r.height - text_h - 74.0f), static_cast<int>(r.width), static_cast<int>(text_h + 74.0f), Color{6, 8, 13, 0}, Color{6, 8, 13, 240});
        float y = r.y + r.height - text_h - 14.0f;
        for (const std::string& l : lines) {
            DrawTextFit(l, r.x + 21.0f, y + 2.0f, size, inner - 8.0f, Color{0, 0, 0, 165});
            DrawTextFit(l, r.x + 20.0f, y, size, inner - 8.0f, focused ? tile::kAmber : ink);
            y += 42.0f;
        }
        if (!t.hint.empty()) DrawTextFit(t.hint, r.x + 21.0f, y + 6.0f, 17, inner - 8.0f, Color{206, 218, 238, 255});
    } else if (row) {
        float x = r.x + 16.0f;
        if (t.icon != TileIcon::NONE) {
            const float s = std::min(62.0f, r.height - 12.0f);
            DrawTileIcon(t.icon, Vector2{x + s * 0.5f, r.y + r.height * 0.5f}, s);
            x += s + 14.0f;
        }
        const float room = r.x + r.width - 14.0f - x;
        const bool two = !t.hint.empty() && r.height > 44.0f;
        DrawTextFit(lines.front(), x, r.y + r.height * 0.5f - (two ? 19.0f : 10.0f), r.height < 64.0f ? 19 : 22, room, ink);
        if (two) DrawTextFit(t.hint, x, r.y + r.height * 0.5f + 5.0f, 14, room, Color{196, 210, 232, 255});
    } else {
        const int size = big ? 32 : 23;
        const float step = big ? 32.0f : 24.0f;
        const float hint_h = t.hint.empty() ? 0.0f : (big ? 46.0f : 22.0f);
        const float text_top = r.height - 14.0f - hint_h - step * static_cast<float>(lines.size());
        const float s = std::min(big ? 114.0f : 62.0f, text_top - 18.0f);
        const Vector2 at{r.x + 18.0f + s * 0.5f, r.y + 14.0f + s * 0.5f};
        if (t.icon != TileIcon::NONE) DrawTileIcon(t.icon, at, s);
        float y = r.y + text_top;
        for (const std::string& l : lines) {
            DrawTextFit(l, r.x + 21.0f, y + 1.5f, size, inner - 6.0f, Color{0, 0, 0, 140});
            DrawTextFit(l, r.x + 20.0f, y, size, inner - 6.0f, ink);
            y += step;
        }
        if (!t.hint.empty()) DrawTextWrapped(t.hint, Rectangle{r.x + 21.0f, y + 6.0f, inner - 8.0f, hint_h - 4.0f}, big ? 16 : 14, Color{202, 214, 234, 255}, 12);
    }

    if (focused) {
        const float pulse = 0.5f + 0.5f * std::sin(time * 4.6f);
        const Rectangle ring{r.x - 2.5f, r.y - 2.5f, r.width + 5.0f, r.height + 5.0f};
        look::Glow(ring, tile::kAmber, 0.55f + 0.75f * pulse, kCorner + 2.5f);
        look::Box(ring, BLANK, look::Faint(tile::kAmber, 0.82f), 2.0f, kCorner + 2.5f);
        look::CornerBrackets(Rectangle{r.x - 4.0f, r.y - 4.0f, r.width + 8.0f, r.height + 8.0f},
                             look::Mix(tile::kAmber, RAYWHITE, 0.25f + 0.25f * pulse), 16.0f, 2.8f);
    } else {
        look::Box(r, BLANK, look::Faint(look::Mix(look::kEdge, look::Readable(t.color), 0.35f), 0.62f), 1.25f, kCorner);
    }
}

void DrawOwnedTick(Vector2 c) {
    DrawCircleV(c, 11.0f, Color{8, 12, 14, 220});
    DrawCircleV(c, 9.5f, Color{38, 176, 88, 255});
    DrawLineEx(Vector2{c.x - 4.8f, c.y + 0.2f}, Vector2{c.x - 1.2f, c.y + 4.0f}, 2.8f, RAYWHITE);
    DrawLineEx(Vector2{c.x - 1.9f, c.y + 4.2f}, Vector2{c.x + 5.2f, c.y - 4.0f}, 2.8f, RAYWHITE);
}

}  // namespace drag
