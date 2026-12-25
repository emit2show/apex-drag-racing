#include "track_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace drag {

void TrackRenderer::DrawChristmasTreeOnTrack(float screen_x, float ground_y, int tree_step, bool red_light) {
    if (screen_x < -120.0f || screen_x > 1450.0f) return;

    float base_y = ground_y - 36.0f;
    // Steel post & light housing
    DrawRectangle(static_cast<int>(screen_x - 4), static_cast<int>(base_y - 175), 8, 175, Color{58, 62, 70, 255});
    DrawRectangleRounded(Rectangle{screen_x - 24.0f, base_y - 182.0f, 48.0f, 148.0f}, 0.18f, 6, Color{20, 22, 28, 250});
    DrawRectangleRoundedLinesEx(Rectangle{screen_x - 24.0f, base_y - 182.0f, 48.0f, 148.0f}, 0.18f, 6, 2.0f, Color{85, 92, 105, 255});

    auto draw_bulb = [&](float y, bool lit, Color on_col, Color off_col, float r = 8.0f) {
        DrawCircleV(Vector2{screen_x - 10.0f, y}, r, lit ? on_col : off_col);
        DrawCircleV(Vector2{screen_x + 10.0f, y}, r, lit ? on_col : off_col);
        if (lit) {
            Color glow = on_col;
            glow.a = 80;
            DrawCircleV(Vector2{screen_x - 10.0f, y}, r * 1.9f, glow);
            DrawCircleV(Vector2{screen_x + 10.0f, y}, r * 1.9f, glow);
        }
    };

    // Pre-stage & Stage small top white/amber LEDs
    draw_bulb(base_y - 168.0f, tree_step >= 0, Color{255, 235, 160, 255}, Color{45, 45, 35, 255}, 4.5f);
    draw_bulb(base_y - 154.0f, tree_step >= 1, Color{255, 235, 160, 255}, Color{45, 45, 35, 255}, 4.5f);

    // 3 Amber bulbs
    draw_bulb(base_y - 132.0f, tree_step == 2, Color{255, 185, 20, 255}, Color{58, 44, 14, 255}, 8.5f);
    draw_bulb(base_y - 108.0f, tree_step == 3, Color{255, 185, 20, 255}, Color{58, 44, 14, 255}, 8.5f);
    draw_bulb(base_y - 84.0f,  tree_step == 4, Color{255, 185, 20, 255}, Color{58, 44, 14, 255}, 8.5f);

    // Green light
    draw_bulb(base_y - 60.0f, (tree_step == 5 && !red_light), Color{35, 245, 85, 255}, Color{15, 52, 24, 255}, 9.5f);

    // Red light (False Start!)
    draw_bulb(base_y - 38.0f, (tree_step == 6 || red_light), Color{255, 32, 36, 255}, Color{58, 16, 18, 255}, 9.5f);
}

void TrackRenderer::DrawDragStripScene(const GameDatabase& db,
                                       const DragRaceSession& session,
                                       const OwnedCar& player_car,
                                       const OwnedCar* opponent_car,
                                       CarRenderer& car_renderer,
                                       ParticleSystem& particles,
                                       float /*dt*/,
                                       int screen_w,
                                       int screen_h) {
    const VehicleSimState& p_st = session.Player();
    const float px_per_m = 92.0f;
    // Camera tracks player smoothly with slight speed-based forward lead
    const float player_screen_anchor_x = 185.0f - std::clamp(p_st.accel_mps2 * 2.2f, -15.0f, 35.0f);
    const float cam_world_x = p_st.position_m;

    auto world_to_screen_x = [&](float world_m) -> float {
        return player_screen_anchor_x + (world_m - cam_world_x) * px_per_m;
    };

    // 1. Night / Dusk Drag Stadium Sky Gradient
    DrawRectangleGradientV(0, 0, screen_w, static_cast<int>(screen_h * 0.56f),
                           Color{10, 14, 28, 255}, Color{32, 38, 66, 255});

    // Distant horizon glow
    DrawRectangleGradientV(0, static_cast<int>(screen_h * 0.36f), screen_w, static_cast<int>(screen_h * 0.22f),
                           Color{255, 120, 55, 0}, Color{235, 110, 50, 48});

    // 2. Parallax City Skyline & Mountains (0.08x parallax)
    float sky_scroll = std::fmod(cam_world_x * 6.5f, 320.0f);
    if (sky_scroll < 0.0f) sky_scroll += 320.0f;
    int horizon_y = static_cast<int>(screen_h * 0.53f);
    for (int i = -1; i < (screen_w / 64) + 6; ++i) {
        int bx = static_cast<int>(i * 64 - sky_scroll);
        int bh = 38 + ((i * 37 + 19) & 63);
        DrawRectangle(bx, horizon_y - bh, 52, bh, Color{18, 22, 36, 255});
        // Lit building windows
        if ((i & 1) == 0) {
            DrawRectangle(bx + 10, horizon_y - bh + 10, 6, 4, Color{245, 210, 120, 110});
            DrawRectangle(bx + 26, horizon_y - bh + 22, 6, 4, Color{120, 210, 255, 95});
        }
    }

    // 3. Mid-ground Stadium Floodlights & Grandstands (0.35x parallax)
    float mid_scroll = std::fmod(cam_world_x * 28.0f, 380.0f);
    if (mid_scroll < 0.0f) mid_scroll += 380.0f;
    for (int i = -1; i < (screen_w / 380) + 3; ++i) {
        float lx = i * 380.0f - mid_scroll;
        // Tower pole
        DrawRectangle(static_cast<int>(lx + 50), horizon_y - 165, 8, 165, Color{34, 38, 48, 255});
        DrawRectangle(static_cast<int>(lx + 32), horizon_y - 174, 44, 14, Color{55, 60, 72, 255});
        // Floodlight volumetric cone
        DrawTriangle(Vector2{lx + 54.0f, static_cast<float>(horizon_y - 165)},
                     Vector2{lx - 90.0f, static_cast<float>(horizon_y + 75)},
                     Vector2{lx + 195.0f, static_cast<float>(horizon_y + 75)},
                     Color{225, 240, 255, 24});
        DrawCircleV(Vector2{lx + 42.0f, static_cast<float>(horizon_y - 167)}, 6.0f, Color{245, 250, 255, 235});
        DrawCircleV(Vector2{lx + 66.0f, static_cast<float>(horizon_y - 167)}, 6.0f, Color{245, 250, 255, 235});

        // Grandstand bleachers near start
        DrawRectangle(static_cast<int>(lx + 110), horizon_y - 48, 210, 48, Color{26, 30, 42, 245});
        for (int row = 0; row < 4; ++row) {
            DrawLine(static_cast<int>(lx + 114), horizon_y - 10 - row * 10,
                     static_cast<int>(lx + 316), horizon_y - 10 - row * 10,
                     Color{68, 76, 96, 175});
        }
    }

    // 4. Concrete Jersey Wall & Sponsor Banners (1.0x world scroll)
    int wall_top_y = horizon_y - 8;
    int wall_h = 46;
    DrawRectangle(0, wall_top_y, screen_w, wall_h, Color{62, 66, 74, 255});
    DrawLine(0, wall_top_y, screen_w, wall_top_y, Color{108, 114, 126, 255});

    float first_banner_m = std::floor((cam_world_x - 8.0f) / 10.0f) * 10.0f;
    for (float m = first_banner_m; m < cam_world_x + 20.0f; m += 10.0f) {
        float sx = world_to_screen_x(m);
        int idx = std::abs(static_cast<int>(std::round(m / 10.0f))) % 4;
        Color bcol = (idx == 0) ? Color{190, 34, 38, 255}
                   : (idx == 1) ? Color{24, 92, 195, 255}
                   : (idx == 2) ? Color{225, 165, 20, 255}
                                : Color{28, 32, 40, 255};
        DrawRectangle(static_cast<int>(sx), wall_top_y + 7, static_cast<int>(4.4f * px_per_m), 31, bcol);
        const char* label = (idx == 0) ? "APEX TURBO"
                          : (idx == 1) ? "NITRO LABS"
                          : (idx == 2) ? "DYNO PRO"
                                       : "SWITCH DRAG";
        DrawText(label, static_cast<int>(sx + 18), wall_top_y + 14, 18, Color{242, 245, 250, 235});
    }

    // 5. Two-Lane 2.5D Asphalt Drag Strip (Far Opponent Lane + Foreground Player Lane)
    int asphalt_top = wall_top_y + wall_h;
    int opp_ground_y = asphalt_top + 78;
    int lane_divider_y = asphalt_top + 96;
    int player_ground_y = asphalt_top + 196;

    DrawRectangleGradientV(0, asphalt_top, screen_w, screen_h - asphalt_top,
                           Color{34, 36, 42, 255}, Color{22, 24, 29, 255});

    // Dark VHT sticky rubber launch groove along both lanes
    DrawRectangle(0, opp_ground_y - 18, screen_w, 22, Color{18, 19, 23, 180});
    DrawRectangle(0, player_ground_y - 24, screen_w, 30, Color{16, 17, 21, 200});

    // Burnout water box behind start line (-9m to -3.5m)
    float wb_x0 = world_to_screen_x(-9.0f);
    float wb_x1 = world_to_screen_x(-3.5f);
    if (wb_x1 > 0.0f && wb_x0 < screen_w) {
        DrawRectangle(static_cast<int>(wb_x0), asphalt_top + 10, static_cast<int>(wb_x1 - wb_x0), 205, Color{55, 95, 135, 55});
    }

    // Center dashed lane divider & track distance markers
    float first_dash_m = std::floor((cam_world_x - 8.0f) / 4.0f) * 4.0f;
    for (float m = first_dash_m; m < cam_world_x + 20.0f; m += 4.0f) {
        float sx = world_to_screen_x(m);
        DrawRectangle(static_cast<int>(sx), lane_divider_y, static_cast<int>(1.8f * px_per_m), 4, Color{215, 185, 45, 205});
    }

    struct TrackMarker {
        float dist_m;
        const char* label;
        bool checkered;
    };
    const TrackMarker markers[] = {
        {0.0f, "START", false},
        {18.288f, "60 FT", false},
        {100.0f, "100M", false},
        {201.168f, "1/8 MILE", false},
        {402.336f, "1/4 MILE", std::abs(session.TargetDistanceM() - 402.336f) < 5.0f},
        {600.0f, "600M", false},
        {804.672f, "1/2 MILE", session.TargetDistanceM() > 600.0f}
    };

    for (const auto& mk : markers) {
        // Nose of car is ~4.4m ahead of rear bumper; stage line is positioned at front axle (~3.6m ahead of rear bumper)
        float beam_x = world_to_screen_x(mk.dist_m + 3.65f);
        if (beam_x < -120.0f || beam_x > screen_w + 120.0f) continue;

        if (mk.checkered) {
            for (int row = 0; row < 12; ++row) {
                int y = asphalt_top + row * 18;
                DrawRectangle(static_cast<int>(beam_x), y, 12, 18, (row % 2 == 0) ? RAYWHITE : BLACK);
                DrawRectangle(static_cast<int>(beam_x + 12), y, 12, 18, (row % 2 == 1) ? RAYWHITE : BLACK);
            }
        } else {
            DrawRectangle(static_cast<int>(beam_x), asphalt_top + 4, 5, 212, Color{235, 238, 244, 195});
        }
        DrawRectangle(static_cast<int>(beam_x - 36), wall_top_y - 24, 82, 22, Color{18, 20, 26, 235});
        DrawText(mk.label, static_cast<int>(beam_x - 30), wall_top_y - 20, 14, Color{245, 215, 55, 255});
    }

    // 6. Far-Lane Opponent Car (slightly smaller 0.82x scale for 2.5D depth!)
    if (session.HasOpponent() && opponent_car != nullptr) {
        const VehicleSimState& o_st = session.Opponent();
        CarRenderPose opp_pose;
        opp_pose.px_per_meter = px_per_m * 0.82f;
        opp_pose.rear_bumper_screen_x = world_to_screen_x(o_st.position_m) + 18.0f;
        opp_pose.ground_screen_y = static_cast<float>(opp_ground_y);
        opp_pose.wheel_rotation_rad = o_st.wheel_rotation_rad;
        opp_pose.chassis_pitch_deg = o_st.chassis_pitch_deg;
        opp_pose.braking = (session.Phase() == RacePhase::BURNOUT && o_st.wheel_slip_ratio > 0.2f);
        opp_pose.wheel_slip = o_st.wheel_slip_ratio;

        CarRenderAnchors opp_anc = car_renderer.DrawCar(db, *opponent_car, opp_pose);
        float opp_exhaust_world_x = cam_world_x + (opp_anc.exhaust_screen_pos.x - player_screen_anchor_x) / px_per_m;
        float opp_tire_world_x = cam_world_x + (opp_anc.driven_tire_contact.x - player_screen_anchor_x) / px_per_m;

        if (o_st.wheel_slip_ratio > 0.14f) {
            particles.EmitTireSmoke(opp_tire_world_x, opp_anc.driven_tire_contact.y, o_st.wheel_slip_ratio, o_st.speed_mps);
        }
        if (o_st.nitro_firing) {
            particles.EmitExhaustFlame(opp_exhaust_world_x, opp_anc.exhaust_screen_pos.y, opp_anc.exhaust_dir, true, o_st.speed_mps);
        } else if (o_st.backfire_intensity > 0.35f) {
            particles.EmitExhaustFlame(opp_exhaust_world_x, opp_anc.exhaust_screen_pos.y, opp_anc.exhaust_dir, false, o_st.speed_mps);
        }
    }

    // 7. Trackside Christmas Tree between the two lanes at Start Line!
    float tree_screen_x = world_to_screen_x(4.45f);
    DrawChristmasTreeOnTrack(tree_screen_x, static_cast<float>(lane_divider_y + 28),
                             session.TreeLightStep(), session.PlayerRedLight());

    // 8. Foreground Player Car + Particles
    CarRenderPose player_pose;
    player_pose.px_per_meter = px_per_m;
    player_pose.rear_bumper_screen_x = player_screen_anchor_x;
    player_pose.ground_screen_y = static_cast<float>(player_ground_y);
    player_pose.wheel_rotation_rad = p_st.wheel_rotation_rad;
    player_pose.chassis_pitch_deg = p_st.chassis_pitch_deg;
    player_pose.braking = (p_st.accel_mps2 < -2.0f) || (session.Phase() == RacePhase::BURNOUT && p_st.wheel_slip_ratio > 0.2f);
    player_pose.wheel_slip = p_st.wheel_slip_ratio;

    CarRenderAnchors p_anc = car_renderer.DrawCar(db, player_car, player_pose);

    float p_exhaust_world_x = cam_world_x + (p_anc.exhaust_screen_pos.x - player_screen_anchor_x) / px_per_m;
    float p_tire_world_x = cam_world_x + (p_anc.driven_tire_contact.x - player_screen_anchor_x) / px_per_m;
    float p_bay_world_x = cam_world_x + (p_anc.engine_bay_pos.x - player_screen_anchor_x) / px_per_m;

    if (p_st.wheel_slip_ratio > 0.12f) {
        particles.EmitTireSmoke(p_tire_world_x, p_anc.driven_tire_contact.y, p_st.wheel_slip_ratio, p_st.speed_mps);
    }
    if (p_st.nitro_firing) {
        particles.EmitExhaustFlame(p_exhaust_world_x, p_anc.exhaust_screen_pos.y, p_anc.exhaust_dir, true, p_st.speed_mps);
    } else if (p_st.backfire_intensity > 0.30f) {
        particles.EmitExhaustFlame(p_exhaust_world_x, p_anc.exhaust_screen_pos.y, p_anc.exhaust_dir, false, p_st.speed_mps);
    }
    if (p_st.engine_blown) {
        particles.EmitEngineBlow(p_bay_world_x, p_anc.engine_bay_pos.y, p_st.speed_mps, p_st.just_blew_engine);
    }

    particles.Draw(cam_world_x, px_per_m, player_screen_anchor_x);

    // Foreground speed lines above 160 km/h for exhilarating sense of velocity
    float kmh = p_st.speed_mps * 3.6f;
    if (kmh > 150.0f) {
        unsigned char alpha = static_cast<unsigned char>(std::clamp((kmh - 150.0f) * 0.65f, 0.0f, 110.0f));
        float streak_offset = std::fmod(cam_world_x * 95.0f, 220.0f);
        for (int s = 0; s < 10; ++s) {
            float sx = screen_w - std::fmod(streak_offset + s * 145.0f, static_cast<float>(screen_w));
            int sy = player_ground_y + 16 + (s * 17) % 90;
            DrawLine(static_cast<int>(sx), sy, static_cast<int>(sx + 65 + kmh * 0.25f), sy, Color{220, 235, 255, alpha});
        }
    }
}

void TrackRenderer::DrawGarageShowroom(int screen_w, int screen_h, bool is_dyno_room, float dyno_roller_rot) {
    // Sleek industrial workshop background
    DrawRectangleGradientV(0, 0, screen_w, static_cast<int>(screen_h * 0.68f),
                           Color{16, 19, 27, 255}, Color{30, 35, 48, 255});

    // Overhead softbox LED ceiling lights
    for (int i = 0; i < 3; ++i) {
        int lx = 120 + i * 260;
        DrawRectangle(lx, 62, 180, 10, Color{230, 240, 255, 220});
        DrawRectangleGradientV(lx - 30, 72, 240, 210, Color{200, 225, 255, 32}, Color{200, 225, 255, 0});
    }

    // Back wall structural pillars & tool cabinets
    int floor_y = static_cast<int>(screen_h * 0.66f);
    for (int p = 0; p < 5; ++p) {
        DrawRectangle(80 + p * 210, 62, 18, floor_y - 62, Color{22, 25, 34, 255});
    }
    DrawRectangle(70, floor_y - 84, 150, 84, Color{155, 28, 32, 220});
    for (int d = 0; d < 4; ++d) {
        DrawLine(76, floor_y - 70 + d * 18, 214, floor_y - 70 + d * 18, Color{220, 225, 232, 180});
    }

    // Polished epoxy showroom floor
    DrawRectangleGradientV(0, floor_y, screen_w, screen_h - floor_y,
                           Color{38, 43, 54, 255}, Color{18, 20, 26, 255});
    DrawLine(0, floor_y, screen_w, floor_y, Color{85, 96, 118, 255});

    if (is_dyno_room) {
        // Recessed steel dyno roller pit beneath the car!
        DrawRectangle(110, floor_y - 4, 520, 28, Color{22, 24, 30, 255});
        DrawRectangleLines(110, floor_y - 4, 520, 28, Color{235, 180, 30, 220});
        const int roller_xs[] = {215, 255, 495, 535};
        for (int rx : roller_xs) {
            DrawCircle(rx, floor_y + 10, 14.0f, Color{135, 145, 158, 255});
            float dx = std::cos(dyno_roller_rot) * 11.0f;
            float dy = std::sin(dyno_roller_rot) * 11.0f;
            DrawLine(static_cast<int>(rx - dx), static_cast<int>(floor_y + 10 - dy),
                     static_cast<int>(rx + dx), static_cast<int>(floor_y + 10 + dy),
                     Color{45, 50, 58, 255});
        }
    }
}

}  // namespace drag
