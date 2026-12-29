#include "title_screen.h"
#include "../core/ota_updater.h"
#include "../render/car_renderer.h"
#include "../render/fx_textures.h"
#include "ui_text.h"
#include "ui_tiles.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace drag {

namespace {

constexpr float kDeafSec = 0.35f;       // the press that opened the game does not close this page
constexpr float kTreeSec = 4.2f;        // three ambers, the green, and again

float Hash(int i, int salt) {
    const float v = std::sin(static_cast<float>(i) * 12.9898f + static_cast<float>(salt) * 78.233f) * 43758.547f;
    return v - std::floor(v);
}

float Ease(float t) {
    const float k = 1.0f - std::clamp(t, 0.0f, 1.0f);
    return 1.0f - k * k * k;
}

Texture2D Load(const char* path) {
    const Image img = FindSpriteImage(path);
    if (img.data == nullptr) return Texture2D{};
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    return t;
}

bool AnythingPressed(const InputState& in) {
    // The keys that change the window belong to it
    bool key = false;
    for (int k = GetKeyPressed(); k != 0; k = GetKeyPressed()) key = key || (k != KEY_F3 && k != KEY_F11 && k != KEY_LEFT_ALT && k != KEY_RIGHT_ALT && k != KEY_LEFT_SUPER && !(k == KEY_ENTER && !EnterPressed()));
    return key || in.confirm || in.cancel || in.pause_pressed || in.minus_pressed || in.x_pressed || in.y_pressed || in.tab_prev || in.tab_next || in.subtab_prev || in.subtab_next || in.nav_up ||
           in.nav_down || in.nav_left || in.nav_right || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

}  // namespace

void TitleScreen::Close() {
    if (IsWindowReady()) {
        if (scene_.id != 0) UnloadTexture(scene_);
        if (logo_.id != 0) UnloadTexture(logo_);
    }
    scene_ = logo_ = Texture2D{};
    open_ = tried_ = false;
    shown_sec_ = 0.0f;
}

bool TitleScreen::Draw(const InputState& in, float dt) {
    if (!tried_) {
        tried_ = true;
        scene_ = Load("assets/scenery/entrada.png");
        logo_ = Load("assets/logo.png");
    }
    shown_sec_ += std::min(dt, 0.05f);
    const float t = shown_sec_;
    const float w = Video::Width(), h = static_cast<float>(Video::kPointsH);

    // The painting covers the screen, a little larger than it and never still. A wider screen loses some of the sky first
    const float grow = 1.035f + 0.015f * std::sin(t * 0.21f);
    const float pw = std::max(w, h * 16.0f / 9.0f) * grow, ph = pw * 9.0f / 16.0f;
    const float px = (w - pw) * (0.5f + 0.35f * std::sin(t * 0.13f)), py = (h - ph) * 0.62f;
    const auto at = [&](float x, float y) { return Vector2{px + pw * x, py + ph * y}; };
    const float unit = pw / 1280.0f;
    DrawRectangleRec(Rectangle{0.0f, 0.0f, w, h}, Color{8, 12, 22, 255});
    if (scene_.id != 0) DrawTexturePro(scene_, Rectangle{0.0f, 0.0f, static_cast<float>(scene_.width), static_cast<float>(scene_.height)}, Rectangle{px, py, pw, ph}, Vector2{0.0f, 0.0f}, 0.0f, WHITE);

    // The tree counts down: the green painted on it stays in the dark until its turn
    const float beat = std::fmod(t, kTreeSec);
    const int lit = beat < 0.9f ? -1 : (beat < 1.4f ? 0 : (beat < 1.9f ? 1 : (beat < 2.4f ? 2 : 3)));
    constexpr std::array<float, 4> kRows = {0.4045f, 0.4360f, 0.4680f, 0.4990f};
    constexpr std::array<float, 3> kBulbs = {0.4790f, 0.4992f, 0.5205f};
    if (lit != 3) {
        for (const float x : kBulbs) DrawGlow(at(x, kRows[3]), 13.0f * unit, 14.0f * unit, Color{4, 20, 14, 225});
    }
    // Smoke rolls away from the tyres, and some of it crosses in front
    for (int i = 0; i < 26; ++i) {
        const bool front = i < 8;
        const float life = std::fmod(Hash(i, 1) + t * (0.045f + 0.05f * Hash(i, 2)), 1.0f);
        const Vector2 from = front ? at(-0.05f + 0.30f * Hash(i, 3), 0.94f) : at(0.80f + 0.14f * Hash(i, 3), 0.70f + 0.08f * Hash(i, 4));
        const float size = (front ? 90.0f + 130.0f * life : 40.0f + 150.0f * life) * unit;
        const Vector2 c{from.x + (front ? 150.0f : 230.0f) * life * unit, from.y - (front ? 40.0f : 190.0f) * life * unit};
        const float seen = std::sin(life * PI);
        DrawGlow(c, size * 1.25f, size * 0.85f, front ? look::Faint(Color{150, 160, 178, 42}, seen) : look::Faint(Color{206, 208, 214, 50}, seen));
    }

    BeginBlendMode(BLEND_ADDITIVE);
    if (lit == 3) {
        const float flash = std::exp(-(beat - 2.4f) * 2.2f);
        for (const float x : kBulbs) DrawGlow(at(x, kRows[3]), 30.0f * unit, 30.0f * unit, Color{70, 255, 130, static_cast<unsigned char>(90.0f + 150.0f * flash)});
        DrawGlow(at(0.49f, 0.80f), 260.0f * unit, 90.0f * unit, Color{40, 220, 110, static_cast<unsigned char>(20.0f + 60.0f * flash)});
    } else if (lit >= 0) {
        for (const float x : kBulbs) DrawGlow(at(x, kRows[static_cast<size_t>(lit)]), 28.0f * unit, 28.0f * unit, Color{255, 190, 60, 220});
    }
    // Flames at the pipes and behind the blue car, stronger with the green
    const float push = lit == 3 ? 1.0f : 0.55f;
    const auto flame = [&](float x, float y, float size, int seed) {
        const float k = push * (0.55f + 0.45f * std::sin(t * 31.0f + static_cast<float>(seed)) * std::sin(t * 19.0f + static_cast<float>(seed) * 2.0f));
        const Vector2 c = at(x, y);
        DrawGlow(Vector2{c.x + size * 0.35f * unit, c.y}, size * unit * (0.8f + 0.4f * k), size * 0.45f * unit, Color{255, 120, 30, static_cast<unsigned char>(150.0f * std::max(0.0f, k))});
        DrawGlow(c, size * 0.35f * unit, size * 0.24f * unit, Color{255, 226, 150, static_cast<unsigned char>(200.0f * std::max(0.0f, k))});
    };
    flame(0.2880f, 0.6590f, 34.0f, 1);
    flame(0.6910f, 0.7640f, 44.0f, 2);
    flame(0.9250f, 0.6850f, 95.0f, 3);
    // The lamps of the grandstand hum
    DrawGlow(at(0.6630f, 0.2620f), 95.0f * unit, 70.0f * unit, Color{220, 226, 200, static_cast<unsigned char>(34.0f + 12.0f * std::sin(t * 2.3f))});
    DrawGlow(at(0.9800f, 0.1660f), 130.0f * unit, 95.0f * unit, Color{220, 226, 200, static_cast<unsigned char>(36.0f + 12.0f * std::sin(t * 1.9f + 1.0f))});
    // Sparks
    for (int i = 0; i < 46; ++i) {
        const float life = std::fmod(Hash(i, 11) + t * (0.16f + 0.22f * Hash(i, 12)), 1.0f);
        const bool blue_car = i % 3 != 0;
        const Vector2 from = blue_car ? at(0.86f + 0.07f * Hash(i, 13), 0.76f) : at(0.40f + 0.04f * Hash(i, 13), 0.69f);
        const Vector2 p{from.x + (60.0f + 330.0f * Hash(i, 14)) * life * unit + std::sin(t * 3.0f + static_cast<float>(i)) * 5.0f * unit, from.y - (60.0f + 420.0f * Hash(i, 15)) * life * unit};
        const Color c = look::Faint(Color{255, 170, 70, 235}, std::sin(life * PI));
        DrawLineEx(p, Vector2{p.x - 6.0f * unit, p.y + 5.0f * unit}, 1.6f * unit, c);
        DrawGlow(p, 6.0f * unit, 6.0f * unit, look::Faint(c, 0.5f));
    }
    EndBlendMode();

    // The name, on the dark side of the sky
    DrawRectangleGradientV(0, 0, static_cast<int>(w), 230, Color{4, 7, 14, 120}, Color{4, 7, 14, 0});
    if (logo_.id != 0) {
        const float in_place = Ease((t - 0.25f) / 0.7f);
        const float lw = 560.0f, lh = lw * static_cast<float>(logo_.height) / static_cast<float>(logo_.width);
        const Rectangle r{w * 0.028f - (1.0f - in_place) * 260.0f, 16.0f, lw, lh};
        // Light behind it: its letters are as dark as the sky
        DrawGlow(Vector2{r.x + lw * 0.5f, r.y + lh * 0.55f}, lw * 0.62f, lh * 0.72f, look::Faint(Color{74, 122, 196, 92}, in_place * (0.86f + 0.14f * std::sin(t * 1.7f))));
        DrawTexturePro(logo_, Rectangle{0.0f, 0.0f, static_cast<float>(logo_.width), static_cast<float>(logo_.height)}, r, Vector2{0.0f, 0.0f}, 0.0f, look::Faint(WHITE, in_place));
    }

    // Concept B Kinetic Street CTA blade at bottom
    DrawRectangleGradientV(0, static_cast<int>(h) - 180, static_cast<int>(w), 180, Color{7, 8, 11, 0}, Color{7, 8, 11, 228});
    const float ask = Ease((t - 0.8f) / 0.5f);
    const float pulse = 0.84f + 0.16f * std::sin(t * 3.8f);
#if defined(__SWITCH__) || defined(__ANDROID__)
    const bool keys = false;
#else
    const bool keys = !in.using_gamepad;
#endif
    const char* const text = in.using_touch ? "TOCA NO ECRÃ PARA COMEÇAR  »" : (keys ? "CARREGA NUMA TECLA PARA COMEÇAR  »" : "CARREGA NUM BOTÃO PARA COMEÇAR  »");
    const float bw = std::min(w - 160.0f, std::max(460.0f, look::DisplayTextWidth(text, 28) + 86.0f));
    const Rectangle cta{w * 0.5f - bw * 0.5f, h - 102.0f, bw, 52.0f};
    if (ask > 0.02f) {
        look::SkewBlade(cta, 15.0f, look::Faint(look::kVolt, ask * pulse), look::Faint(look::kInk, ask), 1.6f, look::Faint(look::kCrimson, ask));
        look::DisplayCentered(text, cta.x + cta.width * 0.5f, cta.y + 11.0f, 28, cta.width - 42.0f, look::Faint(look::kInk, ask), false);
    }
    const Rectangle vtag{24.0f, h - 42.0f, 84.0f, 26.0f};
    look::SkewBlade(vtag, 8.0f, Color{10, 11, 15, 220}, Color{255, 255, 255, 130}, 1.1f);
    look::DisplayCentered(OtaUpdater::kAppVersion, vtag.x + vtag.width * 0.5f, vtag.y + 4.0f, 16, vtag.width - 12.0f, look::kVolt, false);
    look::SlashTicks(vtag.x + vtag.width + 8.0f, vtag.y + 8.0f, 10.0f, 4, Color{255, 255, 255, 135});

    return t > kDeafSec && AnythingPressed(in);
}

}  // namespace drag
