#include "track_renderer.h"
#include "wheel_art.h"
#include "fx_textures.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace drag {

namespace {

// Vertical layout of the race scene (1280x720 virtual screen)
constexpr float kHorizonY = 326.0f;
constexpr float kWallTop = 318.0f;
constexpr float kWallH = 46.0f;
constexpr float kAsphaltTop = kWallTop + kWallH;
constexpr float kOppGround = kAsphaltTop + 72.0f;
constexpr float kDividerY = kAsphaltTop + 92.0f;
constexpr float kPlayerGround = kAsphaltTop + 206.0f;
constexpr float kLampSpacingM = 26.0f;

unsigned int Hash(int x, int y) {
    unsigned int n = static_cast<unsigned int>(x) * 374761393u + static_cast<unsigned int>(y) * 668265263u + 0x9E3779B9u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return n ^ (n >> 16);
}

float Hash01(int x, int y) { return static_cast<float>(Hash(x, y) & 0xFFFFu) / 65535.0f; }

float Wrap(float v, float m) {
    float r = std::fmod(v, m);
    return r < 0.0f ? r + m : r;
}

Color Alpha(Color c, float a) {
    c.a = static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f);
    return c;
}

Texture2D MakeAsphalt(bool streaked) {
    const int w = 512;
    const int h = 128;
    std::vector<Color> px(static_cast<size_t>(w * h));
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float n = 0.0f;
            if (streaked) {
                for (int k = -2; k <= 2; ++k) n += Hash01((x / 40 + k + 512) % 13, y) * 0.2f;
                n = n * 0.75f + Hash01(x / 90, y + 900) * 0.25f;
            } else {
                n = Hash01(x, y) * 0.55f + Hash01(x / 2, y / 2 + 300) * 0.30f + Hash01(x / 7, y / 5 + 700) * 0.15f;
            }
            bool bright = n > 0.52f;
            float a = std::abs(n - 0.52f) * (streaked ? 0.75f : 0.62f);
            unsigned char c = bright ? 190 : 0;
            px[static_cast<size_t>(y * w + x)] = Color{c, c, static_cast<unsigned char>(bright ? 205 : 0), static_cast<unsigned char>(std::min(1.0f, a) * 255.0f)};
        }
    }
    Image img{px.data(), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Texture2D t = LoadTextureFromImage(img);
    SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    return t;
}

// Repeats a strip horizontally without relying on texture wrap modes (kept portable for GLES2).
void DrawScrollingStrip(const Texture2D& t, Rectangle area, float scroll_px, float tile_w, float src_y, float src_h, Color tint) {
    float x = area.x - Wrap(scroll_px, tile_w);
    for (; x < area.x + area.width; x += tile_w) {
        DrawTexturePro(t, Rectangle{0.0f, src_y, static_cast<float>(t.width), src_h}, Rectangle{x, area.y, tile_w + 0.5f, area.height}, Vector2{0.0f, 0.0f}, 0.0f, tint);
    }
}

}  // namespace

TrackRenderer::~TrackRenderer() {
    if (IsWindowReady()) UnloadTextures();
}

void TrackRenderer::UnloadTextures() {
    if (asphalt_.id != 0) UnloadTexture(asphalt_);
    if (asphalt_streak_.id != 0) UnloadTexture(asphalt_streak_);
    asphalt_ = Texture2D{};
    asphalt_streak_ = Texture2D{};
}

void TrackRenderer::EnsureTextures() {
    if (asphalt_.id != 0) return;
    asphalt_ = MakeAsphalt(false);
    asphalt_streak_ = MakeAsphalt(true);
}

void TrackRenderer::UpdateCamera(const DragRaceSession& session, float dt) {
    const VehicleSimState& p = session.Player();
    const float kmh = p.speed_mps * 3.6f;
    dt = std::clamp(dt, 0.0f, 0.05f);

    // Tight on the car at the line, pulling back as speed builds
    const float zoom_target = 1.0f - 0.20f * std::clamp(kmh / 280.0f, 0.0f, 1.0f);
    zoom_ += (zoom_target - zoom_) * std::min(1.0f, dt * 2.2f);

    // The car leaps towards the edge under hard acceleration and settles back when it eases off
    const float lead_target = std::clamp(p.accel_mps2 * 5.0f, -40.0f, 70.0f) + std::clamp(kmh * 0.16f, 0.0f, 46.0f);
    lead_ += (lead_target - lead_) * std::min(1.0f, dt * 3.4f);

    float energy = std::clamp((kmh - 90.0f) / 260.0f, 0.0f, 1.0f) * 1.6f;
    energy += p.wheel_slip_ratio * (session.Phase() == RacePhase::BURNOUT ? 1.6f : 2.4f);
    if (p.nitro_firing) energy += 1.8f;
    if (p.gear != last_gear_) shake_ = std::max(shake_, 5.0f);
    if (p.just_blew_engine) shake_ = 16.0f;
    last_gear_ = p.gear;
    shake_ += (std::min(energy, 4.5f) - shake_) * std::min(1.0f, dt * 7.0f);
    shake_t_ += dt;
}

void TrackRenderer::DrawBackdrop(const SceneView& v) {
    DrawRectangleGradientV(0, -20, v.w, static_cast<int>(kHorizonY * 0.62f) + 20, Color{5, 7, 18, 255}, Color{20, 20, 50, 255});
    DrawRectangleGradientV(0, static_cast<int>(kHorizonY * 0.62f), v.w, static_cast<int>(kHorizonY * 0.38f) + 2, Color{20, 20, 50, 255}, Color{74, 42, 76, 255});

    for (int i = 0; i < 90; ++i) {
        float x = Hash01(i, 11) * v.w;
        float y = Hash01(i, 23) * kHorizonY * 0.60f;
        float tw = 0.45f + 0.35f * std::sin(static_cast<float>(GetTime()) * (0.8f + Hash01(i, 5) * 2.0f) + i);
        DrawRectangle(static_cast<int>(x), static_cast<int>(y), (i % 9 == 0) ? 2 : 1, (i % 9 == 0) ? 2 : 1, Alpha(Color{214, 224, 255, 255}, tw * 0.75f));
    }

    BeginBlendMode(BLEND_ADDITIVE);
    DrawGlow(Vector2{v.w * 0.62f - v.cam_m * 0.25f, kHorizonY + 24.0f}, 620.0f, 170.0f, Color{255, 118, 60, 96});
    DrawGlow(Vector2{v.w * 0.18f - v.cam_m * 0.25f, kHorizonY + 24.0f}, 420.0f, 120.0f, Color{190, 60, 150, 70});
    EndBlendMode();

    // Two parallax layers of skyline
    struct Layer {
        float parallax;
        float step;
        float base;
        float range;
        Color col;
        float lit;
    };
    const Layer layers[2] = {{0.9f, 58.0f, 46.0f, 78.0f, Color{25, 23, 48, 255}, 0.20f}, {2.2f, 88.0f, 30.0f, 92.0f, Color{14, 15, 30, 255}, 0.34f}};
    for (int l = 0; l < 2; ++l) {
        const Layer& L = layers[l];
        float scroll = v.cam_m * L.parallax * 3.0f;
        int first = static_cast<int>(std::floor(scroll / L.step)) - 1;
        for (int i = first; i < first + static_cast<int>(v.w / L.step) + 4; ++i) {
            float x = i * L.step - scroll;
            float h = L.base + Hash01(i, 40 + l) * L.range;
            float bw = L.step * (0.74f + 0.30f * Hash01(i, 60 + l));
            DrawRectangleV(Vector2{x, kHorizonY - h}, Vector2{bw, h + 4.0f}, L.col);
            if (Hash01(i, 71) > 0.72f) DrawRectangleV(Vector2{x + bw * 0.45f, kHorizonY - h - 16.0f}, Vector2{2.0f, 16.0f}, L.col);
            const int cols = static_cast<int>(bw / 9.0f);
            const int rows = static_cast<int>(h / 11.0f);
            for (int r = 0; r < rows; ++r) {
                for (int c = 0; c < cols; ++c) {
                    unsigned int hs = Hash(i * 31 + c, r * 17 + l * 101);
                    if (static_cast<float>(hs & 0xFFu) / 255.0f > L.lit) continue;
                    Color wc = ((hs >> 8) & 3u) == 0u ? Color{140, 200, 255, 255} : Color{255, 205, 120, 255};
                    DrawRectangleV(Vector2{x + 4.0f + c * 9.0f, kHorizonY - h + 6.0f + r * 11.0f}, Vector2{4.0f, 5.0f}, Alpha(wc, l == 0 ? 0.38f : 0.62f));
                }
            }
        }
    }

    // Grandstands with a moving crowd and camera flashes
    const float stand_scroll = v.cam_m * 26.0f;
    const float stand_w = 760.0f;
    int first = static_cast<int>(std::floor(stand_scroll / stand_w)) - 1;
    const float t = static_cast<float>(GetTime());
    for (int i = first; i < first + 4; ++i) {
        if (Wrap(static_cast<float>(i), 5.0f) > 2.5f && i > 4) continue;
        float x = i * stand_w - stand_scroll;
        const float w = 560.0f;
        const float top = kHorizonY - 74.0f;
        DrawRectangleV(Vector2{x, top - 22.0f}, Vector2{w, 5.0f}, Color{42, 46, 62, 255});
        for (int p = 0; p < 6; ++p) DrawRectangleV(Vector2{x + 14.0f + p * 106.0f, top - 18.0f}, Vector2{3.0f, 92.0f}, Color{36, 40, 54, 255});
        DrawRectangleGradientV(static_cast<int>(x), static_cast<int>(top - 17), static_cast<int>(w), 92, Color{52, 50, 66, 255}, Color{24, 25, 36, 255});
        const bool blur = v.speed > 32.0f;
        for (int r = 0; r < 6; ++r) {
            float ry = top - 6.0f + r * 12.0f;
            if (blur) {
                DrawRectangleV(Vector2{x + 6.0f, ry}, Vector2{w - 12.0f, 5.0f}, Color{104, 92, 104, 120});
                continue;
            }
            for (int c = 0; c < 62; ++c) {
                unsigned int hs = Hash(c + i * 97, r + 7);
                if ((hs & 7u) < 1u) continue;
                static const Color kShirt[6] = {{190, 60, 60, 255}, {70, 110, 190, 255}, {214, 214, 220, 255}, {60, 62, 72, 255}, {216, 168, 60, 255}, {86, 150, 104, 255}};
                float bob = std::sin(t * (3.0f + (hs & 3u)) + static_cast<float>(hs & 63u)) * 1.0f;
                float px = x + 8.0f + c * 8.8f;
                DrawRectangleV(Vector2{px, ry + bob + 3.0f}, Vector2{5.0f, 7.0f}, Alpha(kShirt[(hs >> 5) % 6u], 0.58f));
                DrawRectangleV(Vector2{px + 1.0f, ry + bob}, Vector2{3.0f, 3.0f}, Color{196, 160, 134, 170});
            }
        }
        BeginBlendMode(BLEND_ADDITIVE);
        for (int f = 0; f < 5; ++f) {
            int slot = static_cast<int>(t * 3.0f) + f * 13 + i * 7;
            if (Hash01(slot, f) < 0.72f) continue;
            float k = 1.0f - Wrap(t * 3.0f, 1.0f);
            DrawGlow(Vector2{x + 20.0f + Hash01(slot, 3) * (w - 40.0f), top + Hash01(slot, 9) * 56.0f}, 16.0f * k + 3.0f, 16.0f * k + 3.0f, Color{235, 242, 255, 230});
        }
        EndBlendMode();
    }

    // Floodlight towers
    const float lamp_scroll = v.cam_m * 40.0f;
    const float lamp_gap = kLampSpacingM * 18.0f;
    first = static_cast<int>(std::floor(lamp_scroll / lamp_gap)) - 1;
    for (int i = first; i < first + 5; ++i) {
        float x = i * lamp_gap - lamp_scroll + 40.0f;
        const float top = 78.0f;
        DrawRectangleGradientV(static_cast<int>(x - 4), static_cast<int>(top), 8, static_cast<int>(kHorizonY - top), Color{74, 80, 98, 255}, Color{30, 33, 44, 255});
        DrawRectangleRounded(Rectangle{x - 46.0f, top - 26.0f, 92.0f, 30.0f}, 0.2f, 4, Color{38, 42, 54, 255});
        for (int c = 0; c < 4; ++c) {
            for (int r = 0; r < 2; ++r) DrawCircleV(Vector2{x - 33.0f + c * 22.0f, top - 18.0f + r * 13.0f}, 5.5f, Color{255, 252, 238, 255});
        }
        BeginBlendMode(BLEND_ADDITIVE);
        DrawGlow(Vector2{x, top - 11.0f}, 150.0f, 100.0f, Color{216, 228, 255, 150});
        DrawGlow(Vector2{x, top - 11.0f}, 66.0f, 36.0f, Color{255, 252, 240, 235});
        const Texture2D& beam = BeamTexture();
        DrawTexturePro(beam, Rectangle{0.0f, 0.0f, static_cast<float>(beam.width), static_cast<float>(beam.height)},
                       Rectangle{x, top - 6.0f, 420.0f, 470.0f}, Vector2{0.0f, 235.0f}, 90.0f, Color{206, 222, 255, 58});
        EndBlendMode();
    }
}

void TrackRenderer::DrawBarrier(const SceneView& v) {
    DrawRectangleGradientV(0, static_cast<int>(kWallTop), v.w, static_cast<int>(kWallH), Color{88, 93, 108, 255}, Color{40, 43, 52, 255});
    DrawRectangle(0, static_cast<int>(kWallTop), v.w, 3, Color{156, 164, 182, 255});

    static const char* kLabels[4] = {"APEX TURBO", "NITRO LABS", "DYNO PRO", "402 STREET"};
    static const Color kBoard[4] = {{214, 34, 46, 255}, {22, 104, 226, 255}, {232, 158, 22, 255}, {126, 38, 196, 255}};
    const float gap = 11.0f;
    int first = static_cast<int>(std::floor((v.cam_m - v.anchor_x / v.ppm) / gap)) - 1;
    for (int i = first; i < first + static_cast<int>(v.w / (gap * v.ppm)) + 4; ++i) {
        float x = v.X(i * gap);
        float w = 7.4f * v.ppm;
        int k = static_cast<int>(Wrap(static_cast<float>(i), 4.0f));
        Rectangle r{x, kWallTop + 7.0f, w, 32.0f};
        DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width), static_cast<int>(r.height),
                               kBoard[k], Color{static_cast<unsigned char>(kBoard[k].r * 0.55f), static_cast<unsigned char>(kBoard[k].g * 0.55f), static_cast<unsigned char>(kBoard[k].b * 0.55f), 255});
        const int fs = 26;
        const int tw = MeasureText(kLabels[k], fs);
        for (int rep = 0; rep < 2; ++rep) {
            DrawText(kLabels[k], static_cast<int>(x + w * (0.25f + 0.5f * rep) - tw * 0.5f), static_cast<int>(r.y + 3), fs, Color{250, 250, 255, 245});
        }
        BeginBlendMode(BLEND_ADDITIVE);
        DrawGlow(Vector2{x + w * 0.5f, kAsphaltTop + 8.0f}, w * 0.60f, 44.0f, Alpha(kBoard[k], 0.34f));
        EndBlendMode();
    }
    DrawRectangleGradientV(0, static_cast<int>(kAsphaltTop - 5), v.w, 12, Color{0, 0, 0, 150}, Color{0, 0, 0, 0});
}

void TrackRenderer::DrawAsphalt(const SceneView& v) {
    DrawRectangleGradientV(0, static_cast<int>(kAsphaltTop), v.w, static_cast<int>(v.h - kAsphaltTop) + 24, Color{42, 44, 54, 255}, Color{19, 20, 27, 255});

}

void TrackRenderer::DrawAsphaltDetail(const SceneView& v) {
    // Rubbered-in grooves of both lanes
    auto groove = [&](float cy, float half) {
        DrawRectangleGradientV(0, static_cast<int>(cy - half), v.w, static_cast<int>(half), Color{8, 8, 11, 0}, Color{8, 8, 11, 190});
        DrawRectangleGradientV(0, static_cast<int>(cy), v.w, static_cast<int>(half), Color{8, 8, 11, 190}, Color{8, 8, 11, 0});
    };
    groove(kOppGround - 3.0f, 17.0f);
    groove(kPlayerGround - 6.0f, 34.0f);

    // Grain close to standstill cross-fades into motion streaks at speed; nearer bands scroll faster
    const float fast = std::clamp((v.speed - 9.0f) / 26.0f, 0.0f, 1.0f);
    const int bands = 4;
    float y = kAsphaltTop;
    for (int b = 0; b < bands; ++b) {
        float bh = (v.h + 24.0f - kAsphaltTop) * (0.16f + 0.06f * b);
        float scale = 0.86f + 0.16f * b;
        Rectangle area{0.0f, y, static_cast<float>(v.w), bh};
        float scroll = v.cam_m * v.ppm * scale;
        if (fast < 0.99f) DrawScrollingStrip(asphalt_, area, scroll, 512.0f * scale, b * 32.0f, 32.0f, Color{255, 255, 255, static_cast<unsigned char>(120.0f * (1.0f - fast))});
        if (fast > 0.01f) DrawScrollingStrip(asphalt_streak_, area, scroll, 900.0f * scale, b * 32.0f, 32.0f, Color{255, 255, 255, static_cast<unsigned char>(165.0f * fast)});
        y += bh;
    }

    // Pools of light from the towers
    BeginBlendMode(BLEND_ADDITIVE);
    int first = static_cast<int>(std::floor((v.cam_m - v.anchor_x / v.ppm) / kLampSpacingM)) - 1;
    for (int i = first; i < first + static_cast<int>(v.w / (kLampSpacingM * v.ppm)) + 4; ++i) {
        float x = v.X(i * kLampSpacingM);
        DrawGlow(Vector2{x, kPlayerGround - 40.0f}, 9.5f * v.ppm, 190.0f, Color{150, 172, 214, 52});
        DrawGlow(Vector2{x, kPlayerGround + 6.0f}, 5.0f * v.ppm, 46.0f, Color{190, 208, 240, 46});
    }
    EndBlendMode();
}

void TrackRenderer::DrawMarkers(const SceneView& v, float target_m) {
    // Water box behind the line
    float a = v.X(-9.0f);
    float b = v.X(-3.8f);
    if (b > 0.0f && a < v.w) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawGlow(Vector2{(a + b) * 0.5f, kPlayerGround - 2.0f}, (b - a) * 0.72f, 30.0f, Color{96, 130, 180, 92});
        DrawGlow(Vector2{(a + b) * 0.5f, kOppGround - 1.0f}, (b - a) * 0.66f, 14.0f, Color{96, 130, 180, 80});
        EndBlendMode();
    }

    const float gap = 4.0f;
    int first = static_cast<int>(std::floor((v.cam_m - v.anchor_x / v.ppm) / gap)) - 1;
    const float stretch = std::clamp(v.speed / 60.0f, 0.0f, 1.0f);
    for (int i = first; i < first + static_cast<int>(v.w / (gap * v.ppm)) + 4; ++i) {
        float x = v.X(i * gap);
        DrawRectangleV(Vector2{x, kDividerY}, Vector2{(1.9f + 1.7f * stretch) * v.ppm, 5.0f}, Color{238, 196, 62, static_cast<unsigned char>(225 - 95 * stretch)});
    }
    DrawRectangle(0, static_cast<int>(kAsphaltTop + 14), v.w, 3, Color{226, 230, 238, 120});
    DrawRectangle(0, static_cast<int>(kPlayerGround + 46), v.w, 6, Color{226, 230, 238, 165});

    struct Marker {
        float m;
        const char* label;
    };
    const Marker marks[] = {{0.0f, "PARTIDA"}, {18.288f, "60 PÉS"}, {100.0f, "100 M"}, {201.168f, "1/8 MILHA"}, {304.8f, "1000 PÉS"}, {402.336f, "1/4 MILHA"}, {600.0f, "600 M"}, {804.672f, "1/2 MILHA"}, {1000.0f, "1000 M"}, {1207.0f, "3/4 MILHA"}, {1400.0f, "1400 M"}, {1609.344f, "1 MILHA"}};
    for (const Marker& mk : marks) {
        if (mk.m > target_m + 5.0f) continue;
        float x = v.X(mk.m + 3.65f);
        if (x < -260.0f || x > v.w + 260.0f) continue;
        const bool finish = std::abs(mk.m - target_m) < 5.0f;
        const float y0 = kAsphaltTop + 4.0f;
        const float y1 = kPlayerGround + 46.0f;
        const float slant = 26.0f;
        if (finish) {
            for (int r = 0; r < 16; ++r) {
                for (int c = 0; c < 4; ++c) {
                    float t0 = r / 16.0f;
                    float px = x - slant * t0 + c * 13.0f;
                    DrawRectangleV(Vector2{px, y0 + (y1 - y0) * t0}, Vector2{13.0f, (y1 - y0) / 16.0f + 1.0f}, ((r + c) % 2 == 0) ? Color{240, 242, 248, 235} : Color{14, 14, 18, 235});
                }
            }
        } else {
            for (int r = 0; r < 16; ++r) {
                float t0 = r / 16.0f;
                DrawRectangleV(Vector2{x - slant * t0, y0 + (y1 - y0) * t0}, Vector2{6.0f, (y1 - y0) / 16.0f + 1.0f}, Color{236, 240, 248, 200});
            }
        }
        // Overhead gantry with an illuminated sign
        const float gx = x + 8.0f;
        DrawRectangleV(Vector2{gx - 3.0f, 196.0f}, Vector2{7.0f, kAsphaltTop - 192.0f}, Color{66, 72, 88, 255});
        const int fs = finish ? 30 : 24;
        const int tw = MeasureText(mk.label, fs);
        Rectangle sign{gx - tw * 0.5f - 18.0f, 176.0f, tw + 36.0f, fs + 16.0f};
        DrawRectangleRounded(sign, 0.18f, 6, finish ? Color{206, 28, 40, 255} : Color{16, 20, 32, 255});
        DrawRectangleRoundedLinesEx(sign, 0.18f, 6, 2.0f, finish ? RAYWHITE : Color{250, 196, 60, 255});
        DrawText(mk.label, static_cast<int>(sign.x + 18), static_cast<int>(sign.y + 8), fs, finish ? RAYWHITE : Color{255, 206, 74, 255});
        BeginBlendMode(BLEND_ADDITIVE);
        DrawGlow(Vector2{gx, sign.y + sign.height * 0.5f}, sign.width * 0.9f, 54.0f, finish ? Color{255, 60, 60, 80} : Color{255, 190, 70, 54});
        EndBlendMode();
    }
}

void TrackRenderer::DrawForeground(const SceneView& v) {
    // Near-side kerb and marker posts racing past the camera
    const float y = kPlayerGround + 72.0f;
    DrawRectangleGradientV(0, static_cast<int>(y), v.w, static_cast<int>(v.h - y) + 24, Color{16, 18, 25, 255}, Color{7, 8, 12, 255});
    DrawRectangle(0, static_cast<int>(y), v.w, 2, Color{70, 78, 96, 255});
    const float gap = 6.0f;
    const float ppm = v.ppm * 1.55f;
    const float smear = 1.0f + std::clamp(v.speed / 12.0f, 0.0f, 7.0f);
    int first = static_cast<int>(std::floor(v.cam_m / gap)) - 2;
    for (int i = first; i < first + static_cast<int>(v.w / (gap * ppm)) + 5; ++i) {
        float x = v.anchor_x + (i * gap - v.cam_m) * ppm;
        float w = 8.0f * smear;
        unsigned char a = static_cast<unsigned char>(235.0f / std::sqrt(smear));
        DrawRectangleV(Vector2{x - w * 0.5f, y - 12.0f}, Vector2{w, 14.0f}, (i % 2 == 0) ? Color{226, 46, 50, a} : Color{236, 238, 244, a});
    }
}

void TrackRenderer::DrawChristmasTreeOnTrack(float x, float ground_y, int step, bool red_light) {
    if (x < -140.0f || x > 1460.0f) return;
    const float top = ground_y - 236.0f;
    DrawGlow(Vector2{x, ground_y}, 40.0f, 9.0f, Color{0, 0, 0, 210});
    DrawRectangleGradientH(static_cast<int>(x - 4), static_cast<int>(top + 172), 8, 64, Color{98, 104, 122, 255}, Color{42, 46, 58, 255});
    Rectangle box{x - 29.0f, top, 58.0f, 180.0f};
    DrawRectangleRounded(box, 0.16f, 6, Color{16, 18, 25, 255});
    DrawRectangleRoundedLinesEx(box, 0.16f, 6, 2.0f, Color{104, 112, 132, 255});

    struct Glow {
        Vector2 c;
        Color col;
        float r;
    };
    std::vector<Glow> glows;
    auto lamp = [&](float y, bool lit, Color on, float r) {
        for (float dx : {-13.0f, 13.0f}) {
            Vector2 c{x + dx, y};
            DrawCircleV(c, r + 1.5f, Color{6, 7, 9, 255});
            DrawCircleV(c, r, lit ? on : Color{static_cast<unsigned char>(on.r / 6 + 10), static_cast<unsigned char>(on.g / 6 + 10), static_cast<unsigned char>(on.b / 6 + 10), 255});
            if (lit) glows.push_back(Glow{c, on, r});
            else DrawCircleV(Vector2{c.x - r * 0.3f, c.y - r * 0.35f}, r * 0.22f, Color{255, 255, 255, 40});
        }
    };
    const Color amber{255, 172, 24, 255};
    lamp(top + 14.0f, step >= 0, Color{255, 236, 176, 255}, 5.0f);
    lamp(top + 30.0f, step >= 1, Color{255, 236, 176, 255}, 5.0f);
    lamp(top + 55.0f, step == 2, amber, 10.0f);
    lamp(top + 81.0f, step == 3, amber, 10.0f);
    lamp(top + 107.0f, step == 4, amber, 10.0f);
    lamp(top + 133.0f, step == 5 && !red_light, Color{40, 255, 96, 255}, 10.0f);
    lamp(top + 159.0f, step == 6 || red_light, Color{255, 34, 38, 255}, 10.0f);
    BeginBlendMode(BLEND_ADDITIVE);
    for (const Glow& g : glows) {
        DrawGlow(g.c, g.r * 5.0f, g.r * 5.0f, Alpha(g.col, 0.55f));
        DrawGlow(g.c, g.r * 0.9f, g.r * 0.9f, Color{255, 255, 255, 190});
        DrawGlow(Vector2{g.c.x, ground_y + 18.0f}, g.r * 6.0f, 22.0f, Alpha(g.col, 0.20f));
    }
    EndBlendMode();
}

void TrackRenderer::DrawDragStripScene(const GameDatabase& db,
                                       const DragRaceSession& session,
                                       const OwnedCar& player_car,
                                       const OwnedCar* opponent_car,
                                       CarRenderer& car_renderer,
                                       ParticleSystem& particles,
                                       float dt,
                                       int screen_w,
                                       int screen_h) {
    EnsureTextures();
    UpdateCamera(session, dt);
    const VehicleSimState& p_st = session.Player();

    SceneView v;
    v.w = screen_w;
    v.h = screen_h;
    v.cam_m = p_st.position_m;
    v.speed = p_st.speed_mps;
    v.ppm = 106.0f * zoom_;
    v.anchor_x = 190.0f + lead_;

    Camera2D cam{};
    cam.zoom = 1.0f + 0.012f;
    cam.target = Vector2{screen_w * 0.5f, screen_h * 0.5f};
    cam.offset = Vector2{screen_w * 0.5f + std::sin(shake_t_ * 71.0f) * shake_, screen_h * 0.5f + std::sin(shake_t_ * 93.0f + 1.3f) * shake_ * 0.75f};
    BeginMode2D(cam);

    DrawBackdrop(v);
    DrawBarrier(v);
    DrawAsphalt(v);

    auto sweep_at = [&](float world_m) { return Wrap(world_m, kLampSpacingM) / kLampSpacingM; };
    auto make_pose = [&](const VehicleSimState& st, float ppm, float x, float ground) {
        CarRenderPose pose;
        pose.px_per_meter = ppm;
        pose.rear_bumper_screen_x = x;
        pose.ground_screen_y = ground;
        pose.wheel_rotation_rad = st.wheel_rotation_rad;
        pose.wheel_speed_rad = st.driven_wheel_omega;
        pose.chassis_pitch_deg = st.chassis_pitch_deg;
        pose.wheel_slip = st.wheel_slip_ratio;
        pose.braking = (st.accel_mps2 < -2.0f && st.speed_mps > 1.0f) || (session.Phase() == RacePhase::BURNOUT && st.wheel_slip_ratio > 0.2f);
        pose.ambient = 0.90f;
        pose.light_sweep = 1.0f - sweep_at(st.position_m);
        return pose;
    };

    const bool has_opp = session.HasOpponent() && opponent_car != nullptr;
    CarRenderPose player_pose = make_pose(p_st, v.ppm, v.anchor_x, kPlayerGround);
    CarRenderPose opp_pose;
    const float opp_scale = 0.80f;
    if (has_opp) {
        const VehicleSimState& o = session.Opponent();
        opp_pose = make_pose(o, v.ppm * opp_scale, v.X(o.position_m) + 0.35f * v.ppm, kOppGround);
        opp_pose.ambient = 0.80f;
    }
    const bool opp_visible = has_opp && opp_pose.rear_bumper_screen_x > -700.0f && opp_pose.rear_bumper_screen_x < screen_w + 200.0f;

    // Mirror images on the sealed surface, then a translucent coat of asphalt over them
    if (opp_visible) {
        CarRenderPose m = opp_pose;
        m.reflection = true;
        car_renderer.DrawCar(db, *opponent_car, m);
        DrawRectangleGradientV(0, static_cast<int>(kOppGround), screen_w, static_cast<int>(kPlayerGround - kOppGround), Color{34, 36, 45, 196}, Color{31, 32, 41, 255});
    }
    CarRenderPose mirror = player_pose;
    mirror.reflection = true;
    car_renderer.DrawCar(db, player_car, mirror);
    DrawRectangleGradientV(0, static_cast<int>(kPlayerGround), screen_w, screen_h + 24 - static_cast<int>(kPlayerGround), Color{26, 27, 35, 186}, Color{20, 21, 28, 255});
    DrawAsphaltDetail(v);
    DrawMarkers(v, session.TargetDistanceM());

    auto to_world = [&](float sx) { return v.cam_m + (sx - v.anchor_x) / v.ppm; };
    auto emit = [&](const VehicleSimState& st, const CarRenderAnchors& a, bool is_player) {
        if (st.wheel_slip_ratio > 0.12f) particles.EmitTireSmoke(to_world(a.driven_tire_contact.x), a.driven_tire_contact.y, st.wheel_slip_ratio, st.speed_mps);
        if (st.nitro_firing) particles.EmitExhaustFlame(to_world(a.exhaust_screen_pos.x), a.exhaust_screen_pos.y, a.exhaust_dir, true, st.speed_mps);
        else if (st.backfire_intensity * st.exhaust_flame > 0.30f) particles.EmitExhaustFlame(to_world(a.exhaust_screen_pos.x), a.exhaust_screen_pos.y, a.exhaust_dir, false, st.speed_mps);
        if (is_player && st.engine_blown) particles.EmitEngineBlow(to_world(a.engine_bay_pos.x), a.engine_bay_pos.y, st.speed_mps, st.just_blew_engine);
    };

    if (opp_visible) {
        CarRenderAnchors a = car_renderer.DrawCar(db, *opponent_car, opp_pose);
        emit(session.Opponent(), a, false);
        particles.Draw(v.cam_m, v.ppm, v.anchor_x, -1.0e6f, kOppGround + 40.0f);
    }

    DrawChristmasTreeOnTrack(v.X(4.75f), kDividerY + 26.0f, session.TreeLightStep(), session.PlayerRedLight());

    CarRenderAnchors pa = car_renderer.DrawCar(db, player_car, player_pose);
    emit(p_st, pa, true);
    particles.Draw(v.cam_m, v.ppm, v.anchor_x, kOppGround + 40.0f, 1.0e6f);

    DrawForeground(v);

    // Air streaks and a darkened rim of the frame at speed
    const float kmh = p_st.speed_mps * 3.6f;
    const float rush = std::clamp((kmh - 140.0f) / 180.0f, 0.0f, 1.0f) + (p_st.nitro_firing ? 0.35f : 0.0f);
    if (rush > 0.01f) {
        for (int s = 0; s < 26; ++s) {
            float lane = Hash01(s, 77);
            float sx = screen_w + 300.0f - Wrap(v.cam_m * v.ppm * (1.3f + lane) + s * 173.0f, screen_w + 700.0f);
            float sy = 70.0f + Hash01(s, 91) * (screen_h - 150.0f);
            float l = 110.0f + 240.0f * rush;
            DrawRectangleGradientH(static_cast<int>(sx), static_cast<int>(sy), static_cast<int>(l), (s % 3 == 0) ? 2 : 1,
                                   Color{215, 228, 255, 0}, Color{215, 228, 255, static_cast<unsigned char>(std::min(1.0f, rush) * 85.0f)});
        }
    }
    EndMode2D();

    const unsigned char vig = static_cast<unsigned char>(90.0f + 80.0f * std::min(1.0f, rush));
    DrawRectangleGradientH(0, 0, 170, screen_h, Color{0, 0, 0, vig}, Color{0, 0, 0, 0});
    DrawRectangleGradientH(screen_w - 170, 0, 170, screen_h, Color{0, 0, 0, 0}, Color{0, 0, 0, vig});
    DrawRectangleGradientV(0, 0, screen_w, 90, Color{0, 0, 0, 120}, Color{0, 0, 0, 0});
    if (p_st.nitro_firing) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawGlow(Vector2{0.0f, screen_h * 0.72f}, 420.0f, 460.0f, Color{40, 120, 255, 70});
        EndBlendMode();
    }
}

void TrackRenderer::DrawGarageShowroom(int screen_w, int screen_h, bool is_dyno_room, float dyno_roller_rot) {
    EnsureTextures();
    const int floor_y = static_cast<int>(screen_h * 0.60f);

    // Back wall: dark cladding, ribs and a coloured light strip
    DrawRectangleGradientV(0, 0, screen_w, floor_y, Color{17, 19, 28, 255}, Color{38, 42, 58, 255});
    for (int i = 0; i < 22; ++i) {
        int x = i * 60;
        DrawRectangle(x, 54, 1, floor_y - 54, Color{255, 255, 255, 10});
        DrawRectangle(x + 1, 54, 2, floor_y - 54, Color{0, 0, 0, 70});
    }
    const Color accent = is_dyno_room ? Color{255, 96, 34, 255} : Color{34, 132, 255, 255};
    DrawRectangle(0, floor_y - 92, screen_w, 3, accent);
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < 6; ++i) DrawGlow(Vector2{i * 250.0f, floor_y - 91.0f}, 240.0f, 60.0f, Alpha(accent, 0.22f));
    EndBlendMode();

    // Tool chest, wheel rack and stacked tyres
    const Rectangle chest{34.0f, floor_y - 104.0f, 132.0f, 104.0f};
    DrawRectangleRounded(chest, 0.06f, 4, Color{150, 24, 32, 255});
    for (int d = 0; d < 5; ++d) {
        DrawRectangleV(Vector2{chest.x + 7.0f, chest.y + 10.0f + d * 18.0f}, Vector2{chest.width - 14.0f, 14.0f}, Color{182, 34, 42, 255});
        DrawRectangleV(Vector2{chest.x + 38.0f, chest.y + 14.0f + d * 18.0f}, Vector2{chest.width - 76.0f, 3.0f}, Color{226, 230, 238, 220});
    }
    const int kRack[4] = {ArtRimForCar(16), ArtRimForCar(36), ArtRimForCar(33), ArtRimForCar(51)};
    for (int i = 0; i < 4 && HasWheelAtlas(); ++i) {
        CarRenderer::DrawWheelShowcase(Vector2{232.0f + i * 66.0f, floor_y - 176.0f}, 27.0f, 0.71f, kRack[i], Color{225, 225, 225, 0}, Color{70, 74, 84, 255}, 0.3f, false);
    }
    DrawRectangle(196, floor_y - 147, 268, 5, Color{74, 80, 98, 255});
    for (int c = 0; c < 2; ++c) {
        for (int k = 0; k < 4; ++k) {
            Rectangle t{610.0f + c * 66.0f, floor_y - 23.0f - k * 23.0f, 60.0f, 22.0f};
            DrawRectangleRounded(t, 0.55f, 6, Color{18, 19, 23, 255});
            DrawRectangleRounded(Rectangle{t.x + 4.0f, t.y + 8.0f, t.width - 8.0f, 2.0f}, 1.0f, 2, Color{46, 49, 58, 255});
        }
    }

    // Polished floor
    DrawRectangleGradientV(0, floor_y, screen_w, screen_h - floor_y, Color{44, 48, 62, 255}, Color{17, 18, 25, 255});
    DrawRectangleGradientV(0, floor_y, screen_w, 14, Color{0, 0, 0, 130}, Color{0, 0, 0, 0});

    // Overhead softboxes: lamp, haze and their reflection
    for (int i = 0; i < 3; ++i) {
        float lx = 70.0f + i * 215.0f;
        DrawRectangleRounded(Rectangle{lx, 60.0f, 176.0f, 9.0f}, 1.0f, 4, Color{250, 252, 255, 255});
        BeginBlendMode(BLEND_ADDITIVE);
        DrawGlow(Vector2{lx + 88.0f, 64.0f}, 170.0f, 52.0f, Color{190, 212, 255, 120});
        const Texture2D& beam = BeamTexture();
        DrawTexturePro(beam, Rectangle{0.0f, 0.0f, static_cast<float>(beam.width), static_cast<float>(beam.height)},
                       Rectangle{lx + 88.0f, 66.0f, 430.0f, 470.0f}, Vector2{0.0f, 235.0f}, 90.0f, Color{190, 212, 255, 44});
        DrawGlow(Vector2{lx + 88.0f, floor_y + 62.0f}, 150.0f, 46.0f, Color{170, 196, 245, 60});
        EndBlendMode();
    }

    if (is_dyno_room) {
        const float y = screen_h * 0.66f;
        DrawRectangleRounded(Rectangle{70.0f, y - 5.0f, 610.0f, 34.0f}, 0.2f, 4, Color{20, 22, 29, 255});
        for (int i = 0; i < 31; ++i) {
            DrawTriangle(Vector2{72.0f + i * 19.6f, y + 28.0f}, Vector2{82.0f + i * 19.6f, y + 28.0f}, Vector2{88.0f + i * 19.6f, y + 20.0f}, Color{240, 184, 30, 255});
        }
        for (float rx : {196.0f, 246.0f, 466.0f, 516.0f}) {
            DrawCircleV(Vector2{rx, y + 12.0f}, 16.0f, Color{118, 126, 140, 255});
            DrawCircleV(Vector2{rx, y + 12.0f}, 13.0f, Color{160, 168, 182, 255});
            for (int k = 0; k < 3; ++k) {
                float a = dyno_roller_rot + k * 1.0472f;
                DrawLineEx(Vector2{rx - std::cos(a) * 12.0f, y + 12.0f - std::sin(a) * 12.0f}, Vector2{rx + std::cos(a) * 12.0f, y + 12.0f + std::sin(a) * 12.0f}, 2.0f, Color{74, 80, 92, 255});
            }
        }
    }
}

}  // namespace drag
