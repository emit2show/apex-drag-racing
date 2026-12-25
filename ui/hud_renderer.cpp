#include "hud_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace drag {

const char* HudRenderer::GetHudStyleName(HudStyle style) {
    switch (style) {
        case HudStyle::ANALOG_CLASSIC: return "Analógico Clássico";
        case HudStyle::DIGITAL_JDM:    return "Digital JDM";
        case HudStyle::RACING_MINIMAL: return "Racing Minimalista";
        case HudStyle::NEON_CYBERPUNK: return "Neon Cyberpunk";
    }
    return "Analógico Clássico";
}

void HudRenderer::DrawAnalogClassic(const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh) const {
    Vector2 center{static_cast<float>(sw - 148), static_cast<float>(sh - 134)};
    float radius = 108.0f;

    int max_k = std::clamp(static_cast<int>(std::ceil((stats.max_rpm + 200.0f) / 1000.0f)), 5, 13);
    float dial_max_rpm = static_cast<float>(max_k) * 1000.0f;
    float red_start_deg = 135.0f + std::clamp(stats.redline_rpm / dial_max_rpm, 0.55f, 0.98f) * 260.0f;

    DrawCircleV(center, radius + 6.0f, Color{42, 46, 54, 245});
    DrawCircleV(center, radius, Color{16, 18, 24, 245});
    DrawRing(center, radius - 12.0f, radius - 2.0f, red_start_deg, 395.0f, 16, Color{215, 35, 35, 225});

    for (int k = 0; k <= max_k; ++k) {
        float t = static_cast<float>(k * 1000) / dial_max_rpm;
        float deg = 135.0f + t * 260.0f;
        float rad = deg * 0.01745329f;
        Vector2 p0{center.x + std::cos(rad) * (radius - 16.0f), center.y + std::sin(rad) * (radius - 16.0f)};
        Vector2 p1{center.x + std::cos(rad) * (radius - 3.0f), center.y + std::sin(rad) * (radius - 3.0f)};
        Color tc = (k * 1000 >= stats.redline_rpm - 50.0f) ? Color{245, 60, 60, 255} : RAYWHITE;
        DrawLineEx(p0, p1, 2.5f, tc);

        char num[8];
        std::snprintf(num, sizeof(num), "%d", k);
        Vector2 pt{center.x + std::cos(rad) * (radius - 31.0f) - 5.0f, center.y + std::sin(rad) * (radius - 31.0f) - 7.0f};
        DrawText(num, static_cast<int>(pt.x), static_cast<int>(pt.y), 14, tc);
    }

    // Exact Redline tick marker
    float red_rad = red_start_deg * 0.01745329f;
    DrawLineEx(Vector2{center.x + std::cos(red_rad) * (radius - 20.0f), center.y + std::sin(red_rad) * (radius - 20.0f)},
               Vector2{center.x + std::cos(red_rad) * (radius - 1.0f), center.y + std::sin(red_rad) * (radius - 1.0f)},
               3.0f, Color{255, 215, 55, 255});

    // Shift light LED
    bool shift_now = (st.rpm >= stats.redline_rpm * 0.94f);
    DrawCircleV(Vector2{center.x, center.y - 46.0f}, 9.0f, shift_now ? Color{255, 45, 30, 255} : Color{50, 22, 22, 255});
    if (shift_now) DrawCircleV(Vector2{center.x, center.y - 46.0f}, 16.0f, Color{255, 60, 30, 95});
    DrawText(TextFormat("RED %.0f", stats.redline_rpm), static_cast<int>(center.x - 32), static_cast<int>(center.y - 30), 11, Color{235, 130, 130, 230});

    // Sweeping red tachometer needle aligned 1:1 with numbered k*1000 ticks
    float rpm_t = std::clamp(st.rpm / dial_max_rpm, 0.0f, 1.02f);
    float needle_rad = (135.0f + rpm_t * 260.0f) * 0.01745329f;
    Vector2 tip{center.x + std::cos(needle_rad) * (radius - 14.0f), center.y + std::sin(needle_rad) * (radius - 14.0f)};
    DrawLineEx(center, tip, 4.0f, Color{245, 48, 42, 255});
    DrawCircleV(center, 10.0f, Color{190, 196, 205, 255});

    // Digital speed & gear inset inside dial
    char spd_buf[32];
    std::snprintf(spd_buf, sizeof(spd_buf), "%d", static_cast<int>(std::round(st.speed_mps * 3.6f)));
    DrawText(spd_buf, static_cast<int>(center.x - 28), static_cast<int>(center.y + 24), 28, RAYWHITE);
    DrawText("KM/H", static_cast<int>(center.x - 18), static_cast<int>(center.y + 56), 12, Color{170, 178, 190, 255});

    char gear_buf[8];
    if (st.gear == 0) std::snprintf(gear_buf, sizeof(gear_buf), "N");
    else std::snprintf(gear_buf, sizeof(gear_buf), "%d", st.gear);
    DrawRectangleRounded(Rectangle{center.x + 32.0f, center.y - 16.0f, 34.0f, 36.0f}, 0.2f, 4, Color{30, 34, 44, 255});
    DrawText(gear_buf, static_cast<int>(center.x + 41), static_cast<int>(center.y - 11), 26, Color{250, 205, 45, 255});

    // Secondary Analog Boost Dial
    Vector2 bcenter{static_cast<float>(sw - 295), static_cast<float>(sh - 86)};
    float br = 52.0f;
    DrawCircleV(bcenter, br + 4.0f, Color{42, 46, 54, 240});
    DrawCircleV(bcenter, br, Color{16, 18, 24, 245});
    float boost_t = std::clamp(st.current_boost_bar / 2.6f, 0.0f, 1.0f);
    float b_rad = (145.0f + boost_t * 250.0f) * 0.01745329f;
    DrawLineEx(bcenter, Vector2{bcenter.x + std::cos(b_rad) * (br - 8.0f), bcenter.y + std::sin(b_rad) * (br - 8.0f)},
               3.0f, Color{65, 205, 255, 255});
    char b_txt[32];
    std::snprintf(b_txt, sizeof(b_txt), "%.2f BAR", st.current_boost_bar);
    DrawText(b_txt, static_cast<int>(bcenter.x - 30), static_cast<int>(bcenter.y + 18), 12, Color{150, 220, 255, 255});
    DrawText("BOOST", static_cast<int>(bcenter.x - 22), static_cast<int>(bcenter.y - 32), 11, Color{165, 175, 185, 255});
}

void HudRenderer::DrawDigitalJdm(const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh) const {
    Rectangle box{static_cast<float>(sw - 430), static_cast<float>(sh - 154), 410.0f, 138.0f};
    DrawRectangleRounded(box, 0.14f, 6, Color{10, 14, 18, 238});
    DrawRectangleRoundedLinesEx(box, 0.14f, 6, 2.0f, Color{245, 155, 25, 220});

    int max_k = std::clamp(static_cast<int>(std::ceil((stats.max_rpm + 200.0f) / 1000.0f)), 5, 13);
    float dial_max_rpm = static_cast<float>(max_k) * 1000.0f;

    int segs = 32;
    float rpm_norm = std::clamp(st.rpm / dial_max_rpm, 0.0f, 1.0f);
    float red_norm = stats.redline_rpm / dial_max_rpm;

    for (int i = 0; i < segs; ++i) {
        float t = static_cast<float>(i) / segs;
        float sx = box.x + 18.0f + i * 11.6f;
        float curve_y = box.y + 52.0f - std::sin(t * 2.1f) * 26.0f;
        bool lit = (t <= rpm_norm);
        Color c = (t >= red_norm) ? Color{255, 42, 42, 255}
                : (t >= red_norm - 0.13f) ? Color{255, 195, 25, 255}
                                          : Color{255, 140, 20, 255};
        if (!lit) c = Color{34, 38, 44, 220};
        DrawRectangle(static_cast<int>(sx), static_cast<int>(curve_y), 8, 24, c);
    }

    char spd[32];
    std::snprintf(spd, sizeof(spd), "%03d", static_cast<int>(std::round(st.speed_mps * 3.6f)));
    DrawText(spd, static_cast<int>(box.x + 18), static_cast<int>(box.y + 74), 46, Color{255, 190, 40, 255});
    DrawText("KM/H", static_cast<int>(box.x + 114), static_cast<int>(box.y + 98), 15, Color{220, 165, 65, 255});

    char rpm_txt[48];
    std::snprintf(rpm_txt, sizeof(rpm_txt), "%04d / %.0f RPM", static_cast<int>(st.rpm), stats.redline_rpm);
    DrawText(rpm_txt, static_cast<int>(box.x + 170), static_cast<int>(box.y + 76), 17, Color{135, 245, 155, 255});

    char bst_txt[40];
    std::snprintf(bst_txt, sizeof(bst_txt), "BOOST %.2f BAR (%.0f PSI)", st.current_boost_bar, st.current_boost_bar * 14.5038f);
    DrawText(bst_txt, static_cast<int>(box.x + 170), static_cast<int>(box.y + 105), 13, Color{125, 215, 255, 255});

    char gtxt[8];
    std::snprintf(gtxt, sizeof(gtxt), "%s", st.gear == 0 ? "N" : std::to_string(st.gear).c_str());
    DrawRectangleRounded(Rectangle{box.x + 346.0f, box.y + 68.0f, 48.0f, 54.0f}, 0.18f, 4, Color{28, 32, 38, 255});
    DrawText(gtxt, static_cast<int>(box.x + 360), static_cast<int>(box.y + 75), 38,
             (st.rpm >= stats.redline_rpm * 0.94f) ? Color{255, 50, 50, 255} : Color{95, 255, 130, 255});
}

void HudRenderer::DrawRacingMinimal(const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh) const {
    float w = 520.0f;
    Rectangle panel{static_cast<float>(sw) * 0.5f - w * 0.5f, static_cast<float>(sh - 114), w, 98.0f};
    DrawRectangleRounded(panel, 0.15f, 6, Color{14, 16, 22, 232});
    DrawRectangleRoundedLinesEx(panel, 0.15f, 6, 1.5f, Color{110, 120, 138, 200});

    // Sequential MoTeC shift LED strip calibrated from engine idle_rpm to redline_rpm
    float span = std::max(1000.0f, stats.redline_rpm - stats.idle_rpm);
    float band_norm = std::clamp((st.rpm - stats.idle_rpm) / span, 0.0f, 1.05f);
    for (int i = 0; i < 16; ++i) {
        float t = static_cast<float>(i + 1) / 16.0f;
        bool on = band_norm >= (0.28f + t * 0.70f);
        Color lc = (i < 7) ? Color{45, 235, 90, 255}
                 : (i < 12) ? Color{255, 200, 30, 255}
                            : Color{255, 38, 42, 255};
        if (!on) lc = Color{32, 35, 42, 255};
        DrawRectangleRounded(Rectangle{panel.x + 18.0f + i * 30.4f, panel.y + 10.0f, 24.0f, 12.0f}, 0.3f, 4, lc);
    }

    char gtxt[8];
    std::snprintf(gtxt, sizeof(gtxt), "%s", st.gear == 0 ? "N" : std::to_string(st.gear).c_str());
    DrawRectangleRounded(Rectangle{panel.x + 232.0f, panel.y + 30.0f, 56.0f, 56.0f}, 0.16f, 4, Color{26, 30, 38, 255});
    DrawText(gtxt, static_cast<int>(panel.x + 248), static_cast<int>(panel.y + 37), 40, RAYWHITE);

    char left_txt[64];
    std::snprintf(left_txt, sizeof(left_txt), "%4d / %.0f RPM\n%.2f BAR", static_cast<int>(st.rpm), stats.redline_rpm, st.current_boost_bar);
    DrawText(left_txt, static_cast<int>(panel.x + 18), static_cast<int>(panel.y + 34), 17, Color{215, 222, 235, 255});

    char right_txt[64];
    std::snprintf(right_txt, sizeof(right_txt), "%3d KM/H", static_cast<int>(std::round(st.speed_mps * 3.6f)));
    DrawText(right_txt, static_cast<int>(panel.x + 328), static_cast<int>(panel.y + 42), 30, Color{245, 215, 55, 255});
}

void HudRenderer::DrawNeonCyberpunk(const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh) const {
    Vector2 center{static_cast<float>(sw - 165), static_cast<float>(sh - 128)};
    float r = 104.0f;
    int max_k = std::clamp(static_cast<int>(std::ceil((stats.max_rpm + 200.0f) / 1000.0f)), 5, 13);
    float dial_max_rpm = static_cast<float>(max_k) * 1000.0f;
    float red_deg = 135.0f + std::clamp(stats.redline_rpm / dial_max_rpm, 0.55f, 0.98f) * 260.0f;

    DrawCircleV(center, r + 8.0f, Color{12, 6, 26, 235});
    DrawRing(center, r - 2.0f, r + 2.0f, 0.0f, 360.0f, 36, Color{255, 20, 185, 220});
    DrawRing(center, r - 22.0f, r - 8.0f, 135.0f, 395.0f, 32, Color{28, 22, 52, 240});
    DrawRing(center, r - 8.0f, r - 3.0f, red_deg, 395.0f, 16, Color{255, 45, 85, 230});

    float rpm_t = std::clamp(st.rpm / dial_max_rpm, 0.0f, 1.0f);
    Color arc_c = (st.rpm >= stats.redline_rpm * 0.93f) ? Color{255, 35, 145, 255} : Color{0, 245, 255, 255};
    DrawRing(center, r - 22.0f, r - 8.0f, 135.0f, 135.0f + rpm_t * 260.0f, 32, arc_c);

    float bst_t = std::clamp(st.current_boost_bar / 2.6f, 0.0f, 1.0f);
    DrawRing(center, r - 36.0f, r - 28.0f, 135.0f, 135.0f + bst_t * 260.0f, 24, Color{255, 45, 210, 245});

    char gtxt[8];
    std::snprintf(gtxt, sizeof(gtxt), "%s", st.gear == 0 ? "N" : std::to_string(st.gear).c_str());
    DrawText(gtxt, static_cast<int>(center.x - 14), static_cast<int>(center.y - 42), 42, Color{255, 45, 210, 255});

    char spd[32];
    std::snprintf(spd, sizeof(spd), "%03d KM/H", static_cast<int>(std::round(st.speed_mps * 3.6f)));
    DrawText(spd, static_cast<int>(center.x - 54), static_cast<int>(center.y + 10), 20, Color{0, 248, 255, 255});

    char rpm_s[40];
    std::snprintf(rpm_s, sizeof(rpm_s), "%d / %.0f RPM", static_cast<int>(st.rpm), stats.redline_rpm);
    DrawText(rpm_s, static_cast<int>(center.x - 56), static_cast<int>(center.y + 36), 13, Color{235, 175, 255, 255});
}

void HudRenderer::DrawSharedOverlays(const DragRaceSession& session,
                                     const OwnedCar& player_car,
                                     const std::string& player_car_name,
                                     const std::string& opponent_label,
                                     HudStyle style,
                                     bool using_gamepad,
                                     bool is_pink_slips,
                                     int cash_stake,
                                     int sw,
                                     int sh) const {
    const VehicleSimState& st = session.Player();
    const ComputedCarStats& stats = session.PlayerStats();

    // Top Track Progress Bar (0m -> 402m / 804m)
    Rectangle prog{280.0f, 14.0f, static_cast<float>(sw - 560), 34.0f};
    DrawRectangleRounded(prog, 0.3f, 6, Color{14, 17, 25, 225});
    DrawRectangleRoundedLinesEx(prog, 0.3f, 6, 1.5f, Color{75, 86, 110, 220});

    float dist_label_km = session.TargetDistanceM() > 600.0f ? 804.0f : 402.0f;
    char dist_title[64];
    std::snprintf(dist_title, sizeof(dist_title), "%s (%.0fm)  |  TEMPO: %.3fs",
                  session.TargetDistanceM() > 600.0f ? "1/2 MILHA" : "1/4 MILHA",
                  dist_label_km,
                  session.RaceClockSec());
    DrawText(dist_title, static_cast<int>(prog.x + 16), static_cast<int>(prog.y + 9), 16, Color{230, 236, 245, 255});

    float track_bar_x = prog.x + 310.0f;
    float track_bar_w = prog.width - 330.0f;
    DrawLineEx(Vector2{track_bar_x, prog.y + 17.0f}, Vector2{track_bar_x + track_bar_w, prog.y + 17.0f}, 4.0f, Color{52, 58, 72, 255});

    if (session.HasOpponent()) {
        float ot = std::clamp(session.Opponent().position_m / session.TargetDistanceM(), 0.0f, 1.0f);
        DrawCircleV(Vector2{track_bar_x + ot * track_bar_w, prog.y + 13.0f}, 6.5f, Color{255, 70, 70, 255});
    }
    float pt = std::clamp(st.position_m / session.TargetDistanceM(), 0.0f, 1.0f);
    DrawCircleV(Vector2{track_bar_x + pt * track_bar_w, prog.y + 21.0f}, 7.0f, Color{45, 235, 115, 255});

    // Left Status Panel: Tire Temp (Grip), Engine Temp (Overheat!), Nitrous Bottle & Stake Badge
    Rectangle left_panel{16.0f, static_cast<float>(sh - 166), 270.0f, 150.0f};
    DrawRectangleRounded(left_panel, 0.14f, 6, Color{14, 17, 24, 232});
    DrawRectangleRoundedLinesEx(left_panel, 0.14f, 6, 1.5f, Color{72, 82, 102, 210});

    DrawText(player_car_name.c_str(), 28, static_cast<int>(left_panel.y + 10), 15, Color{240, 245, 255, 255});

    auto draw_bar = [&](float y, const char* label, float val_norm, Color fill_c, const char* val_text) {
        DrawText(label, 28, static_cast<int>(y), 13, Color{180, 190, 206, 255});
        Rectangle bg{108.0f, y + 1.0f, 112.0f, 13.0f};
        DrawRectangleRounded(bg, 0.3f, 4, Color{34, 38, 48, 255});
        Rectangle fg{bg.x, bg.y, bg.width * std::clamp(val_norm, 0.0f, 1.0f), bg.height};
        if (fg.width > 1.0f) DrawRectangleRounded(fg, 0.3f, 4, fill_c);
        DrawText(val_text, 226, static_cast<int>(y), 13, RAYWHITE);
    };

    // Tire Temp Bar with Optimal Window Color
    float t_diff = std::abs(st.tire_temp_c - stats.optimal_tire_temp_c);
    Color tire_c = (t_diff <= 14.0f) ? Color{45, 235, 95, 255}
                 : (st.tire_temp_c < stats.optimal_tire_temp_c) ? Color{65, 165, 255, 255}
                                                                : Color{255, 60, 45, 255};
    char tire_txt[24];
    std::snprintf(tire_txt, sizeof(tire_txt), "%.0fC", st.tire_temp_c);
    draw_bar(left_panel.y + 38.0f, "PNEUS", (st.tire_temp_c - 20.0f) / 110.0f, tire_c, tire_txt);

    // Engine Temp Bar
    float eng_norm = (st.engine_temp_c - 75.0f) / std::max(25.0f, (stats.max_safe_temp_c + 10.0f - 75.0f));
    Color eng_c = (st.engine_temp_c >= stats.max_safe_temp_c - 4.0f) ? Color{255, 38, 38, 255}
                : (st.engine_temp_c >= stats.max_safe_temp_c - 15.0f) ? Color{255, 185, 30, 255}
                                                                      : Color{60, 215, 130, 255};
    char eng_txt[24];
    std::snprintf(eng_txt, sizeof(eng_txt), "%.0fC", st.engine_temp_c);
    draw_bar(left_panel.y + 64.0f, "MOTOR", eng_norm, eng_c, eng_txt);

    // Nitrous Bottle Bar
    float nos_norm = (st.nos_capacity_sec > 0.01f) ? (st.nos_remaining_sec / st.nos_capacity_sec) : 0.0f;
    char nos_txt[24];
    if (st.nos_capacity_sec > 0.01f) std::snprintf(nos_txt, sizeof(nos_txt), "%.0f%%", nos_norm * 100.0f);
    else std::snprintf(nos_txt, sizeof(nos_txt), "N/A");
    draw_bar(left_panel.y + 90.0f, "NITRO", nos_norm, Color{50, 210, 255, 255}, nos_txt);

    // HUD Style & Controls footer inside left panel
    char hud_lbl[96];
    std::snprintf(hud_lbl, sizeof(hud_lbl), "HUD [%s]: %s",
                  using_gamepad ? "-" : "H", GetHudStyleName(style));
    DrawText(hud_lbl, 28, static_cast<int>(left_panel.y + 118), 12, Color{150, 165, 190, 255});

    // Top-left Stake / Mode info
    Rectangle mode_box{16.0f, 14.0f, 250.0f, 52.0f};
    DrawRectangleRounded(mode_box, 0.2f, 6, Color{14, 17, 25, 225});
    if (session.HasOpponent()) {
        DrawText(opponent_label.c_str(), 26, 20, 15, Color{255, 195, 60, 255});
        if (is_pink_slips) {
            DrawText("APOSTA: PINK SLIPS (CARRO!)", 26, 40, 14, Color{255, 65, 180, 255});
        } else {
            char bet_s[64];
            std::snprintf(bet_s, sizeof(bet_s), "APOSTA: $%d", cash_stake);
            DrawText(bet_s, 26, 40, 14, Color{85, 235, 115, 255});
        }
    } else {
        DrawText("TEST & TUNE - PISTA LIVRE", 26, 21, 15, Color{95, 215, 255, 255});
        DrawText(using_gamepad ? "[+] Menu / Reiniciar" : "[R] Reiniciar  [ESC] Oficina", 26, 41, 13, Color{180, 190, 210, 255});
    }

    // Phase-specific center banners (Burnout Guide, Christmas Tree RT, Overheat, Engine Blown)
    if (session.Phase() == RacePhase::BURNOUT) {
        Rectangle b_card{static_cast<float>(sw / 2 - 255), 62.0f, 510.0f, 88.0f};
        DrawRectangleRounded(b_card, 0.18f, 6, Color{12, 16, 24, 232});
        DrawRectangleRoundedLinesEx(b_card, 0.18f, 6, 2.0f, tire_c);

        char b_hdr[96];
        std::snprintf(b_hdr, sizeof(b_hdr), "FASE DE BURNOUT - AQUECE OS PNEUS! (%.1fs)", session.BurnoutTimerSec());
        DrawText(b_hdr, static_cast<int>(b_card.x + 22), static_cast<int>(b_card.y + 10), 18, Color{255, 210, 55, 255});

        const char* ctrl_hint = using_gamepad
                                    ? "Mantém [ZL Travão] + [ZR Acelerador] p/ Burnout  |  Solta ZL p/ Alinhar"
                                    : "Mantém [S Travão] + [W Acelerador] p/ Burnout  |  [SPACE/ENTER] Alinhar Já";
        DrawText(ctrl_hint, static_cast<int>(b_card.x + 18), static_cast<int>(b_card.y + 36), 13, Color{215, 224, 238, 255});

        float grip_mult = session.ComputeGripFactor(player_car, stats, st.tire_temp_c) / std::max(0.5f, stats.base_tire_grip);
        char grip_info[96];
        std::snprintf(grip_info, sizeof(grip_info), "Temp Pneu: %.0f°C (Ideal: %.0f°C)  ->  Eficiência Grip: %.0f%%",
                      st.tire_temp_c, stats.optimal_tire_temp_c, grip_mult * 100.0f);
        DrawText(grip_info, static_cast<int>(b_card.x + 22), static_cast<int>(b_card.y + 60), 15, tire_c);
    } else if (session.Phase() == RacePhase::TREE_COUNTDOWN) {
        Rectangle c_card{static_cast<float>(sw / 2 - 220), 64.0f, 440.0f, 62.0f};
        DrawRectangleRounded(c_card, 0.2f, 6, Color{12, 16, 24, 232});
        DrawText("PREPARA O ARRANQUE! (CAIXA MANUAL)", static_cast<int>(c_card.x + 34), static_cast<int>(c_card.y + 10), 18, Color{255, 200, 45, 255});
        const char* launch_hint = using_gamepad
                                      ? "Segura [L Embraiagem] + [ZR] p/ Launch Control; larga L no VERDE!"
                                      : "Segura [SHIFT Embraiagem] + [W] p/ Launch Control; larga no VERDE!";
        DrawText(launch_hint, static_cast<int>(c_card.x + 16), static_cast<int>(c_card.y + 36), 12, Color{200, 215, 235, 255});
    } else if (session.Phase() == RacePhase::RACING) {
        if (st.telemetry.reaction_recorded && session.RaceClockSec() < 3.2f) {
            Rectangle rt_box{static_cast<float>(sw / 2 - 145), 62.0f, 290.0f, 38.0f};
            Color rtc = st.telemetry.false_start_red_light ? Color{255, 42, 42, 255} : Color{55, 245, 115, 255};
            DrawRectangleRounded(rt_box, 0.25f, 6, Color{12, 16, 24, 225});
            DrawRectangleRoundedLinesEx(rt_box, 0.25f, 6, 2.0f, rtc);
            char rt_s[64];
            if (st.telemetry.false_start_red_light) {
                std::snprintf(rt_s, sizeof(rt_s), "RED LIGHT! FALSA PARTIDA (%.3fs)", st.telemetry.reaction_time_sec);
            } else {
                std::snprintf(rt_s, sizeof(rt_s), "TEMPO DE REAÇÃO: %.3fs", st.telemetry.reaction_time_sec);
            }
            DrawText(rt_s, static_cast<int>(rt_box.x + 18), static_cast<int>(rt_box.y + 11), 15, rtc);
        }

        // Shift Up Warning Pill
        if (!st.engine_blown && st.rpm >= stats.redline_rpm * 0.94f) {
            Rectangle s_box{static_cast<float>(sw / 2 - 90), 108.0f, 180.0f, 34.0f};
            DrawRectangleRounded(s_box, 0.3f, 6, Color{235, 34, 34, 235});
            DrawText(using_gamepad ? "SHIFT UP! [R / A]" : "SHIFT UP! [E / SPACE]",
                     static_cast<int>(s_box.x + 14), static_cast<int>(s_box.y + 9), 15, RAYWHITE);
        }
    }

    // Critical Engine Overheat / Blown Warning
    if (st.engine_blown) {
        Rectangle blow_box{static_cast<float>(sw / 2 - 190), 150.0f, 380.0f, 54.0f};
        DrawRectangleRounded(blow_box, 0.2f, 6, Color{185, 22, 24, 240});
        DrawText("MOTOR ESTOUROU! SOBREAQUECIMENTO!", static_cast<int>(blow_box.x + 22), static_cast<int>(blow_box.y + 18), 17, RAYWHITE);
    } else if (st.engine_temp_c >= stats.max_safe_temp_c - 5.0f) {
        Rectangle warn_box{static_cast<float>(sw / 2 - 165), 150.0f, 330.0f, 36.0f};
        DrawRectangleRounded(warn_box, 0.2f, 6, Color{220, 95, 18, 225});
        DrawText("ALERTA: TEMPERATURA CRÍTICA DO MOTOR!", static_cast<int>(warn_box.x + 16), static_cast<int>(warn_box.y + 10), 14, RAYWHITE);
    }
}

void HudRenderer::DrawRaceHud(const DragRaceSession& session,
                              const OwnedCar& player_car,
                              const std::string& player_car_name,
                              const std::string& opponent_label,
                              HudStyle style,
                              bool using_gamepad,
                              bool is_pink_slips,
                              int cash_stake,
                              int screen_w,
                              int screen_h) const {
    DrawSharedOverlays(session, player_car, player_car_name, opponent_label,
                       style, using_gamepad, is_pink_slips, cash_stake, screen_w, screen_h);

    const VehicleSimState& st = session.Player();
    const ComputedCarStats& stats = session.PlayerStats();

    switch (style) {
        case HudStyle::ANALOG_CLASSIC:
            DrawAnalogClassic(st, stats, screen_w, screen_h);
            break;
        case HudStyle::DIGITAL_JDM:
            DrawDigitalJdm(st, stats, screen_w, screen_h);
            break;
        case HudStyle::RACING_MINIMAL:
            DrawRacingMinimal(st, stats, screen_w, screen_h);
            break;
        case HudStyle::NEON_CYBERPUNK:
            DrawNeonCyberpunk(st, stats, screen_w, screen_h);
            break;
    }
}

}  // namespace drag
