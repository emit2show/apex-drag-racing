#include "ui_tiles.h"
#include "ui_text.h"

#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace drag {

namespace {

Color Lit(Color c, float k) {
    auto ch = [k](unsigned char v) { return static_cast<unsigned char>(std::clamp(static_cast<float>(v) * k, 0.0f, 255.0f)); };
    return Color{ch(c.r), ch(c.g), ch(c.b), c.a};
}

void Gear(Vector2 c, float r, int teeth, Color fg, Color bg) {
    for (int i = 0; i < teeth; ++i) {
        const float a = 6.2831853f * static_cast<float>(i) / static_cast<float>(teeth);
        const Vector2 d{std::cos(a), std::sin(a)};
        DrawLineEx(Vector2{c.x + d.x * r * 0.7f, c.y + d.y * r * 0.7f}, Vector2{c.x + d.x * r * 1.18f, c.y + d.y * r * 1.18f}, r * 0.36f, fg);
    }
    DrawCircleV(c, r, fg);
    DrawCircleV(c, r * 0.42f, bg);
}

}  // namespace

void DrawTileIcon(TileIcon icon, Vector2 centre, float size, Color fg, Color bg) {
    // Everything below is drawn in a box from -50 to 50
    rlPushMatrix();
    rlTranslatef(centre.x, centre.y, 0.0f);
    rlScalef(size / 100.0f, size / 100.0f, 1.0f);
    auto line = [](float x0, float y0, float x1, float y1, float w, Color c) { DrawLineEx(Vector2{x0, y0}, Vector2{x1, y1}, w, c); };
    auto dot = [](float x, float y, float r, Color c) { DrawCircleV(Vector2{x, y}, r, c); };
    auto box = [](float x, float y, float w, float h, float, Color c) { DrawRectangleRec(Rectangle{x, y, w, h}, c); };
    switch (icon) {
        case TileIcon::WRENCH:
            line(-28.0f, 28.0f, 16.0f, -16.0f, 17.0f, fg);
            dot(-30.0f, 30.0f, 13.0f, fg);
            dot(-30.0f, 30.0f, 5.0f, bg);
            dot(22.0f, -22.0f, 23.0f, fg);
            line(24.0f, -24.0f, 48.0f, -48.0f, 19.0f, bg);
            break;
        case TileIcon::BRUSH:
            line(42.0f, -44.0f, 2.0f, 2.0f, 13.0f, fg);
            line(8.0f, -4.0f, -8.0f, 12.0f, 24.0f, fg);
            line(-4.0f, -6.0f, 10.0f, 8.0f, 4.0f, bg);
            dot(-22.0f, 26.0f, 17.0f, fg);
            line(-30.0f, 34.0f, -46.0f, 44.0f, 9.0f, fg);
            break;
        case TileIcon::CAR:
            DrawTriangle(Vector2{-14.0f, -22.0f}, Vector2{-34.0f, 2.0f}, Vector2{-14.0f, 2.0f}, fg);
            box(-15.0f, -22.0f, 26.0f, 26.0f, 0.1f, fg);
            DrawTriangle(Vector2{10.0f, -22.0f}, Vector2{10.0f, 2.0f}, Vector2{30.0f, 2.0f}, fg);
            box(-48.0f, 0.0f, 96.0f, 22.0f, 0.45f, fg);
            for (float x : {-26.0f, 27.0f}) {
                dot(x, 22.0f, 14.0f, bg);
                dot(x, 22.0f, 10.0f, fg);
            }
            break;
        case TileIcon::GAUGE:
            DrawRing(Vector2{0.0f, 8.0f}, 34.0f, 44.0f, 150.0f, 390.0f, 30, fg);
            line(0.0f, 8.0f, 22.0f, -18.0f, 8.0f, fg);
            dot(0.0f, 8.0f, 9.0f, fg);
            break;
        case TileIcon::FOLDER:
            box(-42.0f, -30.0f, 40.0f, 20.0f, 0.3f, fg);
            box(-42.0f, -20.0f, 84.0f, 54.0f, 0.12f, fg);
            line(-28.0f, 0.0f, 28.0f, 0.0f, 6.0f, bg);
            line(-28.0f, 15.0f, 10.0f, 15.0f, 6.0f, bg);
            break;
        case TileIcon::BULB:
            dot(0.0f, -12.0f, 28.0f, fg);
            box(-14.0f, 8.0f, 28.0f, 20.0f, 0.1f, fg);
            line(-13.0f, 34.0f, 13.0f, 34.0f, 6.0f, fg);
            line(-8.0f, 43.0f, 8.0f, 43.0f, 6.0f, fg);
            line(-9.0f, -14.0f, 0.0f, -4.0f, 5.0f, bg);
            line(9.0f, -14.0f, 0.0f, -4.0f, 5.0f, bg);
            break;
        case TileIcon::CART:
            line(-46.0f, -32.0f, -30.0f, -32.0f, 8.0f, fg);
            line(-31.0f, -33.0f, -18.0f, 16.0f, 8.0f, fg);
            DrawTriangle(Vector2{-27.0f, -20.0f}, Vector2{-19.0f, 12.0f}, Vector2{36.0f, 12.0f}, fg);
            DrawTriangle(Vector2{-27.0f, -20.0f}, Vector2{36.0f, 12.0f}, Vector2{44.0f, -20.0f}, fg);
            dot(-10.0f, 32.0f, 9.0f, fg);
            dot(28.0f, 32.0f, 9.0f, fg);
            break;
        case TileIcon::TAG:
            DrawPoly(Vector2{-16.0f, 0.0f}, 3, 34.0f, 180.0f, fg);
            box(-18.0f, -29.0f, 62.0f, 58.0f, 0.12f, fg);
            dot(-22.0f, 0.0f, 8.0f, bg);
            line(0.0f, -10.0f, 32.0f, -10.0f, 6.0f, bg);
            line(0.0f, 9.0f, 22.0f, 9.0f, 6.0f, bg);
            break;
        case TileIcon::FLAG:
            line(-34.0f, -44.0f, -34.0f, 46.0f, 8.0f, fg);
            for (int y = 0; y < 4; ++y) {
                for (int x = 0; x < 5; ++x) DrawRectangleRec(Rectangle{-30.0f + static_cast<float>(x) * 15.0f, -40.0f + static_cast<float>(y) * 13.0f, 15.0f, 13.0f}, (x + y) % 2 == 0 ? fg : bg);
            }
            break;
        case TileIcon::DICE:
            box(-38.0f, -38.0f, 76.0f, 76.0f, 0.22f, fg);
            for (float x : {-19.0f, 19.0f}) {
                dot(x, -19.0f, 8.0f, bg);
                dot(x, 19.0f, 8.0f, bg);
            }
            dot(0.0f, 0.0f, 8.0f, bg);
            break;
        case TileIcon::ROAD:
            DrawTriangle(Vector2{-10.0f, -42.0f}, Vector2{-44.0f, 42.0f}, Vector2{44.0f, 42.0f}, fg);
            DrawTriangle(Vector2{-10.0f, -42.0f}, Vector2{44.0f, 42.0f}, Vector2{10.0f, -42.0f}, fg);
            line(0.0f, -34.0f, 0.0f, -20.0f, 5.0f, bg);
            line(0.0f, -8.0f, 0.0f, 10.0f, 7.0f, bg);
            line(0.0f, 21.0f, 0.0f, 42.0f, 9.0f, bg);
            break;
        case TileIcon::CALENDAR:
            box(-40.0f, -34.0f, 80.0f, 74.0f, 0.14f, fg);
            line(-34.0f, -10.0f, 34.0f, -10.0f, 5.0f, bg);
            line(-20.0f, -44.0f, -20.0f, -26.0f, 9.0f, fg);
            line(20.0f, -44.0f, 20.0f, -26.0f, 9.0f, fg);
            line(-14.0f, 14.0f, -3.0f, 25.0f, 8.0f, bg);
            line(-3.0f, 25.0f, 18.0f, 3.0f, 8.0f, bg);
            break;
        case TileIcon::CLOCK:
            DrawRing(Vector2{0.0f, 5.0f}, 29.0f, 38.0f, 0.0f, 360.0f, 36, fg);
            line(0.0f, -46.0f, 0.0f, -32.0f, 10.0f, fg);
            line(-10.0f, -46.0f, 10.0f, -46.0f, 7.0f, fg);
            line(0.0f, 6.0f, 0.0f, -14.0f, 7.0f, fg);
            line(0.0f, 6.0f, 14.0f, 12.0f, 7.0f, fg);
            break;
        case TileIcon::PISTON:
            box(-22.0f, -44.0f, 44.0f, 34.0f, 0.14f, fg);
            line(-22.0f, -33.0f, 22.0f, -33.0f, 4.0f, bg);
            line(-22.0f, -25.0f, 22.0f, -25.0f, 4.0f, bg);
            line(0.0f, -14.0f, 0.0f, 24.0f, 14.0f, fg);
            dot(0.0f, 30.0f, 17.0f, fg);
            dot(0.0f, 30.0f, 8.0f, bg);
            break;
        case TileIcon::BRAKE:
            dot(0.0f, 0.0f, 42.0f, fg);
            DrawRing(Vector2{0.0f, 0.0f}, 17.0f, 20.0f, 0.0f, 360.0f, 30, bg);
            for (int i = 0; i < 10; ++i) {
                const float a = static_cast<float>(i) * 0.6283185f;
                dot(std::cos(a) * 30.0f, std::sin(a) * 30.0f, 3.6f, bg);
            }
            dot(0.0f, 0.0f, 6.0f, bg);
            DrawRing(Vector2{0.0f, 0.0f}, 24.0f, 50.0f, 140.0f, 220.0f, 16, bg);
            DrawRing(Vector2{0.0f, 0.0f}, 27.0f, 48.0f, 145.0f, 215.0f, 16, fg);
            break;
        case TileIcon::AXLE:
            for (float s : {-1.0f, 1.0f}) {
                box(s * 38.0f - 9.0f, -28.0f, 18.0f, 56.0f, 0.4f, fg);
                line(0.0f, 0.0f, s * 32.0f, 0.0f, 9.0f, fg);
            }
            dot(0.0f, 0.0f, 16.0f, fg);
            dot(0.0f, 0.0f, 6.0f, bg);
            line(0.0f, -16.0f, 0.0f, -42.0f, 9.0f, fg);
            break;
        case TileIcon::TYRE:
            dot(0.0f, 0.0f, 44.0f, fg);
            dot(0.0f, 0.0f, 29.0f, bg);
            for (int i = 0; i < 5; ++i) {
                const float a = static_cast<float>(i) * 1.2566371f - 1.5707963f;
                line(0.0f, 0.0f, std::cos(a) * 27.0f, std::sin(a) * 27.0f, 8.0f, fg);
            }
            dot(0.0f, 0.0f, 9.0f, fg);
            break;
        case TileIcon::WING:
            line(-44.0f, -10.0f, 40.0f, -24.0f, 12.0f, fg);
            line(-46.0f, -20.0f, -42.0f, 8.0f, 7.0f, fg);
            line(41.0f, -34.0f, 45.0f, -6.0f, 7.0f, fg);
            line(-16.0f, -12.0f, -10.0f, 28.0f, 8.0f, fg);
            line(16.0f, -18.0f, 16.0f, 28.0f, 8.0f, fg);
            line(-36.0f, 31.0f, 40.0f, 31.0f, 9.0f, fg);
            break;
        case TileIcon::GEARS:
            Gear(Vector2{-14.0f, 10.0f}, 24.0f, 8, fg, bg);
            Gear(Vector2{25.0f, -23.0f}, 15.0f, 7, fg, bg);
            break;
        case TileIcon::SLIDERS:
            for (int i = 0; i < 3; ++i) {
                const float y = -28.0f + static_cast<float>(i) * 28.0f;
                const float knob[3] = {16.0f, -18.0f, 6.0f};
                line(-42.0f, y, 42.0f, y, 7.0f, fg);
                dot(knob[i], y, 13.0f, bg);
                dot(knob[i], y, 9.5f, fg);
            }
            break;
        case TileIcon::MAGIC:
            line(-38.0f, 38.0f, 10.0f, -10.0f, 11.0f, fg);
            for (const Vector2 c : {Vector2{24.0f, -24.0f}, Vector2{-12.0f, -34.0f}, Vector2{36.0f, 14.0f}}) {
                const float r = c.y == -24.0f ? 21.0f : 11.0f;
                line(c.x - r, c.y, c.x + r, c.y, r * 0.28f, fg);
                line(c.x, c.y - r, c.x, c.y + r, r * 0.28f, fg);
                line(c.x - r * 0.5f, c.y - r * 0.5f, c.x + r * 0.5f, c.y + r * 0.5f, r * 0.22f, fg);
                line(c.x - r * 0.5f, c.y + r * 0.5f, c.x + r * 0.5f, c.y - r * 0.5f, r * 0.22f, fg);
            }
            break;
        case TileIcon::DISK:
            box(-38.0f, -38.0f, 76.0f, 76.0f, 0.12f, fg);
            DrawRectangleRec(Rectangle{-20.0f, -38.0f, 40.0f, 24.0f}, bg);
            DrawRectangleRec(Rectangle{5.0f, -34.0f, 9.0f, 16.0f}, fg);
            DrawRectangleRec(Rectangle{-25.0f, 2.0f, 50.0f, 36.0f}, bg);
            line(-16.0f, 14.0f, 16.0f, 14.0f, 5.0f, fg);
            line(-16.0f, 26.0f, 16.0f, 26.0f, 5.0f, fg);
            break;
        case TileIcon::QUESTION:
            dot(0.0f, 0.0f, 43.0f, fg);
            DrawText("?", -MeasureText("?", 66) / 2, -33, 66, bg);
            break;
        case TileIcon::ARROW_DOWN:
            line(0.0f, -42.0f, 0.0f, 4.0f, 16.0f, fg);
            DrawTriangle(Vector2{-28.0f, -4.0f}, Vector2{0.0f, 26.0f}, Vector2{28.0f, -4.0f}, fg);
            line(-38.0f, 40.0f, 38.0f, 40.0f, 9.0f, fg);
            break;
        case TileIcon::POWER:
            DrawRing(Vector2{0.0f, 4.0f}, 27.0f, 37.0f, -50.0f, 230.0f, 34, fg);
            line(0.0f, -44.0f, 0.0f, -2.0f, 10.0f, fg);
            break;
        case TileIcon::NONE: break;
    }
    rlPopMatrix();
}

void DrawSlanted(Rectangle r, float slant, Color c) {
    const Vector2 tl{r.x + slant, r.y};
    const Vector2 tr{r.x + r.width + slant, r.y};
    const Vector2 bl{r.x, r.y + r.height};
    const Vector2 br{r.x + r.width, r.y + r.height};
    DrawTriangle(tl, bl, br, c);
    DrawTriangle(tl, br, tr, c);
}

void DrawRibbon(const std::string& text, float x, float y, float height, Color back, Color ink) {
    const int size = static_cast<int>(height * 0.66f);
    const float w = static_cast<float>(MeasureText(text.c_str(), size)) + height * 1.1f;
    const float slant = height * 0.30f;
    DrawSlanted(Rectangle{x + w + slant * 0.6f, y, height * 0.16f, height}, slant, tile::kRed);
    DrawSlanted(Rectangle{x, y, w, height}, slant, back);
    DrawText(text.c_str(), static_cast<int>(x + height * 0.62f), static_cast<int>(y + height * 0.17f), size, ink);
}

void DrawPanel(Rectangle r) {
    DrawRectangleRec(r, tile::kNight);
    DrawRectangleRec(Rectangle{r.x, r.y, r.width, 2.0f}, Color{74, 86, 112, 255});
}

void DrawTileBack(const Tile& t, bool focused) {
    const Rectangle r = t.rect;
    const Color c = focused ? Lit(t.color, 1.28f) : t.color;
    DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width), static_cast<int>(r.height), Lit(c, 1.10f), Lit(c, 0.62f));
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
            const float s = std::min(46.0f, r.height - 22.0f);
            DrawTileIcon(t.icon, Vector2{x + s * 0.5f, r.y + r.height * 0.5f}, s, focused ? tile::kAmber : ink, Lit(t.color, 0.8f));
            x += s + 15.0f;
        }
        const float room = r.x + r.width - 14.0f - x;
        const bool two = !t.hint.empty() && r.height > 48.0f;
        DrawTextFit(lines.front(), x, r.y + r.height * 0.5f - (two ? 21.0f : 11.0f), 22, room, ink);
        if (two) DrawTextFit(t.hint, x, r.y + r.height * 0.5f + 6.0f, 14, room, Color{198, 210, 230, 255});
    } else {
        const float s = big ? 78.0f : std::min(52.0f, r.height * 0.36f);
        const Vector2 at{r.x + 20.0f + s * 0.5f, r.y + 18.0f + s * 0.5f};
        if (t.icon != TileIcon::NONE) DrawTileIcon(t.icon, at, s, focused ? tile::kAmber : ink, Lit(t.color, focused ? 1.28f : 1.0f));
        const int size = big ? 32 : 23;
        const float step = big ? 32.0f : 24.0f;
        const float hint_h = t.hint.empty() ? 0.0f : (big ? 46.0f : 22.0f);
        float y = r.y + r.height - 14.0f - hint_h - step * static_cast<float>(lines.size());
        for (const std::string& l : lines) {
            DrawTextFit(l, r.x + 20.0f, y, size, inner - 6.0f, ink);
            y += step;
        }
        if (!t.hint.empty()) DrawTextWrapped(t.hint, Rectangle{r.x + 21.0f, y + 6.0f, inner - 8.0f, hint_h - 4.0f}, big ? 16 : 14, Color{204, 214, 232, 255}, 12);
    }

    if (focused) {
        const float pulse = 0.5f + 0.5f * std::sin(time * 4.6f);
        for (int i = 3; i >= 1; --i) {
            const float g = 3.0f + static_cast<float>(i) * 3.0f;
            DrawRectangleLinesEx(Rectangle{r.x - g, r.y - g, r.width + g * 2.0f, r.height + g * 2.0f}, 3.0f, Color{255, 190, 40, static_cast<unsigned char>((16.0f + 26.0f * pulse) * (4.0f - static_cast<float>(i)))});
        }
        DrawRectangleLinesEx(Rectangle{r.x - 4.0f, r.y - 4.0f, r.width + 8.0f, r.height + 8.0f}, 4.0f, tile::kAmber);
    } else {
        DrawRectangleLinesEx(r, 1.0f, Color{255, 255, 255, 26});
    }
}

void DrawOwnedTick(Vector2 c) {
    DrawCircleV(c, 11.0f, Color{8, 12, 14, 220});
    DrawCircleV(c, 9.5f, Color{38, 176, 88, 255});
    DrawLineEx(Vector2{c.x - 4.8f, c.y + 0.2f}, Vector2{c.x - 1.2f, c.y + 4.0f}, 2.8f, RAYWHITE);
    DrawLineEx(Vector2{c.x - 1.9f, c.y + 4.2f}, Vector2{c.x + 5.2f, c.y - 4.0f}, 2.8f, RAYWHITE);
}

}  // namespace drag
