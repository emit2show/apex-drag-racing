#include "ui_style.h"
#include "../core/localization.h"
#include "ui_text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace drag::look {

namespace {

Font g_display_font{};

float DisplayEffectiveSize(int size) {
    return (size <= 18) ? (static_cast<float>(size) * 1.24f + 2.0f) : (static_cast<float>(size) * 1.16f + 2.0f);
}

unsigned char Byte(float v) { return static_cast<unsigned char>(std::clamp(v, 0.0f, 255.0f)); }

void Quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col) {
    DrawTriangle(a, b, c, col);
    DrawTriangle(a, c, d, col);
}

struct Key {
    const char* name;
    Color ink;
};
constexpr std::array<Key, 18> kKeys{{{"A", {212, 255, 0, 255}}, {"B", {255, 31, 110, 255}}, {"X", {0, 229, 255, 255}}, {"Y", {255, 214, 60, 255}}, {"+", RAYWHITE}, {"-", RAYWHITE}, {"L", RAYWHITE}, {"R", RAYWHITE},
                                     {"ZL", RAYWHITE}, {"ZR", RAYWHITE}, {"LT", RAYWHITE}, {"RT", RAYWHITE}, {"SL", RAYWHITE}, {"SR", RAYWHITE}, {"L3", RAYWHITE}, {"R3", RAYWHITE}, {"ESC", RAYWHITE}, {"ENTER", RAYWHITE}}};

const Key* KeyAt(const std::string& text, size_t at, size_t& end) {
    if (text[at] != '[') return nullptr;
    const size_t close = text.find(']', at);
    if (close == std::string::npos || close - at > 7) return nullptr;
    const std::string name = text.substr(at + 1, close - at - 1);
    for (const Key& k : kKeys) {
        if (name != k.name) continue;
        end = close + 1;
        return &k;
    }
    return nullptr;
}

float KeyGap(int size) { return static_cast<float>(size) * 0.28f; }

float KeyWidth(const Key& k, int size) {
    const float base = static_cast<float>(size) * 1.24f;
    return std::strlen(k.name) == 1 ? base : std::max(base, static_cast<float>(MeasureText(k.name, size * 3 / 4)) + static_cast<float>(size) * 0.72f);
}

template <typename Word, typename KeyCap>
void Pieces(const std::string& text, Word word, KeyCap key) {
    size_t from = 0;
    for (size_t at = 0; at < text.size(); ++at) {
        size_t end = 0;
        const Key* const k = KeyAt(text, at, end);
        if (k == nullptr) continue;
        if (at > from) word(text.substr(from, at - from));
        key(*k);
        from = end;
        at = end - 1;
    }
    if (from < text.size()) word(text.substr(from));
}

}  // namespace

Color Mix(Color a, Color b, float k) {
    const auto part = [k](unsigned char x, unsigned char y) { return Byte(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * k); };
    return Color{part(a.r, b.r), part(a.g, b.g), part(a.b, b.b), part(a.a, b.a)};
}

Color Faint(Color c, float alpha) { return Color{c.r, c.g, c.b, Byte(static_cast<float>(c.a) * alpha)}; }

Color Readable(Color c) {
    const float light = (0.30f * static_cast<float>(c.r) + 0.59f * static_cast<float>(c.g) + 0.11f * static_cast<float>(c.b)) / 255.0f;
    return light >= 0.62f ? c : Mix(c, Color{255, 255, 255, c.a}, std::clamp((0.68f - light) / (1.0f - light), 0.0f, 1.0f));
}

void SetDisplayFont(Font font) { g_display_font = font; }

float DisplayTextWidth(const std::string& raw_text, int size) {
    const std::string& text = Loc::Tr(raw_text);
    if (HasKeys(text) || g_display_font.texture.id == 0) return TextWidth(text, size);
    const float eff = DisplayEffectiveSize(size);
    return MeasureTextEx(g_display_font, text.c_str(), eff, 0.8f).x;
}

void DisplayText(const std::string& raw_text, float x, float y, int size, Color c, bool shadow) {
    const std::string& text = Loc::Tr(raw_text);
    if (HasKeys(text) || g_display_font.texture.id == 0) {
        if (shadow && c.a > 40) Text(text, x + 1.5f, y + 1.5f, size, Color{0, 0, 0, Byte(static_cast<float>(c.a) * 0.58f)});
        Text(text, x, y, size, c);
        return;
    }
    const float eff = DisplayEffectiveSize(size);
    const float dy = -(eff - static_cast<float>(size)) * 0.44f;
    if (shadow && c.a > 40) {
        DrawTextEx(g_display_font, text.c_str(), Vector2{x + 1.5f, y + dy + 1.8f}, eff, 0.8f, Color{0, 0, 0, Byte(static_cast<float>(c.a) * 0.65f)});
    }
    DrawTextEx(g_display_font, text.c_str(), Vector2{x, y + dy}, eff, 0.8f, c);
}

void DisplayFit(const std::string& raw_text, float x, float y, int size, float max_w, Color c, int min_size, bool shadow) {
    const std::string& text = Loc::Tr(raw_text);
    int fs = size;
    while (fs > min_size && DisplayTextWidth(text, fs) > max_w) --fs;
    std::string t = text;
    if (!HasKeys(t)) {
        while (t.size() > 4 && DisplayTextWidth(t, fs) > max_w) {
            size_t cut = t.size() - 1;
            while (cut > 0 && (static_cast<unsigned char>(t[cut]) & 0xC0u) == 0x80u) --cut;
            t = t.substr(0, cut);
            const std::string probe = t + "...";
            if (DisplayTextWidth(probe, fs) <= max_w) {
                t = probe;
                break;
            }
        }
    }
    DisplayText(t, x, y + static_cast<float>(size - fs) * 0.5f, fs, c, shadow);
}

void DisplayCentered(const std::string& text, float cx, float y, int size, float max_w, Color c, bool shadow) {
    int fs = size;
    while (fs > 11 && DisplayTextWidth(text, fs) > max_w) --fs;
    DisplayText(text, cx - DisplayTextWidth(text, fs) * 0.5f, y + static_cast<float>(size - fs) * 0.5f, fs, c, shadow);
}

void Shadow(Rectangle r, float /*corner*/, float strength) {
    if (strength <= 0.01f || r.width < 8.0f || r.height < 8.0f) return;
    // Crisp dark architectural offset shadow (Concept B brutalist depth)
    DrawRectangleRec(Rectangle{r.x + 4.0f, r.y + 5.0f, r.width, r.height}, Color{0, 0, 0, Byte(96.0f * strength)});
    DrawRectangleRec(Rectangle{r.x + 8.0f, r.y + 9.0f, r.width, r.height}, Color{0, 0, 0, Byte(46.0f * strength)});
}

void Box(Rectangle r, Color fill, Color edge, float edge_width, float /*corner*/) {
    // Pure Kinetic Street sharp-cornered matte asphalt surface (zero rounded bubbly chrome).
    // Automatically unifies legacy dark-navy panel fills & muted blue-grey borders across all secondary screens/modals.
    if (fill.a >= 185 && fill.r <= 26 && fill.g <= 34 && fill.b <= 52 && (fill.b - fill.r) >= 4) {
        fill = Color{10, 11, 15, fill.a};
    }
    if (edge.a > 0 && edge.r >= 45 && edge.r <= 95 && edge.g >= 55 && edge.g <= 115 && edge.b >= 78 && edge.b <= 145) {
        edge = Color{255, 255, 255, 125};
    }
    if (fill.a > 0) {
        if (r.height >= 40.0f && r.width >= 72.0f && fill.a >= 195) {
            DrawRectangleRec(Rectangle{r.x + 3.0f, r.y + 4.0f, r.width, r.height}, Color{0, 0, 0, 96});
        }
        DrawRectangleRec(r, fill);
        if (r.height >= 24.0f && r.width >= 36.0f && fill.a >= 150) {
            // Subtle matte concrete vertical depth & crisp stark top hairline
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   std::max(1, static_cast<int>(r.width)), std::max(1, static_cast<int>(std::min(r.height * 0.35f, 28.0f))),
                                   Color{255, 255, 255, 9}, Color{255, 255, 255, 0});
            DrawRectangleRec(Rectangle{r.x, r.y, std::min(26.0f, r.width * 0.25f), 2.5f}, look::kVolt);
        }
    }
    if (edge.a > 0 && edge_width > 0.0f) {
        DrawRectangleLinesEx(r, edge_width, edge);
    }
}

void ChamferBox(Rectangle r, float cut, Color fill, Color edge, float edge_width) {
    const float c = std::min({cut, r.width * 0.28f, r.height * 0.45f});
    const Vector2 p0{r.x, r.y};
    const Vector2 p1{r.x + r.width - c, r.y};
    const Vector2 p2{r.x + r.width, r.y + c};
    const Vector2 p3{r.x + r.width, r.y + r.height};
    const Vector2 p4{r.x + c, r.y + r.height};
    const Vector2 p5{r.x, r.y + r.height - c};
    if (fill.a > 0) {
        const Vector2 mid{r.x + r.width * 0.5f, r.y + r.height * 0.5f};
        DrawTriangle(mid, p1, p0, fill);
        DrawTriangle(mid, p2, p1, fill);
        DrawTriangle(mid, p3, p2, fill);
        DrawTriangle(mid, p4, p3, fill);
        DrawTriangle(mid, p5, p4, fill);
        DrawTriangle(mid, p0, p5, fill);
    }
    if (edge.a > 0 && edge_width > 0.0f) {
        const Vector2 ring[7] = {p0, p1, p2, p3, p4, p5, p0};
        for (int i = 0; i < 6; ++i) DrawLineEx(ring[i], ring[i + 1], edge_width, edge);
    }
}

void SkewBlade(Rectangle r, float slant, Color fill, Color edge, float edge_width, Color offset_shadow) {
    auto poly = [&](float ox, float oy, Color col, bool outline) {
        const Vector2 tl{r.x + slant + ox, r.y + oy};
        const Vector2 tr{r.x + r.width + ox, r.y + oy};
        const Vector2 br{r.x + r.width - slant + ox, r.y + r.height + oy};
        const Vector2 bl{r.x + ox, r.y + r.height + oy};
        if (!outline) {
            DrawTriangle(tl, bl, br, col);
            DrawTriangle(tl, br, tr, col);
        } else {
            DrawLineEx(tl, tr, edge_width, col);
            DrawLineEx(tr, br, edge_width, col);
            DrawLineEx(br, bl, edge_width, col);
            DrawLineEx(bl, tl, edge_width, col);
        }
    };
    if (offset_shadow.a > 0) poly(5.0f, 6.0f, offset_shadow, false);
    if (fill.a > 0) poly(0.0f, 0.0f, fill, false);
    if (edge.a > 0 && edge_width > 0.0f) poly(0.0f, 0.0f, edge, true);
}

void SlashTicks(float x, float y, float height, int count, Color c) {
    const float lean = height * 0.42f;
    const float step = std::max(4.5f, height * 0.55f);
    for (int i = 0; i < count; ++i) {
        const float px = x + static_cast<float>(i) * step;
        DrawLineEx(Vector2{px + lean, y}, Vector2{px, y + height}, 1.5f, c);
    }
}

void CarbonSheen(Rectangle r, float alpha) {
    const unsigned char a = Byte(alpha * 255.0f);
    if (a == 0 || r.width < 20.0f || r.height < 14.0f) return;
    const float step = 14.0f;
    const float lean = r.height * 0.45f;
    const Color col{255, 255, 255, a};
    for (float x = r.x - lean; x < r.x + r.width; x += step) {
        const float x0 = std::clamp(x + lean, r.x + 1.0f, r.x + r.width - 1.0f);
        const float x1 = std::clamp(x, r.x + 1.0f, r.x + r.width - 1.0f);
        if (x0 - x1 < 2.0f) continue;
        const float t0 = (x0 - x) / std::max(1.0f, lean);
        const float t1 = (x1 - x) / std::max(1.0f, lean);
        DrawLineEx(Vector2{x0, r.y + (1.0f - t0) * r.height}, Vector2{x1, r.y + (1.0f - t1) * r.height}, 1.0f, col);
    }
}

void Glow(Rectangle r, Color c, float strength, float /*corner*/) {
    // Tight sharp kinetic halo (no muddy round blur)
    for (int i = 1; i <= 2; ++i) {
        const float g = static_cast<float>(i) * 2.0f;
        DrawRectangleLinesEx(Rectangle{r.x - g, r.y - g, r.width + g * 2.0f, r.height + g * 2.0f},
                             1.6f, Faint(c, strength * (0.34f - 0.12f * static_cast<float>(i))));
    }
}

void Shine(Rectangle r, Color c, float alpha) {
    const float h = r.height * 0.42f;
    DrawRectangleGradientV(static_cast<int>(r.x + 1.0f), static_cast<int>(r.y + r.height - h - 1.0f),
                           std::max(1, static_cast<int>(r.width - 2.0f)), std::max(1, static_cast<int>(h)),
                           Faint(c, 0.0f), Faint(c, alpha * 0.65f));
}

void CornerBrackets(Rectangle r, Color c, float len, float thick) {
    const float L = std::min({len, r.width * 0.22f, r.height * 0.28f});
    if (L < 3.0f) return;
    const float x0 = r.x, y0 = r.y, x1 = r.x + r.width, y1 = r.y + r.height;
    auto bracket = [&](Vector2 corner, Vector2 dx, Vector2 dy) {
        DrawLineEx(Vector2{corner.x + dx.x, corner.y + dx.y}, corner, thick, c);
        DrawLineEx(corner, Vector2{corner.x + dy.x, corner.y + dy.y}, thick, c);
    };
    bracket({x0, y0}, {L, 0.0f}, {0.0f, L});
    bracket({x1, y0}, {-L, 0.0f}, {0.0f, L});
    bracket({x0, y1}, {L, 0.0f}, {0.0f, -L});
    bracket({x1, y1}, {-L, 0.0f}, {0.0f, -L});
}

void Chevrons(float x, float y, float height, int count, Color c, bool ahead) {
    const float thick = height * 0.22f, step = height * 0.34f, reach = height * 0.36f;
    const float dir = ahead ? 1.0f : -1.0f;
    for (int i = 0; i < count; ++i) {
        const Color ink = Faint(c, count == 1 ? 1.0f : 0.35f + 0.65f * static_cast<float>(i) / static_cast<float>(count - 1));
        const float a = x + dir * step * static_cast<float>(i);
        const Vector2 top{a, y}, top_end{a + dir * thick, y}, tip{a + dir * reach, y + height * 0.5f}, tip_end{a + dir * (reach + thick), y + height * 0.5f}, foot{a, y + height}, foot_end{a + dir * thick, y + height};
        if (ahead) {
            Quad(top, tip, tip_end, top_end, ink);
            Quad(tip, foot, foot_end, tip_end, ink);
        } else {
            Quad(top_end, tip_end, tip, top, ink);
            Quad(tip_end, foot_end, foot, tip, ink);
        }
    }
}

void ArrowTab(Rectangle r, Color fill, Color edge, float edge_width) {
    // Rebuilt as Concept B skewed parallelogram blade
    const float slant = std::min(12.0f, r.height * 0.30f);
    SkewBlade(r, slant, fill, edge, edge_width);
}

void Stripes(Rectangle r, Color c) {
    const float w = r.height * 0.38f, lean = r.height * 0.72f;
    for (float x = r.x + 2.0f; x + w + lean < r.x + r.width; x += w * 2.2f) {
        Quad(Vector2{x + lean, r.y + 1.0f}, Vector2{x, r.y + r.height - 1.0f}, Vector2{x + w, r.y + r.height - 1.0f}, Vector2{x + w + lean, r.y + 1.0f}, c);
    }
}

void DrawSign(Sign s, Vector2 c, float size, Color ink) {
    const float u = size * 0.5f;
    const float line = std::max(1.5f, size * 0.085f);
    const auto at = [&](float x, float y) { return Vector2{c.x + x * u, c.y + y * u}; };
    const auto stroke = [&](float x0, float y0, float x1, float y1) {
        DrawLineEx(at(x0, y0), at(x1, y1), line, ink);
        DrawCircleV(at(x0, y0), line * 0.5f, ink);
        DrawCircleV(at(x1, y1), line * 0.5f, ink);
    };
    const auto cloud = [&](float y) {
        DrawRing(at(-0.42f, y + 0.12f), u * 0.36f - line * 0.5f, u * 0.36f + line * 0.5f, 90.0f, 258.0f, 14, ink);
        DrawRing(at(-0.02f, y - 0.14f), u * 0.46f - line * 0.5f, u * 0.46f + line * 0.5f, 190.0f, 334.0f, 16, ink);
        DrawRing(at(0.48f, y + 0.14f), u * 0.34f - line * 0.5f, u * 0.34f + line * 0.5f, 256.0f, 450.0f, 14, ink);
        stroke(-0.42f, y + 0.48f, 0.48f, y + 0.48f);
    };
    switch (s) {
        case Sign::WARNING:
        case Sign::SLIPPERY:
            stroke(0.0f, -0.82f, 0.94f, 0.80f);
            stroke(0.94f, 0.80f, -0.94f, 0.80f);
            stroke(-0.94f, 0.80f, 0.0f, -0.82f);
            if (s == Sign::WARNING) {
                stroke(0.0f, -0.24f, 0.0f, 0.24f);
                DrawCircleV(at(0.0f, 0.52f), line * 0.7f, ink);
            } else {
                DrawRectangleRec(Rectangle{c.x - u * 0.30f, c.y - u * 0.06f, u * 0.60f, u * 0.30f}, ink);
                DrawRectangleRec(Rectangle{c.x - u * 0.19f, c.y - u * 0.24f, u * 0.38f, u * 0.24f}, ink);
                stroke(-0.24f, 0.36f, -0.12f, 0.46f);
                stroke(-0.12f, 0.46f, -0.26f, 0.60f);
                stroke(0.24f, 0.36f, 0.36f, 0.46f);
                stroke(0.36f, 0.46f, 0.20f, 0.60f);
            }
            break;
        case Sign::LOCK:
            DrawRectangleRec(Rectangle{c.x - u * 0.62f, c.y - u * 0.08f, u * 1.24f, u * 0.92f}, ink);
            DrawRing(at(0.0f, -0.18f), u * 0.36f - line * 0.8f, u * 0.36f + line * 0.4f, 180.0f, 360.0f, 18, ink);
            DrawRectangleRec(Rectangle{c.x - u * 0.36f - line * 0.4f, c.y - u * 0.18f, line * 1.2f, u * 0.14f}, ink);
            DrawRectangleRec(Rectangle{c.x + u * 0.36f - line * 0.8f, c.y - u * 0.18f, line * 1.2f, u * 0.14f}, ink);
            DrawCircleV(at(0.0f, 0.30f), u * 0.13f, kInk);
            DrawRectangleRec(Rectangle{c.x - u * 0.05f, c.y + u * 0.32f, u * 0.10f, u * 0.26f}, kInk);
            break;
        case Sign::COINS:
            for (int pile = 0; pile < 2; ++pile) {
                const float x = pile == 0 ? -0.36f : 0.44f;
                const int high = pile == 0 ? 3 : 5;
                for (int i = 0; i < high; ++i) {
                    const Vector2 p = at(x, 0.66f - 0.30f * static_cast<float>(i));
                    DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + u * 0.11f), u * 0.44f, u * 0.18f, Mix(ink, BLACK, 0.55f));
                    DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), u * 0.44f, u * 0.18f, ink);
                }
            }
            break;
        case Sign::FLAG:
            stroke(-0.62f, 0.90f, -0.44f, -0.78f);
            for (int row = 0; row < 4; ++row) {
                for (int col = 0; col < 5; ++col) {
                    const float x0 = -0.40f + 0.25f * static_cast<float>(col), wave0 = 0.10f * std::sin(1.3f * static_cast<float>(col)), wave1 = 0.10f * std::sin(1.3f * static_cast<float>(col + 1));
                    const float y0 = -0.74f + 0.23f * static_cast<float>(row);
                    const Color k = (row + col) % 2 == 0 ? ink : Faint(ink, 0.22f);
                    Quad(at(x0, y0 + wave0), at(x0 - 0.02f, y0 + 0.23f + wave0), at(x0 + 0.23f, y0 + 0.23f + wave1), at(x0 + 0.25f, y0 + wave1), k);
                }
            }
            break;
        case Sign::SUN:
            DrawCircleV(c, u * 0.40f, ink);
            for (int i = 0; i < 8; ++i) {
                const float a = static_cast<float>(i) * PI * 0.25f;
                stroke(std::cos(a) * 0.62f, std::sin(a) * 0.62f, std::cos(a) * 0.86f, std::sin(a) * 0.86f);
            }
            break;
        case Sign::CLOUD: cloud(0.0f); break;
        case Sign::RAIN:
            cloud(-0.26f);
            for (int i = 0; i < 4; ++i) DrawLineEx(at(-0.42f + 0.28f * static_cast<float>(i), 0.44f), at(-0.54f + 0.28f * static_cast<float>(i), 0.84f), line, kIce);
            break;
        case Sign::FOG:
        case Sign::SAND:
            for (int i = 0; i < 4; ++i) {
                const float y = -0.54f + 0.36f * static_cast<float>(i), off = i % 2 == 0 ? -0.10f : 0.12f;
                stroke(-0.66f + off, y, 0.62f + off, y);
                if (s == Sign::SAND) DrawCircleV(at(off > 0.0f ? -0.80f : 0.82f, y), line * 0.8f, ink);
            }
            break;
        case Sign::NIGHT:
            for (int i = 0; i < 20; ++i) {
                const float a0 = PI * (0.32f + 1.36f * static_cast<float>(i) / 20.0f), a1 = PI * (0.32f + 1.36f * static_cast<float>(i + 1) / 20.0f);
                const float k0 = std::sin((a0 - PI * 0.32f) / 1.36f), k1 = std::sin((a1 - PI * 0.32f) / 1.36f);
                const auto rim = [&](float a, float k) { return Vector2{c.x + std::cos(a) * u * (0.76f - 0.46f * k), c.y + std::sin(a) * u * 0.76f}; };
                Quad(at(std::cos(a0) * 0.76f, std::sin(a0) * 0.76f), rim(a0, k0), rim(a1, k1), at(std::cos(a1) * 0.76f, std::sin(a1) * 0.76f), ink);
                Quad(at(std::cos(a1) * 0.76f, std::sin(a1) * 0.76f), rim(a1, k1), rim(a0, k0), at(std::cos(a0) * 0.76f, std::sin(a0) * 0.76f), ink);
            }
            break;
        case Sign::KEY:
            DrawRing(at(-0.44f, 0.0f), u * 0.22f, u * 0.42f, 0.0f, 360.0f, 22, ink);
            stroke(-0.02f, 0.0f, 0.88f, 0.0f);
            stroke(0.60f, 0.0f, 0.60f, 0.32f);
            stroke(0.86f, 0.0f, 0.86f, 0.38f);
            break;
    }
}

bool HasKeys(const std::string& text) {
    size_t end = 0;
    for (size_t at = text.find('['); at != std::string::npos; at = text.find('[', at + 1)) {
        if (KeyAt(text, at, end) != nullptr) return true;
    }
    return false;
}

float TextWidth(const std::string& raw_text, int size) {
    const std::string& text = Loc::Tr(raw_text);
    if (!HasKeys(text)) return static_cast<float>(MeasureText(text.c_str(), size));
    float w = 0.0f;
    Pieces(text, [&](const std::string& t) { w += static_cast<float>(MeasureText(t.c_str(), size)); }, [&](const Key& k) { w += KeyWidth(k, size) + KeyGap(size); });
    return w;
}

void Text(const std::string& raw_text, float x, float y, int size, Color c) {
    const std::string& text = Loc::Tr(raw_text);
    if (!HasKeys(text)) {
        DrawText(text.c_str(), static_cast<int>(x), static_cast<int>(y), size, c);
        return;
    }
    const float mid = y + static_cast<float>(size) * 0.5f;
    Pieces(
        text,
        [&](const std::string& t) {
            DrawText(t.c_str(), static_cast<int>(x), static_cast<int>(y), size, c);
            x += static_cast<float>(MeasureText(t.c_str(), size));
        },
        [&](const Key& k) {
            const float w = KeyWidth(k, size), h = static_cast<float>(size) * 1.24f;
            const Color ink = Faint(k.ink, static_cast<float>(c.a) / 255.0f);
            const int letter = std::max(9, size * (std::strlen(k.name) == 1 ? 82 : 75) / 100);
            const Rectangle cap{x, mid - h * 0.5f, w, h};
            DrawRectangleRec(cap, Faint(kInk, static_cast<float>(c.a) / 255.0f));
            DrawRectangleLinesEx(cap, std::max(1.2f, static_cast<float>(size) * 0.085f), ink);
            DrawText(k.name, static_cast<int>(x + (w - static_cast<float>(MeasureText(k.name, letter))) * 0.5f + 0.5f), static_cast<int>(mid - static_cast<float>(letter) * 0.5f), letter, ink);
            x += w + KeyGap(size);
        });
}

void TouchPad(Rectangle r, const char* name, Color c, bool held) {
    // Sharp brutalist racing pedal: solid inverted on hold, pitch-black with stark luminous border on idle
    const Color fill = held ? c : Color{9, 10, 13, 182};
    const Color edge = held ? RAYWHITE : Faint(c, 0.90f);
    DrawRectangleRec(r, fill);
    DrawRectangleLinesEx(r, held ? 2.4f : 1.6f, edge);
    DrawRectangleRec(Rectangle{r.x, r.y + r.height - 4.0f, r.width, 4.0f}, held ? kInk : c);
    const int size = r.height < 45.0f ? 16 : 19;
    DisplayCentered(name, r.x + r.width * 0.5f, r.y + (r.height - static_cast<float>(size)) * 0.5f, size, r.width - 10.0f, held ? kInk : RAYWHITE, !held);
}

void SlideHints(Rectangle r, bool shifting, bool nitro) {
    const Color gear = shifting ? kInk : kVolt, gas = nitro ? kInk : kIce;
    const float x = r.x + 7.0f, mid_y = r.y + r.height * 0.5f, y = r.y + 7.0f, mid_x = r.x + r.width * 0.5f;
    DrawTriangle(Vector2{x, mid_y}, Vector2{x + 9.0f, mid_y + 9.0f}, Vector2{x + 9.0f, mid_y - 9.0f}, gear);
    DrawTriangle(Vector2{mid_x, y}, Vector2{mid_x - 9.0f, y + 9.0f}, Vector2{mid_x + 9.0f, y + 9.0f}, gas);
}

}  // namespace drag::look
