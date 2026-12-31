#include "track_renderer.h"
#include "wheel_art.h"
#include "fx_textures.h"
#include "../core/video.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace drag {

namespace {

// Vertical layout of the race scene (1280x720 virtual screen)
constexpr float kHorizonY = 326.0f;
constexpr float kAsphaltTop = 364.0f;
constexpr float kPxPerM = 106.0f;    // at the line, before the camera pulls back
constexpr float kOppGround = kAsphaltTop + 72.0f;
constexpr float kDividerY = kAsphaltTop + 92.0f;
constexpr float kPlayerGround = kAsphaltTop + 206.0f;
constexpr float kLampSpacingM = 26.0f;
constexpr float kRubberStep = 0.25f;     // metres of each piece of rubber
constexpr float kRubberFrom = -14.0f;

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

Color Lit(Color c, float k) {
    auto up = [k](unsigned char v) { return static_cast<unsigned char>(std::clamp(static_cast<float>(v) * k, 0.0f, 255.0f)); };
    return Color{up(c.r), up(c.g), up(c.b), c.a};
}

// Repeats a strip horizontally without relying on texture wrap modes (kept portable for GLES2).
void DrawScrollingStrip(const Texture2D& t, Rectangle area, float scroll_px, float tile_w, float src_y, float src_h, Color tint) {
    float x = area.x - Wrap(scroll_px, tile_w);
    for (; x < area.x + area.width; x += tile_w) {
        DrawTexturePro(t, Rectangle{0.0f, src_y + 1.0f, static_cast<float>(t.width), src_h - 2.0f}, Rectangle{x, area.y, tile_w + 0.5f, area.height}, Vector2{0.0f, 0.0f}, 0.0f, tint);
    }
}

}  // namespace

int TrackRenderer::garage_theme_ = 0;

TrackRenderer::~TrackRenderer() {
    if (IsWindowReady()) UnloadTextures();
}

void TrackRenderer::UnloadTextures() {
    if (ghost_picture_.id != 0) {
        UnloadRenderTexture(ghost_picture_);
        ghost_picture_ = RenderTexture2D{};
    }
    for (Texture2D& room : rooms_) {
        if (room.id != 0) UnloadTexture(room);
        room = Texture2D{};
    }
    rooms_tried_.fill(false);
    CarRenderer::SetShowroom(nullptr);
    if (asphalt_.id != 0) UnloadTexture(asphalt_);
    asphalt_ = Texture2D{};
    asphalt_tried_ = false;
}

void TrackRenderer::EnsureTextures() {
    if (asphalt_tried_) return;
    asphalt_tried_ = true;
    Image img = FindSpriteImage("assets/scenery/asfalto.png");
    if (img.data == nullptr) return;
    asphalt_ = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(asphalt_, TEXTURE_FILTER_BILINEAR);
}

void TrackRenderer::NewRun() {
    for (std::vector<float>& lane : rubber_) lane.clear();
    rubber_last_ = {};
    zoom_ = 1.0f;
    lead_ = shake_ = punch_ = 0.0f;
    last_gear_ = 1;
    prev_nitro_ = false;
    solo_finish_flashed_ = false;
    view_ = CamView::SIDE;
    held_ = false;
    photo_flash_ = 0.0f;
    photo_banner_ = 0.0f;
    photo_gap_m_ = 0.0f;
    photo_player_won_ = true;
    photo_triggered_ = false;
}

void TrackRenderer::LayRubber(int lane, float world_m, float amount, float& last_m) {
    std::vector<float>& pieces = rubber_[static_cast<size_t>(lane)];
    const float from = std::abs(world_m - last_m) < 6.0f ? std::min(last_m, world_m) : world_m;
    last_m = world_m;
    if (amount <= 0.0f) return;
    const int a = static_cast<int>((from - kRubberFrom) / kRubberStep);
    const int b = static_cast<int>((world_m - kRubberFrom) / kRubberStep);
    if (a < 0 || b > 9000) return;
    if (static_cast<size_t>(b) >= pieces.size()) pieces.resize(static_cast<size_t>(b) + 1, 0.0f);
    for (int i = a; i <= b; ++i) pieces[static_cast<size_t>(i)] = std::min(1.0f, std::max(pieces[static_cast<size_t>(i)], amount) + amount * 0.02f);
}

void TrackRenderer::DrawRubber(const SceneView& v, int lane, float y, float height) {
    const std::vector<float>& pieces = rubber_[static_cast<size_t>(lane)];
    const int first = std::max(0, static_cast<int>((v.cam_m - (v.anchor_x + 40.0f) / v.ppm - kRubberFrom) / kRubberStep));
    const int last = std::min(static_cast<int>(pieces.size()), static_cast<int>((v.cam_m + (static_cast<float>(v.w) - v.anchor_x + 40.0f) / v.ppm - kRubberFrom) / kRubberStep) + 1);
    for (int i = first; i < last; ++i) {
        const float dark = pieces[static_cast<size_t>(i)];
        if (dark < 0.03f) continue;
        const Rectangle r{v.X(kRubberFrom + static_cast<float>(i) * kRubberStep), y, kRubberStep * v.ppm + 0.6f, height};
        DrawRectangleRec(r, Color{4, 4, 6, static_cast<unsigned char>(std::min(255.0f, dark * 238.0f))});
        DrawRectangleRec(Rectangle{r.x, y - height * 1.65f, r.width, height * 0.72f}, Color{4, 4, 6, static_cast<unsigned char>(std::min(255.0f, dark * 148.0f))});
    }
}

void TrackRenderer::DrawNitroJet(Vector2 at, Vector2 dir, float size, float time) {
    // A blue tongue with brighter knots, the pressure waves of a jet
    BeginBlendMode(BLEND_ADDITIVE);
    const float flicker = 0.85f + 0.15f * std::sin(time * 91.0f) * std::sin(time * 57.0f);
    const float length = size * 1.15f * flicker;
    for (int i = 0; i < 9; ++i) {
        const float t = static_cast<float>(i) / 8.0f;
        const Vector2 p{at.x + dir.x * length * t, at.y + dir.y * length * t};
        const float w = size * (0.20f - 0.13f * t);
        DrawGlow(p, w * 2.0f, w * 1.25f, Color{40, static_cast<unsigned char>(120 - 60 * t), 255, static_cast<unsigned char>(150.0f * (1.0f - t * 0.7f))});
        if (i % 2 == 0) DrawGlow(p, w * 0.9f, w * 0.55f, Color{170, 226, 255, static_cast<unsigned char>(225.0f * (1.0f - t))});
    }
    DrawGlow(at, size * 0.9f, size * 0.55f, Color{60, 120, 255, 70});
    EndBlendMode();
}

void TrackRenderer::DrawChute(Vector2 hitch, float ppm, float open, float speed, float time) {
    const float full = std::clamp(open, 0.0f, 1.0f);
    const float air = std::clamp(speed / 36.0f, 0.0f, 1.0f);
    const float lines = (1.35f + 3.95f * std::min(1.0f, full * 1.5f)) * ppm;
    const float swing = std::sin(time * 7.6f) * 4.5f + std::sin(time * 18.5f) * 2.8f * air;
    const Vector2 c{hitch.x - lines, hitch.y - 16.0f + 28.0f * (1.0f - air) + swing};
    const float billow = 1.0f + 0.045f * std::sin(time * 21.0f) * air;
    const float r = (0.20f + 0.98f * full * (0.45f + 0.55f * air)) * ppm * billow;

    // Soft ground shadow cast below the canopy
    DrawGlow(Vector2{c.x - r * 0.2f, hitch.y + 42.0f}, r * 1.9f, 14.0f, Color{0, 0, 0, static_cast<unsigned char>(95.0f * full)});

    // Single main riser cord from car bumper hitch to shroud split knot, then 6 taut shroud lines
    const Vector2 knot{hitch.x - lines * 0.28f, hitch.y + (c.y - hitch.y) * 0.28f};
    DrawLineEx(hitch, knot, 2.2f, Color{226, 232, 242, 220});
    DrawCircleV(knot, 2.4f, Color{240, 192, 52, 235});
    for (int i = 0; i <= 5; ++i) {
        const float frac = static_cast<float>(i) / 5.0f;
        const float y = c.y - r * 0.96f + 2.0f * r * 0.96f * frac;
        const float sag = (1.0f - air) * 8.0f * std::sin(frac * PI);
        DrawLineEx(knot, Vector2{c.x, y + sag}, 1.3f, Color{216, 222, 234, 195});
    }

    // Dark interior canopy mouth for 3D depth
    DrawEllipse(static_cast<int>(c.x + r * 0.04f), static_cast<int>(c.y), r * 0.14f, r * 0.98f, Color{14, 16, 22, 235});

    // Multi-panel checkered/striped domed canopy
    constexpr int kStripes = 10;
    for (int i = 0; i < kStripes; ++i) {
        const float a0 = 90.0f + 180.0f * static_cast<float>(i) / kStripes;
        const float a1 = 90.0f + 180.0f * static_cast<float>(i + 1) / kStripes;
        const float mid = (a0 + a1) * 0.5f;
        const float shade = 0.68f + 0.34f * std::sin((mid - 90.0f) * 0.0174533f + 0.55f);
        const Color base = (i % 2 == 0) ? Color{255, 196, 36, 255} : Color{28, 32, 44, 255};
        const Vector2 edge0{c.x + std::cos(a0 * 0.0174533f) * r * 0.88f, c.y + std::sin(a0 * 0.0174533f) * r};
        const Vector2 edge1{c.x + std::cos(a1 * 0.0174533f) * r * 0.88f, c.y + std::sin(a1 * 0.0174533f) * r};
        DrawTriangle(edge0, edge1, c, Lit(base, shade));
        DrawTriangle(edge1, edge0, c, Lit(base, shade));
        DrawLineEx(c, edge0, 1.0f, Color{12, 14, 20, 120});
    }
    // Reinforced canopy lip rim
    DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y), r * 0.12f, r, Color{18, 20, 26, 255});

    // Small trailing pilot chute behind the main dome
    if (full > 0.35f) {
        const float p_swing = std::sin(time * 13.0f + 1.2f) * 4.0f;
        const Vector2 apex{c.x - r * 0.86f, c.y};
        const Vector2 pc{apex.x - r * 0.72f, c.y + p_swing};
        const float pr = r * 0.24f;
        DrawLineEx(apex, pc, 1.2f, Color{210, 218, 232, 170});
        DrawCircleSector(pc, pr, 90.0f, 270.0f, 10, Color{236, 48, 56, 240});
        DrawEllipseLines(static_cast<int>(pc.x), static_cast<int>(pc.y), pr * 0.18f, pr, Color{20, 22, 28, 220});
    }
}

void TrackRenderer::UpdateCamera(const DragRaceSession& session, float dt) {
    const VehicleSimState& p = session.Player();
    const float kmh = p.speed_mps * 3.6f;
    dt = std::clamp(dt, 0.0f, 0.05f);

    // Tight on the car at the line, pulling back as speed builds
    const float zoom_target = 1.0f - 0.22f * std::clamp(kmh / 260.0f, 0.0f, 1.0f) - 0.07f * std::clamp((kmh - 260.0f) / 160.0f, 0.0f, 1.0f);
    zoom_ += (zoom_target - zoom_) * std::min(1.0f, dt * 2.2f);

    // The car leaps towards the edge under hard acceleration and settles back when it eases off
    float lead_target = std::clamp(p.accel_mps2 * 5.0f, -40.0f, 70.0f) + std::clamp(kmh * 0.16f, 0.0f, 46.0f);
    // Room behind the car for the parachute
    if (p.chute > 0.0f) lead_target += 470.0f;
    lead_ += (lead_target - lead_) * std::min(1.0f, dt * 3.4f);

    float energy = std::clamp((kmh - 90.0f) / 260.0f, 0.0f, 1.0f) * 1.6f;
    energy += p.wheel_slip_ratio * (session.Phase() == RacePhase::BURNOUT ? 1.6f : 2.4f);
    if (p.nitro_firing) energy += 1.8f;
    // The harder it pulls, the more it rattles
    if (session.Phase() == RacePhase::RACING) energy += std::clamp((p.accel_mps2 - 6.0f) / 14.0f, 0.0f, 1.0f) * 1.3f;
    if (p.gear != last_gear_) {
        const bool perfect = (p.shift_grade == 3 && p.shift_grade_timer > 0.72f);
        shake_ = std::max(shake_, perfect ? 7.2f : 5.0f);
        punch_ = p.gear > last_gear_ ? (perfect ? 1.55f : 1.0f) : -0.5f;
    }
    if (p.nitro_firing && !prev_nitro_) {
        shake_ = std::max(shake_, 8.0f);
        punch_ = std::max(punch_, 1.65f);
    }
    prev_nitro_ = p.nitro_firing;
    punch_ *= 1.0f - std::min(1.0f, dt * 8.5f);
    if (p.just_blew_engine) shake_ = 16.0f;
    last_gear_ = p.gear;
    shake_ += (std::min(energy, 4.5f) - shake_) * std::min(1.0f, dt * 7.0f);
    shake_t_ += dt;
}

TrackRenderer::Look TrackRenderer::LookOf(const RaceConditions& c) {
    Look k;
    const bool grey = c.weather == Weather::CLOUDY || c.weather == Weather::FOG;
    if (c.hour == Hour::NIGHT) {
        if (c.weather != Weather::CLEAR) k.sky = "ceu_noite_nublado";
    } else if (c.hour == Hour::SUNSET && c.weather != Weather::RAIN) {
        k = Look{"ceu_poente", Color{255, 178, 146, 255}, 0.36f, 0.94f, Color{92, 76, 80, 255}, Color{44, 37, 44, 255}, 0.20f, true, Color{0, 0, 0, 0}};
        if (grey) k.tint = Color{214, 160, 142, 255};
    } else {
        k = Look{"ceu_dia", Color{255, 255, 255, 255}, 0.0f, 1.04f, Color{122, 123, 128, 255}, Color{70, 70, 75, 255}, 0.07f, false, Color{0, 0, 0, 0}};
        if (grey) k = Look{"ceu_nublado", Color{206, 211, 220, 255}, 0.12f, 0.96f, Color{98, 100, 107, 255}, Color{56, 57, 63, 255}, 0.10f, false, Color{0, 0, 0, 0}};
    }
    switch (c.weather) {
        case Weather::RAIN:
            if (c.hour != Hour::NIGHT) {
                k = Look{"ceu_chuva", Color{136, 146, 164, 255}, 0.30f, 0.82f, Color{58, 63, 73, 255}, Color{30, 33, 40, 255}, 0.50f, true, Color{0, 0, 0, 0}};
                if (c.hour == Hour::SUNSET) k = Look{"ceu_crepusculo", Color{176, 126, 146, 255}, 0.64f, 0.80f, Color{78, 58, 78, 255}, Color{34, 27, 40, 255}, 0.50f, true, Color{0, 0, 0, 0}, Color{255, 142, 88, 74}};
            }
            k.mirror = 0.62f;
            k.haze = c.hour == Hour::NIGHT ? Color{46, 50, 72, 70} : c.hour == Hour::SUNSET ? Color{196, 104, 108, 62} : Color{140, 150, 164, 84};
            break;
        case Weather::FOG:
            k.haze = c.hour == Hour::NIGHT ? Color{66, 68, 88, 176} : (c.hour == Hour::SUNSET ? Color{226, 176, 148, 176} : Color{206, 212, 220, 190});
            break;
        case Weather::SAND:
            k.haze = c.hour == Hour::NIGHT ? Color{74, 56, 40, 156} : (c.hour == Hour::SUNSET ? Color{214, 136, 82, 160} : Color{218, 178, 122, 168});
            break;
        default: break;
    }
    return k;
}

const std::vector<TrackPlace>* TrackRenderer::places_ = nullptr;
float TrackRenderer::effects_ = 1.0f;

const SceneDepth* TrackRenderer::DepthOf(const std::string& scene) {
    if (places_ == nullptr) return nullptr;
    for (const TrackPlace& p : *places_) {
        if (p.id == scene) return &p.depth;
    }
    return nullptr;
}

void TrackRenderer::DrawLayers(const SceneView& v, size_t from, size_t to) {
    const SceneDepth& d = *v.depth;
    const float wide = static_cast<float>(v.w) + 28.0f;
    for (size_t i = from; i < to; ++i) {
        const SceneLayer& l = d.layers[i];
        const Rectangle area{-14.0f, l.y, wide, l.h};
        const float scroll = (v.cam_m - lead_ / v.ppm) * l.px_per_m + 300.0f;
        // From some 15 m/s on the eye does not follow it any more
        const float fast = l.fast_y >= 0.0f ? std::clamp((v.speed * l.px_per_m - 900.0f) / 1500.0f, 0.0f, 1.0f) : 0.0f;
        if (fast > 0.0f) DrawScrollingStrip(*v.scene, area, scroll, d.tile_px, l.fast_y, l.src_h, look_.tint);
        if (fast < 1.0f) DrawScrollingStrip(*v.scene, area, scroll, d.tile_px, l.src_y, l.src_h, Alpha(look_.tint, 1.0f - fast));
        if (l.light_h > 0.0f && v.lights != nullptr && look_.lights > 0.02f) {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawScrollingStrip(*v.lights, area, scroll, d.tile_px, l.light_y, l.light_h, Color{255, 255, 255, static_cast<unsigned char>(255.0f * look_.lights)});
            EndBlendMode();
        }
        if (i + 1 == d.layers.size() && look_.lights > 0.02f) {
            const float k = d.tile_px / static_cast<float>(v.scene->width);
            BeginBlendMode(BLEND_ADDITIVE);
            for (const auto& lamp : d.lamps) {
                for (float x = area.x - Wrap(scroll, d.tile_px) + lamp[0] * k; x < area.x + wide + 90.0f; x += d.tile_px) {
                    const Vector2 at{x, l.y + lamp[1] * l.h / l.src_h};
                    DrawGlow(at, 92.0f, 78.0f, Alpha(Color{255, 190, 110, 255}, 0.42f * look_.lights));
                    DrawGlow(at, 18.0f, 20.0f, Alpha(Color{255, 232, 190, 255}, 0.95f * look_.lights));
                    DrawGlow(Vector2{x, kAsphaltTop + 4.0f}, 150.0f, 34.0f, Alpha(Color{255, 186, 110, 255}, 0.30f * look_.lights));
                }
            }
            EndBlendMode();
        }
        if (look_.haze.a > 0) {
            const Color thick = Alpha(look_.haze, static_cast<float>(look_.haze.a) / 255.0f / (1.4f + static_cast<float>(i)));
            DrawRectangleGradientV(-14, -20, v.w + 28, static_cast<int>(l.y + l.h) + 20, Alpha(thick, static_cast<float>(thick.a) / 765.0f), thick);
        }
    }
}

void TrackRenderer::DrawSky(const SceneView& v) {
    if (v.sky != nullptr) {
        // On a wider screen the highest part stays out, so that the moon stays round
        const float tall = std::min(1.0f, 1280.0f / static_cast<float>(v.w));
        DrawTexturePro(*v.sky, Rectangle{0.0f, static_cast<float>(v.sky->height) * (1.0f - tall), static_cast<float>(v.sky->width), static_cast<float>(v.sky->height) * tall},
                       Rectangle{-14.0f, -22.0f, static_cast<float>(v.w) + 28.0f, kHorizonY + 26.0f}, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
    } else {
        DrawRectangleGradientV(0, -20, v.w, static_cast<int>(kHorizonY) + 24, Color{5, 7, 18, 255}, Color{74, 42, 76, 255});
    }
}

void TrackRenderer::DrawBackdrop(const SceneView& v) {
    DrawSky(v);
    if (v.depth != nullptr && v.scene != nullptr) DrawLayers(v, 0, v.depth->layers.size() - 1);
}

void TrackRenderer::DrawPostcard(CarRenderer& car_renderer, const RaceConditions& day, Rectangle box, bool may_load) {
    const Look look = LookOf(day);
    const std::string name = "assets/scenery/" + (day.scene.empty() ? std::string("texas") : day.scene);
    const SceneDepth* const depth = DepthOf(day.scene.empty() ? "texas" : day.scene);
    const Texture2D* sky = car_renderer.TryGetOptionalSprite(std::string("assets/scenery/") + look.sky + ".png", may_load);
    const Texture2D* scene = car_renderer.TryGetOptionalSprite(name + "_camadas.png", may_load);
    const Texture2D* lights = car_renderer.TryGetOptionalSprite(name + "_luzes.png", may_load);
    const float road = box.height * 0.24f;
    const float tall = box.height - road;
    // Everything stays inside the box by itself: clipping would miss it on phones, where the picture has black bars
    DrawRectangleRec(box, Color{20, 25, 38, 255});
    if (sky != nullptr) {
        DrawTexturePro(*sky, Rectangle{0.0f, 0.0f, static_cast<float>(sky->width), static_cast<float>(sky->height)}, Rectangle{box.x, box.y, box.width, tall}, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
    }
    if (scene != nullptr && depth != nullptr) {
        // As tall as the box, from the wall up; what is above the box is left out
        const float k = std::max(tall / kAsphaltTop, box.width / depth->tile_px);
        for (const SceneLayer& l : depth->layers) {
            const float bottom = box.y + tall - (kAsphaltTop - l.y - l.h) * k;
            const float shown = std::min(l.h * k, bottom - box.y);
            if (shown <= 1.0f) continue;
            const float src = l.src_h * shown / (l.h * k);
            const float from = 300.0f, show = std::min(static_cast<float>(scene->width) - from, box.width / k * static_cast<float>(scene->width) / depth->tile_px);
            const float left = std::min(from, static_cast<float>(scene->width) - show);
            const Rectangle to{box.x, bottom - shown, box.width, shown};
            DrawTexturePro(*scene, Rectangle{left, l.src_y + l.src_h - src, show, src - 1.0f}, to, Vector2{0.0f, 0.0f}, 0.0f, look.tint);
            if (l.light_h > 0.0f && lights != nullptr && look.lights > 0.02f) {
                const float half = static_cast<float>(lights->width) / static_cast<float>(scene->width);
                BeginBlendMode(BLEND_ADDITIVE);
                DrawTexturePro(*lights, Rectangle{left * half, l.light_y + l.light_h - src * half, show * half, src * half}, to, Vector2{0.0f, 0.0f}, 0.0f, Color{255, 255, 255, static_cast<unsigned char>(255.0f * look.lights)});
                EndBlendMode();
            }
        }
    }
    if (look.haze.a > 0) DrawRectangleRec(Rectangle{box.x, box.y, box.width, tall}, Alpha(look.haze, static_cast<float>(look.haze.a) / 255.0f * 0.6f));
    DrawRectangleGradientV(static_cast<int>(box.x), static_cast<int>(box.y + tall), static_cast<int>(box.width), static_cast<int>(road) + 1, look.asphalt_far, look.asphalt_near);
    DrawRectangleRec(Rectangle{box.x, box.y + tall - 1.0f, box.width, 3.0f}, Color{210, 216, 228, 160});
    if (day.weather == Weather::RAIN) {
        const float t = static_cast<float>(GetTime());
        for (int i = 0; i < 80; ++i) {
            const float depth = 0.5f + 0.6f * Hash01(i, 3);
            const float x = box.x + 5.0f + Hash01(i, 6) * (box.width - 6.0f);
            const float y = box.y + Wrap(Hash01(i, 8) * 400.0f + t * 700.0f * depth, box.height - 17.0f * depth);
            DrawLineEx(Vector2{x, y}, Vector2{x - 4.0f, y + 17.0f * depth}, 1.0f, Color{206, 220, 242, 105});
        }
    }
}

void TrackRenderer::DrawBarrier(const SceneView& v) {
    if (v.depth != nullptr && v.scene != nullptr) DrawLayers(v, v.depth->layers.size() - 1, v.depth->layers.size());
    DrawRectangleGradientV(0, static_cast<int>(kAsphaltTop - 3), v.w, 12, Color{0, 0, 0, 120}, Color{0, 0, 0, 0});
}

void TrackRenderer::DrawAsphalt(const SceneView& v) {
    DrawRectangleGradientV(0, static_cast<int>(kAsphaltTop), v.w, static_cast<int>(v.h - kAsphaltTop) + 24, look_.asphalt_far, look_.asphalt_near);
}

void TrackRenderer::DrawAsphaltDetail(const SceneView& v) {
    // Rubbered-in grooves of both lanes
    auto groove = [&](float cy, float half) {
        DrawRectangleGradientV(0, static_cast<int>(cy - half), v.w, static_cast<int>(half), Color{8, 8, 11, 0}, Color{8, 8, 11, 190});
        DrawRectangleGradientV(0, static_cast<int>(cy), v.w, static_cast<int>(half), Color{8, 8, 11, 190}, Color{8, 8, 11, 0});
    };
    groove(kOppGround - 3.0f, 17.0f);
    groove(kPlayerGround - 6.0f, 34.0f);

    // Stones close to standstill cross-fade into motion streaks at speed. Only the streaks run faster the nearer they are
    if (asphalt_.id != 0) {
        const float fast = std::clamp((v.speed - 5.0f) / 20.0f, 0.0f, 1.0f);
        const int bands = 12;
        const float road = v.h + 24.0f - kAsphaltTop;
        const float strip = static_cast<float>(asphalt_.height) * 0.5f / static_cast<float>(bands);
        const auto edge = [&](int b) {
            const float t = static_cast<float>(b) / static_cast<float>(bands);
            return kAsphaltTop + road * t * (0.52f + 0.48f * t);
        };
        const float size_by_car = 0.80f + 0.70f * (kPlayerGround - kAsphaltTop) / road;
        for (int b = 0; b < bands; ++b) {
            const float y = std::floor(edge(b));
            const Rectangle area{0.0f, y, static_cast<float>(v.w), std::floor(edge(b + 1)) - y};
            const float size = 0.80f + 0.70f * (y - kAsphaltTop) / road;
            const float top = strip * static_cast<float>(b);
            const auto coat = [&](float k) { return Color{255, 255, 255, static_cast<unsigned char>(255.0f * k)}; };
            // Stuck to the ground like the paint and the cars, and grown with them when the camera comes closer
            const auto lay = [&](float tile_m, float rate, float src_y, Color tint) {
                const float shift_m = v.cam_m * rate + 1.6f * static_cast<float>(b);
                DrawScrollingStrip(asphalt_, area, Wrap(shift_m, tile_m) * v.ppm - v.anchor_x, tile_m * v.ppm, src_y, strip, tint);
            };
            if (fast < 0.99f) lay(1024.0f / kPxPerM * size, 1.0f, top, coat(1.0f - fast));
            if (fast > 0.01f) lay(1500.0f / kPxPerM * size, size / size_by_car, static_cast<float>(asphalt_.height) * 0.5f + top, coat(fast));
        }
    }

    // Overhead volumetric light cones & specular asphalt pools from the track towers
    if (!look_.lamps) return;
    BeginBlendMode(BLEND_ADDITIVE);
    int first = static_cast<int>(std::floor((v.cam_m - v.anchor_x / v.ppm) / kLampSpacingM)) - 1;
    for (int i = first; i < first + static_cast<int>(v.w / (kLampSpacingM * v.ppm)) + 4; ++i) {
        const float x = v.X(i * kLampSpacingM);
        const float cone_top_y = kHorizonY - 128.0f;
        const float cone_bot_y = kPlayerGround + 42.0f;
        const float half_w = 5.4f * v.ppm;
        // Soft descending volumetric light shaft
        DrawTriangle(Vector2{x - 16.0f, cone_top_y}, Vector2{x - half_w, cone_bot_y}, Vector2{x + half_w, cone_bot_y}, Color{178, 206, 248, 22});
        DrawTriangle(Vector2{x - 16.0f, cone_top_y}, Vector2{x + half_w, cone_bot_y}, Vector2{x + 16.0f, cone_top_y}, Color{178, 206, 248, 22});
        DrawTriangle(Vector2{x - 8.0f, cone_top_y}, Vector2{x - half_w * 0.52f, cone_bot_y}, Vector2{x + half_w * 0.52f, cone_bot_y}, Color{220, 236, 255, 16});
        // Bright overhead lamp fixture halo + ground pools
        DrawGlow(Vector2{x, cone_top_y + 10.0f}, 76.0f, 34.0f, Color{230, 242, 255, 92});
        DrawGlow(Vector2{x, kPlayerGround - 40.0f}, 9.8f * v.ppm, 195.0f, Color{156, 180, 224, 58});
        DrawGlow(Vector2{x, kPlayerGround + 6.0f}, 5.4f * v.ppm, 48.0f, Color{200, 218, 248, 54});
    }
    EndBlendMode();
}

void TrackRenderer::DrawMarkers(const SceneView& v, float target_m, float player_m) {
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
    const Marker marks[] = {{0.0f, "PARTIDA"}, {18.288f, "60 PÉS"}, {100.0f, "100 M"}, {201.168f, "1/8 MILHA"}, {304.8f, "1000 PÉS"}, {402.336f, "1/4 MILHA"}, {600.0f, "600 M"}, {804.672f, "1/2 MILHA"}, {1000.0f, "1000 M"}, {1207.0f, "3/4 MILHA"}, {1400.0f, "1400 M"}, {1609.344f, "1 MILHA"}, {2000.0f, "2 KM"}, {2414.0f, "1 1/2 MILHA"}, {2800.0f, "2800 M"}, {3218.688f, "2 MILHAS"}};
    for (const Marker& mk : marks) {
        if (mk.m > target_m + 5.0f) continue;
        float x = v.X(mk.m + 3.65f);
        if (x < -260.0f || x > v.w + 260.0f) continue;
        const bool finish = std::abs(mk.m - target_m) < 5.0f;
        const float y0 = kAsphaltTop + 4.0f;
        const float y1 = kPlayerGround + 46.0f;
        const float slant = 26.0f;
        // Paint on the asphalt, leaning with the view: a piece of it from one height to another
        const auto stripe = [&](float t0, float t1, float from, float width, Color col) {
            const Vector2 up{x - slant * t0 + from, y0 + (y1 - y0) * t0}, low{x - slant * t1 + from, y0 + (y1 - y0) * t1};
            DrawTriangle(up, low, Vector2{low.x + width, low.y}, col);
            DrawTriangle(up, Vector2{low.x + width, low.y}, Vector2{up.x + width, up.y}, col);
        };
        if (finish) {
            for (int r = 0; r < 16; ++r) {
                for (int c = 0; c < 4; ++c) stripe(static_cast<float>(r) / 16.0f, static_cast<float>(r + 1) / 16.0f, static_cast<float>(c) * 13.0f, 13.0f, (r + c) % 2 == 0 ? Color{240, 242, 248, 235} : Color{14, 14, 18, 235});
            }
        } else {
            stripe(0.0f, 1.0f, 0.0f, 6.0f, Color{236, 240, 248, 200});
        }
        // Overhead gantry with an illuminated LED sign that flashes as the car blasts past it
        const float gx = x + 8.0f;
        const float past = player_m - mk.m;
        const float pass_flash = (mk.m > 5.0f && past >= -2.5f && past <= 18.0f)
                                     ? std::clamp(1.0f - std::abs(past - 1.5f) / 16.5f, 0.0f, 1.0f)
                                     : 0.0f;
        DrawRectangleV(Vector2{gx - 3.0f, 196.0f}, Vector2{7.0f, kAsphaltTop - 192.0f}, Color{66, 72, 88, 255});
        const int fs = finish ? 30 : 24;
        const int tw = MeasureText(mk.label, fs);
        Rectangle sign{gx - tw * 0.5f - 18.0f, 176.0f, tw + 36.0f, fs + 16.0f};
        const Color bg = finish ? Color{206, 28, 40, 255}
                                : (pass_flash > 0.05f ? Color{36, 42, 62, 255} : Color{16, 20, 32, 255});
        const Color border = finish ? RAYWHITE
                                    : (pass_flash > 0.05f ? Color{255, 244, 170, 255} : Color{250, 196, 60, 255});
        DrawRectangleRounded(sign, 0.18f, 6, bg);
        DrawRectangleRoundedLinesEx(sign, 0.18f, 6, 2.0f + pass_flash * 1.4f, border);
        DrawText(mk.label, static_cast<int>(sign.x + 18), static_cast<int>(sign.y + 8), fs, (finish || pass_flash > 0.35f) ? RAYWHITE : Color{255, 206, 74, 255});
        BeginBlendMode(BLEND_ADDITIVE);
        const Color glow_col = finish ? Color{255, 60, 60, static_cast<unsigned char>(85.0f + 135.0f * pass_flash)}
                                      : Color{255, static_cast<unsigned char>(190 + 60 * pass_flash), static_cast<unsigned char>(70 + 130 * pass_flash), static_cast<unsigned char>(54.0f + 150.0f * pass_flash)};
        DrawGlow(Vector2{gx, sign.y + sign.height * 0.5f}, sign.width * (0.9f + 0.55f * pass_flash), 54.0f + 42.0f * pass_flash, glow_col);
        if (pass_flash > 0.05f) {
            DrawGlow(Vector2{gx, kPlayerGround + 6.0f}, 180.0f * pass_flash, 34.0f, Alpha(border, 0.32f * pass_flash));
        }
        EndBlendMode();
    }
}

void TrackRenderer::DrawForeground(const SceneView& v) {
    // Near-side kerb and marker posts racing past the camera
    const float y = kPlayerGround + 72.0f;
    DrawRectangleGradientV(0, static_cast<int>(y), v.w, static_cast<int>(v.h - y) + 24, Lit(look_.asphalt_near, 0.78f), Lit(look_.asphalt_near, 0.38f));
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

void TrackRenderer::DrawWeather(const SceneView& v, Weather weather, bool in_front) {
    const float t = static_cast<float>(GetTime());
    const int frame = static_cast<int>(t * 24.0f);
    if (weather == Weather::RAIN && !in_front) {
        // Drops bursting on the asphalt, and the sheen of the water between them
        for (int i = 0; i < 70 * v.w / 1280; ++i) {
            const int life = (frame + i * 7) % 6;
            const int seed = (frame + i * 7) / 6;
            const float y = kAsphaltTop + 10.0f + Hash01(seed + i * 31, 5) * (kPlayerGround + 60.0f - kAsphaltTop);
            const float near_k = 0.5f + 0.9f * (y - kAsphaltTop) / 260.0f;
            const float x = Wrap(Hash01(seed + i * 17, 9) * (static_cast<float>(v.w) + 320.0f) - v.cam_m * kPxPerM * 0.2f, static_cast<float>(v.w) + 80.0f) - 40.0f;
            const float r = (2.0f + static_cast<float>(life) * 1.9f) * near_k;
            DrawEllipseLines(static_cast<int>(x), static_cast<int>(y), r, r * 0.36f, Color{206, 220, 240, static_cast<unsigned char>(120 - life * 19)});
        }
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < 7; ++i) {
            const float x = Wrap(static_cast<float>(i) * 263.0f - v.cam_m * kPxPerM, static_cast<float>(v.w) + 640.0f) - 320.0f;
            DrawGlow(Vector2{x, kPlayerGround + 18.0f - Hash01(i, 4) * 120.0f}, 240.0f, 11.0f, look_.sheen);
        }
        EndBlendMode();
        return;
    }
    if (!in_front) return;
    if (weather == Weather::RAIN) {
        const float slant = std::clamp(4.0f + v.speed * 0.9f, 4.0f, 78.0f);
        for (int i = 0; i < 190 * v.w / 1280; ++i) {
            const float depth = 0.45f + 0.75f * Hash01(i, 3);
            const float len = (17.0f + 26.0f * depth);
            const float fall = Wrap(Hash01(i, 8) * 900.0f + t * (980.0f * depth), 860.0f) - 90.0f;
            const float x = Wrap(Hash01(i, 6) * (static_cast<float>(v.w) + 220.0f) - t * slant * 9.0f * depth - v.cam_m * 26.0f * depth, static_cast<float>(v.w) + 160.0f) - 80.0f;
            DrawLineEx(Vector2{x, fall}, Vector2{x - slant * 0.42f * depth, fall + len}, 0.8f + depth * 0.7f, Color{198, 214, 238, static_cast<unsigned char>(46.0f + 74.0f * depth)});
        }
    } else if (weather == Weather::SAND) {
        for (int i = 0; i < 120 * v.w / 1280; ++i) {
            const float depth = 0.4f + 0.8f * Hash01(i, 3);
            const float x = static_cast<float>(v.w) + 260.0f - Wrap(Hash01(i, 6) * (static_cast<float>(v.w) + 920.0f) + t * 900.0f * depth + v.cam_m * 60.0f * depth, static_cast<float>(v.w) + 520.0f);
            const float y = 60.0f + Hash01(i, 8) * 640.0f + std::sin(t * 2.0f + static_cast<float>(i)) * 7.0f;
            const float len = 40.0f + 120.0f * depth;
            DrawRectangleGradientH(static_cast<int>(x), static_cast<int>(y), static_cast<int>(len), depth > 0.8f ? 2 : 1, Color{232, 196, 142, 0}, Color{232, 196, 142, static_cast<unsigned char>(110.0f * depth)});
        }
    }
    if (look_.haze.a > 0) {
        Color veil = look_.haze;
        veil.a = static_cast<unsigned char>(look_.haze.a / (weather == Weather::FOG ? 3 : 5));
        DrawRectangle(-14, static_cast<int>(kHorizonY) - 10, v.w + 28, v.h, veil);
        if (weather == Weather::FOG) {
            // Banks of fog drifting over the strip
            for (int i = 0; i < 9; ++i) {
                const float x = Wrap(static_cast<float>(i) * 331.0f - v.cam_m * kPxPerM * 0.8f - t * 12.0f, static_cast<float>(v.w) + 1100.0f) - 550.0f;
                DrawGlow(Vector2{x, kHorizonY + 20.0f + Hash01(i, 5) * 260.0f}, 430.0f, 62.0f, Alpha(look_.haze, 0.26f));
            }
        }
    }
}

void TrackRenderer::DrawChristmasTreeOnTrack(float x, float ground_y, int step, bool red_light, bool deep) {
    if (x < -160.0f || x > Video::Width() + 200.0f) return;
    const float top = ground_y - 252.0f;

    // Ground contact shadow + heavy concrete/steel base pedestal with hazard stripes
    DrawGlow(Vector2{x, ground_y + 2.0f}, 54.0f, 12.0f, Color{0, 0, 0, 220});
    const Rectangle base{x - 24.0f, ground_y - 16.0f, 48.0f, 16.0f};
    DrawRectangleRounded(base, 0.16f, 4, Color{24, 27, 36, 255});
    for (int s = 0; s < 4; ++s) {
        const float sx = base.x + 4.0f + static_cast<float>(s) * 11.0f;
        DrawRectanglePro(Rectangle{sx, base.y + 3.0f, 5.0f, 10.0f}, Vector2{0.0f, 0.0f}, 16.0f, Color{242, 188, 36, 235});
    }
    DrawRectangleRoundedLinesEx(base, 0.16f, 4, 1.5f, Color{96, 104, 124, 255});

    // Brushed metallic central truss mast with cross-bracing
    DrawRectangleGradientH(static_cast<int>(x - 6), static_cast<int>(top + 174), 12, static_cast<int>(ground_y - (top + 188)), Color{112, 120, 140, 255}, Color{40, 44, 56, 255});
    DrawLineEx(Vector2{x - 6.0f, top + 182.0f}, Vector2{x + 6.0f, top + 204.0f}, 1.5f, Color{26, 29, 38, 220});
    DrawLineEx(Vector2{x + 6.0f, top + 182.0f}, Vector2{x - 6.0f, top + 204.0f}, 1.5f, Color{26, 29, 38, 220});
    DrawLineEx(Vector2{x - 6.0f, top + 204.0f}, Vector2{x + 6.0f, top + 226.0f}, 1.5f, Color{26, 29, 38, 220});
    DrawLineEx(Vector2{x + 6.0f, top + 204.0f}, Vector2{x - 6.0f, top + 226.0f}, 1.5f, Color{26, 29, 38, 220});

    // Side mounting brackets & top Pre-Stage / Stage pod
    const Rectangle top_pod{x - 36.0f, top - 6.0f, 72.0f, 46.0f};
    DrawRectangleRounded(top_pod, 0.18f, 6, Color{14, 16, 22, 255});
    DrawRectangleRoundedLinesEx(top_pod, 0.18f, 6, 1.8f, Color{114, 124, 146, 255});
    DrawRectangleRec(Rectangle{top_pod.x + 4.0f, top_pod.y + 3.0f, top_pod.width - 8.0f, 2.0f}, Color{176, 188, 212, 95});

    // Main anodized aluminum light column housing with metallic bevel
    const Rectangle box{x - 31.0f, top + 38.0f, 62.0f, 148.0f};
    DrawRectangleRounded(box, 0.14f, 6, Color{13, 15, 21, 255});
    DrawRectangleGradientH(static_cast<int>(box.x + 2), static_cast<int>(box.y + 2), static_cast<int>(box.width - 4), static_cast<int>(box.height - 4), Color{24, 28, 38, 255}, Color{11, 13, 18, 255});
    DrawRectangleRoundedLinesEx(box, 0.14f, 6, 2.0f, Color{118, 128, 152, 255});
    // Center divider spine & rivets
    DrawRectangleRec(Rectangle{x - 1.5f, box.y + 4.0f, 3.0f, box.height - 8.0f}, Color{46, 52, 66, 255});
    for (float ry : {box.y + 7.0f, box.y + box.height - 7.0f}) {
        DrawCircleV(Vector2{box.x + 6.0f, ry}, 1.5f, Color{150, 160, 182, 200});
        DrawCircleV(Vector2{box.x + box.width - 6.0f, ry}, 1.5f, Color{150, 160, 182, 200});
    }

    struct Glow {
        Vector2 c;
        Color col;
        float r;
        bool big;
    };
    std::vector<Glow> glows;
    auto lamp = [&](float y, bool lit, Color on, float r, float spread, bool big) {
        for (float dx : {-spread, spread}) {
            const Vector2 c{x + dx, y};
            // 3D dark hood visor (eyebrow) over the bulb
            DrawCircleSector(Vector2{c.x, c.y - 1.5f}, r + 3.2f, 185.0f, 355.0f, 12, Color{5, 6, 9, 255});
            DrawCircleV(c, r + 2.0f, Color{8, 9, 13, 255});
            DrawCircleLines(static_cast<int>(c.x), static_cast<int>(c.y), r + 1.6f, Color{68, 76, 94, 210});
            if (lit) {
                DrawCircleV(c, r, on);
                DrawCircleV(c, r * 0.62f, Color{255, 255, 245, 235});
                glows.push_back(Glow{c, on, r, big});
            } else {
                const Color off{static_cast<unsigned char>(on.r / 7 + 8), static_cast<unsigned char>(on.g / 7 + 8), static_cast<unsigned char>(on.b / 7 + 8), 255};
                DrawCircleV(c, r, off);
                DrawCircleLines(static_cast<int>(c.x), static_cast<int>(c.y), r * 0.58f, Color{0, 0, 0, 80});
                DrawCircleV(Vector2{c.x - r * 0.30f, c.y - r * 0.34f}, r * 0.24f, Color{255, 255, 255, 62});
            }
        }
    };

    const Color stage_col{255, 234, 152, 255};
    const Color amber{255, 178, 22, 255};
    const Color green{36, 255, 108, 255};
    const Color red{255, 34, 42, 255};
    // Pre-stage & Stage dual LED pods
    lamp(top + 7.0f, step >= 0 && !deep, stage_col, 5.2f, 16.0f, false);
    lamp(top + 25.0f, step >= 1, stage_col, 5.2f, 16.0f, false);
    // 3 Pro Amber countdown bulbs + Green + Red Foul
    lamp(top + 56.0f, step == 2, amber, 10.2f, 14.5f, true);
    lamp(top + 84.0f, step == 3, amber, 10.2f, 14.5f, true);
    lamp(top + 112.0f, step == 4, amber, 10.2f, 14.5f, true);
    lamp(top + 140.0f, step == 5 && !red_light, green, 10.8f, 14.5f, true);
    lamp(top + 168.0f, step == 6 || red_light, red, 10.5f, 14.5f, true);

    BeginBlendMode(BLEND_ADDITIVE);
    for (const Glow& g : glows) {
        DrawGlow(g.c, g.r * (g.big ? 6.4f : 4.2f), g.r * (g.big ? 6.4f : 4.2f), Alpha(g.col, g.big ? 0.62f : 0.44f));
        DrawGlow(g.c, g.r * 2.2f, g.r * 2.2f, Alpha(g.col, 0.85f));
        DrawGlow(g.c, g.r * 0.95f, g.r * 0.95f, Color{255, 255, 255, 225});
        if (g.big) {
            // Vivid colored light pool cast across both lanes of the asphalt
            DrawGlow(Vector2{g.c.x, ground_y + 18.0f}, g.r * 10.5f, 34.0f, Alpha(g.col, 0.30f));
            DrawGlow(Vector2{g.c.x, kPlayerGround + 4.0f}, g.r * 14.0f, 44.0f, Alpha(g.col, 0.14f));
        }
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
    // A smaller scene has to be wider to reach both sides
    if (view_ == CamView::SPLIT) screen_w = static_cast<int>(static_cast<float>(screen_w) / split_scale_);
    const VehicleSimState& p_st = session.Player();

    const RaceConditions& day = session.Rules().conditions;
    look_ = LookOf(day);
    SceneView v;
    const std::string scene = "assets/scenery/" + (day.scene.empty() ? std::string("texas") : day.scene);
    v.depth = DepthOf(day.scene.empty() ? "texas" : day.scene);
    v.sky = car_renderer.TryGetOptionalSprite(std::string("assets/scenery/") + look_.sky + ".png");
    v.scene = car_renderer.TryGetOptionalSprite(scene + "_camadas.png");
    v.lights = car_renderer.TryGetOptionalSprite(scene + "_luzes.png");
    v.w = screen_w;
    v.h = screen_h;
    const auto now_at = [this](const VehicleSimState& st) { return st.position_m + st.speed_mps * since_step_; };
    v.cam_m = now_at(p_st);
    v.speed = p_st.speed_mps;
    v.ppm = kPxPerM * zoom_;
    const float from = 190.0f + static_cast<float>(screen_w - 1280) * 0.35f;    // with more room ahead, also some more behind: clear of the buttons of a phone
    v.anchor_x = from + lead_;
    if (held_) {
        v.cam_m = held_m_;
        v.speed = 0.0f;
        v.ppm = 92.0f;
        v.anchor_x = from;
        shake_ = 0.0f;
        punch_ = 0.0f;
    }

    // The ghost is painted apart and then laid over the track as one see-through picture
    const float ghost_x = v.X(ghost_.position_m + ghost_.speed_mps * since_step_) + 0.35f * v.ppm;
    const float ghost_ppm = v.ppm * 0.80f;
    constexpr int kGhostW = 760;
    constexpr int kGhostH = 330;
    constexpr float kGhostGround = 290.0f;
    constexpr float kGhostX = 100.0f;
    const bool ghost_visible = ghost_.car != nullptr && ghost_x > -700.0f && ghost_x < screen_w + 200.0f;
    if (ghost_visible) {
        const float scale = std::clamp(Video::Scale(), 1.0f, 3.0f);
        if (ghost_picture_.id != 0 && scale != ghost_scale_) {
            UnloadRenderTexture(ghost_picture_);
            ghost_picture_ = RenderTexture2D{};
        }
        if (ghost_picture_.id == 0) {
            ghost_scale_ = scale;
            ghost_picture_ = LoadRenderTexture(static_cast<int>(kGhostW * scale), static_cast<int>(kGhostH * scale));
            SetTextureFilter(ghost_picture_.texture, TEXTURE_FILTER_BILINEAR);
        }
        CarRenderPose pose;
        pose.px_per_meter = ghost_ppm;
        pose.rear_bumper_screen_x = kGhostX;
        pose.ground_screen_y = kGhostGround;
        pose.chassis_pitch_deg = ghost_.pitch_deg;
        const CarDef* def = db.FindCar(ghost_.car->car_id);
        pose.wheel_rotation_rad = ghost_.position_m / std::max(0.2f, def != nullptr ? def->chassis.tire_radius_m : 0.31f);
        pose.headlights_on = false;
        pose.beam = false;
        BeginTextureMode(ghost_picture_);
        ClearBackground(BLANK);
        Camera2D larger{};
        larger.zoom = ghost_scale_;
        BeginMode2D(larger);
        car_renderer.DrawCar(db, *ghost_.car, pose);
        EndMode2D();
        EndTextureMode();
    }

    Camera2D cam{};
    cam.zoom = 1.0f + 0.012f;
    cam.target = Vector2{screen_w * 0.5f, screen_h * 0.5f};
    cam.offset = Vector2{screen_w * 0.5f + std::sin(shake_t_ * 71.0f) * shake_, screen_h * 0.5f + std::sin(shake_t_ * 93.0f + 1.3f) * shake_ * 0.75f};
    cam.zoom += punch_ * 0.016f;
    if (view_ == CamView::WHEEL && !held_) {
        // Down by the rear wheel, where the tyre fights the asphalt
        cam.zoom = 2.05f;
        cam.target = Vector2{rear_wheel_.x + 175.0f, kPlayerGround - 78.0f};
    } else if (view_ == CamView::PHOTO) {
        // Never beyond the edges of what is painted
        cam.zoom = photo_zoom_ * photo_scale_;
        const Vector2 room{screen_w * 0.5f * (1.0f - 1.0f / photo_zoom_), screen_h * 0.5f * (1.0f - 1.0f / photo_zoom_)};
        cam.target = Vector2{screen_w * 0.5f + std::clamp(photo_shift_.x, -room.x, room.x), screen_h * 0.5f + std::clamp(photo_shift_.y, -room.y, room.y)};
        cam.offset = Vector2{screen_w * 0.5f * photo_scale_, screen_h * 0.5f * photo_scale_};
    } else if (view_ == CamView::SPLIT) {
        cam.zoom *= split_scale_;
        cam.offset = Vector2{cam.offset.x * split_scale_, cam.offset.y * split_scale_ + split_shift_};
    }
    BeginMode2D(cam);

    DrawBackdrop(v);
    DrawBarrier(v);

    // Camera flashes & energetic stadium glow bursts up in the real grandstands near start and finish
    const float now_anim = static_cast<float>(GetTime());
    const bool big_moment = (session.Phase() == RacePhase::RACING && session.SinceGreen() < 2.8f) || session.Phase() == RacePhase::FINISHED || session.Phase() == RacePhase::TREE_COUNTDOWN;
    if (big_moment || look_.lamps) {
        const float target_m = session.TargetDistanceM();
        const float zones[2][2] = {{-24.0f, 48.0f}, {target_m - 40.0f, target_m + 40.0f}};
        BeginBlendMode(BLEND_ADDITIVE);
        const int tick = static_cast<int>(now_anim * (big_moment ? 18.0f : 7.0f));
        const int flashes = big_moment ? 10 : 3;
        for (int z = 0; z < 2; ++z) {
            const float x0 = v.X(zones[z][0]);
            const float x1 = v.X(zones[z][1]);
            if (x1 < -40.0f || x0 > screen_w + 40.0f) continue;
            for (int f = 0; f < flashes; ++f) {
                const float wm = zones[z][0] + Hash01(tick + f * 37, 61 + z) * (zones[z][1] - zones[z][0]);
                const float fx = v.X(wm);
                if (fx < -40.0f || fx > screen_w + 40.0f) continue;
                // Positioned in the actual stadium stands above the sponsor wall
                const float fy = kAsphaltTop - 52.0f - Hash01(tick + f * 19, 63) * 68.0f;
                DrawGlow(Vector2{fx, fy}, 32.0f, 32.0f, Color{240, 248, 255, 195});
                DrawCircleV(Vector2{fx, fy}, 2.8f, WHITE);
            }
        }
        EndBlendMode();
    }

    DrawAsphalt(v);

    // Subtle asphalt heat shimmer on hot clear tracks (e.g. Dubai, Nevada, Texas)
    if (day.weather == Weather::CLEAR && day.air_c >= 30.0f) {
        const float heat_k = std::clamp((day.air_c - 28.0f) / 14.0f, 0.25f, 1.0f);
        for (int i = 0; i < 14; ++i) {
            const float wx = Wrap(Hash01(i, 81) * static_cast<float>(screen_w) - v.cam_m * kPxPerM * 0.18f + std::sin(now_anim * 3.8f + i) * 18.0f, static_cast<float>(screen_w) + 180.0f) - 90.0f;
            const float wy = kAsphaltTop - 4.0f + Hash01(i, 82) * 34.0f + std::sin(now_anim * 6.5f + i * 1.9f) * 3.0f;
            const float w = 70.0f + Hash01(i, 83) * 90.0f;
            DrawRectangleRounded(Rectangle{wx, wy, w, 4.0f}, 0.8f, 3, Color{255, 232, 184, static_cast<unsigned char>(24.0f * heat_k)});
        }
    }

    auto sweep_at = [&](float world_m) { return Wrap(world_m, kLampSpacingM) / kLampSpacingM; };
    auto make_pose = [&](const VehicleSimState& st, float redline_rpm, float ppm, float x, float ground) {
        CarRenderPose pose;
        pose.px_per_meter = ppm;
        pose.rear_bumper_screen_x = x;
        pose.ground_screen_y = ground;
        pose.wheel_rotation_rad = st.wheel_rotation_rad;
        pose.wheel_speed_rad = st.driven_wheel_omega;
        pose.rpm_norm = std::clamp((st.rpm - 800.0f) / std::max(2500.0f, redline_rpm - 800.0f), 0.0f, 1.0f);
        pose.chassis_pitch_deg = st.chassis_pitch_deg;
        pose.wheel_slip = st.wheel_slip_ratio;
        pose.braking = (st.accel_mps2 < -2.0f && st.speed_mps > 1.0f) || (session.Phase() == RacePhase::BURNOUT && st.wheel_slip_ratio > 0.2f);
        pose.brake_glow = st.brake_glow;
        pose.soot_film = st.soot_film;
        pose.ambient = look_.ambient;
        pose.headlights_on = look_.lamps || look_.haze.a > 60;
        pose.light_sweep = look_.lamps ? 1.0f - sweep_at(st.position_m) : -1.0f;
        return pose;
    };

    const bool has_opp = session.HasOpponent() && opponent_car != nullptr;
    CarRenderPose player_pose = make_pose(p_st, session.PlayerStats().redline_rpm, v.ppm, v.X(now_at(p_st)), kPlayerGround);
    CarRenderPose opp_pose;
    const float opp_scale = 0.80f;
    if (has_opp) {
        const VehicleSimState& o = session.Opponent();
        opp_pose = make_pose(o, session.OpponentStats().redline_rpm, v.ppm * opp_scale, v.X(now_at(o)) + 0.35f * v.ppm, kOppGround);
        opp_pose.ambient = look_.ambient * 0.90f;
    }
    const bool opp_visible = has_opp && opp_pose.rear_bumper_screen_x > -700.0f && opp_pose.rear_bumper_screen_x < screen_w + 200.0f;

    auto coat_at = [&](float y) {
        const float t = std::clamp((y - kAsphaltTop) / (static_cast<float>(screen_h) + 24.0f - kAsphaltTop), 0.0f, 1.0f);
        auto m = [t](unsigned char a, unsigned char b) { return static_cast<unsigned char>(static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * t); };
        return Color{m(look_.asphalt_far.r, look_.asphalt_near.r), m(look_.asphalt_far.g, look_.asphalt_near.g), m(look_.asphalt_far.b, look_.asphalt_near.b), 255};
    };
    // Mirror images on the sealed surface, then a translucent coat of asphalt over them
    if (opp_visible) {
        CarRenderPose m = opp_pose;
        m.reflection = true;
        if (effects_ > 0.5f) car_renderer.DrawCar(db, *opponent_car, m);
        DrawRectangleGradientV(0, static_cast<int>(kOppGround), screen_w, static_cast<int>(kPlayerGround - kOppGround), Alpha(coat_at(kOppGround), 1.0f - look_.mirror), coat_at(kPlayerGround));
    }
    CarRenderPose mirror = player_pose;
    mirror.reflection = true;
    if (effects_ > 0.5f) car_renderer.DrawCar(db, player_car, mirror);
    DrawRectangleGradientV(0, static_cast<int>(kPlayerGround), screen_w, screen_h + 24 - static_cast<int>(kPlayerGround), Alpha(coat_at(kPlayerGround), 1.0f - look_.mirror), look_.asphalt_near);
    DrawAsphaltDetail(v);
    DrawRubber(v, 0, kOppGround - 4.0f, 4.0f);
    DrawRubber(v, 1, kPlayerGround - 5.0f, 7.0f);
    if (day.weather == Weather::RAIN && look_.lamps) {
        // Headlights and tail lights drawn out over the water
        BeginBlendMode(BLEND_ADDITIVE);
        auto trail = [&](const CarRenderPose& pose, const OwnedCar& car, float ground, bool braking) {
            const CarDef* def = db.FindCar(car.car_id);
            const float len = (def != nullptr ? def->visual.length_m : 4.3f) * pose.px_per_meter;
            DrawGlow(Vector2{pose.rear_bumper_screen_x + len + 120.0f, ground + 16.0f}, 260.0f, 15.0f, Color{255, 236, 190, 120});
            DrawGlow(Vector2{pose.rear_bumper_screen_x + len + 14.0f, ground + 34.0f}, 26.0f, 46.0f, Color{255, 240, 206, 110});
            DrawGlow(Vector2{pose.rear_bumper_screen_x - 6.0f, ground + 30.0f}, 24.0f, 42.0f, Color{255, 30, 24, static_cast<unsigned char>(braking ? 170 : 90)});
        };
        if (opp_visible) trail(opp_pose, *opponent_car, kOppGround, opp_pose.braking);
        trail(player_pose, player_car, kPlayerGround, player_pose.braking);
        EndBlendMode();
    }
    DrawMarkers(v, session.Rules().endless ? kEndlessM : session.TargetDistanceM(), p_st.position_m);

    // Live giant LED finish-line gantry scoreboard displaying real winning ET & trap speed
    {
        const float fx = v.X(session.TargetDistanceM() + 3.65f) + 8.0f;
        if (!session.Rules().endless && fx > -320.0f && fx < screen_w + 320.0f) {
            const bool p_fin = p_st.finished && p_st.telemetry.finish_time_sec > 0.0f;
            const bool o_fin = has_opp && session.Opponent().finished && session.Opponent().telemetry.finish_time_sec > 0.0f;
            const bool any_fin = p_fin || o_fin;
            // The one that crossed first, with the time he took since he left, as in his time slip
            const bool player_best = session.PlayerCrossedFirst();
            const TelemetryData& first = player_best ? p_st.telemetry : session.Opponent().telemetry;
            const float show_et = first.finish_time_sec - first.reaction_time_sec;
            const float show_kmh = first.finish_speed_kmh;
            const Rectangle board{fx - 148.0f, 118.0f, 296.0f, 52.0f};
            DrawRectangleV(Vector2{fx - 134.0f, 168.0f}, Vector2{6.0f, kAsphaltTop - 166.0f}, Color{46, 52, 66, 255});
            DrawRectangleV(Vector2{fx + 128.0f, 168.0f}, Vector2{6.0f, kAsphaltTop - 166.0f}, Color{46, 52, 66, 255});
            DrawRectangleRounded(board, 0.16f, 6, Color{8, 11, 18, 246});
            const Color led = any_fin ? (player_best ? Color{78, 245, 146, 255} : Color{255, 92, 84, 255}) : Color{255, 198, 64, 255};
            DrawRectangleRoundedLinesEx(board, 0.16f, 6, 2.2f, led);
            const char* top_txt = any_fin ? (player_best ? "1.º NA META: PISTA 1" : "1.º NA META: PISTA 2") : "CRONÓMETRO OFICIAL";
            const char* led_txt = any_fin ? TextFormat("%.3f s  |  %.0f KM/H", show_et, show_kmh)
                                          : TextFormat("ALVO: %.0f METROS", session.TargetDistanceM());
            DrawText(top_txt, static_cast<int>(board.x + (board.width - MeasureText(top_txt, 11)) * 0.5f), static_cast<int>(board.y + 6.0f), 11, Color{176, 192, 220, 255});
            DrawText(led_txt, static_cast<int>(board.x + (board.width - MeasureText(led_txt, 22)) * 0.5f), static_cast<int>(board.y + 22.0f), 22, led);
            BeginBlendMode(BLEND_ADDITIVE);
            DrawGlow(Vector2{fx, board.y + board.height * 0.5f}, 190.0f, 44.0f, Alpha(led, any_fin ? 0.34f : 0.18f));
            EndBlendMode();
        }
    }

    DrawWeather(v, day.weather, false);

    auto to_world = [&](float sx) { return v.cam_m + (sx - v.anchor_x) / v.ppm; };
    const float now = static_cast<float>(GetTime());
    puffs_due_ = std::min(puffs_due_ + dt * 60.0f * effects_, 4.0f);
    const int puffs = static_cast<int>(puffs_due_ + 0.02f);
    puffs_due_ = std::max(0.0f, puffs_due_ - static_cast<float>(puffs));
    auto emit = [&](const VehicleSimState& st, const CarRenderAnchors& a, bool is_player) {
        const int lane = is_player ? 1 : 0;
        const bool dry = day.weather != Weather::RAIN;
        const float grind = st.wheel_slip_ratio > 0.12f && dry ? std::clamp(0.25f + st.wheel_slip_ratio * 0.45f, 0.0f, 0.95f) : (st.brake_glow > 0.35f && st.speed_mps > 12.0f && st.finished ? 0.12f : 0.0f);
        LayRubber(lane, to_world(a.driven_tire_contact.x), dt > 0.0f ? grind : 0.0f, rubber_last_[static_cast<size_t>(lane)]);
        // The wheelie bar touches down with the nose in the air
        const OwnedCar& this_car = is_player ? player_car : *opponent_car;
        const CarDef* def = db.FindCar(this_car.car_id);
        const bool rear_drive = def != nullptr && this_car.Drive(*def) != "FWD";
        if (rear_drive && st.front_lift > 0.0f && st.chassis_pitch_deg > 4.2f && st.speed_mps > 2.0f && dt > 0.0f) {
            const float bar_x = a.rear_wheel.x - (is_player ? 1.05f : 0.84f) * v.ppm;
            for (int i = 0; i < puffs; ++i) particles.EmitSparks(to_world(bar_x), (is_player ? kPlayerGround : kOppGround) - 2.0f, st.speed_mps);
        }
        // Lowered cars scrape underbody sparks under heavy post-finish braking
        if (this_car.tuning.ride_height_offset_mm <= -25.0f && st.finished && st.brake_glow > 0.22f && st.speed_mps > 18.0f && dt > 0.0f) {
            for (int i = 0; i < puffs; ++i) particles.EmitSparks(to_world(a.front_wheel.x + (is_player ? 0.38f : 0.30f) * v.ppm), (is_player ? kPlayerGround : kOppGround) - 2.0f, st.speed_mps * 0.85f);
        }
        // Subtle incandescent pad sparks under extreme high-speed braking (> 250 km/h)
        if (st.finished && st.brake_glow > 0.45f && st.speed_mps > 68.0f && dt > 0.0f) {
            if (puffs > 0 && Hash01(static_cast<int>(now * 60.0f), is_player ? 31 : 37) < 0.45f) {
                particles.EmitSparks(to_world(a.front_wheel.x), a.front_wheel.y + 4.0f, st.speed_mps * 0.72f);
            }
        }
        if (st.chute > 0.01f && a.body_size.x > 0.0f) DrawChute(Vector2{a.body_origin.x, a.body_origin.y - a.body_size.y * 0.45f}, v.ppm * (is_player ? 1.0f : opp_scale), st.chute, st.speed_mps, now);
        if (st.nitro_firing) DrawNitroJet(a.exhaust_screen_pos, a.exhaust_dir, (is_player ? 0.95f : 0.75f) * v.ppm, now);
        const Vector2 tire = a.driven_tire_contact, pipe = a.exhaust_screen_pos;
        // Dynamic additive light flash on asphalt & rear bodywork from exhaust flames / Nitro
        const float flame_energy = st.nitro_firing ? 1.0f : std::clamp((st.backfire_intensity * st.exhaust_flame - 0.24f) * 1.4f, 0.0f, 1.0f);
        if (flame_energy > 0.02f && (st.nitro_firing || this_car.flame_style != 4)) {
            Color fc{255, 136, 36, 255};
            if (st.nitro_firing) fc = Color{52, 206, 255, 255};
            else if (this_car.flame_style == 1) fc = Color{48, 214, 255, 255};
            else if (this_car.flame_style == 2) fc = Color{216, 78, 255, 255};
            else if (this_car.flame_style == 3) fc = Color{186, 255, 36, 255};
            const float g_y = is_player ? kPlayerGround : kOppGround;
            const float scale_k = is_player ? 1.0f : opp_scale;
            const float flick = 0.85f + 0.15f * std::sin(now * 83.0f);
            BeginBlendMode(BLEND_ADDITIVE);
            DrawGlow(Vector2{pipe.x - 16.0f * scale_k, g_y + 4.0f}, 148.0f * scale_k * flick, 36.0f * scale_k, Alpha(fc, 0.42f * flame_energy));
            DrawGlow(Vector2{pipe.x + 6.0f * scale_k, pipe.y - 4.0f * scale_k}, 78.0f * scale_k * flick, 56.0f * scale_k, Alpha(fc, 0.34f * flame_energy));
            EndBlendMode();
        }
        if (is_player && st.just_blew_engine) particles.EmitEngineBlow(to_world(a.engine_bay_pos.x), a.engine_bay_pos.y, st.speed_mps, true);
        for (int i = 0; i < puffs; ++i) {
            if (st.wheel_slip_ratio > 0.12f) {
                if (dry) particles.EmitTireSmoke(to_world(tire.x), tire.y, st.wheel_slip_ratio, st.speed_mps);
                else particles.EmitWheelWater(to_world(tire.x), tire.y, st.wheel_slip_ratio, st.speed_mps);
            }
            if (day.weather == Weather::RAIN && st.speed_mps > 9.0f) particles.EmitSpray(to_world(tire.x), tire.y, st.speed_mps);
            if (day.weather == Weather::SAND && st.speed_mps > 9.0f) particles.EmitDust(to_world(tire.x), tire.y, st.speed_mps);
            // A remapped Diesel rolls coal: the more fuel it is given, the thicker the cloud
            const float fuel = std::clamp(((is_player ? session.PlayerStats() : session.OpponentStats()).smoke - 0.30f) / 0.45f, 0.0f, 1.0f);
            const float soot_amt = std::min(1.0f, st.soot * (this_car.flame_style == 4 ? 1.45f : 1.0f) * (1.0f + 2.4f * fuel));
            if (soot_amt > 0.035f) particles.EmitSoot(to_world(pipe.x), pipe.y, a.exhaust_dir, soot_amt, st.speed_mps, fuel);
            if (st.nitro_firing) particles.EmitExhaustFlame(to_world(pipe.x), pipe.y, a.exhaust_dir, true, st.speed_mps, this_car.flame_style);
            else if (st.backfire_intensity * st.exhaust_flame > 0.30f) particles.EmitExhaustFlame(to_world(pipe.x), pipe.y, a.exhaust_dir, false, st.speed_mps, this_car.flame_style);
            if (is_player && st.engine_blown && !st.just_blew_engine) particles.EmitEngineBlow(to_world(a.engine_bay_pos.x), a.engine_bay_pos.y, st.speed_mps, false);
        }
    };

    if (opp_visible) {
        CarRenderAnchors a = car_renderer.DrawCar(db, *opponent_car, opp_pose);
        emit(session.Opponent(), a, false);
        particles.Draw(v.cam_m, v.ppm, v.anchor_x, p_st.speed_mps, -1.0e6f, kOppGround + 40.0f);
    }

    if (ghost_visible) {
        DrawTexturePro(ghost_picture_.texture, Rectangle{0.0f, 0.0f, static_cast<float>(ghost_picture_.texture.width), -static_cast<float>(ghost_picture_.texture.height)},
                       Rectangle{ghost_x - kGhostX, kOppGround - kGhostGround, static_cast<float>(kGhostW), static_cast<float>(kGhostH)}, Vector2{0.0f, 0.0f}, 0.0f, Color{150, 205, 255, 130});
    }

    if (session.Rules().roll_mps <= 0.0f) DrawChristmasTreeOnTrack(v.X(4.75f), kDividerY + 26.0f, session.TreeLightStep(), session.PlayerRedLight(), session.DeepStaged());

    CarRenderAnchors pa = car_renderer.DrawCar(db, player_car, player_pose);
    emit(p_st, pa, true);
    rear_wheel_ = pa.rear_wheel;
    particles.Draw(v.cam_m, v.ppm, v.anchor_x, p_st.speed_mps, kOppGround + 40.0f, 1.0e6f);

    DrawForeground(v);
    DrawWeather(v, day.weather, true);

    // Air streaks and a darkened rim of the frame at speed
    const float kmh = v.speed * 3.6f;
    const float rush = std::clamp((kmh - 140.0f) / 180.0f, 0.0f, 1.0f) + (p_st.nitro_firing ? 0.35f : 0.0f);
    if (rush > 0.01f) {
        for (int s = 0; s < 26; ++s) {
            float lane = Hash01(s, 77);
            float sx = screen_w + 300.0f - Wrap(v.cam_m * kPxPerM * (1.3f + lane) + s * 173.0f, screen_w + 700.0f);
            float sy = 70.0f + Hash01(s, 91) * (screen_h - 150.0f);
            float l = 110.0f + 240.0f * rush;
            DrawRectangleGradientH(static_cast<int>(sx), static_cast<int>(sy), static_cast<int>(l), (s % 3 == 0) ? 2 : 1,
                                   Color{215, 228, 255, 0}, Color{215, 228, 255, static_cast<unsigned char>(std::min(1.0f, rush) * 85.0f)});
        }
    }
    EndMode2D();
    const bool framed = view_ == CamView::PHOTO || view_ == CamView::SPLIT;
    if (framed) {
        Camera2D frame{};
        frame.zoom = view_ == CamView::PHOTO ? photo_scale_ : split_scale_;
        if (view_ == CamView::SPLIT) frame.offset.y = split_shift_;
        BeginMode2D(frame);
    }

    // Sunset / Dawn cinematic horizontal anamorphic lens flare & golden horizon accent
    if (day.hour == Hour::SUNSET && day.weather != Weather::FOG) {
        const float flare_k = (day.weather == Weather::RAIN) ? 0.42f : 0.85f;
        const float sun_x = static_cast<float>(screen_w) * 0.76f;
        const float sun_y = kHorizonY - 56.0f;
        BeginBlendMode(BLEND_ADDITIVE);
        DrawGlow(Vector2{sun_x, sun_y}, 460.0f, 165.0f, Color{255, 162, 76, static_cast<unsigned char>(64.0f * flare_k)});
        // Horizontal anamorphic streak across the lens
        DrawGlow(Vector2{sun_x, sun_y}, 920.0f, 11.0f, Color{255, 198, 120, static_cast<unsigned char>(86.0f * flare_k)});
        DrawGlow(Vector2{sun_x, sun_y}, 420.0f, 4.5f, Color{255, 240, 206, static_cast<unsigned char>(130.0f * flare_k)});
        // Subtle secondary anamorphic bokeh discs along optical axis
        DrawGlow(Vector2{sun_x - 240.0f, sun_y + 44.0f}, 42.0f, 42.0f, Color{255, 148, 86, static_cast<unsigned char>(34.0f * flare_k)});
        DrawGlow(Vector2{sun_x - 420.0f, sun_y + 78.0f}, 24.0f, 24.0f, Color{255, 212, 130, static_cast<unsigned char>(28.0f * flare_k)});
        // Warm golden sunlight wash grazing the track surface
        DrawRectangleGradientV(0, static_cast<int>(kHorizonY - 12.0f), screen_w, 92, Color{255, 152, 74, static_cast<unsigned char>(36.0f * flare_k)}, Color{255, 152, 74, 0});
        EndBlendMode();
    }

    // Rain droplets beading and streaking along camera lens perimeter
    if (day.weather == Weather::RAIN) {
        const float lens_k = std::clamp((kmh - 38.0f) / 180.0f, 0.25f, 1.0f);
        for (int d = 0; d < 22; ++d) {
            const float life = Wrap(now * (0.36f + 0.38f * Hash01(d, 93)) + Hash01(d, 94), 1.0f);
            const bool right_side = (d % 2) == 0;
            const float bx = right_side ? screen_w - 16.0f - Hash01(d, 95) * 200.0f : 16.0f + Hash01(d, 95) * 200.0f;
            const float by = 42.0f + Hash01(d, 96) * (screen_h - 104.0f) + life * (16.0f + 24.0f * lens_k);
            const float rad = 3.0f + Hash01(d, 97) * 4.8f;
            const float fade = std::sin(life * PI) * (0.45f + 0.55f * lens_k);
            DrawEllipse(static_cast<int>(bx), static_cast<int>(by), rad * (1.0f + 0.95f * lens_k), rad * 0.72f, Color{196, 224, 255, static_cast<unsigned char>(62.0f * fade)});
            DrawEllipseLines(static_cast<int>(bx), static_cast<int>(by), rad * (1.0f + 0.95f * lens_k), rad * 0.72f, Color{230, 244, 255, static_cast<unsigned char>(42.0f * fade)});
            DrawCircleV(Vector2{bx - rad * 0.25f, by - rad * 0.22f}, rad * 0.26f, Color{255, 255, 255, static_cast<unsigned char>(135.0f * fade)});
        }
    }

    // Streaks coming in from the corners at very high speed, blue with the nitro open
    const float dive = std::clamp((kmh - 250.0f) / 110.0f, 0.0f, 1.0f) + (p_st.nitro_firing ? 0.45f : 0.0f);
    if (dive > 0.02f) {
        const Color streak = p_st.nitro_firing ? Color{120, 190, 255, 255} : Color{226, 234, 250, 255};
        const Vector2 eye{screen_w * 0.56f, screen_h * 0.56f};
        for (int i = 0; i < 28; ++i) {
            const float a = 6.2831853f * (static_cast<float>(i) + Hash01(i, 12)) / 28.0f;
            const float run = Wrap(Hash01(i, 40) + now * (1.4f + Hash01(i, 7)), 1.0f);
            const float r0 = 560.0f + static_cast<float>(screen_w - 1280) * 0.5f + 220.0f * run;
            const float r1 = r0 + 90.0f + 130.0f * std::min(1.0f, dive);
            const Vector2 d{std::cos(a), std::sin(a) * 0.62f};
            DrawLineEx(Vector2{eye.x + d.x * r0, eye.y + d.y * r0}, Vector2{eye.x + d.x * r1, eye.y + d.y * r1}, 2.0f, Alpha(streak, std::min(1.0f, dive) * 0.34f * run));
        }
    }

    const unsigned char vig = static_cast<unsigned char>(90.0f + 80.0f * std::min(1.0f, rush));
    DrawRectangleGradientH(0, 0, 170, screen_h, Color{0, 0, 0, vig}, Color{0, 0, 0, 0});
    DrawRectangleGradientH(screen_w - 170, 0, 170, screen_h, Color{0, 0, 0, 0}, Color{0, 0, 0, vig});
    DrawRectangleGradientV(0, 0, screen_w, 90, Color{0, 0, 0, 120}, Color{0, 0, 0, 0});
    if (p_st.nitro_firing) {
        const float np = 0.82f + 0.18f * std::sin(now * 26.0f);
        BeginBlendMode(BLEND_ADDITIVE);
        DrawGlow(Vector2{0.0f, screen_h * 0.62f}, 440.0f, 520.0f, Color{36, 175, 255, static_cast<unsigned char>(82.0f * np)});
        DrawGlow(Vector2{static_cast<float>(screen_w), screen_h * 0.62f}, 440.0f, 520.0f, Color{36, 175, 255, static_cast<unsigned char>(82.0f * np)});
        DrawRectangleGradientH(0, 0, 120, screen_h, Color{24, 195, 255, static_cast<unsigned char>(64.0f * np)}, Color{24, 195, 255, 0});
        DrawRectangleGradientH(screen_w - 120, 0, 120, screen_h, Color{24, 195, 255, 0}, Color{24, 195, 255, static_cast<unsigned char>(64.0f * np)});
        EndBlendMode();
    }

    // Subtle Photo-Finish Shutter Flash on every finish line crossing, plus dramatic Close-Gap Banner when neck-and-neck
    if (!framed && session.Phase() != RacePhase::BURNOUT && session.Phase() != RacePhase::STAGING && !session.Rules().endless) {
        const float target_m = session.TargetDistanceM();
        if (has_opp) {
            const VehicleSimState& o = session.Opponent();
            const float lead_m = std::max(p_st.position_m, o.position_m);
            const float gap_m = std::abs(p_st.position_m - o.position_m);
            if (!photo_triggered_ && lead_m >= target_m && gap_m <= 6.5f) {
                photo_triggered_ = true;
                solo_finish_flashed_ = true;
                photo_flash_ = 1.0f;
                photo_banner_ = 2.6f;
                photo_gap_m_ = gap_m;
                photo_player_won_ = p_st.position_m >= o.position_m;
            }
        }
        if (!solo_finish_flashed_ && p_st.position_m >= target_m) {
            solo_finish_flashed_ = true;
            photo_flash_ = std::max(photo_flash_, 0.55f);
        }
        photo_flash_ = std::max(0.0f, photo_flash_ - dt * 2.8f);
        photo_banner_ = std::max(0.0f, photo_banner_ - dt);
        if (photo_flash_ > 0.01f) {
            DrawRectangle(0, 0, screen_w, screen_h, Color{255, 255, 255, static_cast<unsigned char>(photo_flash_ * 175.0f)});
        }
        if (photo_banner_ > 0.01f) {
            const float a = std::clamp(photo_banner_ * 1.8f, 0.0f, 1.0f);
            const Color accent = photo_player_won_ ? Color{212, 255, 0, static_cast<unsigned char>(255.0f * a)} : Color{255, 31, 110, static_cast<unsigned char>(255.0f * a)};
            const char* gap_s = photo_gap_m_ < 1.0f
                ? TextFormat("PHOTO-FINISH  //  %.0f CM!", photo_gap_m_ * 100.0f)
                : TextFormat("PHOTO-FINISH  //  %.2f M!", photo_gap_m_);
            const int tw = MeasureText(gap_s, 28);
            const Rectangle plate{screen_w * 0.5f - tw * 0.5f - 28.0f, 76.0f, static_cast<float>(tw) + 56.0f, 46.0f};
            DrawRectangleRec(plate, Color{8, 10, 14, static_cast<unsigned char>(235.0f * a)});
            DrawRectangleLinesEx(plate, 2.2f, accent);
            DrawText(gap_s, static_cast<int>(plate.x + 28.0f), static_cast<int>(plate.y + 9.0f), 28, accent);
        }
    }
    if (framed) EndMode2D();
}

void TrackRenderer::DrawGarageShowroom(int screen_w, int screen_h, bool is_dyno_room, float dyno_roller_rot) {
    auto ensure_room = [&](int slot, const char* path) -> Texture2D& {
        Texture2D& r = rooms_[static_cast<size_t>(slot)];
        if (r.id == 0 && !rooms_tried_[static_cast<size_t>(slot)]) {
            rooms_tried_[static_cast<size_t>(slot)] = true;
            const Image img = FindSpriteImage(path);
            if (img.data != nullptr) {
                r = LoadTextureFromImage(img);
                UnloadImage(img);
                SetTextureFilter(r, TEXTURE_FILTER_BILINEAR);
            }
        }
        return r;
    };
    const int theme = is_dyno_room ? 0 : std::clamp(garage_theme_, 0, 3);
    Texture2D* active_room = nullptr;
    bool custom_theme_art = false;
    if (is_dyno_room) {
        Texture2D& d = ensure_room(1, "assets/scenery/dyno.png");
        if (d.id != 0) active_room = &d;
    } else {
        if (theme == 1) {
            Texture2D& r = ensure_room(2, "assets/scenery/garagem_jdm.png");
            if (r.id != 0) { active_room = &r; custom_theme_art = true; }
        } else if (theme == 2) {
            Texture2D& r = ensure_room(3, "assets/scenery/garagem_hangar.png");
            if (r.id != 0) { active_room = &r; custom_theme_art = true; }
        } else if (theme == 3) {
            Texture2D& r = ensure_room(4, "assets/scenery/garagem_studio.png");
            if (r.id != 0) { active_room = &r; custom_theme_art = true; }
        }
        if (active_room == nullptr && theme != 3) {
            Texture2D& base = ensure_room(0, "assets/scenery/garagem.png");
            if (base.id != 0) active_room = &base;
        }
    }

    const float floor_y = static_cast<float>(screen_h) * 0.60f;
    const float left = Video::Left();
    const float vw = Video::Width();
    if (active_room != nullptr && active_room->id != 0) {
        const Texture2D& room = *active_room;
        Color room_tint = WHITE;
        if (!is_dyno_room && !custom_theme_art) {
            if (theme == 1) room_tint = Color{98, 118, 188, 255};
            else if (theme == 2) room_tint = Color{236, 174, 128, 255};
        }
        DrawTexturePro(room, Rectangle{0.0f, 0.0f, static_cast<float>(room.width), static_cast<float>(room.height)},
                       Rectangle{0.0f, 0.0f, static_cast<float>(screen_w), static_cast<float>(screen_h)}, Vector2{0.0f, 0.0f}, 0.0f, room_tint);
        if (const float side = -left; side > 0.0f) {
            const float w = static_cast<float>(screen_w), h = static_cast<float>(screen_h);
            const float src = static_cast<float>(room.width) * side / w;
            DrawTexturePro(room, Rectangle{0.0f, 0.0f, -src, static_cast<float>(room.height)}, Rectangle{-side, 0.0f, side, h}, Vector2{0.0f, 0.0f}, 0.0f, room_tint);
            DrawTexturePro(room, Rectangle{static_cast<float>(room.width) - src, 0.0f, -src, static_cast<float>(room.height)}, Rectangle{w, 0.0f, side, h}, Vector2{0.0f, 0.0f}, 0.0f, room_tint);
            DrawRectangleGradientH(static_cast<int>(-side), 0, static_cast<int>(side), screen_h, Color{6, 8, 13, 210}, Color{6, 8, 13, 0});
            DrawRectangleGradientH(screen_w, 0, static_cast<int>(side), screen_h, Color{6, 8, 13, 0}, Color{6, 8, 13, 210});
        }
        CarRenderer::SetShowroom(active_room);
    } else if (!is_dyno_room && theme == 3) {
        // Estúdio Escuro Minimalista (photographic obsidian cyclorama + softbox LEDs)
        DrawRectangleGradientV(static_cast<int>(left), 0, static_cast<int>(vw), static_cast<int>(floor_y), Color{7, 8, 12, 255}, Color{22, 25, 34, 255});
        DrawRectangleGradientV(static_cast<int>(left), static_cast<int>(floor_y), static_cast<int>(vw), screen_h - static_cast<int>(floor_y), Color{18, 20, 27, 255}, Color{5, 6, 9, 255});
        DrawLineEx(Vector2{left, floor_y}, Vector2{left + vw, floor_y}, 1.5f, Color{255, 255, 255, 36});
        BeginBlendMode(BLEND_ADDITIVE);
        for (float sx : {290.0f, 640.0f, 990.0f}) {
            DrawRectangleRec(Rectangle{sx - 115.0f, 18.0f, 230.0f, 9.0f}, Color{236, 244, 255, 225});
            DrawGlow(Vector2{sx, 24.0f}, 260.0f, 52.0f, Color{220, 235, 255, 86});
            DrawGlow(Vector2{sx, floor_y * 0.58f}, 240.0f, 260.0f, Color{190, 208, 235, 28});
            DrawGlow(Vector2{sx, floor_y + 72.0f}, 220.0f, 38.0f, Color{190, 210, 240, 26});
        }
        EndBlendMode();
        CarRenderer::SetShowroom(nullptr);
    } else {
        DrawRectangleGradientV(0, 0, screen_w, static_cast<int>(floor_y), Color{17, 19, 28, 255}, Color{38, 42, 58, 255});
        DrawRectangleGradientV(0, static_cast<int>(floor_y), screen_w, screen_h - static_cast<int>(floor_y), Color{44, 48, 62, 255}, Color{17, 18, 25, 255});
        CarRenderer::SetShowroom(nullptr);
    }

    // Procedural atmosphere lighting for JDM Néon & Hangar Pôr-do-Sol themes
    const float t = static_cast<float>(GetTime());
    if (!is_dyno_room && !custom_theme_art && theme == 1) {
        // Oficina JDM Tóquio Néon: deep midnight indigo wash + glowing cyan & magenta LED tubes + wet floor sheen
        DrawRectangleRec(Rectangle{left, 0.0f, vw, static_cast<float>(screen_h)}, Color{12, 8, 34, 96});
        const float pulse = 0.88f + 0.12f * std::sin(t * 2.1f);
        BeginBlendMode(BLEND_ADDITIVE);
        // Overhead cyan & magenta neon light bars
        DrawRectangleRec(Rectangle{150.0f, 14.0f, 340.0f, 7.0f}, Color{48, 232, 255, 235});
        DrawGlow(Vector2{320.0f, 22.0f}, 340.0f, 76.0f, Color{36, 218, 255, static_cast<unsigned char>(115.0f * pulse)});
        DrawRectangleRec(Rectangle{760.0f, 14.0f, 360.0f, 7.0f}, Color{255, 42, 148, 235});
        DrawGlow(Vector2{940.0f, 22.0f}, 350.0f, 76.0f, Color{255, 34, 138, static_cast<unsigned char>(110.0f * pulse)});
        // Vertical neon column tubes on left/right walls
        DrawRectangleRec(Rectangle{282.0f, 84.0f, 5.0f, 280.0f}, Color{48, 232, 255, 190});
        DrawGlow(Vector2{284.0f, 224.0f}, 44.0f, 180.0f, Color{36, 218, 255, 62});
        DrawRectangleRec(Rectangle{1012.0f, 84.0f, 5.0f, 280.0f}, Color{255, 42, 148, 190});
        DrawGlow(Vector2{1014.0f, 224.0f}, 44.0f, 180.0f, Color{255, 34, 138, 62});
        // Glossy floor neon reflections
        DrawGlow(Vector2{390.0f, floor_y + 88.0f}, 360.0f, 58.0f, Color{36, 215, 255, 46});
        DrawGlow(Vector2{910.0f, floor_y + 88.0f}, 360.0f, 58.0f, Color{255, 34, 138, 44});
        EndBlendMode();
    } else if (!is_dyno_room && !custom_theme_art && theme == 2) {
        // Hangar Drag Pôr-do-Sol: warm amber/crimson sunset sky band + golden light shafts + warm tarmac glow
        DrawRectangleGradientV(static_cast<int>(left), 0, static_cast<int>(vw), static_cast<int>(floor_y * 0.65f), Color{255, 128, 42, 92}, Color{110, 24, 38, 36});
        BeginBlendMode(BLEND_ADDITIVE);
        DrawGlow(Vector2{680.0f, 92.0f}, 620.0f, 165.0f, Color{255, 166, 64, 96});
        DrawGlow(Vector2{980.0f, 150.0f}, 420.0f, 140.0f, Color{255, 92, 48, 72});
        // Warm overhead sodium hangar lamps
        for (float lx : {280.0f, 640.0f, 1000.0f}) {
            DrawRectangleRec(Rectangle{lx - 64.0f, 14.0f, 128.0f, 7.0f}, Color{255, 224, 148, 220});
            DrawGlow(Vector2{lx, 24.0f}, 170.0f, 58.0f, Color{255, 186, 86, 88});
        }
        DrawGlow(Vector2{660.0f, floor_y + 86.0f}, 540.0f, 62.0f, Color{255, 142, 58, 42});
        EndBlendMode();
    }

    // Living Garage: soft overhead volumetric spotlight beams adapted to all 4 themes + drifting lit dust motes
    BeginBlendMode(BLEND_ADDITIVE);
    if (!is_dyno_room) {
        const float pulse = 0.90f + 0.10f * std::sin(t * 1.35f);
        auto draw_beam = [&](float top_x, float bot_x, float top_w, float bot_w, Color col) {
            const float by = floor_y + 110.0f;
            DrawTriangle(Vector2{top_x - top_w * 0.5f, 0.0f}, Vector2{bot_x - bot_w * 0.5f, by}, Vector2{bot_x + bot_w * 0.5f, by}, col);
            DrawTriangle(Vector2{top_x - top_w * 0.5f, 0.0f}, Vector2{bot_x + bot_w * 0.5f, by}, Vector2{top_x + top_w * 0.5f, 0.0f}, col);
        };
        if (theme == 1) {
            // Oficina JDM Néon: cyan & magenta volumetric light shafts
            draw_beam(280.0f, 340.0f, 90.0f, 320.0f, Color{40, 224, 255, static_cast<unsigned char>(18.0f * pulse)});
            draw_beam(620.0f, 640.0f, 110.0f, 360.0f, Color{255, 52, 168, static_cast<unsigned char>(15.0f * pulse)});
        } else if (theme == 2) {
            // Hangar Pôr-do-Sol: angled warm golden sunset shafts
            draw_beam(260.0f, 410.0f, 120.0f, 360.0f, Color{255, 178, 84, static_cast<unsigned char>(20.0f * pulse)});
            draw_beam(580.0f, 760.0f, 140.0f, 420.0f, Color{255, 138, 62, static_cast<unsigned char>(16.0f * pulse)});
        } else if (theme == 3) {
            // Estúdio Escuro: crisp photographic softbox beams
            draw_beam(310.0f, 340.0f, 110.0f, 320.0f, Color{220, 234, 255, static_cast<unsigned char>(16.0f * pulse)});
            draw_beam(600.0f, 610.0f, 130.0f, 360.0f, Color{220, 234, 255, static_cast<unsigned char>(14.0f * pulse)});
        } else {
            // Garagem Betão: cool industrial overhead halogen cones
            draw_beam(270.0f, 310.0f, 96.0f, 330.0f, Color{210, 228, 255, static_cast<unsigned char>(17.0f * pulse)});
            draw_beam(590.0f, 610.0f, 108.0f, 350.0f, Color{210, 228, 255, static_cast<unsigned char>(15.0f * pulse)});
        }
    }
    for (int i = 0; i < 46; ++i) {
        const float depth = 0.4f + 0.6f * Hash01(i, 21);
        const float x = Wrap(Hash01(i, 22) * 760.0f + t * (3.0f + 6.0f * depth) + std::sin(t * 0.31f + static_cast<float>(i)) * 16.0f, 760.0f);
        const float y = 80.0f + Wrap(Hash01(i, 23) * 420.0f + t * 5.0f * depth + std::sin(t * 0.47f + static_cast<float>(i) * 1.7f) * 9.0f, 420.0f);
        const float blink = 0.55f + 0.45f * std::sin(t * 0.9f + static_cast<float>(i) * 2.3f);
        const unsigned char ma = static_cast<unsigned char>(120.0f * depth * blink);
        Color mc{206, 222, 255, ma};
        if (theme == 1) mc = (i % 2 == 0) ? Color{72, 235, 255, ma} : Color{255, 84, 178, ma};
        else if (theme == 2) mc = Color{255, 206, 128, ma};
        else if (theme == 3) mc = Color{230, 236, 248, static_cast<unsigned char>(ma * 0.75f)};
        DrawGlow(Vector2{x, y}, 2.0f + 2.6f * depth, 2.0f + 2.6f * depth, mc);
    }
    EndBlendMode();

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
