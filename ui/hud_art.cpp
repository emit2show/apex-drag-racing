#include "hud_art.h"

#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace drag {

namespace {

Texture2D g_cases{};
Texture2D g_parts{};
Texture2D g_second{};
HudSheet g_sheet;

Rectangle Source(const std::map<std::string, std::array<float, 4>>& from, const char* name) {
    const auto it = from.find(name);
    if (it == from.end()) return Rectangle{0.0f, 0.0f, 0.0f, 0.0f};
    return Rectangle{it->second[0], it->second[1], it->second[2], it->second[3]};
}

// Four corners of the screen on a piece of the sheet, whichever way round they come
void Quad(const Vector2 (&p)[4], Rectangle src, const Color (&col)[4]) {
    if (g_parts.id == 0) return;
    const float w = static_cast<float>(g_parts.width);
    const float h = static_cast<float>(g_parts.height);
    const Vector2 uv[4] = {{src.x / w, src.y / h}, {src.x / w, (src.y + src.height) / h}, {(src.x + src.width) / w, (src.y + src.height) / h}, {(src.x + src.width) / w, src.y / h}};
    float area = 0.0f;
    for (int i = 0; i < 4; ++i) area += p[i].x * p[(i + 1) % 4].y - p[(i + 1) % 4].x * p[i].y;
    rlSetTexture(g_parts.id);
    rlBegin(RL_QUADS);
    for (int k = 0; k < 4; ++k) {
        const int i = area > 0.0f ? 3 - k : k;
        rlColor4ub(col[i].r, col[i].g, col[i].b, col[i].a);
        rlTexCoord2f(uv[i].x, uv[i].y);
        rlVertex2f(p[i].x, p[i].y);
    }
    rlEnd();
    rlSetTexture(0);
}

const HudFont* FontNamed(const char* name) {
    const auto it = g_sheet.fonts.find(name);
    return it == g_sheet.fonts.end() ? nullptr : &it->second;
}

template <class F>
void EachGlyph(const HudFont& font, const std::string& text, F&& use) {
    float widest = 0.0f;
    for (int d = '0'; d <= '9'; ++d) {
        if (const auto it = font.glyphs.find(d); it != font.glyphs.end()) widest = std::max(widest, it->second.advance);
    }
    for (size_t at = 0; at < text.size();) {
        int bytes = 1;
        const int cp = GetCodepointNext(text.c_str() + at, &bytes);
        at += static_cast<size_t>(std::max(1, bytes));
        if (cp == ' ') {
            use(nullptr, font.tall * 0.34f, 0.0f);
            continue;
        }
        const auto it = font.glyphs.find(cp);
        if (it == font.glyphs.end()) continue;
        const bool digit = cp >= '0' && cp <= '9';
        use(&it->second, digit ? widest : it->second.advance, digit ? (widest - it->second.advance) * 0.5f : 0.0f);
    }
}

}  // namespace

void SetHudArt(Texture2D cases, Texture2D parts, Texture2D second_cases, const HudSheet& sheet) {
    g_second = second_cases;
    g_cases = cases;
    g_parts = parts;
    g_sheet = sheet;
}

void UnloadHudArt() {
    if (g_cases.id != 0) UnloadTexture(g_cases);
    if (g_parts.id != 0) UnloadTexture(g_parts);
    g_cases = Texture2D{};
    if (g_second.id != 0) UnloadTexture(g_second);
    g_parts = Texture2D{};
    g_second = Texture2D{};
}

namespace hud {

Color Dim(Color c, float alpha) {
    c.a = static_cast<unsigned char>(static_cast<float>(c.a) * std::clamp(alpha, 0.0f, 1.0f));
    return c;
}

Color Mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    auto m = [t](unsigned char x, unsigned char y) { return static_cast<unsigned char>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t); };
    return Color{m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}

Color Scale(Color c, float k) {
    auto m = [k](unsigned char x) { return static_cast<unsigned char>(std::clamp(static_cast<float>(x) * k, 0.0f, 255.0f)); };
    return Color{m(c.r), m(c.g), m(c.b), c.a};
}

Vector2 Polar(Vector2 c, float deg, float rad) { return Vector2{c.x + std::cos(deg * DEG2RAD) * rad, c.y + std::sin(deg * DEG2RAD) * rad}; }

void Case(const char* name) {
    const Rectangle src = Source(g_sheet.cases, name);
    const auto it = g_sheet.sheet.find(name);
    const Texture2D& sheet = it == g_sheet.sheet.end() ? g_cases : (it->second == 1 ? g_parts : g_second);
    if (sheet.id != 0 && src.width > 0.0f) DrawTexturePro(sheet, src, Rectangle{0.0f, 0.0f, kWidth, kHeight}, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
}

void Part(const char* name, Rectangle to, Color tint) {
    const Rectangle src = Source(g_sheet.parts, name);
    if (g_parts.id != 0 && src.width > 0.0f) DrawTexturePro(g_parts, src, to, Vector2{0.0f, 0.0f}, 0.0f, tint);
}

void Part(const char* name, Vector2 centre, float size, Color tint) { Part(name, Rectangle{centre.x - size * 0.5f, centre.y - size * 0.5f, size, size}, tint); }

void Panel(const char* name, Rectangle to, float corner, Color tint) {
    const Rectangle src = Source(g_sheet.parts, name);
    if (g_parts.id == 0 || src.width <= 0.0f) return;
    const float sc = std::min(src.width, src.height) * 0.5f - 1.0f;
    const float dc = std::min(corner, std::min(to.width, to.height) * 0.5f);
    const float sx[4] = {src.x, src.x + sc, src.x + src.width - sc, src.x + src.width};
    const float sy[4] = {src.y, src.y + sc, src.y + src.height - sc, src.y + src.height};
    const float dx[4] = {to.x, to.x + dc, to.x + to.width - dc, to.x + to.width};
    const float dy[4] = {to.y, to.y + dc, to.y + to.height - dc, to.y + to.height};
    for (int j = 0; j < 3; ++j) {
        for (int i = 0; i < 3; ++i) {
            DrawTexturePro(g_parts, Rectangle{sx[i], sy[j], sx[i + 1] - sx[i], sy[j + 1] - sy[j]}, Rectangle{dx[i], dy[j], dx[i + 1] - dx[i], dy[j + 1] - dy[j]}, Vector2{0.0f, 0.0f}, 0.0f, tint);
        }
    }
}

void Slice(const char* name, Rectangle to, float from, float until, bool sideways, Color tint) {
    Rectangle src = Source(g_sheet.parts, name);
    if (g_parts.id == 0 || src.width <= 0.0f || until <= from) return;
    if (sideways) {
        src = Rectangle{src.x + src.width * from, src.y, src.width * (until - from), src.height};
        to = Rectangle{to.x + to.width * from, to.y, to.width * (until - from), to.height};
    } else {
        src = Rectangle{src.x, src.y + src.height * (1.0f - until), src.width, src.height * (until - from)};
        to = Rectangle{to.x, to.y + to.height * (1.0f - until), to.width, to.height * (until - from)};
    }
    DrawTexturePro(g_parts, src, to, Vector2{0.0f, 0.0f}, 0.0f, tint);
}

void Spin(const char* name, Vector2 centre, float size, float deg, Color tint) {
    const Rectangle src = Source(g_sheet.parts, name);
    if (g_parts.id != 0 && src.width > 0.0f) DrawTexturePro(g_parts, src, Rectangle{centre.x, centre.y, size, size}, Vector2{size * 0.5f, size * 0.5f}, deg, tint);
}

void Bloom(Vector2 centre, float radius, Color c) {
    BeginBlendMode(BLEND_ADDITIVE);
    Part("bloom", centre, radius * 2.0f, c);
    EndBlendMode();
}

void Line(Vector2 a, Vector2 b, float width, Color c) {
    const float len = std::hypot(b.x - a.x, b.y - a.y);
    if (len < 0.01f) return;
    // The edge of the picture is soft, so the solid part is a little narrower than the quad
    const float w = (width + 0.9f) * 0.5f;
    const Vector2 n{-(b.y - a.y) / len * w, (b.x - a.x) / len * w};
    const Vector2 p[4] = {{a.x + n.x, a.y + n.y}, {b.x + n.x, b.y + n.y}, {b.x - n.x, b.y - n.y}, {a.x - n.x, a.y - n.y}};
    const Color col[4] = {c, c, c, c};
    Rectangle src = Source(g_sheet.parts, "px");
    src.y += src.height * 0.5f - 0.5f;
    src.height = 1.0f;
    Quad(p, src, col);
}

void Arc(Vector2 c, float r0, float r1, float from_deg, float to_deg, Color a, Color b) {
    if (to_deg - from_deg < 0.05f) return;
    Rectangle src = Source(g_sheet.parts, "px");
    src.x += src.width * 0.5f - 0.5f;
    src.width = 1.0f;
    const int steps = std::max(1, static_cast<int>(std::ceil((to_deg - from_deg) / 5.0f)));
    for (int i = 0; i < steps; ++i) {
        const float t0 = static_cast<float>(i) / static_cast<float>(steps);
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(steps);
        const float d0 = from_deg + (to_deg - from_deg) * t0;
        const float d1 = from_deg + (to_deg - from_deg) * t1;
        const Color c0 = Mix(a, b, t0);
        const Color c1 = Mix(a, b, t1);
        const Vector2 p[4] = {Polar(c, d0, r1 + 0.45f), Polar(c, d0, r0 - 0.45f), Polar(c, d1, r0 - 0.45f), Polar(c, d1, r1 + 0.45f)};
        const Color col[4] = {c0, c0, c1, c1};
        Quad(p, src, col);
    }
}

void Block(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col) {
    const Vector2 p[4] = {a, b, c, d};
    const Color cols[4] = {col, col, col, col};
    Rectangle src = Source(g_sheet.parts, "px");
    // Most of the soft edge is left out: a stretched one would look blurred
    Quad(p, Rectangle{src.x + 2.4f, src.y + 2.4f, src.width - 4.8f, src.height - 4.8f}, cols);
}

void Flat(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col) {
    const Vector2 p[4] = {a, b, c, d};
    const Color cols[4] = {col, col, col, col};
    const Rectangle src = Source(g_sheet.parts, "px");
    Quad(p, Rectangle{src.x + src.width * 0.4f, src.y + src.height * 0.4f, src.width * 0.2f, src.height * 0.2f}, cols);
}

void Bar(Rectangle box, Color c) { Panel("px", Rectangle{box.x - 0.4f, box.y - 0.4f, box.width + 0.8f, box.height + 0.8f}, 2.5f, c); }

void Frame(Rectangle box, float width, Color c) {
    const Vector2 p[4] = {{box.x, box.y}, {box.x + box.width, box.y}, {box.x + box.width, box.y + box.height}, {box.x, box.y + box.height}};
    Path(p, 4, true, width, c);
}

void Path(const Vector2* pts, int count, bool closed, float width, Color c, float glow) {
    for (int pass = glow > 0.0f ? 0 : 1; pass < 2; ++pass) {
        for (int i = 0; i + 1 < count + (closed ? 1 : 0); ++i) {
            const Vector2 a = pts[i];
            const Vector2 b = pts[(i + 1) % count];
            if (pass == 1) {
                Line(a, b, width, c);
                continue;
            }
            Line(a, b, width * 3.2f, Dim(c, glow * 0.22f));
            Line(a, b, width * 6.5f, Dim(c, glow * 0.09f));
        }
    }
}

void Needle(Vector2 c, float deg, float length, float tail, float width, Color col, bool shadow) {
    if (g_parts.id == 0) return;
    const float w = length + tail;
    if (shadow) DrawTexturePro(g_parts, Source(g_sheet.parts, "shade"), Rectangle{c.x + 2.0f, c.y + 3.5f, w, width * 1.7f}, Vector2{tail, width * 0.85f}, deg, Color{0, 0, 0, 120});
    // Lit from above, whichever way it points
    Rectangle src = Source(g_sheet.parts, "needle");
    if (std::cos(deg * DEG2RAD) < 0.0f) src.height = -src.height;
    DrawTexturePro(g_parts, src, Rectangle{c.x, c.y, w, width * 1.35f}, Vector2{tail, width * 0.675f}, deg, col);
}

float TextWidth(const char* font, const std::string& text, float tall) {
    const HudFont* f = FontNamed(font);
    if (f == nullptr) return 0.0f;
    float w = 0.0f;
    EachGlyph(*f, text, [&](const HudGlyph*, float advance, float) { w += advance; });
    return w * tall / f->tall;
}

float Text(const char* font, const std::string& text, float x, float y, float tall, Color c, int align, float glow) {
    const HudFont* f = FontNamed(font);
    if (f == nullptr || g_parts.id == 0) return 0.0f;
    const float k = tall / f->tall;
    const float w = TextWidth(font, text, tall);
    const float x0 = align < 0 ? x : (align == 0 ? x - w * 0.5f : x - w);
    const float top = y - tall * 0.5f;
    for (int pass = glow > 0.0f ? 0 : 1; pass < 2; ++pass) {
        float at = x0;
        EachGlyph(*f, text, [&](const HudGlyph* g, float advance, float indent) {
            if (g != nullptr) {
                const float gx = at + (indent + g->ox) * k;
                const float gy = top + g->oy * k;
                if (pass == 1) DrawTexturePro(g_parts, Rectangle{g->x, g->y, g->w, g->h}, Rectangle{gx, gy, g->w * k, g->h * k}, Vector2{0.0f, 0.0f}, 0.0f, c);
                // The blurred copy is half the size, with 24 points of margin all round
                else if (g->gw > 0.0f) DrawTexturePro(g_parts, Rectangle{g->gx, g->gy, g->gw, g->gh}, Rectangle{gx - 24.0f * k, gy - 24.0f * k, g->gw * 2.0f * k, g->gh * 2.0f * k}, Vector2{0.0f, 0.0f}, 0.0f, Dim(c, glow));
            }
            at += advance * k;
        });
    }
    return w;
}

}  // namespace hud

}  // namespace drag
