// Ten gauges for the race, each one drawn from scratch
#include "hud_styles.h"
#include "ui_text.h"
#include "../render/fx_textures.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace drag {

namespace {

// What every gauge needs to know, already worked out
struct Reading {
    float rpm, green, red, redline, idle;
    float dial;                  // end of the scale, in whole thousands
    int thousands;
    float kmh;
    float boost, boost_full;
    bool has_boost;
    float temp;                  // 0 cold, 1 at the limit
    bool shift;
    std::string gear;
};

Reading Read(const VehicleSimState& st, const ComputedCarStats& stats) {
    Reading r;
    r.thousands = std::clamp(static_cast<int>(std::ceil((stats.max_rpm + 200.0f) / 1000.0f)), 5, 13);
    r.dial = static_cast<float>(r.thousands) * 1000.0f;
    r.rpm = std::clamp(st.rpm, 0.0f, r.dial);
    r.green = st.lights.green;
    r.red = st.lights.red;
    r.redline = stats.redline_rpm;
    r.idle = stats.idle_rpm;
    r.kmh = std::abs(st.speed_mps) * 3.6f;
    r.boost = std::max(0.0f, st.current_boost_bar);
    r.has_boost = stats.max_boost_bar > 0.05f;
    r.boost_full = std::max(1.0f, stats.max_boost_bar * 1.1f);
    r.temp = std::clamp((st.engine_temp_c - 60.0f) / std::max(20.0f, stats.max_safe_temp_c - 60.0f), 0.0f, 1.0f);
    r.shift = st.rpm >= st.lights.green;
    r.gear = st.gear == 0 ? "N" : std::to_string(st.gear);
    return r;
}

Color Dim(Color c, float k) { return Color{c.r, c.g, c.b, static_cast<unsigned char>(static_cast<float>(c.a) * std::clamp(k, 0.0f, 1.0f))}; }

Vector2 Polar(Vector2 c, float deg, float rad) { return Vector2{c.x + std::cos(deg * 0.01745329f) * rad, c.y + std::sin(deg * 0.01745329f) * rad}; }

void Centred(const std::string& text, float x, float y, int size, Color c) {
    DrawText(text.c_str(), static_cast<int>(x - static_cast<float>(MeasureText(text.c_str(), size)) * 0.5f), static_cast<int>(y - static_cast<float>(size) * 0.5f), size, c);
}

void Right(const std::string& text, float x, float y, int size, Color c) {
    DrawText(text.c_str(), static_cast<int>(x) - MeasureText(text.c_str(), size), static_cast<int>(y), size, c);
}

void Needle(Vector2 c, float deg, float length, float tail, float width, Color col) {
    const Vector2 tip = Polar(c, deg, length);
    const Vector2 a = Polar(c, deg + 90.0f, width * 0.5f);
    const Vector2 b = Polar(c, deg - 90.0f, width * 0.5f);
    const Vector2 end = Polar(c, deg + 180.0f, tail);
    DrawTriangle(tip, b, a, col);
    DrawTriangle(end, a, b, col);
}

void Glow(Vector2 at, float size, Color c) {
    BeginBlendMode(BLEND_ADDITIVE);
    DrawGlow(at, size, size, c);
    EndBlendMode();
}

// A digit of seven segments, the ones that are off left faintly visible
void SevenSegments(int digit, float x, float y, float w, float h, float t, Color on, Color off) {
    static constexpr unsigned char kOn[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    const float s = h * 0.055f;  // the digits lean a little
    const float m = y + h * 0.5f;
    const float g = t * 0.62f;
    const Vector2 seg[7][2] = {{{x + g + s * 2, y}, {x + w - g + s * 2, y}},   {{x + w + s * 2, y + g}, {x + w + s, m - g}},   {{x + w + s, m + g}, {x + w, y + h - g}}, {{x + g, y + h}, {x + w - g, y + h}},
                               {{x + s, m + g}, {x, y + h - g}},               {{x + s * 2, y + g}, {x + s, m - g}},           {{x + g + s, m}, {x + w - g + s, m}}};
    for (int i = 0; i < 7; ++i) DrawLineEx(seg[i][0], seg[i][1], t, digit >= 0 && ((kOn[digit] >> i) & 1) != 0 ? on : off);
}

void SevenNumber(int value, int digits, float x, float y, float w, float h, float t, Color on, Color off) {
    int power = 1;
    for (int i = 1; i < digits; ++i) power *= 10;
    bool started = false;
    for (int i = 0; i < digits; ++i, power /= 10) {
        const int d = value / power % 10;
        started = started || d != 0 || i == digits - 1;
        SevenSegments(started ? d : -1, x + static_cast<float>(i) * (w + t * 2.6f), y, w, h, t, on, off);
    }
}

// ---- 5. Two round clocks with chrome rims and warm light, like the dashboards of the seventies ----------------------
void DrawMuscle(const Reading& r, float right, float bottom) {
    const Color cream{255, 232, 184, 255};
    auto clock = [&](Vector2 c, float rad, float value, float end, float step, float label, float red_from, const char* unit, const std::string& big) {
        DrawCircleV(c, rad + 8.0f, Color{36, 38, 44, 255});
        DrawRing(c, rad + 1.0f, rad + 7.0f, 180.0f, 360.0f, 40, Color{236, 240, 246, 255});
        DrawRing(c, rad + 1.0f, rad + 7.0f, 0.0f, 180.0f, 40, Color{120, 126, 138, 255});
        DrawCircleGradient(static_cast<int>(c.x), static_cast<int>(c.y), rad + 1.0f, Color{74, 48, 20, 255}, Color{18, 13, 9, 255});
        auto deg = [&](float v) { return 140.0f + std::clamp(v / end, 0.0f, 1.0f) * 260.0f; };
        if (red_from < end) DrawRing(c, rad - 9.0f, rad - 3.0f, deg(red_from), deg(end), 20, Color{216, 44, 30, 255});
        for (float v = 0.0f; v <= end + 0.5f; v += step) {
            DrawLineEx(Polar(c, deg(v), rad - 13.0f), Polar(c, deg(v), rad - 3.0f), 2.6f, cream);
            if (v + step * 0.5f < end) DrawLineEx(Polar(c, deg(v + step * 0.5f), rad - 8.0f), Polar(c, deg(v + step * 0.5f), rad - 3.0f), 1.4f, Dim(cream, 0.7f));
            const Vector2 p = Polar(c, deg(v), rad - 25.0f);
            Centred(TextFormat("%.0f", v / label), p.x, p.y, rad > 90.0f ? 16 : 14, cream);
        }
        Centred(unit, c.x, c.y + rad * 0.34f, 12, Dim(cream, 0.75f));
        Centred(big, c.x, c.y + rad * 0.62f, 26, cream);
        Needle(c, deg(value), rad - 12.0f, 18.0f, 8.0f, Color{255, 96, 28, 255});
        DrawCircleV(c, 9.0f, Color{206, 210, 220, 255});
        DrawCircleV(c, 5.0f, Color{70, 74, 84, 255});
    };
    clock(Vector2{right - 108.0f, bottom - 108.0f}, 98.0f, r.rpm, r.dial, 1000.0f, 1000.0f, r.redline, "RPM x1000", r.gear);
    clock(Vector2{right - 300.0f, bottom - 142.0f}, 76.0f, r.kmh, 400.0f, 50.0f, 1.0f, 1.0e6f, "KM/H", TextFormat("%.0f", r.kmh));
    if (r.shift) Glow(Vector2{right - 108.0f, bottom - 108.0f}, 150.0f, Color{255, 90, 30, 90});
}

// ---- 6. Rally box: an enormous gear between two columns of lights ----------------------------------------------------
void DrawRally(const Reading& r, float right, float bottom) {
    const Rectangle b{right - 330.0f, bottom - 206.0f, 330.0f, 206.0f};
    DrawRectangleRec(b, Color{14, 17, 24, 244});
    DrawRectangleRec(Rectangle{b.x, b.y, b.width, 5.0f}, Color{250, 204, 21, 255});
    DrawRectangleRec(Rectangle{b.x, b.y + b.height - 5.0f, b.width, 5.0f}, Color{30, 100, 235, 255});
    constexpr int kSteps = 12;
    const float k = std::clamp((r.rpm - r.redline * 0.35f) / (r.redline * 0.65f), 0.0f, 1.0f);
    for (int i = 0; i < kSteps; ++i) {
        const float at = static_cast<float>(i) / static_cast<float>(kSteps);
        const Color c = i >= 10 ? Color{255, 48, 44, 255} : (i >= 7 ? Color{255, 208, 34, 255} : Color{58, 226, 96, 255});
        const bool on = k > at;
        const float y = b.y + b.height - 28.0f - static_cast<float>(i) * 14.0f;
        const float w = 26.0f + static_cast<float>(i) * 1.6f;
        for (const float x : {b.x + 14.0f, b.x + b.width - 14.0f - w}) DrawRectangleRec(Rectangle{x, y, w, 10.0f}, on ? c : Color{36, 41, 52, 255});
    }
    const float cx = b.x + b.width * 0.5f;
    Centred(r.gear, cx, b.y + 72.0f, 118, r.shift ? Color{255, 60, 52, 255} : RAYWHITE);
    Centred(TextFormat("%.0f", r.kmh), cx, b.y + 144.0f, 34, Color{250, 204, 21, 255});
    Centred(r.has_boost ? std::string(TextFormat("km/h  |  %.1f bar", r.boost)) : std::string("km/h"), cx, b.y + 174.0f, 15, Color{168, 182, 210, 255});
}

// ---- 7. Race display in carbon fibre ----------------------------------------------------------------------------------
void DrawCarbon(const Reading& r, float right, float bottom) {
    const Rectangle b{right - 440.0f, bottom - 176.0f, 440.0f, 176.0f};
    DrawRectangleRec(b, Color{22, 23, 26, 250});
    // The weave: small squares lit from one side or the other
    for (int y = 0; y < 22; ++y) {
        for (int x = 0; x < 55; ++x) {
            const int kind = (x + y) % 4;
            if (kind >= 2) continue;
            DrawRectangleRec(Rectangle{b.x + static_cast<float>(x) * 8.0f, b.y + static_cast<float>(y) * 8.0f, 8.0f, 8.0f}, kind == 0 ? Color{48, 50, 56, 255} : Color{36, 38, 43, 255});
        }
    }
    DrawRectangleLinesEx(b, 2.0f, Color{96, 100, 110, 255});
    const Rectangle screen{b.x + 16.0f, b.y + 38.0f, b.width - 32.0f, b.height - 54.0f};
    DrawRectangleRec(screen, Color{7, 9, 13, 255});
    DrawRectangleLinesEx(screen, 1.0f, Color{70, 76, 90, 255});
    // Lights from the sides to the middle: all of them on is the moment to shift
    const float k = std::clamp((r.rpm - r.green * 0.72f) / std::max(100.0f, r.green * 0.28f), 0.0f, 1.0f);
    for (int i = 0; i < 14; ++i) {
        const int from_side = std::min(i, 13 - i);
        const bool on = k >= static_cast<float>(from_side + 1) / 7.0f;
        const Color c = r.shift ? Color{70, 130, 255, 255} : (from_side < 3 ? Color{54, 232, 98, 255} : (from_side < 5 ? Color{255, 206, 40, 255} : Color{255, 52, 48, 255}));
        const Vector2 p{b.x + 37.0f + static_cast<float>(i) * 28.2f, b.y + 20.0f};
        DrawCircleV(p, 9.0f, Color{10, 11, 14, 255});
        DrawCircleV(p, 7.0f, on ? c : Color{40, 43, 50, 255});
    }
    const Rectangle g{screen.x + screen.width * 0.5f - 38.0f, screen.y, 76.0f, screen.height};
    DrawRectangleRec(g, r.shift ? Color{40, 92, 230, 255} : Color{24, 29, 40, 255});
    Centred(r.gear, g.x + 38.0f, g.y + 52.0f, 84, RAYWHITE);
    DrawText("KM/H", static_cast<int>(screen.x + 14.0f), static_cast<int>(screen.y + 10.0f), 13, Color{140, 154, 184, 255});
    DrawText(TextFormat("%.0f", r.kmh), static_cast<int>(screen.x + 14.0f), static_cast<int>(screen.y + 24.0f), 46, Color{120, 240, 255, 255});
    Right("RPM", screen.x + screen.width - 14.0f, screen.y + 10.0f, 13, Color{140, 154, 184, 255});
    Right(TextFormat("%.0f", r.rpm), screen.x + screen.width - 14.0f, screen.y + 28.0f, 36, RAYWHITE);
    auto bar = [&](float x, const char* name, float v, const std::string& text, Color c) {
        DrawText(name, static_cast<int>(x), static_cast<int>(screen.y + 82.0f), 13, Color{140, 154, 184, 255});
        Right(text, x + 138.0f, screen.y + 81.0f, 14, RAYWHITE);
        DrawRectangleRec(Rectangle{x, screen.y + 102.0f, 138.0f, 7.0f}, Color{34, 40, 54, 255});
        DrawRectangleRec(Rectangle{x, screen.y + 102.0f, 138.0f * std::clamp(v, 0.0f, 1.0f), 7.0f}, c);
    };
    bar(screen.x + 14.0f, "TURBO", r.has_boost ? r.boost / r.boost_full : 0.0f, r.has_boost ? std::string(TextFormat("%.2f bar", r.boost)) : std::string("sem"), Color{70, 190, 255, 255});
    bar(screen.x + screen.width - 152.0f, "MOTOR", r.temp, TextFormat("%.0f%%", r.temp * 100.0f), r.temp > 0.9f ? Color{255, 60, 50, 255} : Color{70, 226, 130, 255});
}

// ---- 8. Arcade cabinet: big square pixels ------------------------------------------------------------------------------
void DrawArcade(const Reading& r, float right, float bottom) {
    const Rectangle b{right - 400.0f, bottom - 168.0f, 400.0f, 168.0f};
    DrawRectangleRec(b, Color{16, 12, 40, 245});
    for (float p = 0.0f; p < b.width; p += 16.0f) {
        const Color c = static_cast<int>(p / 16.0f) % 2 == 0 ? Color{255, 94, 158, 255} : Color{92, 220, 255, 255};
        DrawRectangleRec(Rectangle{b.x + p, b.y, 16.0f, 4.0f}, c);
        DrawRectangleRec(Rectangle{b.x + p, b.y + b.height - 4.0f, 16.0f, 4.0f}, c);
    }
    // Steps that grow with the engine speed
    constexpr int kCols = 18;
    for (int i = 0; i < kCols; ++i) {
        const float at = static_cast<float>(i) / static_cast<float>(kCols);
        const bool on = r.rpm / r.dial > at;
        const Color c = at * r.dial >= r.redline - 200.0f ? Color{255, 66, 84, 255} : (at * r.dial >= r.redline * 0.78f ? Color{255, 214, 64, 255} : Color{96, 236, 120, 255});
        for (int k = 0; k < 2 + i / 2; ++k) {
            DrawRectangleRec(Rectangle{b.x + 18.0f + static_cast<float>(i) * 14.0f, b.y + 100.0f - static_cast<float>(k) * 8.0f, 12.0f, 6.0f}, on ? c : Color{40, 32, 82, 255});
        }
    }
    const Rectangle g{b.x + b.width - 108.0f, b.y + 18.0f, 90.0f, 90.0f};
    DrawRectangleRec(g, Color{255, 94, 158, 255});
    DrawRectangleRec(Rectangle{g.x + 6.0f, g.y + 6.0f, 78.0f, 78.0f}, r.shift && std::fmod(static_cast<float>(GetTime()), 0.16f) < 0.08f ? Color{255, 214, 64, 255} : Color{16, 12, 40, 255});
    Centred(r.gear, g.x + 45.0f, g.y + 46.0f, 68, RAYWHITE);
    DrawText(TextFormat("%03.0f", r.kmh), static_cast<int>(b.x + 18.0f), static_cast<int>(b.y + 112.0f), 44, Color{92, 220, 255, 255});
    DrawText("KM/H", static_cast<int>(b.x + 100.0f), static_cast<int>(b.y + 134.0f), 16, Color{170, 160, 230, 255});
    // Hearts of the engine: they go out as it gets hot
    for (int i = 0; i < 5; ++i) {
        const bool alive = 1.0f - r.temp > static_cast<float>(i) * 0.2f - 0.02f;
        const Color c = alive ? Color{255, 66, 84, 255} : Color{50, 42, 92, 255};
        const float x = b.x + 168.0f + static_cast<float>(i) * 24.0f;
        const float y = b.y + 118.0f;
        DrawRectangleRec(Rectangle{x, y, 7.0f, 7.0f}, c);
        DrawRectangleRec(Rectangle{x + 11.0f, y, 7.0f, 7.0f}, c);
        DrawRectangleRec(Rectangle{x, y + 4.0f, 18.0f, 6.0f}, c);
        DrawRectangleRec(Rectangle{x + 4.0f, y + 10.0f, 10.0f, 4.0f}, c);
        DrawRectangleRec(Rectangle{x + 7.0f, y + 14.0f, 4.0f, 3.0f}, c);
    }
    Right(r.has_boost ? std::string(TextFormat("TURBO %.1f", r.boost)) : std::string(TextFormat("%.0f RPM", r.rpm)), b.x + b.width - 18.0f, b.y + 124.0f, 20, Color{255, 214, 64, 255});
    DrawText(TextFormat("%.0f rpm", r.rpm), static_cast<int>(b.x + 168.0f), static_cast<int>(b.y + 140.0f), 15, Color{170, 160, 230, 255});
}

// ---- 9. Sight of a fighter plane: two moving tapes and the gear in the middle --------------------------------------------
void DrawFighter(const Reading& r, float right, float bottom) {
    const Rectangle b{right - 380.0f, bottom - 226.0f, 380.0f, 226.0f};
    const Color ink = r.shift ? Color{255, 176, 58, 255} : Color{96, 255, 148, 255};
    DrawRectangleRec(b, Color{4, 16, 10, 168});
    const float mid = b.y + b.height * 0.5f;
    auto tape = [&](float x, float side, float value, float step, float px, float label, const char* name, const std::string& now) {
        DrawLineEx(Vector2{x, b.y + 26.0f}, Vector2{x, b.y + b.height - 12.0f}, 2.0f, ink);
        for (float v = std::floor((value - 90.0f / px) / step) * step; v <= value + 90.0f / px; v += step) {
            const float y = mid + 6.0f - (v - value) * px;
            if (v < -0.5f || y < b.y + 28.0f || y > b.y + b.height - 14.0f) continue;
            const bool big = std::fmod(v + 0.5f, step * 2.0f) < 1.0f;
            DrawLineEx(Vector2{x, y}, Vector2{x + side * (big ? 14.0f : 8.0f), y}, 2.0f, ink);
            if (!big || std::abs(y - mid - 6.0f) < 22.0f) continue;
            const std::string t = TextFormat("%.0f", v / label);
            if (side > 0.0f) DrawText(t.c_str(), static_cast<int>(x + 20.0f), static_cast<int>(y - 8.0f), 16, Dim(ink, 0.8f));
            else Right(t, x - 20.0f, y - 8.0f, 16, Dim(ink, 0.8f));
        }
        const Rectangle box{side > 0.0f ? x + 10.0f : x - 86.0f, mid - 9.0f, 76.0f, 30.0f};
        DrawRectangleRec(box, Color{4, 16, 10, 255});
        DrawRectangleLinesEx(box, 2.0f, ink);
        Centred(now, box.x + 38.0f, box.y + 16.0f, 23, ink);
        Centred(name, x + side * 30.0f, b.y + 14.0f, 14, Dim(ink, 0.8f));
    };
    tape(b.x + 16.0f, 1.0f, r.kmh, 10.0f, 1.9f, 1.0f, "KM/H", TextFormat("%.0f", r.kmh));
    tape(b.x + b.width - 16.0f, -1.0f, r.rpm, 500.0f, 0.036f, 1000.0f, "RPM", TextFormat("%.0f", r.rpm));
    const float cx = b.x + b.width * 0.5f;
    for (const float s : {-1.0f, 1.0f}) {
        DrawLineEx(Vector2{cx + s * 48.0f, mid - 50.0f}, Vector2{cx + s * 48.0f, mid + 52.0f}, 2.5f, ink);
        DrawLineEx(Vector2{cx + s * 48.0f, mid - 50.0f}, Vector2{cx + s * 32.0f, mid - 50.0f}, 2.5f, ink);
        DrawLineEx(Vector2{cx + s * 48.0f, mid + 52.0f}, Vector2{cx + s * 32.0f, mid + 52.0f}, 2.5f, ink);
    }
    Centred(r.gear, cx, mid + 2.0f, 74, ink);
    if (r.shift) Centred("SOBE", cx, b.y + 38.0f, 24, ink);
    if (r.has_boost) Centred(TextFormat("%.2f bar", r.boost), cx, b.y + b.height - 32.0f, 18, ink);
}

// ---- 10. A single white arc and a lot of air ------------------------------------------------------------------------------
void DrawArc(const Reading& r, float right, float bottom) {
    const Vector2 c{right - 180.0f, bottom - 40.0f};
    const float rad = 168.0f;
    DrawRing(c, 0.0f, rad + 14.0f, 180.0f, 360.0f, 60, Color{10, 12, 18, 205});
    DrawRectangleRec(Rectangle{c.x - rad - 14.0f, c.y, (rad + 14.0f) * 2.0f, 36.0f}, Color{10, 12, 18, 205});
    auto deg = [&](float rpm) { return 180.0f + std::clamp(rpm / r.dial, 0.0f, 1.0f) * 180.0f; };
    DrawRing(c, rad - 4.0f, rad, 180.0f, 360.0f, 70, Color{92, 100, 118, 255});
    DrawRing(c, rad - 4.0f, rad, deg(r.redline), 360.0f, 20, Color{255, 70, 62, 255});
    DrawRing(c, rad - 14.0f, rad, 180.0f, deg(r.rpm), 70, r.shift ? Color{255, 84, 70, 255} : RAYWHITE);
    DrawCircleV(Polar(c, deg(r.rpm), rad - 7.0f), 10.0f, r.shift ? Color{255, 84, 70, 255} : RAYWHITE);
    for (int k = 0; k <= r.thousands; ++k) {
        const Vector2 p = Polar(c, deg(static_cast<float>(k) * 1000.0f), rad - 32.0f);
        Centred(TextFormat("%d", k), p.x + (k == 0 ? 4.0f : (k == r.thousands ? -4.0f : 0.0f)), p.y - (k == 0 || k == r.thousands ? 8.0f : 0.0f), 16, Color{176, 186, 206, 255});
    }
    Centred(TextFormat("%.0f", r.kmh), c.x, c.y - 66.0f, 84, RAYWHITE);
    Centred("km/h", c.x, c.y - 16.0f, 17, Color{150, 162, 188, 255});
    DrawText(r.gear.c_str(), static_cast<int>(c.x - rad), static_cast<int>(c.y + 2.0f), 32, r.shift ? Color{255, 84, 70, 255} : RAYWHITE);
    DrawText("mudança", static_cast<int>(c.x - rad + 26.0f), static_cast<int>(c.y + 12.0f), 14, Color{150, 162, 188, 255});
    Right(r.has_boost ? std::string(TextFormat("%.2f bar", r.boost)) : std::string(TextFormat("%.0f rpm", r.rpm)), c.x + rad, c.y + 8.0f, 20, Color{206, 216, 236, 255});
}

// ---- 11. The tachometer bolted to the dashboard of a drag car, with its big lamp ----------------------------------------------
void DrawDragTach(const Reading& r, float right, float bottom) {
    const Vector2 c{right - 128.0f, bottom - 122.0f};
    const float rad = 112.0f;
    const Vector2 lamp{c.x - 158.0f, c.y - 74.0f};
    // Cup and lamp
    DrawLineEx(Vector2{lamp.x, lamp.y}, Vector2{c.x - 60.0f, c.y - 20.0f}, 16.0f, Color{44, 47, 55, 255});
    DrawCircleV(lamp, 34.0f, Color{26, 28, 34, 255});
    DrawRing(lamp, 29.0f, 34.0f, 0.0f, 360.0f, 30, Color{140, 146, 160, 255});
    DrawCircleV(lamp, 28.0f, r.shift ? Color{255, 236, 120, 255} : Color{74, 60, 22, 255});
    DrawCircleV(Vector2{lamp.x - 8.0f, lamp.y - 9.0f}, 7.0f, Color{255, 255, 255, static_cast<unsigned char>(r.shift ? 230 : 50)});
    DrawCircleV(c, rad + 10.0f, Color{20, 22, 27, 255});
    DrawRing(c, rad + 3.0f, rad + 9.0f, 0.0f, 360.0f, 60, Color{66, 70, 82, 255});
    DrawCircleGradient(static_cast<int>(c.x), static_cast<int>(c.y), rad + 3.0f, Color{252, 252, 248, 255}, Color{212, 212, 204, 255});
    auto deg = [&](float rpm) { return 120.0f + std::clamp(rpm / r.dial, 0.0f, 1.0f) * 270.0f; };
    DrawRing(c, rad - 12.0f, rad - 1.0f, deg(r.redline), deg(r.dial), 20, Color{222, 34, 34, 255});
    const Color ink{24, 26, 32, 255};
    for (int k = 0; k <= r.thousands * 5; ++k) {
        const bool big = k % 5 == 0;
        const float d = deg(static_cast<float>(k) * 200.0f);
        DrawLineEx(Polar(c, d, rad - (big ? 16.0f : 8.0f)), Polar(c, d, rad - 1.0f), big ? 3.4f : 1.4f, ink);
        if (!big) continue;
        const Vector2 p = Polar(c, d, rad - 32.0f);
        Centred(TextFormat("%d", k / 5), p.x, p.y, 24, ink);
    }
    // Mark of the shift point, set by hand
    const float s = deg(r.green);
    DrawTriangle(Polar(c, s, rad - 14.0f), Polar(c, s + 3.5f, rad + 3.0f), Polar(c, s - 3.5f, rad + 3.0f), Color{30, 170, 74, 255});
    Centred(r.gear, c.x, c.y - 34.0f, 34, ink);
    Centred("x1000 RPM", c.x, c.y + 26.0f, 12, Color{96, 100, 110, 255});
    const Rectangle window{c.x - 24.0f, c.y + 58.0f, 88.0f, 32.0f};
    DrawRectangleRec(window, Color{20, 22, 27, 255});
    Centred(TextFormat("%.0f", r.kmh), window.x + 32.0f, window.y + 17.0f, 25, RAYWHITE);
    Right("km/h", window.x + 87.0f, window.y + 12.0f, 11, Color{170, 176, 190, 255});
    Needle(c, deg(r.rpm), rad - 8.0f, 26.0f, 9.0f, Color{226, 36, 30, 255});
    DrawCircleV(c, 12.0f, ink);
    if (r.has_boost) {
        const Rectangle plate{c.x - 196.0f, c.y + 70.0f, 78.0f, 40.0f};
        DrawRectangleRec(plate, Color{20, 22, 27, 235});
        DrawRectangleLinesEx(plate, 2.0f, Color{66, 70, 82, 255});
        Centred(TextFormat("%.2f", r.boost), plate.x + 39.0f, plate.y + 15.0f, 22, RAYWHITE);
        Centred("bar", plate.x + 39.0f, plate.y + 31.0f, 11, Color{170, 176, 190, 255});
    }
    if (r.shift) Glow(lamp, 110.0f, Color{255, 210, 70, 190});
}

// ---- 12. Fluorescent digits and a bar graph, very 1985 ----------------------------------------------------------------------
void DrawEighties(const Reading& r, float right, float bottom) {
    const Rectangle b{right - 420.0f, bottom - 172.0f, 420.0f, 172.0f};
    const Color on{92, 255, 214, 255};
    const Color off{18, 44, 42, 255};
    DrawRectangleRec(b, Color{5, 10, 12, 248});
    DrawRectangleLinesEx(b, 3.0f, Color{54, 58, 64, 255});
    // The curve of the engine drawn with bars, as tall as the speed they stand for
    constexpr int kBars = 34;
    for (int i = 0; i < kBars; ++i) {
        const float at = (static_cast<float>(i) + 0.5f) / static_cast<float>(kBars);
        const bool lit = r.rpm / r.dial >= at;
        const bool red = at * r.dial >= r.redline;
        const float h = 14.0f + 42.0f * std::pow(at, 0.8f);
        const Color c = red ? (lit ? Color{255, 84, 60, 255} : Color{58, 22, 18, 255}) : (lit ? (at > 0.72f ? Color{255, 206, 74, 255} : on) : off);
        DrawRectangleRec(Rectangle{b.x + 16.0f + static_cast<float>(i) * 11.45f, b.y + 72.0f - h, 8.0f, h}, c);
    }
    for (int k = 0; k <= r.thousands; k += 2) Centred(TextFormat("%d", k), b.x + 18.0f + 386.0f * static_cast<float>(k) / static_cast<float>(r.thousands), b.y + 82.0f, 13, Color{60, 150, 132, 255});
    SevenNumber(static_cast<int>(std::round(r.kmh)), 3, b.x + 20.0f, b.y + 98.0f, 28.0f, 56.0f, 7.0f, on, off);
    DrawText("km/h", static_cast<int>(b.x + 170.0f), static_cast<int>(b.y + 138.0f), 16, on);
    DrawText("TURBO", static_cast<int>(b.x + 222.0f), static_cast<int>(b.y + 98.0f), 13, Color{255, 206, 74, 255});
    for (int i = 0; i < 10; ++i) {
        const bool lit = r.has_boost && r.boost / r.boost_full > static_cast<float>(i) * 0.1f + 0.02f;
        DrawRectangleRec(Rectangle{b.x + 222.0f + static_cast<float>(i) * 9.6f, b.y + 118.0f, 7.0f, 12.0f}, lit ? Color{255, 206, 74, 255} : Color{52, 42, 18, 255});
    }
    DrawText(TextFormat("%.0f rpm", r.rpm), static_cast<int>(b.x + 222.0f), static_cast<int>(b.y + 139.0f), 15, on);
    const Rectangle g{b.x + b.width - 82.0f, b.y + 92.0f, 66.0f, 68.0f};
    DrawRectangleLinesEx(g, 2.0f, r.shift ? Color{255, 84, 60, 255} : Color{60, 150, 132, 255});
    if (r.gear == "N") Centred("N", g.x + 33.0f, g.y + 35.0f, 52, on);
    else SevenNumber(std::stoi(r.gear), r.gear.size() > 1 ? 2 : 1, g.x + (r.gear.size() > 1 ? 7.0f : 19.0f), g.y + 11.0f, r.gear.size() > 1 ? 17.0f : 26.0f, 46.0f, 6.0f, r.shift ? Color{255, 84, 60, 255} : Color{255, 206, 74, 255}, off);
}

// ---- 13. Grand tourer: black, gold and a thin needle -------------------------------------------------------------------------
void DrawGrandTourer(const Reading& r, float right, float bottom) {
    const Vector2 c{right - 128.0f, bottom - 124.0f};
    const float rad = 112.0f;
    const Color gold{226, 186, 104, 255};
    DrawCircleV(c, rad + 11.0f, Color{8, 8, 9, 245});
    DrawRing(c, rad + 7.0f, rad + 10.0f, 0.0f, 360.0f, 70, gold);
    DrawRing(c, rad + 2.0f, rad + 3.5f, 0.0f, 360.0f, 70, Dim(gold, 0.45f));
    DrawCircleGradient(static_cast<int>(c.x), static_cast<int>(c.y), rad, Color{30, 27, 24, 255}, Color{10, 9, 9, 255});
    auto deg = [&](float rpm) { return 135.0f + std::clamp(rpm / r.dial, 0.0f, 1.0f) * 270.0f; };
    for (int k = 0; k <= r.thousands * 4; ++k) {
        const bool big = k % 4 == 0;
        const float rpm = static_cast<float>(k) * 250.0f;
        const Color ink = rpm >= r.redline ? Color{214, 62, 48, 255} : (big ? gold : Dim(gold, 0.55f));
        DrawLineEx(Polar(c, deg(rpm), rad - (big ? 15.0f : 8.0f)), Polar(c, deg(rpm), rad - 2.0f), big ? 2.4f : 1.2f, ink);
        if (!big) continue;
        const Vector2 p = Polar(c, deg(rpm), rad - 28.0f);
        Centred(TextFormat("%d", k / 4), p.x, p.y, 18, rpm >= r.redline ? ink : Color{240, 230, 210, 255});
    }
    // The boost has a small clock of its own inside the big one
    if (r.has_boost) {
        const Vector2 s{c.x, c.y + 62.0f};
        DrawRing(s, 25.0f, 26.5f, 0.0f, 360.0f, 40, Dim(gold, 0.8f));
        for (int i = 0; i <= 6; ++i) DrawLineEx(Polar(s, 150.0f + static_cast<float>(i) * 40.0f, 20.0f), Polar(s, 150.0f + static_cast<float>(i) * 40.0f, 24.0f), 1.5f, gold);
        Needle(s, 150.0f + std::clamp(r.boost / r.boost_full, 0.0f, 1.0f) * 240.0f, 21.0f, 6.0f, 3.5f, Color{240, 230, 210, 255});
        DrawCircleV(s, 3.0f, gold);
    }
    Centred(r.gear, c.x, c.y - 40.0f, 40, r.shift ? Color{255, 92, 70, 255} : Color{240, 230, 210, 255});
    Needle(c, deg(r.rpm), rad - 10.0f, 22.0f, 5.0f, r.shift ? Color{255, 92, 70, 255} : Color{250, 246, 236, 255});
    DrawCircleV(c, 9.0f, gold);
    DrawCircleV(c, 6.0f, Color{20, 18, 16, 255});
    const Rectangle plate{c.x - 246.0f, c.y + 48.0f, 116.0f, 62.0f};
    DrawRectangleRec(plate, Color{8, 8, 9, 235});
    DrawRectangleLinesEx(plate, 2.0f, gold);
    Centred(TextFormat("%.0f", r.kmh), plate.x + 58.0f, plate.y + 25.0f, 40, Color{240, 230, 210, 255});
    Centred("km/h", plate.x + 58.0f, plate.y + 51.0f, 13, gold);
}

// ---- 14. Three pods with coloured light, as in the tuned cars of the nineties ---------------------------------------------------
void DrawPods(const Reading& r, float right, float bottom) {
    auto pod = [&](Vector2 c, float rad, float k, float red_from, Color light, int marks, const std::string& big, int size, const char* unit) {
        DrawCircleV(c, rad + 9.0f, Color{18, 20, 28, 255});
        DrawRing(c, rad + 5.0f, rad + 9.0f, 0.0f, 360.0f, 50, Color{58, 62, 78, 255});
        DrawCircleV(c, rad + 4.0f, Color{5, 6, 12, 255});
        Glow(c, rad * 1.25f, Dim(light, 0.38f));
        for (int i = 0; i <= marks; ++i) {
            const float at = static_cast<float>(i) / static_cast<float>(marks);
            const float d = 130.0f + at * 280.0f;
            const Color ink = at >= red_from ? Color{255, 60, 80, 255} : light;
            DrawLineEx(Polar(c, d, rad - 9.0f), Polar(c, d, rad), 3.0f, at <= k + 0.001f ? ink : Dim(ink, 0.35f));
        }
        DrawRing(c, rad - 15.0f, rad - 12.0f, 130.0f, 130.0f + std::clamp(k, 0.0f, 1.0f) * 280.0f, 50, light);
        const float d = 130.0f + std::clamp(k, 0.0f, 1.0f) * 280.0f;
        DrawLineEx(Polar(c, d, rad * 0.45f), Polar(c, d, rad - 3.0f), 4.0f, RAYWHITE);
        Centred(big, c.x, c.y - 2.0f, size, RAYWHITE);
        Centred(unit, c.x, c.y + rad * 0.62f, rad > 70.0f ? 15 : 12, light);
    };
    const Color blue{64, 176, 255, 255};
    const Color violet{196, 96, 255, 255};
    const Color lime{150, 255, 90, 255};
    pod(Vector2{right - 108.0f, bottom - 110.0f}, 98.0f, r.rpm / r.dial, r.redline / r.dial, r.shift ? Color{255, 70, 90, 255} : blue, r.thousands * 2, r.gear, 78, TextFormat("%.0f rpm", r.rpm));
    pod(Vector2{right - 276.0f, bottom - 172.0f}, 46.0f, r.kmh / 400.0f, 2.0f, violet, 8, TextFormat("%.0f", r.kmh), 28, "km/h");
    if (r.has_boost) pod(Vector2{right - 268.0f, bottom - 54.0f}, 44.0f, r.boost / r.boost_full, 0.92f, lime, 8, TextFormat("%.1f", r.boost), 26, "bar");
    else pod(Vector2{right - 268.0f, bottom - 54.0f}, 44.0f, r.temp, 0.88f, lime, 8, TextFormat("%.0f%%", r.temp * 100.0f), 22, "motor");
}

}  // namespace

Rectangle HudStyleBox(HudStyle style, int sw, int sh) {
    const float right = static_cast<float>(sw) - 14.0f;
    const float bottom = static_cast<float>(sh) - 12.0f;
    auto box = [&](float w, float h) { return Rectangle{right - w, bottom - h, w, h}; };
    switch (style) {
        case HudStyle::MUSCLE_70S: return box(216.0f, 214.0f);
        case HudStyle::RALLY: return box(330.0f, 206.0f);
        case HudStyle::CARBON: return box(440.0f, 176.0f);
        case HudStyle::ARCADE: return box(400.0f, 168.0f);
        case HudStyle::FIGHTER: return box(380.0f, 226.0f);
        case HudStyle::WHITE_ARC: return box(360.0f, 222.0f);
        case HudStyle::DRAG_TACH: return box(256.0f, 244.0f);
        case HudStyle::EIGHTIES: return box(420.0f, 172.0f);
        case HudStyle::GRAND_TOURER: return box(256.0f, 246.0f);
        case HudStyle::THREE_PODS: return box(216.0f, 218.0f);
        default: return box(272.0f, 250.0f);
    }
}

void DrawHudStyle(HudStyle style, const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh) {
    const Reading r = Read(st, stats);
    const float right = static_cast<float>(sw) - 14.0f;
    const float bottom = static_cast<float>(sh) - 12.0f;
    switch (style) {
        case HudStyle::MUSCLE_70S: DrawMuscle(r, right, bottom); break;
        case HudStyle::RALLY: DrawRally(r, right, bottom); break;
        case HudStyle::CARBON: DrawCarbon(r, right, bottom); break;
        case HudStyle::ARCADE: DrawArcade(r, right, bottom); break;
        case HudStyle::FIGHTER: DrawFighter(r, right, bottom); break;
        case HudStyle::WHITE_ARC: DrawArc(r, right, bottom); break;
        case HudStyle::DRAG_TACH: DrawDragTach(r, right, bottom); break;
        case HudStyle::EIGHTIES: DrawEighties(r, right, bottom); break;
        case HudStyle::GRAND_TOURER: DrawGrandTourer(r, right, bottom); break;
        case HudStyle::THREE_PODS: DrawPods(r, right, bottom); break;
        default: break;
    }
}

}  // namespace drag
