#include "ui_style.h"
#include "ui_text.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace drag::look {

namespace {

unsigned char Byte(float v) { return static_cast<unsigned char>(std::clamp(v, 0.0f, 255.0f)); }

float Roundness(const Rectangle& r, float corner) { return std::clamp(2.0f * corner / std::max(1.0f, std::min(r.width, r.height)), 0.0f, 1.0f); }

void Quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col) {
    DrawTriangle(a, b, c, col);
    DrawTriangle(a, c, d, col);
}

// What a key is called and how it looks on the controller
struct Key {
    const char* name;
    Color ink;
};
constexpr std::array<Key, 18> kKeys{{{"A", {104, 226, 120, 255}}, {"B", {255, 104, 92, 255}}, {"X", {96, 176, 255, 255}}, {"Y", {255, 214, 84, 255}}, {"+", RAYWHITE}, {"-", RAYWHITE}, {"L", RAYWHITE}, {"R", RAYWHITE},
                                     {"ZL", RAYWHITE}, {"ZR", RAYWHITE}, {"LT", RAYWHITE}, {"RT", RAYWHITE}, {"SL", RAYWHITE}, {"SR", RAYWHITE}, {"L3", RAYWHITE}, {"R3", RAYWHITE}, {"ESC", RAYWHITE}, {"ENTER", RAYWHITE}}};

// The key that starts at `at`, and where it ends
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

// Between a key and the words after it
float KeyGap(int size) { return static_cast<float>(size) * 0.26f; }

float KeyWidth(const Key& k, int size) {
    const float round = static_cast<float>(size) * 1.24f;
    return std::strlen(k.name) == 1 ? round : std::max(round, static_cast<float>(MeasureText(k.name, size * 3 / 4)) + static_cast<float>(size) * 0.7f);
}

// Calls `word` and `key` for each piece of the text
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
    return light >= 0.62f ? c : Mix(c, Color{255, 255, 255, c.a}, std::clamp((0.66f - light) / (1.0f - light), 0.0f, 1.0f));
}

void Box(Rectangle r, Color fill, Color edge, float edge_width, float corner) {
    const float k = Roundness(r, corner);
    if (fill.a > 0) {
        DrawRectangleRounded(r, k, 5, fill);
        if (r.height >= 26.0f && r.width >= 36.0f && fill.a >= 140) {
            const float pad = std::min(corner * 0.65f, r.width * 0.15f);
            const float top_h = std::min(r.height * 0.44f, 42.0f);
            DrawRectangleGradientV(static_cast<int>(r.x + 2.0f), static_cast<int>(r.y + 1.0f),
                                   std::max(1, static_cast<int>(r.width - 4.0f)), std::max(1, static_cast<int>(top_h)),
                                   Color{255, 255, 255, 16}, Color{255, 255, 255, 0});
            DrawLineEx(Vector2{r.x + pad, r.y + 1.2f}, Vector2{r.x + r.width - pad, r.y + 1.2f}, 1.0f, Color{255, 255, 255, 28});
        }
    }
    if (edge.a > 0 && edge_width > 0.0f) DrawRectangleRoundedLinesEx(r, k, 5, edge_width, edge);
}

void Glow(Rectangle r, Color c, float strength, float corner) {
    for (int i = 1; i <= 4; ++i) {
        const float g = static_cast<float>(i) * 1.85f;
        const Rectangle out{r.x - g, r.y - g, r.width + g * 2.0f, r.height + g * 2.0f};
        DrawRectangleRoundedLinesEx(out, Roundness(out, corner + g), 5, 2.2f, Faint(c, strength * (0.28f - 0.06f * static_cast<float>(i))));
    }
}

void Shine(Rectangle r, Color c, float alpha) {
    const float h = r.height * 0.68f;
    DrawRectangleGradientV(static_cast<int>(r.x + 2.0f), static_cast<int>(r.y + r.height - h - 1.0f), static_cast<int>(r.width - 4.0f), static_cast<int>(h), Faint(c, 0.0f), Faint(c, alpha));
}

void CornerBrackets(Rectangle r, Color c, float len, float thick) {
    const float L = std::min({len, r.width * 0.28f, r.height * 0.28f});
    if (L < 3.0f) return;
    const float x0 = r.x, y0 = r.y, x1 = r.x + r.width, y1 = r.y + r.height;
    const Color soft = Faint(c, 0.34f);
    auto bracket = [&](Vector2 corner, Vector2 dx, Vector2 dy) {
        DrawLineEx(Vector2{corner.x + dx.x, corner.y + dx.y}, corner, thick + 2.6f, soft);
        DrawLineEx(corner, Vector2{corner.x + dy.x, corner.y + dy.y}, thick + 2.6f, soft);
        DrawLineEx(Vector2{corner.x + dx.x, corner.y + dx.y}, corner, thick, c);
        DrawLineEx(corner, Vector2{corner.x + dy.x, corner.y + dy.y}, thick, c);
        DrawCircleV(corner, thick * 0.55f, c);
    };
    bracket({x0, y0}, {L, 0.0f}, {0.0f, L});
    bracket({x1, y0}, {-L, 0.0f}, {0.0f, L});
    bracket({x0, y1}, {L, 0.0f}, {0.0f, -L});
    bracket({x1, y1}, {-L, 0.0f}, {0.0f, -L});
}

void Chevrons(float x, float y, float height, int count, Color c, bool ahead) {
    const float thick = height * 0.20f, step = height * 0.32f, reach = height * 0.36f;
    const float dir = ahead ? 1.0f : -1.0f;
    for (int i = 0; i < count; ++i) {
        const Color ink = Faint(c, count == 1 ? 1.0f : 0.22f + 0.78f * static_cast<float>(i) / static_cast<float>(count - 1));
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
    const float p = r.height * 0.36f;
    const Vector2 a{r.x, r.y}, b{r.x + p, r.y + r.height * 0.5f}, c{r.x, r.y + r.height}, d{r.x + r.width - p, r.y + r.height}, e{r.x + r.width, r.y + r.height * 0.5f}, f{r.x + r.width - p, r.y};
    Quad(a, b, e, f, fill);
    Quad(b, c, d, e, fill);
    const Vector2 round[7] = {a, b, c, d, e, f, a};
    for (int i = 0; i < 6; ++i) DrawLineEx(round[i], round[i + 1], edge_width, edge);
}

void Stripes(Rectangle r, Color c) {
    const float w = r.height * 0.42f, lean = r.height;
    for (float x = r.x + 2.0f; x + w + lean < r.x + r.width; x += w * 2.3f) {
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
        // Outline made of the arcs that show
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
                // A car seen from behind over the marks it leaves
                DrawRectangleRounded(Rectangle{c.x - u * 0.30f, c.y - u * 0.06f, u * 0.60f, u * 0.30f}, 0.4f, 4, ink);
                DrawRectangleRounded(Rectangle{c.x - u * 0.19f, c.y - u * 0.24f, u * 0.38f, u * 0.24f}, 0.5f, 4, ink);
                stroke(-0.24f, 0.36f, -0.12f, 0.46f);
                stroke(-0.12f, 0.46f, -0.26f, 0.60f);
                stroke(0.24f, 0.36f, 0.36f, 0.46f);
                stroke(0.36f, 0.46f, 0.20f, 0.60f);
            }
            break;
        case Sign::LOCK:
            DrawRectangleRounded(Rectangle{c.x - u * 0.62f, c.y - u * 0.08f, u * 1.24f, u * 0.92f}, 0.25f, 5, ink);
            DrawRing(at(0.0f, -0.18f), u * 0.36f - line * 0.8f, u * 0.36f + line * 0.4f, 180.0f, 360.0f, 18, ink);
            DrawRectangleRec(Rectangle{c.x - u * 0.36f - line * 0.4f, c.y - u * 0.18f, line * 1.2f, u * 0.14f}, ink);
            DrawRectangleRec(Rectangle{c.x + u * 0.36f - line * 0.8f, c.y - u * 0.18f, line * 1.2f, u * 0.14f}, ink);
            DrawCircleV(at(0.0f, 0.30f), u * 0.13f, Color{20, 14, 18, 255});
            DrawRectangleRec(Rectangle{c.x - u * 0.05f, c.y + u * 0.32f, u * 0.10f, u * 0.26f}, Color{20, 14, 18, 255});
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
                    // It waves: each column a bit higher or lower than the one before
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
            // A thin moon: one round piece without another one, drawn as slices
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

float TextWidth(const std::string& text, int size) {
    if (!HasKeys(text)) return static_cast<float>(MeasureText(text.c_str(), size));
    float w = 0.0f;
    Pieces(text, [&](const std::string& t) { w += static_cast<float>(MeasureText(t.c_str(), size)); }, [&](const Key& k) { w += KeyWidth(k, size) + KeyGap(size); });
    return w;
}

void Text(const std::string& text, float x, float y, int size, Color c) {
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
            Box(cap, Faint(Color{10, 13, 20, 235}, static_cast<float>(c.a) / 255.0f), ink, std::max(1.2f, static_cast<float>(size) * 0.085f), h * 0.5f);
            DrawText(k.name, static_cast<int>(x + (w - static_cast<float>(MeasureText(k.name, letter))) * 0.5f + 0.5f), static_cast<int>(mid - static_cast<float>(letter) * 0.5f), letter, ink);
            x += w + KeyGap(size);
        });
}

void TouchPad(Rectangle r, const char* name, Color c, bool held) {
    if (held) Glow(r, c, 0.9f, 12.0f);
    Box(r, held ? Color{static_cast<unsigned char>(c.r * 0.72f), static_cast<unsigned char>(c.g * 0.72f), static_cast<unsigned char>(c.b * 0.72f), 214} : Color{13, 18, 28, 158}, held ? Mix(c, RAYWHITE, 0.55f) : Faint(c, 0.86f), held ? 2.6f : 1.8f, 12.0f);
    Shine(Rectangle{r.x + 3.0f, r.y + 3.0f, r.width - 6.0f, r.height - 6.0f}, held ? RAYWHITE : c, held ? 0.20f : 0.26f);
    const int size = r.height < 45.0f ? 14 : 16;
    DrawTextCentered(name, r.x + r.width * 0.5f, r.y + (r.height - static_cast<float>(size)) * 0.5f, size, r.width - 8.0f, RAYWHITE);
}

void SlideHints(Rectangle r, bool shifting, bool nitro) {
    const Color gear = shifting ? RAYWHITE : Color{150, 240, 176, 200}, gas = nitro ? RAYWHITE : Color{120, 220, 255, 200};
    const float x = r.x + 7.0f, mid_y = r.y + r.height * 0.5f, y = r.y + 7.0f, mid_x = r.x + r.width * 0.5f;
    DrawTriangle(Vector2{x, mid_y}, Vector2{x + 9.0f, mid_y + 9.0f}, Vector2{x + 9.0f, mid_y - 9.0f}, gear);
    DrawTriangle(Vector2{mid_x, y}, Vector2{mid_x - 9.0f, y + 9.0f}, Vector2{mid_x + 9.0f, y + 9.0f}, gas);
}

}  // namespace drag::look
