#include "hud_renderer.h"
#include "hud_art.h"
#include "ui_text.h"
#include "ui_widgets.h"

#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace drag {

namespace {

// A dark band, soft at both ends, behind words that float over the scenery
void DrawShade(float cx, float y, float text_w, float text_h, float strength) {
    const Color dark{8, 11, 18, static_cast<unsigned char>(176.0f * strength)};
    const Color clear{8, 11, 18, 0};
    const int half = static_cast<int>(text_w * 0.5f);
    const int soft = 70;
    const int top = static_cast<int>(y - 7.0f);
    const int tall = static_cast<int>(text_h + 12.0f);
    DrawRectangle(static_cast<int>(cx) - half, top, half * 2, tall, dark);
    DrawRectangleGradientH(static_cast<int>(cx) - half - soft, top, soft, tall, clear, dark);
    DrawRectangleGradientH(static_cast<int>(cx) + half, top, soft, tall, dark, clear);
}

float BestOf(const OwnedCar& car, float distance_m) {
    if (distance_m > kTwoMileM + 50.0f) return 0.0f;
    return distance_m > kMileM + 50.0f ? car.best_two_mile_sec : distance_m > kHalfMileM + 50.0f ? car.best_mile_sec : distance_m > kQuarterMileM + 50.0f ? car.best_half_sec : car.best_quarter_sec;
}

void At(Vector2 centre, float scale, float half_w, float half_h) {
    rlPushMatrix();
    rlTranslatef(centre.x, centre.y, 0.0f);
    rlScalef(scale, scale, 1.0f);
    rlTranslatef(-half_w, -half_h, 0.0f);
}

}  // namespace

HudLayout HudRenderer::Place(HudStyle style, const HudSettings& s, bool using_touch, int sw, int sh) {
    HudLayout l;
    const Rectangle b = GaugeBounds(style);
    // Under the thumbs of a touch screen there is a little less room
    l.gauge_scale = (using_touch ? 0.96f : 1.1f) * s.gauge.scale;
    const Vector2 mid{b.x + b.width * 0.5f, b.y + b.height * 0.5f};
    const float hw = b.width * 0.5f * l.gauge_scale;
    const float hh = b.height * 0.5f * l.gauge_scale;
    Vector2 at = s.gauge.moved ? Vector2{Spread(s.gauge.x, static_cast<float>(sw)), s.gauge.y} : Vector2{static_cast<float>(sw) - hw - 10.0f, static_cast<float>(sh) - hh - 6.0f};
    at.x = std::clamp(at.x, hw * 0.6f, static_cast<float>(sw) - hw * 0.6f);
    at.y = std::clamp(at.y, 60.0f + hh * 0.6f, static_cast<float>(sh) - hh * 0.6f);
    l.gauge = Rectangle{at.x - hw, at.y - hh, hw * 2.0f, hh * 2.0f};
    // Middle of the canvas, that is what is scaled
    l.canvas = Vector2{at.x + (hud::kWidth * 0.5f - mid.x) * l.gauge_scale, at.y + (hud::kHeight * 0.5f - mid.y) * l.gauge_scale};

    const bool built_in = GaugeHasLights(style);
    l.lights_on = s.shown == LightsShown::ALWAYS || (s.shown == LightsShown::AUTO && !built_in);
    l.lights_scale = s.lights.scale;
    const Vector2 size = s.light_style == LightStyle::LAMP ? Vector2{50.0f, 50.0f} : Vector2{148.0f, 40.0f};
    Vector2 c = s.lights.moved ? Vector2{Spread(s.lights.x, static_cast<float>(sw)), s.lights.y}
                               : (using_touch ? Vector2{static_cast<float>(sw) - 170.0f, 190.0f} : Vector2{l.gauge.x + l.gauge.width * 0.5f - 34.0f, l.gauge.y - 24.0f * l.lights_scale});
    auto keep = [&](Vector2 v, Vector2 half) { return Vector2{std::clamp(v.x, half.x + 4.0f, static_cast<float>(sw) - half.x - 4.0f), std::clamp(v.y, half.y + 4.0f, static_cast<float>(sh) - half.y - 4.0f)}; };
    c = keep(c, Vector2{size.x * 0.5f * l.lights_scale, size.y * 0.5f * l.lights_scale});
    l.lights = Rectangle{c.x - size.x * 0.5f * l.lights_scale, c.y - size.y * 0.5f * l.lights_scale, size.x * l.lights_scale, size.y * l.lights_scale};

    // The VTEC light stays to the right of whichever lights there are
    l.cam_scale = s.cam.scale * (s.cam.moved || l.lights_on ? 1.0f : l.gauge_scale * 0.86f);
    Vector2 v{l.lights.x + l.lights.width + 41.0f * l.cam_scale, c.y};
    if (s.cam.moved) {
        v = Vector2{Spread(s.cam.x, static_cast<float>(sw)), s.cam.y};
    } else if (!l.lights_on && built_in) {
        const Vector2 spot = GaugeCamSpot(style);
        v = Vector2{l.canvas.x + (spot.x - hud::kWidth * 0.5f) * l.gauge_scale, l.canvas.y + (spot.y - hud::kHeight * 0.5f) * l.gauge_scale};
    }
    v = keep(v, Vector2{37.0f * l.cam_scale, 18.0f * l.cam_scale});
    l.cam = Rectangle{v.x - 37.0f * l.cam_scale, v.y - 18.0f * l.cam_scale, 74.0f * l.cam_scale, 36.0f * l.cam_scale};
    return l;
}

void HudRenderer::DrawSharedOverlays(const DragRaceSession& session,
                                     const OwnedCar& player_car,
                                     const std::string& opponent_label,
                                     int already_shown,
                                     bool using_gamepad,
                                     bool using_touch,
                                     bool is_pink_slips,
                                     int cash_stake,
                                     int sw,
                                     int sh) const {
    const VehicleSimState& st = session.Player();
    const ComputedCarStats& stats = session.PlayerStats();

    const Color panel{9, 10, 13, 228};
    const Color edge{255, 255, 255, 115};

    // Concept B Kinetic Street broadcast top telemetry bar
    Rectangle prog{306.0f, 12.0f, static_cast<float>(sw - 612), 52.0f};
    look::Box(prog, panel, edge, 1.4f);
    const float et = session.PlayerEt();
    const bool stopped = st.finished;
    const bool red = st.telemetry.false_start_red_light;
    const Color ink = !stopped ? RAYWHITE : red ? look::kCrimson : session.PlayerCrossedFirst() ? look::kVolt : look::kWarn;
    const std::string clock = TextFormat("%.3f", et);
    const float clock_end = prog.x + 18.0f + look::DisplayTextWidth(clock, 32);
    look::DisplayText(clock, prog.x + 18.0f, prog.y + 9.0f, 32, ink, true);
    float bar_from = 114.0f;
    const bool endless = session.Rules().endless;
    if (const float best = endless ? 0.0f : BestOf(player_car, session.TargetDistanceM()); stopped && best > 0.0f && session.Rules().roll_mps <= 0.0f) {
        const bool beaten = !red && et < best;
        const int x = static_cast<int>(clock_end + 12.0f);
        DrawText(beaten ? "RECORDE!" : "MELHOR", x, static_cast<int>(prog.y + 11), 11, beaten ? look::kVolt : look::kSoft);
        look::DisplayText(beaten ? TextFormat("antes %.3f", best) : TextFormat("%.3f", best), static_cast<float>(x), prog.y + 24.0f, 16, Color{226, 230, 240, 255}, false);
        bar_from = clock_end + 12.0f + 98.0f - prog.x;
    }
    const std::string dist_lbl = endless ? std::string(TextFormat("%.2f km", std::max(0.0f, st.position_m) * 0.001f))
                                         : (session.TargetDistanceM() > kMileM + 50.0f ? "2 MILHAS"
                                         : session.TargetDistanceM() > kHalfMileM + 50.0f ? "1 MILHA"
                                         : (session.TargetDistanceM() > kQuarterMileM + 50.0f ? "1/2 MILHA" : "1/4 MILHA"));
    look::DisplayText(dist_lbl, prog.x + prog.width - look::DisplayTextWidth(dist_lbl, 17) - 16.0f, prog.y + 17.0f, 17, look::kSoft, false);
    const float bx = prog.x + bar_from;
    const float bw = prog.width - 104.0f - bar_from;
    DrawRectangleRec(Rectangle{bx, prog.y + 24.0f, bw, 5.0f}, Color{42, 46, 56, 255});
    const float p_t = endless ? std::fmod(std::max(0.0f, st.position_m), 1000.0f) * 0.001f : std::clamp(st.position_m / session.TargetDistanceM(), 0.0f, 1.0f);
    if (bw * p_t > 2.0f) {
        DrawRectangleRec(Rectangle{bx, prog.y + 24.0f, bw * p_t, 5.0f}, look::kVolt);
    }
    auto marker = [&](float t, float dy, Color col) {
        const Vector2 m{bx + bw * t, prog.y + 26.5f + dy};
        DrawPoly(m, 3, 7.5f, dy < 0.0f ? 90.0f : -90.0f, col);
    };
    if (session.HasOpponent()) marker(std::clamp(session.Opponent().position_m / session.TargetDistanceM(), 0.0f, 1.0f), -11.0f, look::kCrimson);
    marker(p_t, 11.0f, look::kVolt);

    // Opponent / Mode telemetry plate
    Rectangle mode_box{16.0f, 12.0f, 278.0f, 52.0f};
    look::Box(mode_box, panel, edge, 1.4f);
    DrawRectangleRec(Rectangle{mode_box.x, mode_box.y, 4.0f, mode_box.height}, session.HasOpponent() ? (is_pink_slips ? look::kCrimson : look::kVolt) : look::kIce);
    if (session.HasOpponent()) {
        look::DisplayFit(opponent_label, 28.0f, 17.0f, 20, 254.0f, look::kVolt, 13, true);
        DrawTextFit(session.Rules().remote_rival ? std::string("Corrida online") : is_pink_slips || cash_stake < 0 ? std::string("APOSTA: O TEU CARRO!") : session.Rules().Handicap() ? "Disseste " + std::string(TextFormat("%.2f s", session.Rules().player_dial_sec)) + "  //  prémio " + FormatMoney(cash_stake) : (session.Rules().challenge || session.Rules().prize_race ? (cash_stake > 0 ? "Prémio: " + FormatMoney(cash_stake) : std::string("Sem prémio")) : "Aposta: " + FormatMoney(cash_stake)), 28.0f, 41.0f, 15, 254.0f,
                    is_pink_slips ? look::kCrimson : look::kGood);
    } else {
        look::DisplayFit(opponent_label.empty() ? std::string("PISTA LIVRE") : opponent_label, 28.0f, 17.0f, 20, 254.0f, look::kIce, 13, true);
        DrawTextFit(using_gamepad ? "[+] Pausa" : using_touch ? "Sem rival" : "[R] Reiniciar   [ESC] Pausa", 28.0f, 41.0f, 14, 254.0f, look::kSoft);
    }

    if (const RaceConditions& day = session.Rules().conditions; !day.place.empty()) {
        const Rectangle place{16.0f, 68.0f, 278.0f, 24.0f};
        look::Box(place, Color{9, 10, 13, 210}, Color{86, 90, 102, 160}, 1.0f);
        DrawTextFit(TextFormat("%s  //  %s, %.0f°C", day.place.c_str(), WeatherName(day.weather), day.air_c), 26.0f, 73.0f, 13, 258.0f, Color{196, 202, 214, 255});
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

    const bool clutch_hot = st.clutch_temp_c > 200.0f;
    const Color clutch_c = st.clutch_health < 0.25f || clutch_hot ? Color{255, 70, 52, 255} : (st.clutch_health < 0.5f ? Color{255, 186, 40, 255} : Color{96, 200, 255, 255});
    struct Gauge {
        int key;
        const char* label;
        float norm;
        Color col;
        std::string value;
    };
    // Bar of the nitro: the bottle in use. Number: the full ones waiting
    const float nos_left = st.nos_shot ? st.nos_remaining_sec / std::max(0.01f, st.nos_capacity_sec) : (st.nos_bottles > 0 ? 1.0f : 0.0f);
    std::vector<Gauge> gauges = {
        {INFO_TYRES, "Pneus", (st.tire_temp_c - 20.0f) / (stats.optimal_tire_temp_c + 50.0f), tire_c, TextFormat("%.0f°C", st.tire_temp_c)},
        {INFO_ENGINE, "Motor", eng_norm, eng_c, TextFormat("%.0f°C", st.engine_temp_c)},
        {INFO_GRIP, "Aderência", st.grip_use, grip_c, st.tire_slip > stats.tire_slip_peak * 2.2f ? "a patinar" : TextFormat("%.0f%%", std::min(1.0f, st.grip_use) * 100.0f)},
        {INFO_CLUTCH, "Embr.", st.clutch_health, clutch_c, st.clutch_health <= 0.01f ? "queimada" : (clutch_hot ? "quente" : TextFormat("%.0f%%", st.clutch_health * 100.0f))}};
    if (has_nos) {
        gauges.push_back({INFO_NITRO, using_gamepad ? "Nitro [X]" : "Nitro", nos_left, st.nos_shot ? Color{255, 120, 220, 255} : Color{64, 208, 255, 255},
                          st.nos_shot ? TextFormat("%.1f s", st.nos_remaining_sec) : (st.nos_bottles > 0 ? TextFormat("%dx", st.nos_bottles) : "vazio")});
    }
    // What the gauge of this player already shows is not repeated here
    gauges.erase(std::remove_if(gauges.begin(), gauges.end(), [&](const Gauge& g) { return (g.key & already_shown) != 0; }), gauges.end());
    if (!gauges.empty()) {
        const Rectangle strip{16.0f, static_cast<float>(sh - 58), 22.0f + 152.0f * static_cast<float>(gauges.size()), 46.0f};
        look::Box(strip, panel, edge, 1.35f);
        DrawRectangleRec(Rectangle{strip.x, strip.y, 4.0f, strip.height}, look::kVolt);
        for (size_t i = 0; i < gauges.size(); ++i) {
            const Gauge& g = gauges[i];
            const float x = strip.x + 16.0f + static_cast<float>(i) * 152.0f;
            look::Text(g.label, x, strip.y + 7.0f, 14, look::kSoft);
            look::DisplayText(g.value, x + 136.0f - look::DisplayTextWidth(g.value, 16), strip.y + 6.0f, 16, RAYWHITE, false);
            DrawMeter(Rectangle{x, strip.y + 27.0f, 136.0f, 10.0f}, g.norm, g.col);
        }
    }

    // Concept B kinetic shift feedback right after each gear change
    if (st.shift_grade_timer > 0.0f && session.Phase() == RacePhase::RACING) {
        const float k = std::clamp(st.shift_grade_timer / 0.9f, 0.0f, 1.0f);
        const char* txt = (st.shift_grade == 3) ? "PASSAGEM PERFEITA!" : (st.shift_grade == 2) ? "BOA PASSAGEM" : (st.shift_grade == 1) ? "CEDO DEMAIS" : "TARDE DEMAIS";
        Color col = (st.shift_grade == 3) ? look::kVolt : (st.shift_grade == 2) ? look::kGood : look::kCrimson;
        const float alpha = std::min(1.0f, k * 2.0f);
        const int fs = (st.shift_grade == 3) ? 40 : 30;
        const float y = 114.0f - (1.0f - k) * 20.0f;
        const float tw = look::DisplayTextWidth(txt, fs);
        if (st.shift_grade == 3) {
            const Rectangle badge{sw * 0.5f - tw * 0.5f - 28.0f, y - 6.0f, tw + 56.0f, static_cast<float>(fs) + 12.0f};
            look::SkewBlade(badge, 12.0f, look::Faint(look::kVolt, alpha), BLANK, 0.0f, look::Faint(look::kCrimson, alpha));
            look::DisplayCentered(txt, sw * 0.5f, y, fs, badge.width - 20.0f, look::Faint(look::kInk, alpha), false);
        } else {
            DrawShade(sw * 0.5f, y, tw + 24.0f, static_cast<float>(fs), alpha);
            look::DisplayCentered(txt, sw * 0.5f, y, fs, static_cast<float>(sw) - 120.0f, look::Faint(col, alpha), true);
        }
    }
    if (st.clutch_slipping && session.Phase() == RacePhase::RACING) {
        const char* why = st.clutch_health <= 0.01f ? "EMBRAIAGEM QUEIMADA: na próxima larga-a de uma vez"
                        : st.clutch_health < 0.5f   ? "A EMBRAIAGEM ESTÁ A QUEIMAR: solta-a ou alivia o acelerador"
                                                    : "A EMBRAIAGEM ESTÁ A PATINAR: precisas de uma mais forte";
        DrawShade(sw * 0.5f, 96.0f, std::min(700.0f, static_cast<float>(MeasureText(why, 18))), 18.0f, 1.0f);
        DrawTextCentered(why, sw * 0.5f, 96.0f, 18, 700.0f, Color{255, 170, 72, 255});
    }

    // Phase-specific center banners (Burnout Guide, Christmas Tree RT, Overheat, Engine Blown) — Concept B Kinetic Street
    if (session.Rules().coached) {
        // The lesson says what to do instead
    } else if (session.Phase() == RacePhase::BURNOUT) {
        Rectangle b_card{static_cast<float>(sw / 2 - 296), 74.0f, 592.0f, 92.0f};
        look::Box(b_card, Color{10, 11, 15, 238}, tire_c, 1.8f);
        DrawRectangleRec(Rectangle{b_card.x, b_card.y, 5.0f, b_card.height}, tire_c);

        char b_hdr[96];
        std::snprintf(b_hdr, sizeof(b_hdr), "FASE DE BURNOUT // AQUECE OS PNEUS (%.1fs)", session.BurnoutTimerSec());
        look::DisplayText(b_hdr, b_card.x + 20.0f, b_card.y + 8.0f, 21, look::kVolt, true);

        const char* ctrl_hint = using_gamepad
                                    ? "Mantém [ZL Travão] + [ZR Acelerador] p/ Burnout  |  Solta ZL p/ Alinhar"
                                : using_touch
                                    ? "Mantém TRAVÃO + ACELERADOR p/ Burnout  |  Toca em ALINHAR quando estiver quente"
                                    : "Mantém [S Travão] + [W Acelerador] p/ Burnout  |  [SPACE/ENTER] Alinhar Já";
        DrawText(ctrl_hint, static_cast<int>(b_card.x + 20), static_cast<int>(b_card.y + 38), 13, Color{215, 224, 238, 255});

        float grip_mult = session.ComputeGripFactor(player_car, stats, st.tire_temp_c) / std::max(0.5f, stats.base_tire_grip);
        char grip_info[96];
        std::snprintf(grip_info, sizeof(grip_info), "Temp Pneu: %.0f°C (Ideal: %.0f°C)  ->  Eficiência Grip: %.0f%%",
                      st.tire_temp_c, stats.optimal_tire_temp_c, grip_mult * 100.0f);
        DrawText(grip_info, static_cast<int>(b_card.x + 20), static_cast<int>(b_card.y + 62), 15, tire_c);
    } else if (session.Phase() == RacePhase::TREE_COUNTDOWN && session.Rules().roll_mps <= 0.0f && !(session.Rules().manual_staging && session.TreeLightStep() <= 1)) {
        Rectangle c_card{static_cast<float>(sw / 2 - 266), 74.0f, 532.0f, 66.0f};
        look::Box(c_card, Color{10, 11, 15, 238}, look::kVolt, 1.8f);
        DrawRectangleRec(Rectangle{c_card.x, c_card.y, 5.0f, c_card.height}, look::kVolt);
        const float my_wait = session.PlayerDelaySec() - session.OpponentDelaySec();
        const std::string title = !session.Rules().Handicap() ? std::string("PREPARA O ARRANQUE!")
                                  : my_wait > 0.0f ? std::string(TextFormat("O RIVAL SAI PRIMEIRO: ESPERA %.2f s PELO TEU VERDE", my_wait))
                                                   : std::string(TextFormat("SAIS PRIMEIRO, %.2f s ANTES DO RIVAL", -my_wait));
        look::DisplayCentered(title, c_card.x + c_card.width * 0.5f, c_card.y + 8.0f, 21, c_card.width - 28.0f, look::kVolt, true);
        const char* launch_hint = using_gamepad
                                      ? "Segura [L Embraiagem] + [ZR] p/ Launch Control; larga L no VERDE!"
                                  : using_touch
                                      ? "Segura EMBRAIAGEM + ACELERADOR p/ Launch Control; larga a embraiagem no VERDE!"
                                      : "Segura [SHIFT Embraiagem] + [W] p/ Launch Control; larga no VERDE!";
        DrawText(launch_hint, static_cast<int>(c_card.x + 18), static_cast<int>(c_card.y + 39), 12, Color{208, 216, 230, 255});
    } else if (session.Phase() == RacePhase::RACING) {
        if (st.telemetry.reaction_recorded && session.RaceClockSec() < 3.2f && session.Rules().roll_mps <= 0.0f) {
            Rectangle rt_box{static_cast<float>(sw / 2 - 160), 74.0f, 320.0f, 38.0f};
            const bool foul = st.telemetry.false_start_red_light;
            Color rtc = foul ? look::kCrimson : look::kVolt;
            look::SkewBlade(rt_box, 10.0f, Color{10, 11, 15, 235}, rtc, 1.8f);
            char rt_s[64];
            if (foul) {
                std::snprintf(rt_s, sizeof(rt_s), "RED LIGHT! FALSA PARTIDA (%.3fs)", st.telemetry.reaction_time_sec);
            } else {
                std::snprintf(rt_s, sizeof(rt_s), "REAÇÃO // %.3fs", st.telemetry.reaction_time_sec);
            }
            look::DisplayCentered(rt_s, rt_box.x + rt_box.width * 0.5f, rt_box.y + 8.0f, 19, rt_box.width - 28.0f, rtc, false);
        }
    }

    // Critical Engine Overheat / Blown Warning
    if (st.engine_blown) {
        Rectangle blow_box{static_cast<float>(sw / 2 - 210), 172.0f, 420.0f, 52.0f};
        look::SkewBlade(blow_box, 12.0f, look::kCrimson, RAYWHITE, 1.6f, Color{0, 0, 0, 170});
        const char* bmsg = st.over_revved ? "MOTOR PASSOU DAS ROTAÇÕES E PARTIU!" : st.knock_seconds > 0.8f ? "MOTOR DETONOU E PARTIU!" : st.rev_warning > 0.95f ? "MOTOR PARTIU NO CORTE!" : "MOTOR ESTOUROU! SOBREAQUECIMENTO!";
        look::DisplayCentered(bmsg, blow_box.x + blow_box.width * 0.5f, blow_box.y + 14.0f, 20, blow_box.width - 36.0f, RAYWHITE, true);
    } else {
        float y = 172.0f;
        auto warn = [&](const char* text, bool serious) {
            const bool blink = !serious || std::fmod(session.RaceClockSec(), 0.4f) < 0.26f;
            const Rectangle box{static_cast<float>(sw / 2 - 204), y, 408.0f, 36.0f};
            look::SkewBlade(box, 10.0f, serious ? Color{255, 31, 110, static_cast<unsigned char>(blink ? 240 : 145)} : Color{214, 120, 18, 228}, RAYWHITE, 1.2f);
            look::DisplayCentered(text, sw * 0.5f, y + 7.0f, 18, 376.0f, RAYWHITE, true);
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
                              const HudSettings& look,
                              bool using_gamepad,
                              bool using_touch,
                              bool is_pink_slips,
                              int cash_stake,
                              int screen_w,
                              int screen_h) const {
    const VehicleSimState& st = session.Player();
    const ComputedCarStats& stats = session.PlayerStats();
    DrawSharedOverlays(session, player_car, opponent_label, GaugeInfo(style, st, stats), using_gamepad, using_touch, is_pink_slips, cash_stake, screen_w, screen_h);
    const GaugeInput in{st, stats, player_car.tuning.launch_control_rpm, session.PlayerEt(), look.colors[static_cast<size_t>(style)], look.light_colors,
                        session.Phase() == RacePhase::RACING ? (session.PlayerRedLight() ? 6 : 5) : session.TreeLightStep()};
    DrawInstruments(style, in, look, Place(style, look, using_touch, screen_w, screen_h), stats.vtec_rpm > 0.0f);
}

void HudRenderer::DrawInstruments(HudStyle style, const GaugeInput& in, const HudSettings& look, const HudLayout& l, bool has_vtec) const {
    At(l.canvas, l.gauge_scale, hud::kWidth * 0.5f, hud::kHeight * 0.5f);
    DrawGauge(style, in);
    rlPopMatrix();
    if (l.lights_on) {
        At(Vector2{l.lights.x + l.lights.width * 0.5f, l.lights.y + l.lights.height * 0.5f}, l.lights_scale, 0.0f, 0.0f);
        DrawLights(look.light_style, in);
        rlPopMatrix();
    }
    if (has_vtec) {
        At(Vector2{l.cam.x + l.cam.width * 0.5f, l.cam.y + l.cam.height * 0.5f}, l.cam_scale, 0.0f, 0.0f);
        DrawCamLight(in.st, look.cam_color == 0 ? Color{255, 146, 32, 255} : InkColor(look.cam_color).color);
        rlPopMatrix();
    }
}

VehicleSimState HudRenderer::Sample(const ComputedCarStats& stats, float time_sec) {
    VehicleSimState st;
    const float shift_time = 1.9f;
    const float t = std::fmod(time_sec, shift_time * 4.0f) / shift_time;
    st.gear = 1 + static_cast<int>(t);
    const float in_gear = t - std::floor(t);
    const float low = st.gear == 1 ? stats.idle_rpm : stats.redline_rpm * 0.60f;
    st.rpm = std::min(stats.redline_rpm * 1.01f, low + (stats.redline_rpm * 1.06f - low) * in_gear);
    st.speed_mps = 62.0f * std::pow(t / 4.0f, 0.75f);
    st.current_boost_bar = stats.max_boost_bar * std::min(1.0f, in_gear * 1.8f);
    st.best_shift_rpm = stats.redline_rpm * 0.94f;
    st.lights = ShiftLights::Automatic(st.best_shift_rpm, stats);
    st.vtec_on = stats.vtec_rpm > 0.0f && st.rpm >= stats.vtec_rpm;
    st.vtec_timer = 1.0f;
    st.nos_capacity_sec = 3.0f;
    st.nos_bottles = 1;
    st.nos_remaining_sec = 3.0f;
    st.nos_shot = st.gear == 3;
    if (st.nos_shot) st.nos_remaining_sec = 3.0f * (1.0f - in_gear);
    st.tire_temp_c = stats.optimal_tire_temp_c - 6.0f + in_gear * 8.0f;
    st.engine_temp_c = 86.0f + t * 3.0f;
    st.clutch_health = 0.96f;
    st.staged = true;
    st.accel_filtered = 9.81f * (1.5f - 0.28f * t) * (in_gear < 0.08f ? -0.2f : 1.0f + 0.08f * std::sin(time_sec * 17.0f));
    st.telemetry.reaction_recorded = true;
    st.telemetry.reaction_time_sec = 0.184f;
    if (t > 0.9f) st.telemetry.time_60ft_sec = 1.87f;
    if (st.gear > 1 && in_gear < 0.5f) {
        st.shift_grade = 3;
        st.shift_grade_timer = 0.5f;
    }
    return st;
}

void HudRenderer::DrawStylePreview(HudStyle style, const ComputedCarStats& stats, const HudSettings& look, float time_sec, Vector2 centre, float scale) const {
    const VehicleSimState st = Sample(stats, time_sec);
    const Rectangle b = GaugeBounds(style);
    At(centre, scale, b.x + b.width * 0.5f, b.y + b.height * 0.5f);
    DrawGauge(style, GaugeInput{st, stats, 4200.0f, std::fmod(time_sec, 7.6f), look.colors[static_cast<size_t>(style)], look.light_colors, 5});
    rlPopMatrix();
}

}  // namespace drag
