// Screens that lead to the strip: careers, free run and the choice of gauges
#include "ui_screens.h"
#include "ui_text.h"
#include "mech_illustrations.h"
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

// The car with a saved setup on it. What it already owns, its records and the wear stay its own
OwnedCar WithSetup(const OwnedCar& car, const OwnedCar& setup, bool looks_too) {
    OwnedCar out = looks_too ? setup : car;
    out.uid = car.uid;
    out.engine_kits = car.engine_kits;
    if (setup.engine_id != car.engine_id) out.engine_kits[car.engine_id] = car.Kit();
    out.unlocked_items = car.unlocked_items;
    out.clutch_health = car.clutch_health;
    out.wins = car.wins;
    out.losses = car.losses;
    out.best_quarter_sec = car.best_quarter_sec;
    out.best_half_sec = car.best_half_sec;
    out.best_mile_sec = car.best_mile_sec;
    out.best_trap_kmh = car.best_trap_kmh;

    out.engine_id = setup.engine_id;
    out.SetKit(setup.Kit());
    out.weight_id = setup.weight_id;
    out.brakes_id = setup.brakes_id;
    out.clutch_id = setup.clutch_id;
    out.tires_id = setup.tires_id;
    out.gearbox_id = setup.gearbox_id;
    out.drive = setup.drive;
    out.nos_id = setup.nos_id;
    out.nos_bottles = setup.nos_bottles;
    out.tuning = setup.tuning;
    // The gearing was made for these wheels
    out.rim_size_inch = setup.rim_size_inch;
    out.tire_profile = setup.tire_profile;
    return out;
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

void UiScreens::RestartRun(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles) {
    KeepClutchWear(save, race_session);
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

void UiScreens::HandleMyCars(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                             EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, int sw, int sh) {
    const int count = static_cast<int>(save.garage.size());
    if (count == 0) {
        screen_ = AppScreen::DEALERSHIP;
        return;
    }
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawRectangle(0, 54, sw, sh - 54, Color{6, 9, 15, 120});
    DrawTopHeader(db, save, "GARAGEM", in.using_gamepad, sw);
    if (in.cancel || header_back_clicked_) {
        header_back_clicked_ = false;
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    constexpr int kCols = 4;
    constexpr int kRows = 3;
    constexpr int kPage = kCols * kRows;
    const int pages = (count + kPage - 1) / kPage;
    const int before = garage_cursor_;
    garage_cursor_ = std::clamp(garage_cursor_, 0, count - 1);
    if (in.nav_left) garage_cursor_ = std::max(0, garage_cursor_ - 1);
    if (in.nav_right) garage_cursor_ = std::min(count - 1, garage_cursor_ + 1);
    if (in.nav_up && garage_cursor_ >= kCols) garage_cursor_ -= kCols;
    if (in.nav_down) garage_cursor_ = garage_cursor_ + kCols < count ? garage_cursor_ + kCols : (garage_cursor_ / kCols < (count - 1) / kCols ? count - 1 : garage_cursor_);
    int page = garage_cursor_ / kPage;
    int turn = 0;
    if (in.tab_prev) turn = -1;
    if (in.tab_next) turn = 1;
    if (pages > 1) {
        if (DrawInteractiveButton(Rectangle{20.0f, 660.0f, 180.0f, 46.0f}, in.using_gamepad ? "[L] Anteriores" : "Anteriores", false)) turn = -1;
        if (DrawInteractiveButton(Rectangle{210.0f, 660.0f, 180.0f, 46.0f}, in.using_gamepad ? "[R] Seguintes" : "Seguintes", false)) turn = 1;
    }
    if (turn != 0 && page + turn >= 0 && page + turn < pages) {
        page += turn;
        garage_cursor_ = page * kPage;
    }
    if (garage_cursor_ != before) audio.TriggerUiClick();

    bool chosen = false;
    const float cw = 310.0f;
    const float ch = 194.0f;
    for (int i = 0; i < kPage && page * kPage + i < count; ++i) {
        const int at = page * kPage + i;
        const OwnedCar& car = save.garage[static_cast<size_t>(at)];
        const CarDef* cd = db.FindCar(car.car_id);
        if (cd == nullptr) continue;
        const Rectangle r{20.0f + static_cast<float>(i % kCols) * cw, 66.0f + static_cast<float>(i / kCols) * ch, cw - 10.0f, ch - 9.0f};
        const bool sel = at == garage_cursor_;
        const bool in_use = car.uid == save.active_car_uid;
        const bool hover = CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRounded(r, 0.09f, 6, sel ? Color{30, 62, 112, 250} : (hover ? Color{26, 34, 52, 248} : Color{14, 18, 28, 244}));
        DrawRectangleRoundedLinesEx(r, 0.09f, 6, sel ? 2.6f : 1.2f, sel ? RAYWHITE : Color{66, 78, 106, 220});
        CarRenderPose mini;
        mini.px_per_meter = std::min(54.0f, 262.0f / cd->visual.length_m);
        mini.rear_bumper_screen_x = r.x + r.width * 0.5f - cd->visual.length_m * mini.px_per_meter * 0.5f;
        mini.ground_screen_y = r.y + 114.0f;
        mini.headlights_on = false;
        car_renderer.DrawCar(db, car, mini);
        const ComputedCarStats st = db.ComputeCarStats(car);
        DrawTextFit(cd->name, r.x + 14.0f, r.y + 126.0f, 19, r.width - 28.0f, RAYWHITE);
        DrawTextFit(TextFormat("%.0f CV  |  %.0f kg  |  %s", st.peak_hp, st.total_weight_kg, car.Drive(*cd).c_str()), r.x + 14.0f, r.y + 153.0f, 15, r.width - 110.0f, Color{180, 196, 222, 255});
        const std::string best = in_use ? std::string("EM USO") : (car.best_quarter_sec > 0.0f ? std::string(TextFormat("%.2f s", car.best_quarter_sec)) : std::string());
        DrawText(best.c_str(), static_cast<int>(r.x + r.width - 14.0f - MeasureText(best.c_str(), 15)), static_cast<int>(r.y + 153.0f), 15, in_use ? Color{250, 208, 84, 255} : Color{96, 240, 134, 255});
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (sel) chosen = true;
            garage_cursor_ = at;
            audio.TriggerUiClick();
        }
    }

    const bool use = DrawInteractiveButton(Rectangle{sw * 0.5f - 190.0f, 660.0f, 380.0f, 46.0f}, in.using_gamepad ? "[A] Usar este carro" : "Usar este carro", true, Color{38, 155, 85, 255});
    const std::string info = pages > 1 ? std::string(TextFormat("Página %d de %d  |  %d carros", page + 1, pages, count)) : std::string(TextFormat(count == 1 ? "%d carro" : "%d carros", count));
    DrawText(info.c_str(), sw - 24 - MeasureText(info.c_str(), 17), 674, 17, Color{180, 196, 222, 255});
    if (use || chosen || in.confirm) {
        save.active_car_uid = save.garage[static_cast<size_t>(garage_cursor_)].uid;
        draft_car_uid_ = -1;
        save_mgr.Save(save);
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerBackfire(0.4f);
    }
}

void UiScreens::DrawSetups(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh) {
    OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) {
        show_setups_ = false;
        return;
    }
    constexpr size_t kMaxSetups = 40;
    const bool pad = in.using_gamepad;
    const bool asking = setup_apply_ >= 0 && setup_apply_ < static_cast<int>(save.setups.size());
    const CarDef* cdef = db.FindCar(car->car_id);
    const std::string car_name = cdef != nullptr ? cdef->name : std::string();

    // Setups of this model first
    std::vector<int> order;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < static_cast<int>(save.setups.size()); ++i) {
            if ((save.setups[static_cast<size_t>(i)].car.car_id == car->car_id) == (pass == 0)) order.push_back(i);
        }
    }
    const int rows = static_cast<int>(order.size()) + 1;
    setup_cursor_ = std::clamp(setup_cursor_, 0, rows - 1);
    g_pointer_blocked = asking;

    DrawRectangle(0, 0, sw, sh, Color{6, 9, 15, 150});
    DrawRectangle(0, 0, sw, 54, Color{10, 13, 20, 245});
    DrawText("SETUPS GUARDADOS", 28, 13, 27, Color{245, 205, 45, 255});
    DrawTextFit("Carro atual: " + car_name, 400.0f, 18.0f, 19, sw - 430.0f, Color{190, 204, 228, 255});

    if (!asking) {
        if (in.nav_up) { setup_cursor_ = (setup_cursor_ + rows - 1) % rows; audio.TriggerUiClick(); }
        if (in.nav_down) { setup_cursor_ = (setup_cursor_ + 1) % rows; audio.TriggerUiClick(); }
    }
    bool pressed = false;
    auto row_box = [&](int row, Rectangle r) {
        const bool sel = setup_cursor_ == row;
        const bool hover = !asking && CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRounded(r, 0.12f, 6, sel ? Color{30, 62, 112, 250} : (hover ? Color{26, 34, 52, 248} : Color{14, 18, 28, 244}));
        DrawRectangleRoundedLinesEx(r, 0.12f, 6, sel ? 2.4f : 1.2f, sel ? RAYWHITE : Color{66, 78, 106, 220});
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (sel) pressed = true;
            setup_cursor_ = row;
            audio.TriggerUiClick();
        }
    };

    const Rectangle add{100.0f, 70.0f, sw - 200.0f, 60.0f};
    row_box(0, add);
    DrawTextCentered("+  Guardar o setup atual deste carro", add.x + add.width * 0.5f, add.y + 19.0f, 22, add.width - 40.0f, Color{96, 240, 134, 255});

    constexpr int kVisible = 5;
    const int first = std::clamp(setup_cursor_ - 1 - kVisible / 2, 0, std::max(0, rows - 1 - kVisible));
    for (int i = 0; i < kVisible && first + i < rows - 1; ++i) {
        const SavedSetup& s = save.setups[static_cast<size_t>(order[static_cast<size_t>(first + i)])];
        const Rectangle r{100.0f, 140.0f + static_cast<float>(i) * 98.0f, sw - 200.0f, 90.0f};
        row_box(first + i + 1, r);
        const bool fits = s.car.car_id == car->car_id;
        const CarDef* sd = db.FindCar(s.car.car_id);
        if (sd == nullptr) continue;
        CarRenderPose mini;
        mini.px_per_meter = 38.0f;
        mini.rear_bumper_screen_x = r.x + 110.0f - sd->visual.length_m * 19.0f;
        mini.ground_screen_y = r.y + 74.0f;
        mini.headlights_on = false;
        car_renderer.DrawCar(db, s.car, mini);
        const Color ink = fits ? RAYWHITE : Color{130, 140, 160, 255};
        DrawTextFit(s.name, r.x + 230.0f, r.y + 14.0f, 22, r.width - 480.0f, ink);
        const EngineDef* e = db.FindEngine(s.car.engine_id);
        const ComputedCarStats st = db.ComputeCarStats(s.car);
        DrawTextFit(TextFormat("%s  |  %s  |  %.0f CV  |  %.0f kg", e != nullptr ? e->code.c_str() : "", s.car.Drive(*sd).c_str(), st.peak_hp, st.total_weight_kg), r.x + 230.0f, r.y + 48.0f, 17,
                    r.width - 480.0f, fits ? Color{190, 204, 228, 255} : Color{110, 120, 140, 255});
        std::string cost = "Só para outro modelo";
        if (fits) {
            int total = 0;
            for (const auto& item : CollectCartItems(db, *car, WithSetup(*car, s.car, true))) total += item.price;
            cost = total > 0 ? FormatMoney(total) : std::string("Sem custos");
        }
        DrawText(cost.c_str(), static_cast<int>(r.x + r.width - 22.0f - MeasureText(cost.c_str(), fits ? 24 : 16)), static_cast<int>(r.y + 32.0f), fits ? 24 : 16, fits ? Color{250, 210, 65, 255} : Color{130, 140, 160, 255});
    }
    if (rows == 1) {
        DrawTextCentered("Ainda não guardaste nenhum setup.", sw * 0.5f, 250.0f, 22, 900.0f, Color{190, 204, 228, 255});
        DrawTextCentered("Guarda o deste carro e aplica-o depois noutro igual: só pagas as peças que faltarem.", sw * 0.5f, 284.0f, 18, 1000.0f, Color{160, 174, 200, 255});
    }

    const bool on_setup = setup_cursor_ > 0;
    const int chosen = on_setup ? order[static_cast<size_t>(setup_cursor_ - 1)] : -1;
    const bool fits = on_setup && save.setups[static_cast<size_t>(chosen)].car.car_id == car->car_id;
    const float by = static_cast<float>(sh) - 72.0f;
    const char* act = !on_setup ? "Guardar" : (fits ? "Aplicar neste carro" : "Não serve neste carro");
    const bool go = DrawInteractiveButton(Rectangle{100.0f, by, 460.0f, 54.0f}, (std::string(pad ? "[A] " : "") + act).c_str(), true, (!on_setup || fits) ? Color{38, 155, 85, 255} : Color{70, 74, 84, 255}) || pressed;
    const bool wipe = DrawInteractiveButton(Rectangle{576.0f, by, 290.0f, 54.0f}, pad ? "[Y] Apagar" : "Apagar", false, on_setup ? Color{176, 46, 50, 255} : Color{60, 64, 74, 255});
    const bool back = DrawInteractiveButton(Rectangle{882.0f, by, 298.0f, 54.0f}, pad ? "[B] Voltar" : "Voltar", false, Color{62, 76, 102, 255});

    if (asking) {
        const SavedSetup& s = save.setups[static_cast<size_t>(setup_apply_)];
        const OwnedCar full = WithSetup(*car, s.car, true);
        const OwnedCar mech = WithSetup(*car, s.car, false);
        const auto items = CollectCartItems(db, *car, full);
        const auto mech_items = CollectCartItems(db, *car, mech);
        int total = 0;
        int mech_total = 0;
        for (const auto& it : items) total += it.price;
        for (const auto& it : mech_items) mech_total += it.price;

        g_pointer_blocked = false;
        g_pad_menu.Begin(in, 7, 0);
        DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 195});
        const Rectangle md{sw * 0.5f - 390.0f, 70.0f, 780.0f, 590.0f};
        DrawRectangleRounded(md, 0.05f, 6, Color{15, 20, 30, 252});
        DrawRectangleRoundedLinesEx(md, 0.05f, 6, 2.0f, Color{80, 155, 245, 245});
        DrawTextCentered("APLICAR: " + s.name, md.x + 390.0f, md.y + 20.0f, 24, 740.0f, Color{250, 210, 60, 255});
        DrawTextCentered(items.empty() ? "Já tens todas as peças deste setup." : "Peças que faltam neste carro:", md.x + 390.0f, md.y + 58.0f, 18, 740.0f, Color{190, 204, 228, 255});
        constexpr int kRows = 10;
        for (int i = 0; i < static_cast<int>(items.size()) && i < kRows; ++i) {
            const auto& it = items[static_cast<size_t>(i)];
            const float y = md.y + 92.0f + static_cast<float>(i) * 32.0f;
            DrawTextFit(it.category + ": " + it.label, md.x + 40.0f, y, 17, 540.0f, RAYWHITE);
            const std::string p = FormatMoney(it.price);
            DrawText(p.c_str(), static_cast<int>(md.x + 740.0f - MeasureText(p.c_str(), 17)), static_cast<int>(y), 17, Color{250, 210, 65, 255});
        }
        if (static_cast<int>(items.size()) > kRows) {
            DrawTextFit(TextFormat("... e mais %d", static_cast<int>(items.size()) - kRows), md.x + 40.0f, md.y + 92.0f + kRows * 32.0f, 17, 400.0f, Color{170, 184, 210, 255});
        }
        DrawTextCentered("Tens " + FormatMoney(save.money), md.x + 390.0f, md.y + 448.0f, 18, 740.0f, Color{96, 240, 134, 255});
        const bool all = DrawInteractiveButton(Rectangle{md.x + 30.0f, md.y + 476.0f, 354.0f, 46.0f}, ("Aplicar tudo: " + FormatMoney(total)).c_str(), false,
                                               save.money >= total ? Color{38, 155, 85, 255} : Color{110, 50, 50, 255});
        const bool only_mech = DrawInteractiveButton(Rectangle{md.x + 396.0f, md.y + 476.0f, 354.0f, 46.0f}, ("Só a mecânica: " + FormatMoney(mech_total)).c_str(), false,
                                                     save.money >= mech_total ? Color{44, 118, 226, 255} : Color{110, 50, 50, 255});
        const bool no = DrawInteractiveButton(Rectangle{md.x + 30.0f, md.y + 530.0f, 720.0f, 46.0f}, pad ? "[B] Cancelar" : "Cancelar", false, Color{62, 76, 102, 255});
        g_pad_menu.End();
        if (all || only_mech) {
            const int price = all ? total : mech_total;
            if (save.money < price) {
                ShowToast("Faltam " + FormatMoney(price - save.money) + " para este setup.", Color{255, 80, 80, 255});
                return;
            }
            OwnedCar done = all ? full : mech;
            for (const auto& it : all ? items : mech_items) {
                if (!it.unlock_key.empty()) done.unlocked_items.insert(it.unlock_key);
            }
            save.money -= price;
            *car = done;
            draft_car_uid_ = -1;
            save_mgr.Save(save);
            setup_apply_ = -1;
            show_setups_ = false;
            audio.TriggerBackfire(0.8f);
            ShowToast("Setup aplicado!");
        } else if (no || in.cancel) {
            setup_apply_ = -1;
            audio.TriggerUiClick();
        }
        return;
    }

    if (go || in.confirm) {
        if (!on_setup) {
            if (save.setups.size() >= kMaxSetups) {
                ShowToast("Já tens 40 setups. Apaga um para guardares outro.", Color{255, 180, 50, 255});
                return;
            }
            // First free number for this model
            int number = 1;
            auto taken = [&](const std::string& name) { return std::any_of(save.setups.begin(), save.setups.end(), [&](const SavedSetup& s) { return s.name == name; }); };
            while (taken(car_name + "  #" + std::to_string(number))) ++number;
            save.setups.push_back(SavedSetup{car_name + "  #" + std::to_string(number), *car});
            save_mgr.Save(save);
            ShowToast("Setup guardado.");
        } else if (fits) {
            setup_apply_ = chosen;
        } else {
            ShowToast("Este setup é de outro modelo.", Color{255, 180, 50, 255});
        }
        audio.TriggerUiClick();
    } else if ((wipe || in.y_pressed) && on_setup) {
        save.setups.erase(save.setups.begin() + chosen);
        save_mgr.Save(save);
        audio.TriggerUiClick();
    } else if (back || in.cancel) {
        show_setups_ = false;
        audio.TriggerUiClick();
    }
}

void UiScreens::OpenSaves(const GameDatabase& db, const PlayerSaveData& save, SaveManager& save_mgr) {
    save_mgr.Save(save);
    slot_views_.assign(static_cast<size_t>(SaveManager::kSlots), SlotView{});
    for (int i = 0; i < SaveManager::kSlots; ++i) {
        SlotView& v = slot_views_[static_cast<size_t>(i)];
        v.used = save_mgr.LoadSlot(db, i, v.game) && !v.game.choosing_starter;
    }
    slot_cursor_ = save_mgr.Slot();
    slot_delete_ = -1;
    show_saves_ = true;
}

void UiScreens::DrawSaves(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh) {
    constexpr int kSlots = SaveManager::kSlots;
    const bool pad = in.using_gamepad;
    const bool asking = slot_delete_ >= 0;
    g_pointer_blocked = asking;
    DrawRectangle(0, 0, sw, sh, Color{6, 9, 15, 150});
    DrawRectangle(0, 0, sw, 54, Color{10, 13, 20, 245});
    DrawText("JOGOS GUARDADOS", 28, 13, 27, Color{245, 205, 45, 255});
    DrawTextFit("Cada um tem os seus carros, dinheiro e carreiras. O jogo grava sozinho.", 380.0f, 19.0f, 17, sw - 410.0f, Color{190, 204, 228, 255});

    if (!asking) {
        if (in.nav_up) { slot_cursor_ = (slot_cursor_ + kSlots - 1) % kSlots; audio.TriggerUiClick(); }
        if (in.nav_down) { slot_cursor_ = (slot_cursor_ + 1) % kSlots; audio.TriggerUiClick(); }
    }
    int opened = -1;
    for (int i = 0; i < kSlots; ++i) {
        const SlotView& v = slot_views_[static_cast<size_t>(i)];
        const Rectangle r{140.0f, 72.0f + static_cast<float>(i) * 112.0f, sw - 280.0f, 104.0f};
        const bool sel = slot_cursor_ == i;
        const bool hover = !asking && CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRounded(r, 0.12f, 6, sel ? Color{30, 62, 112, 250} : (hover ? Color{26, 34, 52, 248} : Color{14, 18, 28, 244}));
        DrawRectangleRoundedLinesEx(r, 0.12f, 6, sel ? 2.4f : 1.2f, sel ? RAYWHITE : Color{66, 78, 106, 220});
        DrawText(TextFormat("%d", i + 1), static_cast<int>(r.x + 24.0f), static_cast<int>(r.y + 32.0f), 38, Color{245, 205, 45, 255});
        if (v.used) {
            const OwnedCar* active = v.game.garage.empty() ? nullptr : &v.game.garage.front();
            for (const auto& c : v.game.garage) {
                if (c.uid == v.game.active_car_uid) active = &c;
            }
            const CarDef* cd = active != nullptr ? db.FindCar(active->car_id) : nullptr;
            if (cd != nullptr) {
                CarRenderPose mini;
                mini.px_per_meter = 44.0f;
                mini.rear_bumper_screen_x = r.x + 190.0f - cd->visual.length_m * 22.0f;
                mini.ground_screen_y = r.y + 86.0f;
                mini.headlights_on = false;
                car_renderer.DrawCar(db, *active, mini);
            }
            DrawTextFit(cd != nullptr ? cd->name : std::string("Sem carro"), r.x + 320.0f, r.y + 18.0f, 24, 360.0f, RAYWHITE);
            std::string line = TextFormat("Carros: %zu  |  Vitórias: %d", v.game.garage.size(), v.game.total_wins);
            for (const auto& c : db.Careers()) line += TextFormat("  |  %s: tier %d", c.name.c_str(), v.game.UnlockedTier(c.id));
            DrawTextFit(line, r.x + 320.0f, r.y + 56.0f, 17, r.width - 350.0f, Color{190, 204, 228, 255});
            const std::string money = FormatMoney(v.game.money);
            DrawText(money.c_str(), static_cast<int>(r.x + r.width - 24.0f - MeasureText(money.c_str(), 24)), static_cast<int>(r.y + 18.0f), 24, Color{96, 240, 134, 255});
        } else {
            DrawTextFit("Vazio: começar um jogo novo", r.x + 320.0f, r.y + 40.0f, 22, 500.0f, Color{170, 184, 210, 255});
        }
        if (i == save_mgr.Slot()) {
            const char* tag = "A JOGAR";
            DrawText(tag, static_cast<int>(r.x + r.width - 24.0f - MeasureText(tag, 15)), static_cast<int>(r.y + 80.0f), 15, Color{250, 208, 84, 255});
        }
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (sel) opened = i;
            slot_cursor_ = i;
            audio.TriggerUiClick();
        }
    }

    const SlotView& chosen = slot_views_[static_cast<size_t>(slot_cursor_)];
    const float by = static_cast<float>(sh) - 76.0f;
    const bool open = DrawInteractiveButton(Rectangle{140.0f, by, 420.0f, 54.0f}, (std::string(pad ? "[A] " : "") + (chosen.used ? "Jogar este" : "Começar jogo novo")).c_str(), true, Color{38, 155, 85, 255});
    const bool wipe = DrawInteractiveButton(Rectangle{576.0f, by, 280.0f, 54.0f}, pad ? "[Y] Apagar" : "Apagar", false, chosen.used ? Color{176, 46, 50, 255} : Color{60, 64, 74, 255});
    const bool back = DrawInteractiveButton(Rectangle{872.0f, by, 268.0f, 54.0f}, pad ? "[B] Voltar" : "Voltar", false, Color{62, 76, 102, 255});

    auto enter = [&](int slot) {
        save_mgr.SelectSlot(slot);
        const SlotView& v = slot_views_[static_cast<size_t>(slot)];
        if (v.used) {
            save = v.game;
            save_mgr.EnsurePlayableState(db, save);
        } else {
            save_mgr.ResetToNewGame(save);
            starter_idx_ = 0;
        }
        save_mgr.Save(save);
        draft_car_uid_ = -1;
        career_rival_idx_ = -1;
        career_tier_idx_ = 0;
        hub_cursor_ = 0;
        show_saves_ = false;
        screen_ = save.choosing_starter ? AppScreen::STARTER_SELECT : (save.garage.empty() ? AppScreen::DEALERSHIP : AppScreen::GARAGE_HUB);
        audio.TriggerBackfire(0.5f);
    };

    if (asking) {
        g_pointer_blocked = false;
        g_pad_menu.Begin(in, 6, 0);
        DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 190});
        const Rectangle md{sw * 0.5f - 310.0f, sh * 0.5f - 115.0f, 620.0f, 230.0f};
        DrawRectangleRounded(md, 0.08f, 6, Color{15, 20, 30, 252});
        DrawRectangleRoundedLinesEx(md, 0.08f, 6, 2.0f, Color{235, 72, 72, 245});
        DrawTextCentered(TextFormat("APAGAR O JOGO %d?", slot_delete_ + 1), md.x + 310.0f, md.y + 26.0f, 26, 580.0f, RAYWHITE);
        DrawTextCentered("Perdes os carros, o dinheiro e as carreiras deste jogo.", md.x + 310.0f, md.y + 76.0f, 18, 580.0f, Color{255, 150, 140, 255});
        const bool no = DrawInteractiveButton(Rectangle{md.x + 30.0f, md.y + 144.0f, 270.0f, 54.0f}, "Não apagar", true, Color{48, 92, 168, 255});
        const bool yes = DrawInteractiveButton(Rectangle{md.x + 320.0f, md.y + 144.0f, 270.0f, 54.0f}, "Apagar", false, Color{190, 44, 48, 255});
        g_pad_menu.End();
        if (yes) {
            save_mgr.DeleteSlot(slot_delete_);
            slot_views_[static_cast<size_t>(slot_delete_)] = SlotView{};
            const bool current = slot_delete_ == save_mgr.Slot();
            slot_delete_ = -1;
            if (current) {
                // Go on with another saved game if there is one, otherwise with a fresh start here
                int next = save_mgr.Slot();
                for (int i = kSlots - 1; i >= 0; --i) {
                    if (slot_views_[static_cast<size_t>(i)].used) next = i;
                }
                enter(next);
            }
            audio.TriggerUiClick();
        } else if (no || in.cancel) {
            slot_delete_ = -1;
            audio.TriggerUiClick();
        }
        return;
    }
    if (opened >= 0 || open || in.confirm) {
        if (slot_cursor_ == save_mgr.Slot() && chosen.used) {
            show_saves_ = false;
            audio.TriggerUiClick();
        } else {
            enter(slot_cursor_);
        }
    } else if ((wipe || in.special_action) && chosen.used) {
        slot_delete_ = slot_cursor_;
        audio.TriggerUiClick();
    } else if (back || in.cancel) {
        show_saves_ = false;
        audio.TriggerUiClick();
    }
}

}  // namespace drag
