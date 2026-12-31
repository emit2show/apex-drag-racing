#include "car_renderer.h"
#include "icon_art.h"
#include "../ui/hud_art.h"
#include "hand_paint.h"
#include "vinyl_art.h"
#include "wheel_art.h"
#include "fx_textures.h"

#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>

namespace drag {

namespace {

Color BlendColor(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t)
    };
}

Color ScaleBrightness(Color c, float factor) {
    return Color{
        static_cast<unsigned char>(std::clamp(c.r * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.g * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.b * factor, 0.0f, 255.0f)),
        c.a
    };
}

Vector2 RotateAround(Vector2 pt, Vector2 pivot, float sin_a, float cos_a) {
    float dx = pt.x - pivot.x;
    float dy = pt.y - pivot.y;
    return Vector2{
        pivot.x + dx * cos_a - dy * sin_a,
        pivot.y + dx * sin_a + dy * cos_a
    };
}

void DrawConvexPolyFilled(const std::vector<Vector2>& pts, Color col) {
    if (pts.size() < 3) return;
    Vector2 center{0.0f, 0.0f};
    for (const auto& p : pts) {
        center.x += p.x;
        center.y += p.y;
    }
    center.x /= static_cast<float>(pts.size());
    center.y /= static_cast<float>(pts.size());

    for (size_t i = 0; i < pts.size(); ++i) {
        Vector2 p0 = pts[i];
        Vector2 p1 = pts[(i + 1) % pts.size()];
        // Draw both windings or ensure CCW for Raylib DrawTriangle
        float cross = (p0.x - center.x) * (p1.y - center.y) - (p0.y - center.y) * (p1.x - center.x);
        if (cross <= 0.0f) {
            DrawTriangle(center, p0, p1, col);
        } else {
            DrawTriangle(center, p1, p0, col);
        }
    }
}

void DrawWheelDetailed(Vector2 center,
                       float tire_r,
                       float rim_ratio,
                       int rim_style,
                       Color rim_col,
                       Color caliper_col,
                       float wheel_rot_rad,
                       bool is_slick,
                       int tire_style = 0) {
    // 1. Multi-layer photorealistic rubber tire with curved sidewall volume, tread bevel & recessed rim bead
    DrawCircleV(center, tire_r, Color{18, 20, 24, 255});
    DrawRing(center, tire_r * 0.93f, tire_r, 0.0f, 360.0f, 40, Color{10, 11, 14, 255});
    // Soft upper studio sheen on rubber shoulder & darker lower compression zone
    DrawRing(center, tire_r * 0.78f, tire_r * 0.92f, 205.0f, 335.0f, 28, Color{54, 58, 68, 200});
    DrawRing(center, tire_r * 0.82f, tire_r * 0.88f, 230.0f, 310.0f, 20, Color{72, 78, 90, 130});
    DrawRing(center, tire_r * 0.77f, tire_r * 0.91f, 20.0f, 160.0f, 28, Color{24, 27, 32, 225});
    // Subtle sidewall molding rib
    DrawRing(center, tire_r * 0.75f, tire_r * 0.78f, 0.0f, 360.0f, 36, Color{34, 38, 46, 165});

    float rim_r = tire_r * rim_ratio;

    // 1b. Sidewall visual styling (adapts automatically to rim size & tire profile!)
    const float sw = std::max(2.0f, tire_r - rim_r);
    const float mid_r = rim_r + sw * 0.50f;
    const float deg = wheel_rot_rad * 57.29578f;
    auto draw_stencil = [&](Color c1, Color c2) {
        const float r_in = std::max(rim_r + sw * 0.24f, mid_r - sw * 0.16f);
        const float r_out = std::min(tire_r - sw * 0.18f, mid_r + sw * 0.18f);
        if (r_out <= r_in + 0.6f) return;
        // Segmented racing stencil lettering on opposite sides of the sidewall (rotates with wheel)
        static constexpr float kSegs[6][2] = {{0.0f, 9.0f}, {12.0f, 21.0f}, {24.0f, 33.0f}, {36.0f, 45.0f}, {51.0f, 60.0f}, {63.0f, 72.0f}};
        for (int i = 0; i < 6; ++i) {
            DrawRing(center, r_in, r_out, deg + 16.0f + kSegs[i][0], deg + 16.0f + kSegs[i][1], 4, c1);
            DrawRing(center, r_in, r_out, deg + 196.0f + kSegs[i][0], deg + 196.0f + kSegs[i][1], 4, c2);
        }
        // Subtle twin racing accent dashes between the two lettering arcs
        const float thin_in = mid_r - sw * 0.06f;
        const float thin_out = mid_r + sw * 0.06f;
        DrawRing(center, thin_in, thin_out, deg + 128.0f, deg + 146.0f, 6, Color{c1.r, c1.g, c1.b, 150});
        DrawRing(center, thin_in, thin_out, deg + 308.0f, deg + 326.0f, 6, Color{c2.r, c2.g, c2.b, 150});
    };

    if (tire_style == 0) {
        if (is_slick) draw_stencil(Color{245, 208, 46, 232}, Color{238, 242, 248, 224});
    } else if (tire_style == 2) {
        draw_stencil(Color{242, 245, 250, 235}, Color{242, 245, 250, 235});
    } else if (tire_style == 3) {
        draw_stencil(Color{250, 212, 42, 238}, Color{250, 212, 42, 238});
    } else if (tire_style == 4) {
        draw_stencil(Color{212, 255, 0, 238}, Color{212, 255, 0, 238});
    } else if (tire_style == 5) {
        draw_stencil(Color{245, 52, 68, 238}, Color{245, 52, 68, 238});
    } else if (tire_style == 6) {
        // Classic wide vintage whitewall
        const float r_in = rim_r + sw * 0.14f;
        const float r_out = rim_r + sw * 0.68f;
        if (r_out > r_in + 1.0f) {
            DrawRing(center, r_in, r_out, 0.0f, 360.0f, 40, Color{236, 234, 226, 242});
            DrawRing(center, r_in, r_in + sw * 0.05f, 0.0f, 360.0f, 36, Color{178, 176, 170, 180});
        }
    } else if (tire_style == 7) {
        // Classic muscle-car thin redline stripe
        const float r_in = mid_r - sw * 0.08f;
        const float r_out = mid_r + sw * 0.08f;
        DrawRing(center, r_in, r_out, 0.0f, 360.0f, 40, Color{232, 38, 52, 238});
    } else if (tire_style == 8) {
        // Kinetic Street Acid Volt thin stripe
        const float r_in = mid_r - sw * 0.08f;
        const float r_out = mid_r + sw * 0.08f;
        DrawRing(center, r_in, r_out, 0.0f, 360.0f, 40, Color{212, 255, 0, 238});
    }

    // 2. Deep inner wheel barrel & recessed bead groove
    DrawRing(center, rim_r, rim_r * 1.045f, 0.0f, 360.0f, 36, Color{8, 9, 12, 245});
    DrawCircleV(center, rim_r, Color{13, 15, 19, 255});
    DrawRing(center, rim_r * 0.82f, rim_r * 0.96f, 0.0f, 360.0f, 36, Color{34, 38, 46, 255});
    DrawRing(center, rim_r * 0.88f, rim_r * 0.96f, 210.0f, 330.0f, 20, Color{62, 68, 82, 160});

    // 3. Stationary Ventilated / Cross-Drilled Brake Rotor + Sculpted 6-Piston Caliper
    float rotor_r = rim_r * 0.78f;
    DrawRing(center, rotor_r * 0.34f, rotor_r, 0.0f, 360.0f, 36, Color{162, 170, 182, 255});
    DrawRing(center, rotor_r * 0.34f, rotor_r * 0.44f, 0.0f, 360.0f, 24, Color{42, 46, 54, 255}); // anodized rotor hat
    DrawRing(center, rotor_r * 0.56f, rotor_r * 0.60f, 0.0f, 360.0f, 28, Color{122, 128, 140, 190});
    DrawRing(center, rotor_r * 0.78f, rotor_r * 0.82f, 0.0f, 360.0f, 28, Color{192, 198, 210, 150});
    for (int s = 0; s < 10; ++s) {
        float sa = wheel_rot_rad + s * (6.2831853f / 10.0f);
        Vector2 s0{center.x + std::cos(sa) * (rotor_r * 0.46f), center.y + std::sin(sa) * (rotor_r * 0.46f)};
        Vector2 s1{center.x + std::cos(sa + 0.16f) * (rotor_r * 0.93f), center.y + std::sin(sa + 0.16f) * (rotor_r * 0.93f)};
        DrawLineEx(s0, s1, std::max(1.0f, rim_r * 0.028f), Color{64, 68, 78, 225});
    }
    // Sculpted 6-piston Brembo-style brake caliper with bevel & center bridge
    DrawRing(center, rotor_r * 0.52f, rotor_r * 1.09f, 144.0f, 214.0f, 14, ScaleBrightness(caliper_col, 0.65f));
    DrawRing(center, rotor_r * 0.56f, rotor_r * 1.04f, 147.0f, 211.0f, 14, caliper_col);
    DrawRing(center, rotor_r * 0.68f, rotor_r * 0.94f, 155.0f, 203.0f, 10, ScaleBrightness(caliper_col, 1.32f));
    DrawRing(center, rotor_r * 0.76f, rotor_r * 0.82f, 168.0f, 190.0f, 6, Color{240, 244, 250, 210}); // caliper logo highlight

    // 4a. Wheels with artwork: rim_col.a == 0 keeps the factory finish and rgb is then the ambient light
    if (rim_style >= kFirstArtRim) {
        const float ambient = rim_col.a == 0 ? rim_col.r / 255.0f : 1.0f;
        if (DrawRimArt(rim_style, center, rim_r, wheel_rot_rad, rim_col, ambient)) {
            // Subtle curved top studio rim highlight over factory art rims for 3D depth
            DrawRing(center, rim_r * 0.92f, rim_r * 0.99f, 215.0f, 325.0f, 20, Color{255, 255, 255, static_cast<unsigned char>(48.0f * ambient)});
            return;
        }
        rim_col = Color{170, 174, 180, 255};
    }

    // 4b. Outer Machined / Polished Rim Barrel Lip
    bool polished_lip = (rim_style == 3 || rim_style == 5 || rim_style == 6 || rim_style == 8);
    Color lip_col = polished_lip ? Color{234, 238, 246, 255} : ScaleBrightness(rim_col, 1.16f);
    float lip_inner = (rim_style == 5) ? 0.80f : 0.88f; // Deep-dish stepped lip on style 5
    DrawRing(center, rim_r * lip_inner, rim_r, 0.0f, 360.0f, 36, lip_col);
    DrawRing(center, rim_r * (lip_inner - 0.03f), rim_r * lip_inner, 0.0f, 360.0f, 32, ScaleBrightness(lip_col, 0.65f));

    Color hi_spoke = ScaleBrightness(rim_col, 1.22f);
    Color sh_spoke = ScaleBrightness(rim_col, 0.58f);

    // 5. 10 Distinct Authentic Rotating Rim Geometries!
    if (rim_style == 7) {
        // Style 7: Rally / Group-B Aero Turbofan Disc with cooling vanes!
        DrawCircleV(center, rim_r * 0.85f, ScaleBrightness(rim_col, 0.96f));
        DrawRing(center, rim_r * 0.56f, rim_r * 0.60f, 0.0f, 360.0f, 28, sh_spoke);
        for (int i = 0; i < 16; ++i) {
            float a = wheel_rot_rad + i * (6.2831853f / 16.0f);
            Vector2 p0{center.x + std::cos(a) * (rim_r * 0.58f), center.y + std::sin(a) * (rim_r * 0.58f)};
            Vector2 p1{center.x + std::cos(a + 0.14f) * (rim_r * 0.87f), center.y + std::sin(a + 0.14f) * (rim_r * 0.87f)};
            DrawLineEx(p0, p1, std::max(1.4f, rim_r * 0.065f), sh_spoke);
        }
    } else if (rim_style == 3 || rim_style == 9) {
        // Style 3: Classic BBS Cross-Mesh (10 Y-branches) | Style 9: Forged GT3 / Supercar Y-Spoke (7 Y-branches)
        int branches = (rim_style == 3) ? 10 : 7;
        float stem_t = std::max(1.4f, rim_r * ((rim_style == 3) ? 0.075f : 0.095f));
        float fork_spread = (rim_style == 3) ? 0.20f : 0.25f;
        for (int i = 0; i < branches; ++i) {
            float a = wheel_rot_rad + i * (6.2831853f / branches);
            Vector2 p_hub{center.x + std::cos(a) * (rim_r * 0.22f), center.y + std::sin(a) * (rim_r * 0.22f)};
            Vector2 p_mid{center.x + std::cos(a) * (rim_r * 0.46f), center.y + std::sin(a) * (rim_r * 0.46f)};
            Vector2 p_l{center.x + std::cos(a - fork_spread) * (rim_r * 0.88f), center.y + std::sin(a - fork_spread) * (rim_r * 0.88f)};
            Vector2 p_r{center.x + std::cos(a + fork_spread) * (rim_r * 0.88f), center.y + std::sin(a + fork_spread) * (rim_r * 0.88f)};
            DrawLineEx(p_hub, p_mid, stem_t * 1.15f, rim_col);
            DrawLineEx(p_mid, p_l, stem_t * 0.85f, rim_col);
            DrawLineEx(p_mid, p_r, stem_t * 0.85f, hi_spoke);
        }
    } else {
        // Styles 0, 1, 2, 4, 5, 6, 8: Multi-spoke with 3D beveled edge highlight!
        int spokes = 5;
        float thick = rim_r * 0.16f;
        if (rim_style == 0) { spokes = 5; thick = rim_r * 0.16f; }       // OEM 5-Spoke Alloy
        else if (rim_style == 1) { spokes = 6; thick = rim_r * 0.175f; } // Volk Racing TE37 Concave 6-Spoke
        else if (rim_style == 2) { spokes = 5; thick = rim_r * 0.125f; } // Thin Advan / RPF1 Sport
        else if (rim_style == 4) { spokes = 10; thick = rim_r * 0.088f; }// Twin-5 Split Spoke
        else if (rim_style == 5) { spokes = 5; thick = rim_r * 0.19f; }  // Work Meister Deep-Dish 5-Spoke
        else if (rim_style == 6) { spokes = 5; thick = rim_r * 0.22f; }  // Weld Racing Pro Drag Star
        else if (rim_style == 8) { spokes = 5; thick = rim_r * 0.185f; } // Classic Torq-Thrust / Cragar Mag

        float outer_reach = (rim_style == 5) ? 0.81f : 0.89f;
        for (int i = 0; i < spokes; ++i) {
            float a = wheel_rot_rad + (static_cast<float>(i) / spokes) * 6.2831853f;
            if (rim_style == 4 && (i % 2 == 1)) {
                a -= 0.24f; // Paired Twin-5 spokes
            }
            Vector2 p0{center.x + std::cos(a) * (rim_r * 0.20f), center.y + std::sin(a) * (rim_r * 0.20f)};
            Vector2 p1{center.x + std::cos(a) * (rim_r * outer_reach), center.y + std::sin(a) * (rim_r * outer_reach)};
            DrawLineEx(p0, p1, std::max(2.0f, thick * 1.16f), sh_spoke);
            DrawLineEx(p0, p1, std::max(1.5f, thick), rim_col);
            // Bright machined spoke ridge highlight
            Vector2 h1{center.x + std::cos(a - 0.03f) * (rim_r * (outer_reach - 0.03f)),
                       center.y + std::sin(a - 0.03f) * (rim_r * (outer_reach - 0.03f))};
            DrawLineEx(p0, h1, std::max(1.0f, thick * 0.36f), hi_spoke);

            // Drag Weld window cutout slot inside thick drag spokes
            if (rim_style == 6) {
                Vector2 w0{center.x + std::cos(a) * (rim_r * 0.38f), center.y + std::sin(a) * (rim_r * 0.38f)};
                Vector2 w1{center.x + std::cos(a) * (rim_r * 0.68f), center.y + std::sin(a) * (rim_r * 0.68f)};
                DrawLineEx(w0, w1, std::max(1.0f, thick * 0.34f), Color{22, 24, 28, 245});
            }
        }
    }

    // 6. Beadlock ring bolts (style 6 Drag Beadlock) or 3-piece rivets (style 5 Deep Dish)
    if (rim_style == 6 || rim_style == 5) {
        int bolts = (rim_style == 6) ? 14 : 18;
        Color bcol = (rim_style == 6) ? Color{245, 192, 32, 255} : Color{190, 196, 206, 240};
        float br = (rim_style == 6) ? 0.93f : 0.82f;
        for (int b = 0; b < bolts; ++b) {
            float a = wheel_rot_rad + b * (6.2831853f / bolts);
            Vector2 bp{center.x + std::cos(a) * (rim_r * br), center.y + std::sin(a) * (rim_r * br)};
            DrawCircleV(bp, std::max(1.2f, rim_r * 0.042f), bcol);
        }
    }

    // 7. Center Hub Bowl, 5 Lug Nuts & Center Cap
    DrawCircleV(center, rim_r * 0.25f, ScaleBrightness(rim_col, 0.72f));
    for (int l = 0; l < 5; ++l) {
        float la = wheel_rot_rad + l * (6.2831853f / 5.0f);
        Vector2 lp{center.x + std::cos(la) * (rim_r * 0.17f), center.y + std::sin(la) * (rim_r * 0.17f)};
        DrawCircleV(lp, std::max(1.0f, rim_r * 0.036f), Color{215, 220, 230, 245});
    }
    Color cap_col = (rim_style == 3 || rim_style == 7) ? Color{205, 38, 38, 255} : Color{32, 35, 42, 255};
    DrawCircleV(center, rim_r * 0.105f, cap_col);
}

}  // namespace

CarRenderer::~CarRenderer() {
    if (IsWindowReady()) UnloadCachedTextures();
}

float CarRenderer::RimRatio(const ChassisDef& chassis, const OwnedCar& owned) {
    const float rim = chassis.RimRadius(owned.rim_size_inch);
    const float edge = 0.009f;  // the lip of the rim stands a little outside the bead
    return std::clamp((rim + edge) / (rim + chassis.tire_width_mm * 0.001f * owned.tire_profile), 0.45f, 0.93f);
}

float CarRenderer::DropRoomMm(const CarDef& def, const OwnedCar& owned) {
    const CarVisualProfile& vis = def.visual;
    const auto kit = vis.kits.find(owned.bodykit_preset);
    const CarAnchors& an = kit != vis.kits.end() ? kit->second : vis.anchors;
    const float lowest = std::min({an.sill, an.front_bottom, an.rear_bottom}) * vis.height_m;
    const float tyre = vis.wheel_radius_m * (def.chassis.TireRadius(owned.rim_size_inch, owned.tire_profile) / def.chassis.tire_radius_m - 1.0f);
    constexpr float kLeft = 0.012f;  // a finger over the asphalt
    return std::max(0.0f, (lowest + tyre - kLeft) * 1000.0f + owned.tuning.ride_height_offset_mm);
}

void CarRenderer::DrawHotDisc(Vector2 center, float rotor_r, float heat) {
    const float h = std::clamp(heat, 0.0f, 1.0f);
    BeginBlendMode(BLEND_ADDITIVE);
    const unsigned char a = static_cast<unsigned char>(h * 228.0f);
    DrawRing(center, rotor_r * 0.44f, rotor_r, 0.0f, 360.0f, 32, Color{255, 52, 8, a});
    DrawRing(center, rotor_r * 0.62f, rotor_r * 0.96f, 0.0f, 360.0f, 32, Color{255, 162, 42, static_cast<unsigned char>(a * h * 0.82f)});
    if (h > 0.60f) {
        const float core = (h - 0.60f) / 0.40f;
        DrawRing(center, rotor_r * 0.72f, rotor_r * 0.90f, 0.0f, 360.0f, 28, Color{255, 240, 192, static_cast<unsigned char>(core * 185.0f)});
    }
    DrawGlow(center, rotor_r * 2.75f, rotor_r * 2.75f, Color{255, 68, 12, static_cast<unsigned char>(a * 0.56f)});
    EndBlendMode();
}

void CarRenderer::DrawWheelShowcase(Vector2 center,
                                    float tire_r,
                                    float rim_ratio,
                                    int rim_style,
                                    Color rim_col,
                                    Color caliper_col,
                                    float wheel_rot_rad,
                                    bool is_slick,
                                    int tire_style) {
    DrawWheelDetailed(center, tire_r, rim_ratio, rim_style, rim_col, caliper_col, wheel_rot_rad, is_slick, tire_style);
}

void CarRenderer::UnloadCachedTextures() {
    for (auto& kv : sprite_cache_) {
        if (kv.second.id != 0) {
            UnloadTexture(kv.second);
        }
    }
    sprite_cache_.clear();
    sprite_checked_.clear();
    sprite_last_use_.clear();
    sprite_retry_.clear();
    if (shaders_ready_) {
        for (Shader* sh : {&paint_sh_, &vinyl_sh_, &rub_sh_, &trim_sh_, &glass_sh_, &aero_mask_sh_, &soot_sh_}) UnloadShader(*sh);
        shaders_ready_ = false;
    }
    UnloadFxTextures();
    UnloadWheelArt();
    UnloadVinylArt();
    UnloadIconArt();
    UnloadBrandArt();
    UnloadSpoilerArt();
    UnloadAeroArt();
    UnloadHudArt();
    atlases_checked_ = false;
}

namespace {

}  // namespace

Image FindSpriteImage(const std::string& relative_path) {
#ifdef __ANDROID__
    for (const auto& c : {std::string("data/") + relative_path, relative_path}) {
        const Image img = LoadImage(c.c_str());
        if (img.data != nullptr) return img;
    }
#else
    std::vector<std::string> candidates = {
#ifdef __SWITCH__
        "sdmc:/switch/drag_racing/" + relative_path,
        "sdmc:/switch/drag_racing/data/" + relative_path,
        "romfs:/" + relative_path,
        "romfs:/data/" + relative_path,
#endif
        relative_path,
        "data/" + relative_path,
        "../" + relative_path,
        "../data/" + relative_path,
        "../../data/" + relative_path
    };

    const char* app_dir = GetApplicationDirectory();
    if (app_dir != nullptr && app_dir[0] != '\0') {
        std::string base(app_dir);
        candidates.push_back(base + relative_path);
        candidates.push_back(base + "data/" + relative_path);
        candidates.push_back(base + "../data/" + relative_path);
    }

    for (const auto& c : candidates) {
        if (!std::filesystem::exists(c)) continue;
        const Image img = LoadImage(c.c_str());
        if (img.data != nullptr) return img;
    }
#endif
    return Image{};
}

void CarRenderer::EnsureAtlases(const GameDatabase& db) {
    if (atlases_checked_) return;
    atlases_checked_ = true;
    // These textures live for the whole game, so they leave the cache of car sprites
    auto take = [&](const std::string& path) {
        const Texture2D* t = TryGetOptionalSprite(path);
        const Texture2D out = t != nullptr ? *t : Texture2D{};
        sprite_cache_.erase(path);
        sprite_checked_.erase(path);
        sprite_last_use_.erase(path);
        return out;
    };
    if (const Texture2D wheels = take("assets/wheels.png"); wheels.id != 0) SetWheelAtlas(wheels, db.WheelArt());
    if (Image vinyls = FindSpriteImage("assets/vinyls.png"); vinyls.data != nullptr) {
        // The shapes of the player go below the others, in the same texture
        Image own = db.Vinyls().has_custom ? FindSpriteImage("assets/vinyls_custom.png") : Image{};
        if (own.data != nullptr && own.width == vinyls.width) {
            ImageFormat(&vinyls, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
            ImageFormat(&own, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
            const size_t size = static_cast<size_t>(vinyls.width) * static_cast<size_t>(vinyls.height);
            const size_t more = static_cast<size_t>(own.width) * static_cast<size_t>(own.height);
            vinyls.data = MemRealloc(vinyls.data, static_cast<unsigned int>(size + more));
            std::memcpy(static_cast<unsigned char*>(vinyls.data) + size, own.data, more);
            vinyls.height += own.height;
        }
        if (own.data != nullptr) UnloadImage(own);
        const Texture2D atlas = LoadTextureFromImage(vinyls);
        UnloadImage(vinyls);
        if (atlas.id != 0) SetVinylAtlas(atlas, db.Vinyls());
    }
    if (const Texture2D icons = take("assets/icons.png"); icons.id != 0) SetIconAtlas(icons, db.Icons());
    if (const Texture2D brands = take("assets/brands.png"); brands.id != 0) SetBrandAtlas(brands, db.Brands());
    if (const Texture2D spoilers = take("assets/spoilers.png"); spoilers.id != 0) SetSpoilerAtlas(spoilers, db.Spoilers());
    if (const Texture2D aero = take("assets/aero_parts.png"); aero.id != 0) SetAeroAtlas(aero, db.AeroParts());
    const Texture2D cases = take("assets/hud_cases.png");
    if (const Texture2D parts = take("assets/hud_parts.png"); cases.id != 0 && parts.id != 0) SetHudArt(cases, parts, take("assets/hud_cases_2.png"), db.Hud());
}

void CarRenderer::BeginFrame() {
    constexpr size_t kMaxSprites = 72;
    // The scenery of one place weighs as much as thirty cars: what counts is the memory, and a phone or a console has little
#if defined(__ANDROID__) || defined(__SWITCH__)
    constexpr size_t kMaxBytes = 150u * 1024u * 1024u;
#else
    constexpr size_t kMaxBytes = 400u * 1024u * 1024u;
#endif
    ++frame_index_;
    PaintByHand();
    const auto weight = [](const Texture2D& t) { return static_cast<size_t>(GetPixelDataSize(t.width, t.height, t.format)) * 4u / 3u; };
    size_t bytes = 0;
    for (const auto& kv : sprite_cache_) bytes += weight(kv.second);
    while (sprite_cache_.size() > kMaxSprites || bytes > kMaxBytes) {
        auto oldest = sprite_cache_.begin();
        for (auto it = sprite_cache_.begin(); it != sprite_cache_.end(); ++it) {
            if (sprite_last_use_[it->first] < sprite_last_use_[oldest->first]) oldest = it;
        }
        const std::string key = oldest->first;
        if (sprite_last_use_[key] + 2 > frame_index_) break;    // all of them are on the screen
        bytes -= weight(oldest->second);
        UnloadTexture(oldest->second);
        sprite_cache_.erase(oldest);
        sprite_checked_.erase(key);
        sprite_last_use_.erase(key);
    }
}

const Texture2D* CarRenderer::TryGetOptionalSprite(const std::string& relative_path, bool may_load) {
    constexpr unsigned int kRetryFrames = 20;
    const auto chk = sprite_checked_.find(relative_path);
    if (chk != sprite_checked_.end() && chk->second) {
        sprite_last_use_[relative_path] = frame_index_;
        return &sprite_cache_[relative_path];
    }
    if (!may_load) return nullptr;
    // One that failed is asked for again after a while: a phone that is coming back to the game has no screen for a moment, and
    // what is loaded then does not arrive
    if (chk != sprite_checked_.end() && frame_index_ < sprite_retry_[relative_path]) return nullptr;

    sprite_checked_[relative_path] = false;
    sprite_retry_[relative_path] = frame_index_ + kRetryFrames;
    const Image img = FindSpriteImage(relative_path);
    if (img.data == nullptr) return nullptr;
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    if (tex.id == 0) return nullptr;
    GenTextureMipmaps(&tex);  // small cars (dealership, starter tiles, far lane) would shimmer without them
    SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    sprite_cache_[relative_path] = tex;
    sprite_checked_[relative_path] = true;
    sprite_last_use_[relative_path] = frame_index_;
    sprite_retry_.erase(relative_path);
    return &sprite_cache_[relative_path];
}

CarRenderAnchors CarRenderer::DrawCar(const GameDatabase& db,
                                      const OwnedCar& owned,
                                      const CarRenderPose& pose) {
    CarRenderAnchors anchors{};
    const CarDef* cdef = db.FindCar(owned.car_id);
    if (cdef == nullptr) return anchors;

    EnsureAtlases(db);
    auto resolve_caliper = [&](const MechPartDef* bp) {
        static constexpr Color kCalipers[8] = {
            {160, 165, 172, 255},  // 0 = Auto (from brakes part)
            {225, 32, 42, 255},    // 1 = Brembo Red
            {245, 205, 34, 255},   // 2 = Ceramic Yellow
            {202, 250, 0, 255},    // 3 = Acid Volt
            {34, 148, 255, 255},   // 4 = Motorsport Blue
            {218, 174, 68, 255},   // 5 = Anodized Gold
            {172, 68, 245, 255},   // 6 = Purple
            {236, 240, 248, 255},  // 7 = White
        };
        if (owned.caliper_style >= 1 && owned.caliper_style <= 7) return kCalipers[owned.caliper_style];
        return bp ? bp->caliper_color.ToRaylib() : kCalipers[0];
    };
    if (cdef->visual.anchors.Valid()) {
        const MechPartDef* hd_brakes = db.FindMechPart(owned.brakes_id);
        const CarRenderAnchors drawn = DrawCarHd(*cdef, owned, pose, resolve_caliper(hd_brakes));
        if (drawn.body_size.x > 0.0f) return drawn;
        // Its pictures are not here: a plain drawing of the car, and never an empty lane
    }

    const float scale = pose.px_per_meter;
    const float len_px = cdef->visual.length_m * scale;
    const float hgt_px = cdef->visual.height_m * scale;

    float tire_r = cdef->visual.wheel_radius_m * scale * cdef->chassis.TireRadius(owned.rim_size_inch, owned.tire_profile) / cdef->chassis.tire_radius_m;

    // Ride height offset in pixels
    float ride_offset_px = ((owned.tuning.ride_height_offset_mm - std::min(owned.drop_mm, DropRoomMm(*cdef, owned))) / 1000.0f) * scale;
    float sill_clearance_px = tire_r * 0.42f + ride_offset_px;

    float x0 = pose.rear_bumper_screen_x;
    float ground_y = pose.ground_screen_y;

    Vector2 rear_wheel_base{x0 + cdef->visual.rear_axle_x * len_px, ground_y - tire_r};
    Vector2 front_wheel_base{x0 + cdef->visual.front_axle_x * len_px, ground_y - tire_r};

    // Negative angle in screen coords (+Y down) rotates front (+X) UPWARD during acceleration/wheelie!
    float pitch_rad = -pose.chassis_pitch_deg * 0.0174532925f;
    float sin_p = std::sin(pitch_rad);
    float cos_p = std::cos(pitch_rad);

    auto to_screen = [&](float nx, float ny) -> Vector2 {
        Vector2 raw{
            x0 + nx * len_px,
            ground_y - sill_clearance_px - ny * (hgt_px - tire_r * 0.35f)
        };
        return RotateAround(raw, rear_wheel_base, sin_p, cos_p);
    };

    Vector2 front_wheel_pos = RotateAround(front_wheel_base, rear_wheel_base, sin_p, cos_p);
    // Front wheel never sinks below asphalt
    if (front_wheel_pos.y > ground_y - tire_r) {
        front_wheel_pos.y = ground_y - tire_r;
    }

    // 1. Ground contact shadow & Underglow Neon reflection on asphalt
    DrawEllipse(static_cast<int>(x0 + len_px * 0.50f),
                static_cast<int>(ground_y + 2.0f),
                len_px * 0.52f,
                std::max(5.0f, scale * 0.11f),
                Color{0, 0, 0, 145});

    if (owned.neon_enabled && owned.neon_color.a > 10) {
        Color nc = owned.neon_color.ToRaylib();
        for (int g = 3; g >= 1; --g) {
            float rx = len_px * (0.34f + g * 0.055f);
            float ry = std::max(4.0f, scale * (0.045f + g * 0.038f));
            Color glow = nc;
            glow.a = static_cast<unsigned char>((owned.neon_color.a / (g + 1)) * 0.72f);
            DrawEllipse(static_cast<int>(x0 + len_px * 0.50f),
                        static_cast<int>(ground_y + 1.0f),
                        rx, ry, glow);
        }
    }

    // 2. Far-side 2.5D shadow wheels (gives 2.5D three-dimensional stance!)
    float depth_dx = scale * 0.06f;
    float depth_dy = -scale * 0.03f;
    DrawCircleV(Vector2{rear_wheel_base.x + depth_dx, rear_wheel_base.y + depth_dy}, tire_r * 0.96f, Color{14, 15, 18, 220});
    DrawCircleV(Vector2{front_wheel_pos.x + depth_dx, front_wheel_pos.y + depth_dy}, tire_r * 0.96f, Color{14, 15, 18, 220});

    // HD 2-Layer Sprite Check (`assets/cars/<car_id>_kit<1..6>_{paint,trim}.png` or stock `<car_id>_{paint,trim}.png`)
    const Texture2D* kit_paint_tex = nullptr;
    const Texture2D* kit_trim_tex  = nullptr;
    if (owned.bodykit_preset >= 1 && owned.bodykit_preset <= 6) {
        std::string kprefix = "assets/cars/" + cdef->ArtId() + "_kit" + std::to_string(owned.bodykit_preset);
        kit_paint_tex = TryGetOptionalSprite(kprefix + "_paint.png");
        kit_trim_tex  = TryGetOptionalSprite(kprefix + "_trim.png");
    }
    const bool using_hd_kit = (kit_paint_tex != nullptr);

    const Texture2D* paint_tex  = using_hd_kit ? kit_paint_tex : TryGetOptionalSprite("assets/cars/" + cdef->ArtId() + "_paint.png");
    const Texture2D* trim_tex   = using_hd_kit ? kit_trim_tex  : TryGetOptionalSprite("assets/cars/" + cdef->ArtId() + "_trim.png");
    const Texture2D* single_tex = (paint_tex == nullptr) ? TryGetOptionalSprite("assets/cars/" + cdef->ArtId() + ".png") : nullptr;
    const bool has_hd_sprite = (paint_tex != nullptr) || (single_tex != nullptr);

    std::vector<Vector2> body_pts;
    body_pts.reserve(cdef->visual.body_points.size());
    for (const auto& bp : cdef->visual.body_points) {
        body_pts.push_back(to_screen(bp.x, bp.y));
    }

    std::vector<Vector2> win_pts;
    win_pts.reserve(cdef->visual.window_points.size());
    for (const auto& wp : cdef->visual.window_points) {
        win_pts.push_back(to_screen(wp.x, wp.y));
    }

    // Base & finish colors
    Color base_paint = owned.paint_color.ToRaylib();
    Color hi_paint = ScaleBrightness(base_paint, 1.28f);
    Color lo_paint = ScaleBrightness(base_paint, 0.58f);
    if (owned.paint_finish == PaintFinish::MATTE) {
        hi_paint = ScaleBrightness(base_paint, 1.08f);
        lo_paint = ScaleBrightness(base_paint, 0.74f);
    } else if (owned.paint_finish == PaintFinish::PEARL) {
        hi_paint = BlendColor(base_paint, owned.pearl_color.ToRaylib(), 0.72f);
        lo_paint = ScaleBrightness(BlendColor(base_paint, owned.pearl_color.ToRaylib(), 0.22f), 0.62f);
    } else if (owned.paint_finish == PaintFinish::SOLID) {
        hi_paint = ScaleBrightness(base_paint, 1.18f);
        lo_paint = ScaleBrightness(base_paint, 0.68f);
    }

    // Stock HD sprites span [0..1] x [hgt..0]; HD bodykit sprites span [-0.18..+1.08] (1.26x len) x [1.22x hgt..0]
    // so protruding Pro-Mod Drag wheelie bars/parachutes and tall Time Attack GT wings fit with 1:1 axle lock!
    const float spr_w = using_hd_kit ? (1.26f * len_px) : len_px;
    const float spr_h = using_hd_kit ? (1.22f * hgt_px) : hgt_px;
    const float origin_x_frac = using_hd_kit ? (cdef->visual.rear_axle_x + 0.18f) : cdef->visual.rear_axle_x;
    Vector2 sprite_origin{
        origin_x_frac * len_px,
        spr_h - ride_offset_px - tire_r
    };
    Rectangle sprite_dst{
        rear_wheel_base.x,
        rear_wheel_base.y,
        spr_w,
        spr_h
    };

    auto draw_hd_layer = [&](const Texture2D* tex, Color tint) {
        if (tex == nullptr) return;
        Rectangle src{0.0f, 0.0f, static_cast<float>(tex->width), static_cast<float>(tex->height)};
        DrawTexturePro(*tex, src, sprite_dst, sprite_origin, -pose.chassis_pitch_deg, tint);
    };

    // 3. Interior Cabin Visible Behind Real Translucent Glass (Seats + Steering Wheel + Roll Cage + Custom Window Tint!)
    auto draw_cabin_interior = [&]() {
        if (win_pts.size() < 4) return;

        DrawConvexPolyFilled(win_pts, Color{18, 20, 25, 255});

        // Seat style & color
        Color seat_col{52, 56, 62, 255};
        if (owned.interior_style == 2) seat_col = Color{198, 28, 32, 255};         // Red JDM Bride
        else if (owned.interior_style == 3) seat_col = Color{180, 165, 42, 255};   // Carbon Kevlar
        else if (owned.interior_style == 7) seat_col = Color{185, 192, 200, 255};  // Kirkey Aluminum
        else if (owned.interior_style == 8) seat_col = Color{155, 110, 58, 255};   // Alcantara Tan

        Vector2 seat_base{
            (win_pts[0].x * 0.45f + win_pts[3].x * 0.55f),
            (win_pts[0].y * 0.55f + win_pts[3].y * 0.45f)
        };
        Vector2 seat_top{
            seat_base.x - len_px * 0.045f,
            (win_pts[1].y * 0.78f + seat_base.y * 0.22f)
        };
        DrawLineEx(seat_base, seat_top, std::max(4.0f, scale * 0.11f), seat_col);
        DrawCircleV(seat_top, std::max(3.0f, scale * 0.055f), ScaleBrightness(seat_col, 1.15f));

        // Dashboard & steering wheel
        Vector2 dash = win_pts[3];
        Vector2 wheel_rim{dash.x - len_px * 0.055f, dash.y - hgt_px * 0.05f};
        DrawLineEx(dash, wheel_rim, std::max(2.0f, scale * 0.035f), Color{42, 45, 52, 255});
        DrawCircleLines(static_cast<int>(wheel_rim.x), static_cast<int>(wheel_rim.y), std::max(3.0f, scale * 0.055f), Color{90, 95, 105, 255});

        // Roll Cage bars for interior styles 4..9!
        if (owned.interior_style >= 4) {
            Color cage_col{210, 215, 222, 255};
            if (owned.interior_style == 5) cage_col = Color{225, 48, 42, 255};
            else if (owned.interior_style == 6) cage_col = Color{42, 138, 235, 255};
            else if (owned.interior_style == 8) cage_col = Color{232, 185, 48, 255};
            else if (owned.interior_style == 9) cage_col = Color{110, 235, 75, 255};

            float cage_t = std::max(2.0f, scale * 0.038f);
            Vector2 b_top = Vector2{(win_pts[1].x + win_pts[2].x) * 0.48f, (win_pts[1].y + win_pts[2].y) * 0.50f};
            Vector2 b_bot = Vector2{(win_pts[0].x + win_pts[3].x) * 0.48f, (win_pts[0].y + win_pts[3].y) * 0.50f};
            DrawLineEx(win_pts[0], b_top, cage_t, cage_col);  // Diagonal rear brace
            DrawLineEx(b_bot, b_top, cage_t, cage_col);       // Main hoop
            if (owned.interior_style >= 5) {
                DrawLineEx(b_top, win_pts[2], cage_t, cage_col);
                DrawLineEx(win_pts[2], win_pts[3], cage_t, cage_col);
                DrawLineEx(b_bot, win_pts[3], cage_t * 0.85f, cage_col);  // Door bar
            }
        }

        // Smoked / Tinted Windows adjustable opacity
        unsigned char tint_a = static_cast<unsigned char>(std::clamp(owned.window_tint * 235.0f, 25.0f, 228.0f));
        DrawConvexPolyFilled(win_pts, Color{10, 13, 18, tint_a});

        if (!has_hd_sprite) {
            Vector2 g0{win_pts[1].x * 0.65f + win_pts[2].x * 0.35f, win_pts[1].y + 2.0f};
            Vector2 g1{win_pts[0].x * 0.50f + win_pts[3].x * 0.50f, win_pts[0].y - 2.0f};
            DrawLineEx(g0, g1, std::max(2.5f, scale * 0.06f), Color{220, 238, 255, 48});

            Vector2 b_up{win_pts[1].x * 0.46f + win_pts[2].x * 0.54f, win_pts[1].y * 0.46f + win_pts[2].y * 0.54f};
            Vector2 b_dn{win_pts[0].x * 0.46f + win_pts[3].x * 0.54f, win_pts[0].y * 0.46f + win_pts[3].y * 0.54f};
            DrawLineEx(b_up, b_dn, std::max(2.0f, scale * 0.045f), Color{20, 22, 26, 245});

            for (size_t i = 0; i < win_pts.size(); ++i) {
                DrawLineEx(win_pts[i], win_pts[(i + 1) % win_pts.size()], std::max(1.6f, scale * 0.028f), Color{24, 26, 30, 255});
            }
        }
    };

    // 4. Main Chassis Body + Shading Layers
    if (paint_tex != nullptr) {
        // Draw interior BEFORE paint_tex & trim_tex so real car pillars/frames mask the cabin cleanly!
        draw_cabin_interior();

        // Dark wheel-well backing circles so suspension lift/drop never leaves a bright gap behind tires
        DrawCircleV(Vector2{rear_wheel_base.x, rear_wheel_base.y - ride_offset_px * 0.4f}, tire_r * 0.96f, Color{12, 13, 17, 250});
        DrawCircleV(Vector2{front_wheel_pos.x, front_wheel_pos.y - ride_offset_px * 0.4f}, tire_r * 0.96f, Color{12, 13, 17, 250});

        Color sheet_tint = base_paint;
        if (owned.paint_finish == PaintFinish::MATTE) {
            sheet_tint = ScaleBrightness(base_paint, 0.88f);
        }
        draw_hd_layer(paint_tex, sheet_tint);

        // Iridescent Pearl secondary color coat!
        if (owned.paint_finish == PaintFinish::PEARL) {
            Color pearl_c = owned.pearl_color.ToRaylib();
            pearl_c.a = 96;
            BeginBlendMode(BLEND_ADDITIVE);
            draw_hd_layer(paint_tex, Color{
                static_cast<unsigned char>(pearl_c.r * 0.34f),
                static_cast<unsigned char>(pearl_c.g * 0.34f),
                static_cast<unsigned char>(pearl_c.b * 0.34f),
                110
            });
            EndBlendMode();
        } else if (owned.paint_finish == PaintFinish::METALLIC) {
            BeginBlendMode(BLEND_ADDITIVE);
            draw_hd_layer(paint_tex, Color{
                static_cast<unsigned char>(hi_paint.r * 0.14f),
                static_cast<unsigned char>(hi_paint.g * 0.14f),
                static_cast<unsigned char>(hi_paint.b * 0.14f),
                85
            });
            EndBlendMode();
        }
    } else if (single_tex != nullptr) {
        draw_hd_layer(single_tex, base_paint);
        draw_cabin_interior();
    } else {
        DrawConvexPolyFilled(body_pts, base_paint);

        std::vector<Vector2> upper_band = {
            to_screen(0.03f, 0.55f), to_screen(0.28f, 0.62f),
            to_screen(0.70f, 0.58f), to_screen(0.95f, 0.44f),
            to_screen(0.92f, 0.50f), to_screen(0.68f, 0.52f),
            to_screen(0.26f, 0.54f), to_screen(0.04f, 0.49f)
        };
        DrawConvexPolyFilled(upper_band, Color{hi_paint.r, hi_paint.g, hi_paint.b, 145});

        std::vector<Vector2> lower_band = {
            to_screen(0.03f, 0.14f), to_screen(0.02f, 0.30f),
            to_screen(0.97f, 0.27f), to_screen(0.98f, 0.13f)
        };
        DrawConvexPolyFilled(lower_band, Color{lo_paint.r, lo_paint.g, lo_paint.b, 175});
        draw_cabin_interior();
    }

    // 6. Layered Vinyls / Decals (Move, Scale, Rotate, Color — applied onto painted bodywork, underneath trim/glass!)
    for (const auto& vl : owned.vinyls) {
        if (vl.erase && vl.erase_group > 0) continue;
        Vector2 vcenter = to_screen(std::clamp(vl.pos_x, 0.08f, 0.92f), std::clamp(vl.pos_y, 0.18f, 0.85f));
        float vw = vl.scale_x * len_px;
        float vh = vl.scale_y * hgt_px;
        float rot = vl.rotation_deg - pose.chassis_pitch_deg;
        Color vc = vl.erase ? base_paint : vl.color.ToRaylib();

        rlPushMatrix();
        rlTranslatef(vcenter.x, vcenter.y, 0.0f);
        rlRotatef(rot, 0.0f, 0.0f, 1.0f);
        DrawVinylLayerFlat(vl, vw, vh, vc);
        rlPopMatrix();
    }

    // Overlay HD trim, dark rubber, grilles, chrome, translucent glass & clearcoat specular sheen!
    if (trim_tex != nullptr) {
        Color trim_tint = WHITE;
        if (owned.paint_finish == PaintFinish::MATTE) {
            // Matte satin finish softens clearcoat specular intensity
            trim_tint = Color{225, 225, 225, 195};
        }
        draw_hd_layer(trim_tex, trim_tint);
    }

    // Procedural panel lines only needed when no HD sprite is present
    if (!has_hd_sprite) {
        Vector2 door_top = to_screen(0.62f, 0.58f);
        Vector2 door_bot = to_screen(0.62f, 0.18f);
        Vector2 door_rear_top = to_screen(0.36f, 0.58f);
        Vector2 door_rear_bot = to_screen(0.36f, 0.18f);
        DrawLineEx(door_top, door_bot, 1.3f, ScaleBrightness(base_paint, 0.45f));
        DrawLineEx(door_rear_top, door_rear_bot, 1.3f, ScaleBrightness(base_paint, 0.45f));

        Vector2 handle_a = to_screen(0.41f, 0.48f);
        Vector2 handle_b = to_screen(0.45f, 0.48f);
        DrawLineEx(handle_a, handle_b, std::max(2.0f, scale * 0.03f), Color{28, 30, 35, 230});

        Vector2 mirror_pos = to_screen(0.65f, 0.62f);
        DrawCircleV(mirror_pos, std::max(3.0f, scale * 0.052f), ScaleBrightness(base_paint, 0.85f));

        if (cdef->visual.has_side_scoop) {
            std::vector<Vector2> scoop = {
                to_screen(0.32f, 0.46f), to_screen(0.42f, 0.50f),
                to_screen(0.40f, 0.28f), to_screen(0.31f, 0.30f)
            };
            DrawConvexPolyFilled(scoop, Color{18, 20, 24, 225});
        }
    }

    // 7. 10 Hood Variations (hood_style 0..9 — style 0 keeps clean stock HD hood!)
    int hs = owned.hood_style;
    if (hs == 1 || hs == 8) {
        std::vector<Vector2> cf = {to_screen(0.69f, 0.59f), to_screen(0.95f, 0.46f), to_screen(0.93f, 0.42f), to_screen(0.68f, 0.54f)};
        DrawConvexPolyFilled(cf, Color{26, 28, 33, 235});
    }
    if (hs == 2 || hs == 7 || hs == 8) {
        for (int v = 0; v < 3; ++v) {
            float vx = 0.75f + v * 0.045f;
            DrawLineEx(to_screen(vx, 0.54f), to_screen(vx + 0.025f, 0.50f), std::max(2.0f, scale * 0.03f), Color{18, 20, 24, 240});
        }
    } else if (hs == 3 || hs == 4 || hs == 9) {
        float scoop_h = (hs == 9) ? 0.14f : 0.08f;
        std::vector<Vector2> cowl = {
            to_screen(0.71f, 0.57f),
            to_screen(0.73f, 0.57f + scoop_h),
            to_screen(0.88f, 0.50f + scoop_h * 0.85f),
            to_screen(0.89f, 0.49f)
        };
        DrawConvexPolyFilled(cowl, (hs == 9) ? Color{26, 28, 34, 255} : ScaleBrightness(base_paint, 0.94f));
        DrawLineEx(cowl[2], cowl[3], std::max(2.0f, scale * 0.035f), Color{14, 15, 18, 255});
    } else if (hs == 5) {
        // Chrome Supercharger Blower & Red Butterfly Hat!
        std::vector<Vector2> blower = {
            to_screen(0.75f, 0.55f), to_screen(0.75f, 0.74f),
            to_screen(0.86f, 0.72f), to_screen(0.86f, 0.51f)
        };
        DrawConvexPolyFilled(blower, Color{215, 222, 232, 255});
        DrawLineEx(to_screen(0.76f, 0.64f), to_screen(0.85f, 0.63f), std::max(1.5f, scale * 0.025f), Color{125, 132, 145, 255});
        Vector2 bhat = to_screen(0.865f, 0.68f);
        DrawCircleV(bhat, std::max(3.0f, scale * 0.048f), Color{215, 32, 32, 255});
    } else if (hs == 6) {
        std::vector<Vector2> win = {to_screen(0.74f, 0.55f), to_screen(0.87f, 0.49f), to_screen(0.85f, 0.44f), to_screen(0.73f, 0.50f)};
        DrawConvexPolyFilled(win, Color{65, 85, 105, 195});
    }

    // 8. 10 Front Bumper Variations (front_bumper_style 0..9)
    int fbs = owned.front_bumper_style;
    if (fbs >= 1) {
        Color aero_col = (fbs == 7) ? Color{220, 225, 232, 255} : ((fbs == 8 || fbs == 9) ? base_paint : Color{24, 26, 32, 255});
        float ext = (fbs == 3 || fbs == 9) ? 0.048f : 0.026f;
        std::vector<Vector2> lip = {
            to_screen(0.91f, 0.09f),
            to_screen(1.00f + ext, 0.075f),
            to_screen(1.00f + ext, 0.035f),
            to_screen(0.89f, 0.05f)
        };
        DrawConvexPolyFilled(lip, aero_col);

        if (fbs == 3) {
            DrawLineEx(to_screen(0.985f, 0.20f), to_screen(1.035f, 0.07f), 1.8f, Color{210, 215, 222, 255});
        } else if (fbs == 5) {
            // Exposed Aluminum Front-Mount Intercooler + piping!
            std::vector<Vector2> fmic = {
                to_screen(0.955f, 0.24f), to_screen(1.002f, 0.23f),
                to_screen(1.002f, 0.09f), to_screen(0.955f, 0.09f)
            };
            DrawConvexPolyFilled(fmic, Color{198, 206, 218, 255});
            DrawLineEx(to_screen(0.958f, 0.16f), to_screen(1.000f, 0.16f), 1.4f, Color{120, 128, 140, 255});
        } else if (fbs == 6) {
            DrawLineEx(to_screen(0.935f, 0.24f), to_screen(1.01f, 0.19f), std::max(2.5f, scale * 0.04f), Color{22, 24, 28, 255});
            DrawLineEx(to_screen(0.945f, 0.17f), to_screen(1.02f, 0.12f), std::max(2.5f, scale * 0.04f), Color{22, 24, 28, 255});
        } else if (fbs == 8) {
            DrawRing(front_wheel_pos, tire_r * 1.03f, tire_r * 1.24f, 185.0f, 350.0f, 16, ScaleBrightness(base_paint, 0.88f));
        }
    }

    // 9. 10 Side Skirt Variations (side_skirt_style 0..9)
    int sss = owned.side_skirt_style;
    if (sss >= 1) {
        Color sk_col = (sss == 2 || sss == 8) ? ScaleBrightness(base_paint, 0.86f)
                     : ((sss == 7) ? Color{215, 220, 226, 255} : Color{24, 26, 31, 255});
        float s_x0 = cdef->visual.rear_axle_x + 0.09f;
        float s_x1 = cdef->visual.front_axle_x - 0.09f;
        float low = (sss == 9 || sss == 2) ? 0.025f : 0.045f;
        std::vector<Vector2> skirt = {
            to_screen(s_x0, 0.095f),
            to_screen(s_x1, 0.090f),
            to_screen(s_x1, low),
            to_screen(s_x0, low)
        };
        DrawConvexPolyFilled(skirt, sk_col);
        if (sss == 3 || sss == 6) {
            std::vector<Vector2> fin = {to_screen(s_x0, low), to_screen(s_x0 + 0.04f, low), to_screen(s_x0 + 0.01f, 0.20f)};
            DrawConvexPolyFilled(fin, Color{22, 24, 28, 255});
        }
    }

    // 10. 10 Rear Bumper Variations (rear_bumper_style 0..9)
    int rbs = owned.rear_bumper_style;
    if (rbs >= 1) {
        if (rbs == 5) {
            std::vector<Vector2> pack = {
                to_screen(-0.055f, 0.46f), to_screen(0.005f, 0.46f),
                to_screen(0.005f, 0.31f), to_screen(-0.055f, 0.31f)
            };
            DrawConvexPolyFilled(pack, Color{32, 34, 40, 255});
            DrawLineEx(to_screen(0.015f, 0.27f), to_screen(-0.035f, 0.33f), 2.0f, Color{190, 195, 205, 255});
        } else if (rbs != 4 && rbs != 7) {
            Color diff_col = (rbs == 1 || rbs == 8) ? ScaleBrightness(base_paint, 0.82f) : Color{24, 26, 31, 255};
            std::vector<Vector2> diff = {
                to_screen(-0.022f, 0.06f),
                to_screen(0.075f, 0.09f),
                to_screen(0.075f, 0.17f),
                to_screen(-0.015f, 0.15f)
            };
            DrawConvexPolyFilled(diff, diff_col);
        }
        if (rbs == 8) {
            DrawRing(rear_wheel_base, tire_r * 1.03f, tire_r * 1.25f, 185.0f, 355.0f, 16, ScaleBrightness(base_paint, 0.88f));
        }
    }

    // 11. 10 Spoiler / Wing Variations (spoiler_style 0 = keep real HD stock wing/deck; 2..9 = aftermarket wings!)
    int sps = owned.spoiler_style;
    bool is_hatch_or_wagon = (cdef->visual.archetype == "hatchback_90s" ||
                              cdef->visual.archetype == "boxy_hatch" ||
                              cdef->visual.archetype == "wagon_sleeper");
    float deck_x = is_hatch_or_wagon ? 0.08f : 0.05f;
    float deck_y = is_hatch_or_wagon ? 0.92f : 0.58f;

    int eff_sp = 0;
    if (has_hd_sprite) {
        // Real HD sprites already include the car's authentic OEM spoiler when sps == 0!
        eff_sp = (sps >= 2) ? sps : 0;
    } else if (sps != 1 && (sps > 0 || cdef->visual.default_spoiler_style > 1)) {
        eff_sp = (sps == 0) ? cdef->visual.default_spoiler_style : sps;
    }

    if (eff_sp >= 2) {
        if (eff_sp == 2) {
            std::vector<Vector2> dt = {
                to_screen(deck_x + 0.05f, deck_y - 0.02f),
                to_screen(deck_x - 0.038f, deck_y + 0.10f),
                to_screen(deck_x - 0.01f, deck_y - 0.03f)
            };
            DrawConvexPolyFilled(dt, Color{26, 28, 33, 255});
        } else if (eff_sp == 3) {
            DrawLineEx(to_screen(deck_x + 0.03f, deck_y), to_screen(deck_x + 0.01f, deck_y + 0.15f), std::max(3.0f, scale * 0.05f), base_paint);
            DrawLineEx(to_screen(deck_x + 0.06f, deck_y + 0.14f), to_screen(deck_x - 0.045f, deck_y + 0.17f), std::max(3.5f, scale * 0.06f), ScaleBrightness(base_paint, 1.12f));
        } else if (eff_sp == 4 || eff_sp == 5 || eff_sp == 9) {
            float wh = (eff_sp == 9) ? 0.27f : 0.21f;
            DrawLineEx(to_screen(deck_x + 0.04f, deck_y), to_screen(deck_x + 0.01f, deck_y + wh), 2.6f, Color{28, 30, 35, 255});
            DrawLineEx(to_screen(deck_x + 0.06f, deck_y + wh - 0.02f), to_screen(deck_x - 0.06f, deck_y + wh + 0.03f), std::max(3.5f, scale * 0.055f), Color{22, 24, 28, 255});
            std::vector<Vector2> ep = {
                to_screen(deck_x - 0.065f, deck_y + wh + 0.05f),
                to_screen(deck_x + 0.055f, deck_y + wh + 0.01f),
                to_screen(deck_x + 0.045f, deck_y + wh - 0.06f),
                to_screen(deck_x - 0.060f, deck_y + wh - 0.03f)
            };
            DrawConvexPolyFilled(ep, (eff_sp == 9) ? ScaleBrightness(base_paint, 0.92f) : Color{30, 33, 38, 245});
        } else if (eff_sp == 6) {
            std::vector<Vector2> drag_blade = {
                to_screen(0.06f, deck_y),
                to_screen(-0.085f, deck_y + 0.05f),
                to_screen(-0.085f, deck_y + 0.01f),
                to_screen(0.03f, deck_y - 0.04f)
            };
            DrawConvexPolyFilled(drag_blade, Color{205, 212, 220, 255});
            DrawLineEx(to_screen(0.01f, deck_y - 0.14f), to_screen(-0.065f, deck_y + 0.02f), 1.8f, Color{165, 172, 180, 255});
        } else if (eff_sp == 7) {
            std::vector<Vector2> wt = {
                to_screen(0.11f, deck_y),
                to_screen(-0.045f, deck_y + 0.11f),
                to_screen(-0.035f, deck_y + 0.04f),
                to_screen(0.06f, deck_y - 0.03f)
            };
            DrawConvexPolyFilled(wt, base_paint);
            DrawLineEx(to_screen(-0.045f, deck_y + 0.11f), to_screen(0.02f, deck_y + 0.09f), std::max(3.0f, scale * 0.05f), Color{22, 24, 28, 255});
        } else if (eff_sp == 8) {
            std::vector<Vector2> rw = {
                to_screen(0.12f, 0.95f),
                to_screen(0.01f, 1.04f),
                to_screen(0.02f, 0.94f)
            };
            DrawConvexPolyFilled(rw, base_paint);
        }
    }

    // 12. 10 Headlight & 10 Taillight Styles
    Color hl_col{245, 248, 255, 245};
    if (owned.headlights_style == 2) hl_col = Color{255, 220, 45, 245};
    else if (owned.headlights_style == 3) hl_col = Color{95, 100, 110, 240};
    else if (owned.headlights_style == 4) hl_col = Color{220, 240, 255, 250};
    else if (owned.headlights_style == 7) hl_col = Color{22, 24, 28, 255};  // Drag intake duct delete!
    else if (owned.headlights_style == 8) hl_col = Color{110, 210, 255, 250};
    else if (owned.headlights_style == 9) hl_col = Color{0, 255, 220, 255};

    Vector2 hl_pos = to_screen(0.975f, 0.36f);
    if (cdef->visual.has_popup_headlights && pose.headlights_on && owned.headlights_style != 7) {
        std::vector<Vector2> popup = {to_screen(0.92f, 0.43f), to_screen(0.96f, 0.52f), to_screen(0.97f, 0.43f)};
        DrawConvexPolyFilled(popup, ScaleBrightness(base_paint, 0.88f));
        hl_pos = to_screen(0.965f, 0.47f);
    }
    if (!has_hd_sprite || owned.headlights_style != 0 || pose.headlights_on) {
        DrawCircleV(hl_pos, std::max(2.6f, scale * 0.042f), hl_col);
    }

    if (pose.headlights_on && owned.headlights_style != 7) {
        Color beam = hl_col;
        beam.a = 38;
        Vector2 b1{hl_pos.x + len_px * 0.65f, hl_pos.y - hgt_px * 0.16f};
        Vector2 b2{hl_pos.x + len_px * 0.65f, hl_pos.y + hgt_px * 0.32f};
        DrawConvexPolyFilled({hl_pos, b1, b2}, beam);
    }

    Color tl_col = pose.braking ? Color{255, 35, 35, 255} : Color{175, 24, 28, 240};
    if (owned.taillights_style == 1 || owned.taillights_style == 6) tl_col = pose.braking ? Color{225, 30, 30, 255} : Color{58, 24, 28, 245};
    else if (owned.taillights_style == 2) tl_col = pose.braking ? Color{255, 65, 65, 255} : Color{215, 220, 228, 245};
    else if (owned.taillights_style == 9) tl_col = Color{255, 30, 190, 255};

    Vector2 tl_pos = to_screen(0.015f, 0.42f);
    if (!has_hd_sprite || owned.taillights_style != 0 || pose.braking) {
        DrawRectanglePro(Rectangle{tl_pos.x, tl_pos.y, std::max(3.5f, scale * 0.055f), std::max(4.5f, scale * 0.085f)},
                         Vector2{scale * 0.025f, scale * 0.04f}, -pose.chassis_pitch_deg, tl_col);
    }
    if (pose.braking) {
        DrawCircleV(tl_pos, scale * 0.13f, Color{255, 30, 30, 82});
    }

    // 13. 10 Exhaust Visual Styles + World Anchor for Backfire/Nitro Flames!
    int exs = owned.exhaust_visual_style;
    if (exs == 7) {
        Vector2 p = to_screen(cdef->visual.rear_axle_x + 0.13f, 0.07f);
        DrawCircleV(p, std::max(2.5f, scale * 0.038f), Color{185, 192, 202, 255});
        anchors.exhaust_screen_pos = p;
        anchors.exhaust_dir = Vector2{-0.75f, 0.25f};
    } else if (exs == 8 || exs == 9) {
        Vector2 p = (exs == 8) ? to_screen(0.83f, 0.52f) : to_screen(cdef->visual.front_axle_x - 0.10f, 0.10f);
        DrawCircleV(p, std::max(3.0f, scale * 0.042f), Color{65, 70, 80, 255});
        anchors.exhaust_screen_pos = p;
        anchors.exhaust_dir = (exs == 8) ? Vector2{-0.35f, -0.92f} : Vector2{-0.65f, 0.45f};
    } else {
        Vector2 p0 = to_screen(0.025f, 0.09f);
        Vector2 p1 = (exs == 6) ? to_screen(-0.060f, 0.24f) : to_screen(-0.022f, 0.09f);
        Color tip_c = (exs == 2) ? Color{70, 155, 245, 255} : Color{195, 202, 212, 255};
        float tip_t = (exs == 1 || exs == 5) ? std::max(4.0f, scale * 0.062f) : std::max(3.0f, scale * 0.045f);
        DrawLineEx(p0, p1, tip_t, tip_c);
        anchors.exhaust_screen_pos = p1;
        anchors.exhaust_dir = Vector2{-1.0f, (exs == 6) ? -0.45f : 0.0f};
    }

    // 13b. Full Body Kit Preset Package (1=Street Aero, 2=Widebody GT, 3=Time Attack, 4=Pro-Mod Drag) for cars without dedicated HD kit sprite
    if (owned.bodykit_preset >= 1 && !using_hd_kit) {
        const int bk = owned.bodykit_preset;
        const float s_x0 = cdef->visual.rear_axle_x + 0.08f;
        const float s_x1 = cdef->visual.front_axle_x - 0.08f;
        const bool hatch_body = (cdef->visual.archetype == "hatchback_90s" ||
                                 cdef->visual.archetype == "boxy_hatch" ||
                                 cdef->visual.archetype == "wagon_sleeper");
        const float dk_x = hatch_body ? 0.08f : 0.05f;
        const float dk_y = hatch_body ? 0.92f : 0.58f;

        if (bk == 1) {
            // STREET AERO: clean dark front lip, side skirt extension & subtle rear valence
            DrawConvexPolyFilled({to_screen(0.91f, 0.08f), to_screen(1.022f, 0.065f), to_screen(1.022f, 0.035f), to_screen(0.90f, 0.045f)}, Color{24, 26, 31, 255});
            DrawConvexPolyFilled({to_screen(s_x0, 0.08f), to_screen(s_x1, 0.075f), to_screen(s_x1, 0.035f), to_screen(s_x0, 0.035f)}, Color{24, 26, 31, 255});
        } else if (bk == 2) {
            // WIDEBODY GT: bolted body-colored overfender flares + rivets, deep side skirts, front splitter & GT wing!
            Color flare_col = ScaleBrightness(base_paint, 0.92f);
            Color flare_hi  = ScaleBrightness(base_paint, 1.14f);
            DrawRing(rear_wheel_base,  tire_r * 1.02f, tire_r * 1.30f, 184.0f, 356.0f, 20, flare_col);
            DrawRing(front_wheel_pos,  tire_r * 1.02f, tire_r * 1.30f, 184.0f, 356.0f, 20, flare_col);
            DrawRing(rear_wheel_base,  tire_r * 1.24f, tire_r * 1.30f, 205.0f, 335.0f, 16, flare_hi);
            DrawRing(front_wheel_pos,  tire_r * 1.24f, tire_r * 1.30f, 205.0f, 335.0f, 16, flare_hi);
            for (int rv = 0; rv < 6; ++rv) {
                float ang = (198.0f + rv * 28.0f) * 0.01745329f;
                Vector2 br{rear_wheel_base.x + std::cos(ang) * tire_r * 1.22f, rear_wheel_base.y + std::sin(ang) * tire_r * 1.22f};
                Vector2 bf{front_wheel_pos.x + std::cos(ang) * tire_r * 1.22f, front_wheel_pos.y + std::sin(ang) * tire_r * 1.22f};
                DrawCircleV(br, std::max(1.2f, scale * 0.016f), Color{22, 24, 28, 240});
                DrawCircleV(bf, std::max(1.2f, scale * 0.016f), Color{22, 24, 28, 240});
            }
            DrawConvexPolyFilled({to_screen(s_x0, 0.11f), to_screen(s_x1, 0.105f), to_screen(s_x1, 0.025f), to_screen(s_x0, 0.025f)}, flare_col);
            DrawConvexPolyFilled({to_screen(0.90f, 0.09f), to_screen(1.035f, 0.07f), to_screen(1.035f, 0.03f), to_screen(0.89f, 0.04f)}, Color{22, 24, 29, 255});
            if (owned.spoiler_style == 0) {
                DrawLineEx(to_screen(dk_x + 0.035f, dk_y), to_screen(dk_x + 0.005f, dk_y + 0.18f), 2.6f, Color{24, 26, 30, 255});
                DrawLineEx(to_screen(dk_x + 0.055f, dk_y + 0.17f), to_screen(dk_x - 0.055f, dk_y + 0.20f), std::max(3.5f, scale * 0.055f), Color{22, 24, 28, 255});
            }
        } else if (bk == 3) {
            // TIME ATTACK: widebody arches + fender louvers + massive front splitter w/ rods + dual canards + rear diffuser + high swan-neck GT wing!
            Color flare_col = ScaleBrightness(base_paint, 0.90f);
            DrawRing(rear_wheel_base,  tire_r * 1.02f, tire_r * 1.32f, 184.0f, 356.0f, 20, flare_col);
            DrawRing(front_wheel_pos,  tire_r * 1.02f, tire_r * 1.32f, 184.0f, 356.0f, 20, flare_col);
            // Carbon front fender vent & top louvers
            DrawConvexPolyFilled({to_screen(cdef->visual.front_axle_x - 0.13f, 0.38f), to_screen(cdef->visual.front_axle_x - 0.09f, 0.38f),
                                  to_screen(cdef->visual.front_axle_x - 0.10f, 0.12f), to_screen(cdef->visual.front_axle_x - 0.14f, 0.12f)}, Color{20, 22, 26, 245});
            for (int lv = 0; lv < 4; ++lv) {
                float lx = cdef->visual.front_axle_x - 0.04f + lv * 0.024f;
                DrawLineEx(to_screen(lx, 0.49f), to_screen(lx + 0.015f, 0.46f), std::max(1.8f, scale * 0.025f), Color{18, 20, 24, 245});
            }
            // Extended carbon splitter + tie rods + dual canards + carbon side aero + rear diffuser
            DrawConvexPolyFilled({to_screen(0.89f, 0.08f), to_screen(1.06f, 0.06f), to_screen(1.06f, 0.02f), to_screen(0.88f, 0.03f)}, Color{20, 22, 27, 255});
            DrawLineEx(to_screen(0.99f, 0.20f), to_screen(1.048f, 0.055f), 1.8f, Color{205, 212, 222, 255});
            DrawLineEx(to_screen(0.935f, 0.24f), to_screen(1.015f, 0.19f), std::max(2.5f, scale * 0.04f), Color{20, 22, 26, 255});
            DrawLineEx(to_screen(0.945f, 0.17f), to_screen(1.025f, 0.12f), std::max(2.5f, scale * 0.04f), Color{20, 22, 26, 255});
            DrawConvexPolyFilled({to_screen(s_x0, 0.09f), to_screen(s_x1, 0.085f), to_screen(s_x1, 0.02f), to_screen(s_x0, 0.02f)}, Color{20, 22, 27, 255});
            DrawConvexPolyFilled({to_screen(-0.045f, 0.04f), to_screen(0.08f, 0.08f), to_screen(0.08f, 0.18f), to_screen(-0.035f, 0.15f)}, Color{20, 22, 27, 255});
            // Tall Swan-Neck Time Attack Wing + endplate
            float wh = 0.28f;
            DrawLineEx(to_screen(dk_x + 0.05f, dk_y), to_screen(dk_x + 0.005f, dk_y + wh), 2.8f, Color{22, 24, 28, 255});
            DrawLineEx(to_screen(dk_x + 0.02f, dk_y), to_screen(dk_x - 0.025f, dk_y + wh), 2.4f, Color{22, 24, 28, 255});
            DrawConvexPolyFilled({to_screen(dk_x - 0.075f, dk_y + wh + 0.05f), to_screen(dk_x + 0.055f, dk_y + wh + 0.01f),
                                  to_screen(dk_x + 0.045f, dk_y + wh - 0.07f), to_screen(dk_x - 0.070f, dk_y + wh - 0.04f)}, Color{22, 24, 29, 250});
        } else if (bk == 4) {
            // PRO-MOD DRAG: Dual tubular wheelie bars + rear caster wheel + drag parachute pack & tether + sheet-metal drag spoiler + cowl hood!
            Vector2 wb_top_a = to_screen(0.03f, 0.14f);
            Vector2 wb_bot_a = to_screen(0.04f, 0.04f);
            Vector2 wb_tip   = to_screen(-0.155f, 0.015f);
            Vector2 wb_mid   = to_screen(-0.06f, 0.075f);
            DrawLineEx(wb_top_a, wb_tip, std::max(2.0f, scale * 0.028f), Color{38, 42, 50, 255});
            DrawLineEx(wb_bot_a, wb_tip, std::max(2.0f, scale * 0.028f), Color{52, 58, 68, 255});
            DrawLineEx(to_screen(-0.05f, 0.03f), wb_mid, 1.6f, Color{45, 50, 58, 255});
            DrawCircleV(wb_tip, std::max(3.2f, scale * 0.048f), Color{22, 24, 28, 255});
            DrawCircleV(wb_tip, std::max(1.5f, scale * 0.020f), Color{185, 192, 202, 255});
            // Drag Parachute Pack + mount tube
            DrawLineEx(to_screen(0.01f, 0.30f), to_screen(-0.055f, 0.40f), 2.2f, Color{180, 188, 198, 255});
            DrawConvexPolyFilled({to_screen(-0.085f, 0.50f), to_screen(-0.025f, 0.51f),
                                  to_screen(-0.020f, 0.36f), to_screen(-0.080f, 0.35f)}, Color{24, 26, 32, 255});
            // Pro-Mod Sheet-Metal Drag Deck Wing + Struts
            DrawConvexPolyFilled({to_screen(0.06f, dk_y), to_screen(-0.095f, dk_y + 0.04f),
                                  to_screen(-0.095f, dk_y + 0.005f), to_screen(0.03f, dk_y - 0.035f)}, ScaleBrightness(base_paint, 0.96f));
            DrawLineEx(to_screen(0.01f, dk_y - 0.13f), to_screen(-0.075f, dk_y + 0.01f), 1.8f, Color{170, 178, 188, 255});
            // Cowl induction drag hood bulge if stock hood
            if (owned.hood_style == 0) {
                DrawConvexPolyFilled({to_screen(0.70f, 0.56f), to_screen(0.73f, 0.67f),
                                      to_screen(0.89f, 0.58f), to_screen(0.90f, 0.49f)}, ScaleBrightness(base_paint, 0.95f));
            }
        }
    }

    // Procedural wheel-arch cutouts & outline only when fallback vector silhouette is active
    if (!has_hd_sprite) {
        Vector2 rear_arch = to_screen(cdef->visual.rear_axle_x, 0.18f);
        Vector2 front_arch = to_screen(cdef->visual.front_axle_x, 0.18f);
        DrawCircleSector(Vector2{rear_wheel_base.x, rear_arch.y + tire_r * 0.28f}, tire_r * 1.13f, 180.0f, 360.0f, 18, Color{14, 15, 19, 250});
        DrawCircleSector(Vector2{front_wheel_pos.x, front_arch.y + tire_r * 0.28f}, tire_r * 1.13f, 180.0f, 360.0f, 18, Color{14, 15, 19, 250});
        if (body_pts.size() >= 3) {
            for (size_t i = 0; i < body_pts.size(); ++i) {
                DrawLineEx(body_pts[i], body_pts[(i + 1) % body_pts.size()], 1.6f, Color{18, 20, 25, 220});
            }
        }
    }

    // 14. Foreground Tires, Brake Discs, Upgraded Calipers & Rotating Rims
    const MechPartDef* brakes = db.FindMechPart(owned.brakes_id);
    Color caliper_col = resolve_caliper(brakes);
    bool has_slicks = db.PartStage(owned.tires_id) >= 3;

    DrawWheelDetailed(rear_wheel_base, tire_r, RimRatio(cdef->chassis, owned), owned.rims_style,
                      owned.rim_color.ToRaylib(), caliper_col, pose.wheel_rotation_rad, has_slicks, owned.tire_style);
    DrawWheelDetailed(front_wheel_pos, tire_r, RimRatio(cdef->chassis, owned), owned.rims_style,
                      owned.rim_color.ToRaylib(), caliper_col, pose.wheel_rotation_rad, has_slicks, owned.tire_style);

    if (pose.brake_glow > 0.02f) {
        const float rotor = tire_r * RimRatio(cdef->chassis, owned) * 0.77f;
        DrawHotDisc(rear_wheel_base, rotor, pose.brake_glow * 0.6f);
        DrawHotDisc(front_wheel_pos, rotor, pose.brake_glow);
    }
    anchors.rear_wheel = rear_wheel_base;
    anchors.front_wheel = front_wheel_pos;

    // Driven tire contact patch for smoke emission
    if (owned.Drive(*cdef) == "FWD") {
        anchors.driven_tire_contact = Vector2{front_wheel_pos.x, ground_y - 3.0f};
    } else {
        anchors.driven_tire_contact = Vector2{rear_wheel_base.x, ground_y - 3.0f};
    }
    anchors.engine_bay_pos = to_screen(0.80f, 0.52f);
    return anchors;
}

}  // namespace drag
