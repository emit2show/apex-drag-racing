#include "hud_renderer.h"
#include "hud_styles.h"
#include "ui_text.h"
#include "../render/fx_textures.h"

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
        case HudStyle::MUSCLE_70S:     return "Muscle Anos 70";
        case HudStyle::RALLY:          return "Rali";
        case HudStyle::CARBON:         return "Fibra de Carbono";
        case HudStyle::ARCADE:         return "Arcade";
        case HudStyle::FIGHTER:        return "Caça";
        case HudStyle::WHITE_ARC:      return "Arco Branco";
        case HudStyle::DRAG_TACH:      return "Tacómetro de Drag";
        case HudStyle::EIGHTIES:       return "Fluorescente Anos 80";
        case HudStyle::GRAND_TOURER:   return "Preto e Ouro";
        case HudStyle::THREE_PODS:     return "Três Manómetros";
    }
    return "Analógico Clássico";
}

void HudRenderer::DrawAnalogClassic(const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh) const {
    const Vector2 c{static_cast<float>(sw - 136), static_cast<float>(sh - 132)};
    const float r = 118.0f;
    const int max_k = std::clamp(static_cast<int>(std::ceil((stats.max_rpm + 200.0f) / 1000.0f)), 5, 13);
    const float dial = static_cast<float>(max_k) * 1000.0f;
    auto deg_at = [&](float rpm) { return 135.0f + std::clamp(rpm / dial, 0.0f, 1.02f) * 270.0f; };
    auto polar = [&](float deg, float rad) { return Vector2{c.x + std::cos(deg * 0.01745329f) * rad, c.y + std::sin(deg * 0.01745329f) * rad}; };
    const bool shift_now = st.rpm >= st.lights.green;

    DrawCircleV(c, r + 7.0f, Color{8, 10, 15, 235});
    DrawRing(c, r + 2.0f, r + 6.0f, 0.0f, 360.0f, 64, shift_now ? Color{255, 60, 40, 255} : Color{78, 88, 112, 255});
    DrawCircleGradient(static_cast<int>(c.x), static_cast<int>(c.y), r + 1.0f, Color{30, 34, 46, 250}, Color{11, 13, 19, 250});

    // Track, live arc, ideal shift window and red zone
    DrawRing(c, r - 13.0f, r - 4.0f, 135.0f, 405.0f, 64, Color{38, 44, 60, 255});
    DrawRing(c, r - 13.0f, r - 4.0f, deg_at(stats.redline_rpm), 405.0f, 16, Color{214, 34, 40, 255});
    DrawRing(c, r - 13.0f, r - 4.0f, deg_at(st.lights.green), deg_at(std::max(st.lights.red, st.lights.green + 60.0f)), 8, Color{58, 236, 116, 255});
    DrawRing(c, r - 19.0f, r - 15.0f, 135.0f, deg_at(st.rpm), 64, shift_now ? Color{255, 92, 60, 255} : Color{88, 190, 255, 255});

    for (int k = 0; k <= max_k; ++k) {
        const float d = deg_at(static_cast<float>(k) * 1000.0f);
        const bool red = static_cast<float>(k) * 1000.0f >= stats.redline_rpm - 50.0f;
        DrawLineEx(polar(d, r - 14.0f), polar(d, r - 3.0f), 3.0f, red ? Color{255, 220, 214, 255} : RAYWHITE);
        if (k < max_k) DrawLineEx(polar(deg_at(k * 1000.0f + 500.0f), r - 10.0f), polar(deg_at(k * 1000.0f + 500.0f), r - 4.0f), 1.5f, Color{150, 160, 184, 255});
        const char* n = TextFormat("%d", k);
        const Vector2 p = polar(d, r - 33.0f);
        DrawText(n, static_cast<int>(p.x - MeasureText(n, 19) * 0.5f), static_cast<int>(p.y - 9.0f), 19, red ? Color{255, 96, 90, 255} : Color{232, 238, 250, 255});
    }

    const float nd = deg_at(st.rpm);
    DrawLineEx(polar(nd + 180.0f, 16.0f), polar(nd, r - 17.0f), 4.5f, Color{255, 58, 44, 255});
    BeginBlendMode(BLEND_ADDITIVE);
    DrawGlow(polar(nd, r - 26.0f), 22.0f, 22.0f, Color{255, 70, 40, 120});
    if (shift_now) DrawGlow(c, r * 1.35f, r * 1.35f, Color{255, 50, 30, 70});
    EndBlendMode();
    DrawCircleV(c, 11.0f, Color{200, 206, 218, 255});
    DrawCircleV(c, 6.0f, Color{60, 66, 80, 255});

    const char* gear = (st.gear == 0) ? "N" : TextFormat("%d", st.gear);
    DrawText(gear, static_cast<int>(c.x - MeasureText(gear, 40) * 0.5f), static_cast<int>(c.y - 66.0f), 40, shift_now ? Color{255, 96, 72, 255} : Color{255, 208, 64, 255});
    const char* spd = TextFormat("%.0f", st.speed_mps * 3.6f);
    DrawText(spd, static_cast<int>(c.x - MeasureText(spd, 38) * 0.5f), static_cast<int>(c.y + 24.0f), 38, RAYWHITE);
    DrawText("km/h", static_cast<int>(c.x - MeasureText("km/h", 15) * 0.5f), static_cast<int>(c.y + 64.0f), 15, Color{160, 172, 198, 255});

    if (stats.max_boost_bar > 0.05f) {
        const Vector2 b{static_cast<float>(sw - 304), static_cast<float>(sh - 66)};
        const float br = 44.0f;
        const float full = std::max(1.0f, stats.max_boost_bar * 1.1f);
        DrawCircleV(b, br + 5.0f, Color{8, 10, 15, 235});
        DrawRing(b, br + 1.0f, br + 4.0f, 0.0f, 360.0f, 40, Color{78, 88, 112, 255});
        DrawRing(b, br - 9.0f, br - 3.0f, 135.0f, 405.0f, 40, Color{38, 44, 60, 255});
        DrawRing(b, br - 9.0f, br - 3.0f, 135.0f, 135.0f + std::clamp(st.current_boost_bar / full, 0.0f, 1.0f) * 270.0f, 40, Color{70, 204, 255, 255});
        const char* bt = TextFormat("%.2f", st.current_boost_bar);
        DrawText(bt, static_cast<int>(b.x - MeasureText(bt, 23) * 0.5f), static_cast<int>(b.y - 14.0f), 23, RAYWHITE);
        DrawText("bar", static_cast<int>(b.x - MeasureText("bar", 13) * 0.5f), static_cast<int>(b.y + 12.0f), 13, Color{160, 172, 198, 255});
    }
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
             (st.rpm >= st.lights.green) ? Color{255, 50, 50, 255} : Color{95, 255, 130, 255});
}

void HudRenderer::DrawRacingMinimal(const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh) const {
    float w = 520.0f;
    Rectangle panel{static_cast<float>(sw) - w - 14.0f, static_cast<float>(sh - 170), w, 98.0f};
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
    Color arc_c = (st.rpm >= st.lights.green) ? Color{255, 35, 145, 255} : Color{0, 245, 255, 255};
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
                                     const std::string& opponent_label,
                                     bool using_gamepad,
                                     bool using_touch,
                                     bool is_pink_slips,
                                     int cash_stake,
                                     int sw,
                                     int sh) const {
    const VehicleSimState& st = session.Player();
    const ComputedCarStats& stats = session.PlayerStats();

    const Color panel{9, 12, 19, 214};
    const Color edge{70, 82, 108, 210};

    // Race progress with both cars on the same line
    Rectangle prog{306.0f, 14.0f, static_cast<float>(sw - 612), 50.0f};
    DrawRectangleRounded(prog, 0.3f, 6, panel);
    DrawRectangleRoundedLinesEx(prog, 0.3f, 6, 1.4f, edge);
    const char* clock = TextFormat("%.3f", session.RaceClockSec());
    DrawText(clock, static_cast<int>(prog.x + 18), static_cast<int>(prog.y + 11), 28, RAYWHITE);
    DrawText(session.TargetDistanceM() > kHalfMileM + 50.0f ? "1 milha" : (session.TargetDistanceM() > kQuarterMileM + 50.0f ? "1/2 milha" : "1/4 milha"), static_cast<int>(prog.x + prog.width - 88), static_cast<int>(prog.y + 17), 16, Color{160, 174, 202, 255});
    const float bx = prog.x + 118.0f;
    const float bw = prog.width - 222.0f;
    DrawLineEx(Vector2{bx, prog.y + 25.0f}, Vector2{bx + bw, prog.y + 25.0f}, 4.0f, Color{44, 52, 70, 255});
    const float p_t = std::clamp(st.position_m / session.TargetDistanceM(), 0.0f, 1.0f);
    DrawLineEx(Vector2{bx, prog.y + 25.0f}, Vector2{bx + bw * p_t, prog.y + 25.0f}, 4.0f, Color{54, 226, 116, 255});
    auto marker = [&](float t, float dy, Color col) {
        const Vector2 m{bx + bw * t, prog.y + 25.0f + dy};
        DrawPoly(m, 3, 9.0f, dy < 0.0f ? 90.0f : -90.0f, col);
    };
    if (session.HasOpponent()) marker(std::clamp(session.Opponent().position_m / session.TargetDistanceM(), 0.0f, 1.0f), -11.0f, Color{255, 82, 78, 255});
    marker(p_t, 11.0f, Color{72, 244, 132, 255});

    // Who and what is at stake
    Rectangle mode_box{16.0f, 14.0f, 278.0f, 50.0f};
    DrawRectangleRounded(mode_box, 0.2f, 6, panel);
    DrawRectangleRoundedLinesEx(mode_box, 0.2f, 6, 1.4f, edge);
    if (session.HasOpponent()) {
        DrawTextFit(opponent_label, 28.0f, 20.0f, 17, 254.0f, Color{255, 200, 72, 255});
        DrawTextFit(is_pink_slips || cash_stake < 0 ? std::string("APOSTA: O TEU CARRO!") : session.Rules().Handicap() ? "Disseste " + std::string(TextFormat("%.2f s", session.Rules().player_dial_sec)) + "  |  prémio " + FormatMoney(cash_stake) : (session.Rules().challenge || session.Rules().prize_race ? (cash_stake > 0 ? "Prémio: " + FormatMoney(cash_stake) : std::string("Sem prémio")) : "Aposta: " + FormatMoney(cash_stake)), 28.0f, 41.0f, 16, 254.0f,
                    is_pink_slips ? Color{255, 82, 190, 255} : Color{96, 236, 128, 255});
    } else {
        DrawTextFit(opponent_label.empty() ? std::string("PISTA LIVRE") : opponent_label, 28.0f, 20.0f, 17, 254.0f, Color{104, 216, 255, 255});
        DrawTextFit(using_gamepad ? "[+] Pausa" : using_touch ? "Sem rival" : "[R] Reiniciar   [ESC] Pausa", 28.0f, 41.0f, 15, 254.0f, Color{170, 184, 210, 255});
    }

    if (const RaceConditions& day = session.Rules().conditions; !day.place.empty()) {
        const Rectangle place{16.0f, 68.0f, 278.0f, 24.0f};
        DrawRectangleRounded(place, 0.35f, 6, panel);
        DrawTextFit(TextFormat("%s  |  %s, %.0f°C", day.place.c_str(), WeatherName(day.weather), day.air_c), 28.0f, 73.0f, 14, 256.0f, Color{186, 202, 230, 255});
    }

    // Slim status strip along the bottom: it never covers the car
    const float t_diff = std::abs(st.tire_temp_c - stats.optimal_tire_temp_c);
    const Color tire_c = (t_diff <= 14.0f) ? Color{52, 232, 104, 255}
                       : (st.tire_temp_c < stats.optimal_tire_temp_c ? Color{74, 168, 255, 255} : Color{255, 70, 52, 255});
    const float eng_norm = (st.engine_temp_c - 75.0f) / std::max(25.0f, stats.max_safe_temp_c + 10.0f - 75.0f);
    const Color eng_c = (st.engine_temp_c >= stats.max_safe_temp_c - 4.0f) ? Color{255, 46, 42, 255}
                      : (st.engine_temp_c >= stats.max_safe_temp_c - 15.0f ? Color{255, 186, 40, 255} : Color{70, 214, 140, 255});
    const Color grip_c = (st.tire_slip > stats.tire_slip_peak * 2.2f) ? Color{255, 74, 54, 255} : Color{250, 208, 70, 255};
    const bool has_nos = st.nos_capacity_sec > 0.01f;

    Rectangle strip{16.0f, static_cast<float>(sh - 58), has_nos ? 782.0f : 630.0f, 46.0f};
    DrawRectangleRounded(strip, 0.28f, 6, panel);
    DrawRectangleRoundedLinesEx(strip, 0.28f, 6, 1.4f, edge);
    auto gauge = [&](int slot, const char* label, float norm, Color col, const char* value) {
        const float x = strip.x + 16.0f + slot * 152.0f;
        DrawText(label, static_cast<int>(x), static_cast<int>(strip.y + 7), 15, Color{172, 186, 212, 255});
        DrawText(value, static_cast<int>(x + 136.0f - MeasureText(value, 16)), static_cast<int>(strip.y + 6), 16, RAYWHITE);
        Rectangle bg{x, strip.y + 28.0f, 136.0f, 8.0f};
        DrawRectangleRounded(bg, 1.0f, 4, Color{36, 42, 58, 255});
        const float w = bg.width * std::clamp(norm, 0.0f, 1.0f);
        if (w > 5.0f) DrawRectangleRounded(Rectangle{bg.x, bg.y, w, bg.height}, 1.0f, 4, col);
    };
    gauge(0, "Pneus", (st.tire_temp_c - 20.0f) / (stats.optimal_tire_temp_c + 50.0f), tire_c, TextFormat("%.0f°C", st.tire_temp_c));
    gauge(1, "Motor", eng_norm, eng_c, TextFormat("%.0f°C", st.engine_temp_c));
    gauge(2, "Aderência", st.grip_use, grip_c, st.tire_slip > stats.tire_slip_peak * 2.2f ? "a patinar" : TextFormat("%.0f%%", std::min(1.0f, st.grip_use) * 100.0f));
    const bool clutch_hot = st.clutch_temp_c > 200.0f;
    const Color clutch_c = st.clutch_health < 0.25f || clutch_hot ? Color{255, 70, 52, 255} : (st.clutch_health < 0.5f ? Color{255, 186, 40, 255} : Color{96, 200, 255, 255});
    gauge(3, "Embr.", st.clutch_health, clutch_c, st.clutch_health <= 0.01f ? "queimada" : (clutch_hot ? "quente" : TextFormat("%.0f%%", st.clutch_health * 100.0f)));
    if (has_nos) {
        // Bar: the bottle in use. Number: the full ones waiting
        const float left = st.nos_shot ? st.nos_remaining_sec / st.nos_capacity_sec : (st.nos_bottles > 0 ? 1.0f : 0.0f);
        gauge(4, using_gamepad ? "Nitro [X]" : "Nitro", left, st.nos_shot ? Color{255, 120, 220, 255} : Color{64, 208, 255, 255},
              st.nos_shot ? TextFormat("%.1f s", st.nos_remaining_sec) : (st.nos_bottles > 0 ? TextFormat("%dx", st.nos_bottles) : "vazio"));
    }

    // Shift feedback right after each gear change
    if (st.shift_grade_timer > 0.0f && session.Phase() == RacePhase::RACING) {
        const float k = std::clamp(st.shift_grade_timer / 0.9f, 0.0f, 1.0f);
        const char* txt = (st.shift_grade == 3) ? "PASSAGEM PERFEITA!" : (st.shift_grade == 2) ? "Boa passagem" : (st.shift_grade == 1) ? "Cedo demais" : "Tarde demais";
        Color col = (st.shift_grade == 3) ? Color{72, 250, 132, 255} : (st.shift_grade == 2) ? Color{250, 214, 82, 255} : Color{255, 128, 90, 255};
        col.a = static_cast<unsigned char>(255.0f * std::min(1.0f, k * 2.0f));
        const int fs = (st.shift_grade == 3) ? 36 : 28;
        DrawText(txt, static_cast<int>(sw * 0.5f - MeasureText(txt, fs) * 0.5f), static_cast<int>(118.0f - (1.0f - k) * 18.0f), fs, col);
    }
    if (st.clutch_slipping && session.Phase() == RacePhase::RACING) {
        const char* why = st.clutch_health <= 0.01f ? "EMBRAIAGEM QUEIMADA: na próxima larga-a de uma vez"
                        : st.clutch_health < 0.5f   ? "A EMBRAIAGEM ESTÁ A QUEIMAR: solta-a ou alivia o acelerador"
                                                    : "A EMBRAIAGEM ESTÁ A PATINAR: precisas de uma mais forte";
        DrawTextCentered(why, sw * 0.5f, 96.0f, 18, 700.0f, Color{255, 170, 72, 255});
    }

    // Phase-specific center banners (Burnout Guide, Christmas Tree RT, Overheat, Engine Blown)
    if (session.Rules().coached) {
        // The lesson says what to do instead
    } else if (session.Phase() == RacePhase::BURNOUT) {
        Rectangle b_card{static_cast<float>(sw / 2 - 290), 74.0f, 580.0f, 92.0f};
        DrawRectangleRounded(b_card, 0.18f, 6, Color{12, 16, 24, 232});
        DrawRectangleRoundedLinesEx(b_card, 0.18f, 6, 2.0f, tire_c);

        char b_hdr[96];
        std::snprintf(b_hdr, sizeof(b_hdr), "FASE DE BURNOUT - AQUECE OS PNEUS! (%.1fs)", session.BurnoutTimerSec());
        DrawText(b_hdr, static_cast<int>(b_card.x + 22), static_cast<int>(b_card.y + 10), 18, Color{255, 210, 55, 255});

        const char* ctrl_hint = using_gamepad
                                    ? "Mantém [ZL Travão] + [ZR Acelerador] p/ Burnout  |  Solta ZL p/ Alinhar"
                                : using_touch
                                    ? "Mantém TRAVÃO + ACELERADOR p/ Burnout  |  Toca em ALINHAR quando estiver quente"
                                    : "Mantém [S Travão] + [W Acelerador] p/ Burnout  |  [SPACE/ENTER] Alinhar Já";
        DrawText(ctrl_hint, static_cast<int>(b_card.x + 18), static_cast<int>(b_card.y + 36), 13, Color{215, 224, 238, 255});

        float grip_mult = session.ComputeGripFactor(player_car, stats, st.tire_temp_c) / std::max(0.5f, stats.base_tire_grip);
        char grip_info[96];
        std::snprintf(grip_info, sizeof(grip_info), "Temp Pneu: %.0f°C (Ideal: %.0f°C)  ->  Eficiência Grip: %.0f%%",
                      st.tire_temp_c, stats.optimal_tire_temp_c, grip_mult * 100.0f);
        DrawText(grip_info, static_cast<int>(b_card.x + 22), static_cast<int>(b_card.y + 60), 15, tire_c);
    } else if (session.Phase() == RacePhase::TREE_COUNTDOWN && session.Rules().roll_mps <= 0.0f && !(session.Rules().manual_staging && session.TreeLightStep() <= 1)) {
        Rectangle c_card{static_cast<float>(sw / 2 - 260), 74.0f, 520.0f, 66.0f};
        DrawRectangleRounded(c_card, 0.2f, 6, Color{12, 16, 24, 232});
        const float my_wait = session.PlayerDelaySec() - session.OpponentDelaySec();
        const std::string title = !session.Rules().Handicap() ? std::string("PREPARA O ARRANQUE!")
                                  : my_wait > 0.0f ? std::string(TextFormat("O RIVAL SAI PRIMEIRO: ESPERA %.2f s PELO TEU VERDE", my_wait))
                                                   : std::string(TextFormat("SAIS PRIMEIRO, %.2f s ANTES DO RIVAL", -my_wait));
        DrawTextCentered(title, c_card.x + c_card.width * 0.5f, c_card.y + 10.0f, 18, c_card.width - 24.0f, Color{255, 200, 45, 255});
        const char* launch_hint = using_gamepad
                                      ? "Segura [L Embraiagem] + [ZR] p/ Launch Control; larga L no VERDE!"
                                  : using_touch
                                      ? "Segura EMBRAIAGEM + ACELERADOR p/ Launch Control; larga a embraiagem no VERDE!"
                                      : "Segura [SHIFT Embraiagem] + [W] p/ Launch Control; larga no VERDE!";
        DrawText(launch_hint, static_cast<int>(c_card.x + 16), static_cast<int>(c_card.y + 36), 12, Color{200, 215, 235, 255});
    } else if (session.Phase() == RacePhase::RACING) {
        if (st.telemetry.reaction_recorded && session.RaceClockSec() < 3.2f && session.Rules().roll_mps <= 0.0f) {
            Rectangle rt_box{static_cast<float>(sw / 2 - 145), 74.0f, 290.0f, 38.0f};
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
    }

    // Critical Engine Overheat / Blown Warning
    if (st.engine_blown) {
        Rectangle blow_box{static_cast<float>(sw / 2 - 190), 172.0f, 380.0f, 54.0f};
        DrawRectangleRounded(blow_box, 0.2f, 6, Color{185, 22, 24, 240});
        DrawText(st.over_revved ? "O MOTOR PASSOU DAS ROTAÇÕES E PARTIU!" : st.knock_seconds > 0.8f ? "O MOTOR DETONOU E PARTIU!" : st.rev_warning > 0.95f ? "O MOTOR PARTIU NO CORTE!" : "MOTOR ESTOUROU! SOBREAQUECIMENTO!", static_cast<int>(blow_box.x + 22), static_cast<int>(blow_box.y + 18), 17, RAYWHITE);
    } else {
        float y = 172.0f;
        auto warn = [&](const char* text, bool serious) {
            const bool blink = !serious || std::fmod(session.RaceClockSec(), 0.4f) < 0.26f;
            const Rectangle box{static_cast<float>(sw / 2 - 200), y, 400.0f, 36.0f};
            DrawRectangleRounded(box, 0.3f, 6, serious ? Color{205, 34, 26, static_cast<unsigned char>(blink ? 240 : 150)} : Color{214, 120, 18, 225});
            DrawTextCentered(text, sw * 0.5f, y + 9.0f, 17, 380.0f, RAYWHITE);
            y += 42.0f;
        };
        if (st.tire_blown) warn("REBENTOU UM PNEU!", true);
        else if (st.tire_risk > 0.12f) warn("PNEUS A ARDER: PODEM REBENTAR", true);
        else if (st.tire_risk > 0.004f) warn("Pneus demasiado quentes", false);
        if (st.knock > 3.0f) warn("A DETONAR: FALTAM OCTANAS", true);
        else if (st.knock > 0.5f) warn("O motor está a detonar", false);
        if (st.rev_warning > 0.95f) warn("NO CORTE: O MOTOR PODE PARTIR", true);
        else if (st.rev_warning > 0.45f) warn("Larga o corte: sobe a mudança", false);
        else if (st.engine_risk > 0.08f) warn("MOTOR NO LIMITE: PODE ESTOURAR", true);
        else if (st.engine_risk > 0.012f) warn("Motor a aquecer demais", false);
    }
}

void HudRenderer::DrawRaceHud(const DragRaceSession& session,
                              const OwnedCar& player_car,
                              const std::string& opponent_label,
                              HudStyle style,
                              bool using_gamepad,
                              bool using_touch,
                              bool is_pink_slips,
                              int cash_stake,
                              int screen_w,
                              int screen_h) const {
    DrawSharedOverlays(session, player_car, opponent_label,
                       using_gamepad, using_touch, is_pink_slips, cash_stake, screen_w, screen_h);

    const VehicleSimState& st = session.Player();
    const ComputedCarStats& stats = session.PlayerStats();

    DrawStyle(style, st, stats, using_touch, screen_w, screen_h);
}

void HudRenderer::DrawShiftLights(HudStyle style, const VehicleSimState& st, bool has_vtec, bool using_touch, int sw, int sh) const {
    Vector2 c{static_cast<float>(sw - 136), static_cast<float>(sh - 286)};
    if (style == HudStyle::DIGITAL_JDM) c = Vector2{static_cast<float>(sw - 225), static_cast<float>(sh - 182)};
    else if (style == HudStyle::RACING_MINIMAL) c = Vector2{static_cast<float>(sw - 274), static_cast<float>(sh - 198)};
    else if (style == HudStyle::NEON_CYBERPUNK) c = Vector2{static_cast<float>(sw - 165), static_cast<float>(sh - 268)};
    else if (style > HudStyle::NEON_CYBERPUNK) {
        const Rectangle r = HudStyleBox(style, sw, sh);
        c = Vector2{r.x + r.width * 0.5f, r.y - 28.0f};
    }
    if (using_touch) c = Vector2{static_cast<float>(sw - 90), 172.0f};  // clear of the buttons on the screen

    const Rectangle box{c.x - 74.0f, c.y - 21.0f, 148.0f, 42.0f};
    DrawRectangleRounded(box, 0.5f, 8, Color{9, 12, 19, 225});
    DrawRectangleRoundedLinesEx(box, 0.5f, 8, 1.4f, Color{70, 82, 108, 220});
    const float at[3] = {st.lights.yellow, st.lights.green, st.lights.red};
    const Color on[3] = {Color{255, 206, 40, 255}, Color{52, 246, 108, 255}, Color{255, 44, 38, 255}};
    for (int i = 0; i < 3; ++i) {
        const Vector2 p{c.x + static_cast<float>(i - 1) * 46.0f, c.y};
        const bool lit = st.rpm >= at[i] && !st.engine_blown;
        DrawCircleV(p, 15.0f, Color{24, 29, 40, 255});
        DrawCircleV(p, 12.5f, lit ? on[i] : Color{static_cast<unsigned char>(on[i].r / 6), static_cast<unsigned char>(on[i].g / 6), static_cast<unsigned char>(on[i].b / 6), 255});
        if (lit) {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircleGradient(static_cast<int>(p.x), static_cast<int>(p.y), 34.0f, Color{on[i].r, on[i].g, on[i].b, 130}, Color{on[i].r, on[i].g, on[i].b, 0});
            EndBlendMode();
        }
        DrawCircleV(Vector2{p.x - 4.0f, p.y - 4.5f}, 3.0f, Color{255, 255, 255, static_cast<unsigned char>(lit ? 170 : 40)});
    }
    if (!has_vtec) return;
    // Hot cam: flashes when it comes in, then stays lit while it is working
    const Rectangle sign{c.x - 42.0f, box.y - 32.0f, 84.0f, 27.0f};
    const bool flash = st.vtec_on && st.vtec_timer < 0.5f && std::fmod(st.vtec_timer, 0.16f) < 0.08f;
    if (st.vtec_on) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleGradient(static_cast<int>(c.x), static_cast<int>(sign.y + 13.0f), flash ? 92.0f : 62.0f, Color{255, 50, 40, 120}, Color{255, 50, 40, 0});
        EndBlendMode();
    }
    DrawRectangleRounded(sign, 0.4f, 6, st.vtec_on ? (flash ? Color{255, 236, 226, 255} : Color{226, 32, 34, 255}) : Color{16, 19, 28, 225});
    DrawRectangleRoundedLinesEx(sign, 0.4f, 6, 1.4f, st.vtec_on ? Color{255, 170, 150, 255} : Color{70, 82, 108, 220});
    DrawTextCentered("VTEC", c.x, sign.y + 5.0f, 18, 76.0f, st.vtec_on ? (flash ? Color{190, 20, 24, 255} : RAYWHITE) : Color{104, 114, 136, 255});
}

void HudRenderer::DrawStyle(HudStyle style, const VehicleSimState& st, const ComputedCarStats& stats, bool using_touch, int screen_w, int screen_h) const {
    DrawShiftLights(style, st, stats.vtec_rpm > 0.0f, using_touch, screen_w, screen_h);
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
        default:
            DrawHudStyle(style, st, stats, screen_w, screen_h);
            break;
    }
}

void HudRenderer::DrawStylePreview(HudStyle style, const ComputedCarStats& stats, float time_sec, int screen_w, int screen_h) const {
    VehicleSimState st;
    const float shift_time = 1.6f;
    const float t = std::fmod(time_sec, shift_time * 4.0f) / shift_time;
    st.gear = 1 + static_cast<int>(t);
    const float in_gear = t - std::floor(t);
    const float low = st.gear == 1 ? stats.idle_rpm : stats.redline_rpm * 0.68f;
    st.rpm = low + (stats.redline_rpm - low) * in_gear;
    st.speed_mps = 62.0f * std::pow(t / 4.0f, 0.75f);
    st.current_boost_bar = stats.max_boost_bar * std::min(1.0f, in_gear * 1.8f);
    st.best_shift_rpm = stats.redline_rpm * 0.97f;
    st.lights = ShiftLights::Automatic(st.best_shift_rpm, stats);
    st.vtec_on = stats.vtec_rpm > 0.0f && st.rpm >= stats.vtec_rpm;
    st.vtec_timer = 1.0f;
    DrawStyle(style, st, stats, false, screen_w, screen_h);
}

}  // namespace drag
