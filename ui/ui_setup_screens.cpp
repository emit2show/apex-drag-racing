// Screens that lead to the strip: careers, free run and the choice of gauges
#include "ui_screens.h"
#include "ui_text.h"
#include "ui_widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace drag {

namespace {

const char* DistanceName(float meters) {
    if (meters > kHalfMileM + 50.0f) return "1 milha (1609 m)";
    return meters > kQuarterMileM + 50.0f ? "1/2 milha (804 m)" : "1/4 de milha (402 m)";
}

int BeatenIn(const PlayerSaveData& save, const CareerTierDef& tier) {
    int n = 0;
    for (const auto& r : tier.rivals) n += (!r.is_boss && save.defeated_rivals.count(r.id) > 0) ? 1 : 0;
    return n;
}

// First rival still to beat, so that the list opens where the player left off
int NextRival(const PlayerSaveData& save, const CareerDef& career, const CareerTierDef& tier) {
    const bool boss_ready = BeatenIn(save, tier) >= career.boss_after;
    for (size_t i = 0; i < tier.rivals.size(); ++i) {
        const RivalDef& r = tier.rivals[i];
        if (save.defeated_rivals.count(r.id) == 0 && (!r.is_boss || boss_ready)) return static_cast<int>(i);
    }
    return 0;
}

}  // namespace

void UiScreens::StartRun(const GameDatabase& db, DragRaceSession& race_session, ParticleSystem& particles, const OwnedCar& car, const RivalDef* rival,
                         float distance_m, bool test) {
    race_car_ = car;
    test_drive_ = test;
    active_race_is_career_ = rival != nullptr;
    if (rival != nullptr) {
        active_rival_ = *rival;
        active_rival_car_ = db.BuildRivalOwnedCar(*rival);
    }
    reward_summary_ = RaceRewardSummary{};
    race_paused_ = false;
    particles.Clear();
    race_session.Initialize(db, race_car_, rival != nullptr ? &active_rival_car_ : nullptr, rival != nullptr ? rival->ai_skill : 0.8f, distance_m);
    screen_ = AppScreen::RACE_ACTIVE;
}

void UiScreens::RestartRun(const GameDatabase& db, DragRaceSession& race_session, ParticleSystem& particles) {
    particles.Clear();
    reward_summary_ = RaceRewardSummary{};
    race_session.Initialize(db, race_car_, nullptr, 0.8f, race_session.TargetDistanceM());
}

void UiScreens::HandleCareerSelect(GameDatabase& db, PlayerSaveData& save, const InputState& in,
                                   EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                   DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    OwnedCar* player_car = GetActiveCar(save);
    if (player_car == nullptr) { screen_ = AppScreen::DEALERSHIP; return; }

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, "MODO CARREIRA", in.using_gamepad, sw);

    if (in.cancel || header_back_clicked_) {
        header_back_clicked_ = false;
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    const auto& careers = db.Careers();
    const int career_count = static_cast<int>(careers.size());
    career_idx_ = std::clamp(career_idx_, 0, career_count - 1);
    int want_career = career_idx_;
    if (in.subtab_prev) want_career = (career_idx_ + career_count - 1) % career_count;
    if (in.subtab_next) want_career = (career_idx_ + 1) % career_count;

    const float cw = 1240.0f / static_cast<float>(career_count);
    for (int c = 0; c < career_count; ++c) {
        const CareerDef& cd = careers[static_cast<size_t>(c)];
        if (DrawInteractiveButton(Rectangle{20.0f + cw * c, 60.0f, cw - 8.0f, 40.0f},
                                  TextFormat("%s  -  tier %d de %zu", cd.name.c_str(), save.UnlockedTier(cd.id), cd.tiers.size()), career_idx_ == c, Color{226, 46, 78, 255})) {
            want_career = c;
        }
    }
    const CareerDef& career = careers[static_cast<size_t>(want_career)];
    const int tier_count = static_cast<int>(career.tiers.size());
    const int open_tier = save.UnlockedTier(career.id);
    int want_tier = std::clamp(career_tier_idx_, 0, tier_count - 1);
    if (want_career != career_idx_) want_tier = std::min(open_tier, tier_count) - 1;
    if (in.tab_prev) want_tier = (want_tier + tier_count - 1) % tier_count;
    if (in.tab_next) want_tier = (want_tier + 1) % tier_count;

    const float tw = 1240.0f / static_cast<float>(tier_count);
    for (int t = 0; t < tier_count; ++t) {
        const bool open = t + 1 <= open_tier;
        const Rectangle r{20.0f + tw * t, 106.0f, tw - 6.0f, 32.0f};
        if (DrawInteractiveButton(r, TextFormat("Tier %d", t + 1), want_tier == t, open ? Color{44, 128, 225, 255} : Color{70, 72, 84, 255})) want_tier = t;
        if (!open) DrawRectangleRounded(r, 0.2f, 4, Color{8, 10, 16, 130});
    }
    const CareerTierDef& tier = career.tiers[static_cast<size_t>(want_tier)];
    const int rivals = static_cast<int>(tier.rivals.size());
    if (want_career != career_idx_ || want_tier != career_tier_idx_) {
        career_idx_ = want_career;
        career_tier_idx_ = want_tier;
        career_rival_idx_ = NextRival(save, career, tier);
        audio.TriggerUiClick();
    } else if (career_rival_idx_ < 0) {
        career_rival_idx_ = NextRival(save, career, tier);
    }
    career_rival_idx_ = std::clamp(career_rival_idx_, 0, rivals - 1);

    if (in.nav_up) { career_rival_idx_ = (career_rival_idx_ + rivals - 1) % rivals; audio.TriggerUiClick(); }
    if (in.nav_down) { career_rival_idx_ = (career_rival_idx_ + 1) % rivals; audio.TriggerUiClick(); }
    if (in.special_action) { career_pink_slips_ = !career_pink_slips_; audio.TriggerUiClick(); }

    const bool tier_open = tier.tier <= open_tier;
    const int beaten_here = BeatenIn(save, tier);
    const bool boss_ready = beaten_here >= career.boss_after;

    const RivalDef& rival = tier.rivals[static_cast<size_t>(career_rival_idx_)];
    const OwnedCar rival_car = db.BuildRivalOwnedCar(rival);
    const ComputedCarStats r_stats = db.ComputeCarStats(rival_car);
    const ComputedCarStats my_stats = db.ComputeCarStats(*player_car);
    const CarDef* r_cdef = db.FindCar(rival_car.car_id);
    const bool already_beaten = save.defeated_rivals.count(rival.id) > 0;
    const int prize = already_beaten ? rival.cash_reward / 2 : rival.cash_reward;

    CarRenderPose pose;
    pose.px_per_meter = 110.0f;
    pose.rear_bumper_screen_x = 90.0f;
    pose.ground_screen_y = sh * 0.62f;
    car_renderer.DrawCarShowroom(db, rival_car, pose);

    // Rival and stakes
    Rectangle card{24.0f, sh * 0.655f, 692.0f, 236.0f};
    DrawRectangleRounded(card, 0.09f, 6, Color{14, 18, 26, 238});
    DrawRectangleRoundedLinesEx(card, 0.09f, 6, 1.8f, career_pink_slips_ ? Color{255, 48, 175, 240} : Color{75, 95, 130, 220});
    DrawTextFit(rival.name + "  -  " + rival.title, card.x + 18.0f, card.y + 12.0f, 21, card.width - 36.0f, rival.is_boss ? Color{255, 195, 35, 255} : RAYWHITE);
    DrawTextFit(TextFormat("%s (%s)  |  %.0f CV  |  %.0f kg  |  %s", r_cdef ? r_cdef->name.c_str() : "", r_cdef ? r_cdef->drivetrain.c_str() : "",
                           r_stats.peak_hp, r_stats.total_weight_kg, DistanceName(career.distance_m)),
                card.x + 18.0f, card.y + 42.0f, 16, card.width - 36.0f, Color{200, 215, 238, 255});
    DrawTextFit(TextFormat("O teu carro: %.0f CV  |  %.0f kg", my_stats.peak_hp, my_stats.total_weight_kg), card.x + 18.0f, card.y + 66.0f, 16, card.width - 36.0f,
                Color{120, 230, 160, 255});

    if (DrawInteractiveButton(Rectangle{card.x + 18.0f, card.y + 94.0f, 322.0f, 44.0f}, TextFormat("Dinheiro: perdes $%d / ganhas $%d", rival.cash_bet, prize),
                              !career_pink_slips_, Color{38, 155, 85, 255})) {
        career_pink_slips_ = false;
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{card.x + 350.0f, card.y + 94.0f, 324.0f, 44.0f}, in.using_gamepad ? "[X] Pink slips: apostar o carro" : "Pink slips: apostar o carro",
                              career_pink_slips_, Color{215, 35, 145, 255})) {
        career_pink_slips_ = true;
        audio.TriggerUiClick();
    }
    std::string note = tier.description;
    Color note_col{175, 190, 215, 255};
    if (career_pink_slips_) {
        note = "Se ganhares ficas com o carro do rival. Se perderes, ficas sem o teu.";
        note_col = Color{255, 125, 205, 255};
    } else if (already_beaten) {
        note = "Já o venceste: a desforra paga metade do prémio.";
    }
    DrawTextFit(note, card.x + 18.0f, card.y + 148.0f, 16, card.width - 36.0f, note_col);

    const bool can_race = tier_open && (!rival.is_boss || boss_ready);
    std::string go = std::string(in.using_gamepad ? "[A] " : "") + "Ir para a pista";
    if (!tier_open) go = TextFormat("Tier fechado: vence o boss do tier %d", open_tier);
    else if (!can_race) go = TextFormat("O boss só aceita depois de venceres mais %d", career.boss_after - beaten_here);
    const bool start_clicked = DrawInteractiveButton(Rectangle{card.x + 18.0f, card.y + 178.0f, card.width - 36.0f, 46.0f}, go.c_str(), true,
                                                     can_race ? Color{225, 65, 48, 255} : Color{75, 75, 85, 255});

    // Rivals of the tier
    const Rectangle list{730.0f, 146.0f, 530.0f, 562.0f};
    DrawRectangleRounded(list, 0.05f, 6, Color{14, 18, 26, 234});
    DrawTextFit(tier.name, list.x + 16.0f, list.y + 11.0f, 19, 300.0f, Color{250, 205, 55, 255});
    const std::string progress = boss_ready ? std::string(save.defeated_rivals.count(tier.rivals.back().id) > 0 ? "Tier vencido" : "O boss está à tua espera")
                                            : std::string(TextFormat("Boss: vence %d de %d", beaten_here, career.boss_after));
    DrawText(progress.c_str(), static_cast<int>(list.x + list.width - 16.0f - MeasureText(progress.c_str(), 16)), static_cast<int>(list.y + 13.0f), 16,
             boss_ready ? Color{96, 240, 134, 255} : Color{170, 184, 210, 255});

    const float rh = (list.height - 44.0f) / static_cast<float>(rivals);
    for (int i = 0; i < rivals; ++i) {
        const RivalDef& rv = tier.rivals[static_cast<size_t>(i)];
        const bool beaten = save.defeated_rivals.count(rv.id) > 0;
        const bool locked = !tier_open || (rv.is_boss && !boss_ready);
        const CarDef* rc = db.FindCar(rv.car_id);
        const Rectangle b{list.x + 12.0f, list.y + 38.0f + rh * static_cast<float>(i), list.width - 24.0f, rh - 5.0f};
        const bool sel = career_rival_idx_ == i;
        const bool hover = CheckCollisionPointRec(GetMousePosition(), b);
        const Color ac = rv.is_boss ? Color{226, 60, 50, 255} : Color{44, 118, 226, 255};
        DrawRectangleRounded(b, 0.16f, 5, Color{20, 25, 37, 245});
        if (sel || hover) {
            DrawRectangleGradientH(static_cast<int>(b.x + 5), static_cast<int>(b.y), static_cast<int>(b.width - 10), static_cast<int>(b.height),
                                   Color{ac.r, ac.g, ac.b, static_cast<unsigned char>(sel ? 205 : 100)}, Color{ac.r, ac.g, ac.b, 20});
        }
        DrawRectangleRounded(Rectangle{b.x, b.y, 6.0f, b.height}, 0.8f, 4, ac);
        if (sel) DrawRectangleRoundedLinesEx(b, 0.16f, 5, 2.0f, RAYWHITE);
        const unsigned char a = locked ? 120 : 255;
        DrawTextFit((rv.is_boss ? std::string("BOSS  ") : std::string()) + rv.name, b.x + 18.0f, b.y + 6.0f, 19, 330.0f, Color{245, 245, 245, a});
        DrawTextFit(rc ? rc->name : std::string(), b.x + 18.0f, b.y + 28.0f, 14, 330.0f, Color{196, 210, 234, a});
        const std::string money = FormatMoney(beaten ? rv.cash_reward / 2 : rv.cash_reward);
        DrawText(money.c_str(), static_cast<int>(b.x + b.width - 14.0f - MeasureText(money.c_str(), 19)), static_cast<int>(b.y + 6.0f), 19, Color{96, 240, 134, a});
        const char* tag = beaten ? "Vencido" : (locked ? "Fechado" : "");
        DrawText(tag, static_cast<int>(b.x + b.width - 14.0f - MeasureText(tag, 14)), static_cast<int>(b.y + 28.0f), 14, beaten ? Color{250, 208, 84, 255} : Color{160, 170, 190, 200});
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            career_rival_idx_ = i;
            audio.TriggerUiClick();
        }
    }

    if (in.confirm || start_clicked) {
        if (!can_race) {
            ShowToast(go, Color{255, 180, 50, 255});
            return;
        }
        if (!career_pink_slips_ && save.money < rival.cash_bet && tier.tier > 1) {
            ShowToast("Não tens dinheiro para esta aposta. Escolhe um rival de um tier abaixo.", Color{255, 80, 80, 255});
            return;
        }
        StartRun(db, race_session, particles, *player_car, &rival, career.distance_m, false);
    }
}

void UiScreens::HandleFreeRunSetup(GameDatabase& db, PlayerSaveData& save, const InputState& in,
                                   EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                   DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    OwnedCar* player_car = GetActiveCar(save);
    if (player_car == nullptr) return;

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, "PISTA LIVRE", in.using_gamepad, sw);

    if (in.cancel || header_back_clicked_) {
        header_back_clicked_ = false;
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    if (in.nav_left || in.nav_up) { free_run_dist_idx_ = (free_run_dist_idx_ + 2) % 3; audio.TriggerUiClick(); }
    if (in.nav_right || in.nav_down) { free_run_dist_idx_ = (free_run_dist_idx_ + 1) % 3; audio.TriggerUiClick(); }

    CarRenderPose pose;
    pose.px_per_meter = 114.0f;
    pose.rear_bumper_screen_x = 110.0f;
    pose.ground_screen_y = sh * 0.68f;
    car_renderer.DrawCarShowroom(db, *player_car, pose);

    const Rectangle panel{725.0f, 130.0f, 510.0f, 470.0f};
    DrawRectangleRounded(panel, 0.08f, 6, Color{14, 18, 26, 238});
    DrawRectangleRoundedLinesEx(panel, 0.08f, 6, 1.8f, Color{65, 165, 245, 220});
    DrawText("ESCOLHE A DISTÂNCIA", static_cast<int>(panel.x + 26), static_cast<int>(panel.y + 24), 21, RAYWHITE);

    const float records[3] = {player_car->best_quarter_sec, player_car->best_half_sec, player_car->best_mile_sec};
    for (int i = 0; i < 3; ++i) {
        const Rectangle b{panel.x + 26.0f, panel.y + 66.0f + i * 84.0f, 458.0f, 58.0f};
        if (DrawInteractiveButton(b, kDistances[i].label, free_run_dist_idx_ == i, Color{38, 138, 235, 255})) {
            free_run_dist_idx_ = i;
            audio.TriggerUiClick();
        }
        DrawTextCentered(records[i] > 0.0f ? TextFormat("Recorde deste carro: %.3f s", records[i]) : "Ainda sem recorde", panel.x + 255.0f, b.y + 62.0f, 14, 440.0f,
                         Color{185, 200, 225, 255});
    }

    DrawTextCentered("Sem rival nem apostas. No fim tens a folha de tempos completa.", panel.x + 255.0f, panel.y + 334.0f, 15, 460.0f, Color{185, 200, 225, 255});

    const bool go = DrawInteractiveButton(Rectangle{panel.x + 26.0f, panel.y + 380.0f, 458.0f, 60.0f}, in.using_gamepad ? "[A] Ir para a pista" : "Ir para a pista", true, Color{36, 180, 92, 255});
    if (in.confirm || go) StartRun(db, race_session, particles, *player_car, nullptr, kDistances[free_run_dist_idx_].meters, false);
}

void UiScreens::DrawHudPicker(const GameDatabase& db, const OwnedCar& car, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                              EngineAudioSynth& audio, const HudRenderer& hud_renderer, int sw, int sh) {
    constexpr int kStyles = 4;
    const ComputedCarStats stats = db.ComputeCarStats(car);
    DrawRectangleGradientV(0, 0, sw, sh, Color{20, 25, 38, 255}, Color{34, 38, 48, 255});
    DrawRectangle(0, static_cast<int>(sh * 0.56f), sw, sh, Color{30, 32, 38, 255});
    DrawTextCentered("ESCOLHE O VELOCÍMETRO", sw * 0.5f, 34.0f, 30, 900.0f, Color{250, 210, 60, 255});
    DrawTextCentered("É este que aparece durante as corridas. Também podes mudar com [-] a meio da corrida.", sw * 0.5f, 76.0f, 17, 1100.0f, Color{180, 196, 222, 255});

    const int before = static_cast<int>(save.hud_style);
    int style = before;
    if (in.nav_left || in.nav_up || in.tab_prev) style = (style + kStyles - 1) % kStyles;
    if (in.nav_right || in.nav_down || in.tab_next || in.hud_cycle_pressed) style = (style + 1) % kStyles;
    const float w = 292.0f;
    for (int i = 0; i < kStyles; ++i) {
        if (DrawInteractiveButton(Rectangle{40.0f + i * (w + 11.0f), 122.0f, w, 58.0f}, HudRenderer::GetHudStyleName(static_cast<HudStyle>(i)), style == i, Color{38, 138, 225, 255})) style = i;
    }
    if (style != before) {
        save.hud_style = static_cast<HudStyle>(style);
        audio.TriggerUiClick();
    }

    // The gauge itself, going up and down through the gears
    hud_renderer.DrawStylePreview(save.hud_style, stats, static_cast<float>(GetTime()), sw, sh);
    DrawTextFit("Assim fica no canto do ecrã:", 60.0f, static_cast<float>(sh) - 140.0f, 20, 560.0f, RAYWHITE);

    const bool done = DrawInteractiveButton(Rectangle{60.0f, static_cast<float>(sh) - 96.0f, 420.0f, 58.0f}, in.using_gamepad ? "[A] Usar este" : "Usar este", true, Color{38, 155, 85, 255});
    if (done || in.confirm || in.cancel || in.pause_pressed) {
        show_hud_picker_ = false;
        save_mgr.Save(save);
        audio.TriggerUiClick();
    }
}

}  // namespace drag
