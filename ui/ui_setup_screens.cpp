// Screens that lead to the strip: careers, free run and the choice of gauges
#include "ui_screens.h"
#include "ui_text.h"
#include "mech_illustrations.h"
#include "ui_widgets.h"
#include "../physics/auto_tune.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace drag {

namespace {

// The car with a saved setup on it. What it already owns, its records and the wear stay its own
OwnedCar WithSetup(const OwnedCar& car, const OwnedCar& setup, bool looks_too) {
    OwnedCar out = looks_too ? setup : car;
    out.uid = car.uid;
    out.engine_kits = car.engine_kits;
    if (setup.engine_id != car.engine_id) out.engine_kits[car.engine_id] = car.Kit();
    out.unlocked_items = car.unlocked_items;
    out.clutch_health = car.clutch_health;
    out.health = car.health;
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
    out.diff_id = setup.diff_id;
    out.suspension_id = setup.suspension_id;
    out.wheelie_id = setup.wheelie_id;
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

uint32_t UiScreens::DayOf(const PlayerSaveData& save, const std::string& rival_id) {
    uint32_t h = 2166136261u;
    for (char c : rival_id) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
    return h ^ (static_cast<uint32_t>(save.total_wins * 31 + save.total_losses * 17 + 7) * 2654435761u);
}

float UiScreens::CarStamp(const OwnedCar& car, const ComputedCarStats& stats) {
    const CarTuning& t = car.tuning;
    float s = stats.peak_hp * 1.7f + stats.total_weight_kg * 0.13f + stats.base_tire_grip * 31.0f + stats.wet_grip * 17.0f + stats.shift_duration_sec * 101.0f + stats.diff_gain * 211.0f + t.final_drive * 7.0f +
              t.launch_control_rpm * 0.011f + t.stall_rpm * 0.013f + t.tire_pressure_psi * 0.7f + t.suspension_stiffness * 9.0f + t.damper_front * 5.0f + t.damper_rear * 3.0f + static_cast<float>(car.uid) * 3.3f + stats.vtec_rpm * 0.019f;
    for (float g : t.gear_ratios) s += g * 2.3f;
    return s;
}

void UiScreens::DrawConditions(const RaceConditions& c, Rectangle box) {
    DrawRectangleRounded(box, 0.16f, 6, Color{12, 17, 27, 236});
    DrawRectangleRoundedLinesEx(box, 0.16f, 6, 1.3f, Color{66, 104, 150, 210});
    const float grip = (c.SurfaceGrip() * c.WeatherGrip(0.86f) - 1.0f) * 100.0f;
    const float air = (c.AirDensity() - 1.0f) * 100.0f;
    const bool rough = c.weather == Weather::RAIN || c.weather == Weather::SAND || c.weather == Weather::FOG;
    DrawTextFit(c.place + "  -  " + c.where, box.x + 14.0f, box.y + 7.0f, 17, box.width * 0.60f, RAYWHITE);
    DrawTextFit(std::string(WeatherName(c.weather)) + ", " + HourName(c.hour), box.x + box.width * 0.64f, box.y + 7.0f, 17, box.width * 0.36f - 14.0f, rough ? Color{255, 190, 92, 255} : Color{140, 214, 255, 255});
    DrawTextFit(TextFormat("Ar %.0f°C   asfalto %.0f°C   %.0f m", c.air_c, c.track_c, c.altitude_m), box.x + 14.0f, box.y + 29.0f, 15, box.width * 0.38f, Color{186, 202, 230, 255});
    DrawTextFit(TextFormat("Potência %+.0f%%", air), box.x + box.width * 0.42f, box.y + 29.0f, 15, box.width * 0.20f, air < -4.0f ? Color{255, 176, 96, 255} : Color{124, 236, 156, 255});
    DrawTextFit(TextFormat("Aderência %+.0f%%", grip), box.x + box.width * 0.64f, box.y + 29.0f, 15, box.width * 0.34f, grip < -5.0f ? Color{255, 176, 96, 255} : Color{124, 236, 156, 255});
}

int UiScreens::BracketPrize(const PlayerSaveData& save) const {
    int best = 1;
    for (const auto& [id, tier] : save.career_tier) best = std::max(best, tier);
    const float prize = 300.0f * std::pow(1.7f, static_cast<float>(std::min(save.bracket_round, 5))) * std::pow(1.33f, static_cast<float>(best - 1));
    return static_cast<int>(prize / 10.0f) * 10;
}

void UiScreens::PrepareBracket(const GameDatabase& db, const PlayerSaveData& save, const OwnedCar& car) {
    const uint32_t day = DayOf(save, "handicap") + static_cast<uint32_t>(free_run_dist_idx_) * 97u;
    const ComputedCarStats stats = db.ComputeCarStats(car);
    const float power = stats.peak_hp + stats.total_weight_kg * 0.01f + stats.base_tire_grip * 3.0f + car.tuning.final_drive;
    if (bracket_.day == day && bracket_.distance == free_run_dist_idx_ && bracket_.car_uid == car.uid && std::abs(bracket_.car_power - power) < 0.01f) return;
    const float meters = kDistances[free_run_dist_idx_].meters;
    bracket_ = BracketSetup{};
    bracket_.day = day;
    bracket_.distance = free_run_dist_idx_;
    bracket_.car_uid = car.uid;
    bracket_.car_power = power;
    bracket_.conditions = db.RollConditions(day);
    bracket_.expected = SimulateRun(db, car, bracket_.conditions, meters, save.traction_help).et_sec;
    // Somebody whose time is not a world apart, so that the wait on the line stays short
    const CareerDef& career = db.Careers()[static_cast<size_t>(free_run_dist_idx_) % db.Careers().size()];
    uint32_t pick = day | 1u;
    float closest = 1.0e9f;
    for (int k = 0; k < 10; ++k) {
        pick = pick * 1664525u + 1013904223u;
        const CareerTierDef& tier = career.tiers[(pick >> 8) % career.tiers.size()];
        const RivalDef& rival = tier.rivals[(pick >> 20) % tier.rivals.size()];
        const float t = RivalTime(db, db.BuildRivalOnDay(rival, bracket_.conditions), bracket_.conditions, meters, rival.ai_skill);
        const float apart = std::abs(t - bracket_.expected);
        if (t > 0.0f && apart < closest) {
            closest = apart;
            bracket_.rival = rival;
            bracket_.rival_time = std::ceil(t * 100.0f + 2.0f) / 100.0f;
            if (apart < bracket_.expected * 0.18f) break;
        }
    }
    bracket_.my_time = std::ceil(bracket_.expected * 100.0f + 5.0f) / 100.0f;
}

void UiScreens::StartRun(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles, const OwnedCar& car, const RivalDef* rival,
                         float distance_m, bool test, const RaceRules& rules) {
    race_car_ = car;
    test_drive_ = test;
    active_race_is_bracket_ = rules.Handicap();
    active_race_is_career_ = rival != nullptr && !active_race_is_bracket_;
    if (const FuelDef* fuel = db.FindFuel(car.tuning.fuel_id); fuel != nullptr && !test) save.money = std::max<int64_t>(0, save.money - fuel->run_price);
    if (rival != nullptr) {
        active_rival_ = *rival;
        active_rival_car_ = db.BuildRivalOnDay(*rival, rules.conditions);
    }
    reward_summary_ = RaceRewardSummary{};
    race_paused_ = false;
    particles.Clear();
    race_session.Initialize(db, race_car_, rival != nullptr ? &active_rival_car_ : nullptr, rival != nullptr ? rival->ai_skill : 0.8f, distance_m, rules);
    screen_ = AppScreen::RACE_ACTIVE;
}

void UiScreens::RestartRun(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles) {
    KeepWear(save, race_session);
    if (!test_drive_ && HoldForWear(db, race_car_)) {
        race_paused_ = false;
        free_bracket_ = false;
        screen_ = AppScreen::FREE_RUN_SETUP;
        return;
    }
    particles.Clear();
    reward_summary_ = RaceRewardSummary{};
    if (const FuelDef* fuel = db.FindFuel(race_car_.tuning.fuel_id); fuel != nullptr && !test_drive_) save.money = std::max<int64_t>(0, save.money - fuel->run_price);
    RaceRules rules = race_session.Rules();
    rules.traction_help = save.traction_help;
    race_session.Initialize(db, race_car_, nullptr, 0.8f, race_session.TargetDistanceM(), rules);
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
    // Two ways to race the same three distances: by class or with any car
    std::array<std::vector<int>, 2> modes;
    for (int c = 0; c < career_count; ++c) modes[careers[static_cast<size_t>(c)].ByClass() ? 1 : 0].push_back(c);
    const bool by_class = careers[static_cast<size_t>(career_idx_)].ByClass();
    const std::vector<int>& shown = modes[by_class ? 1 : 0];
    const std::vector<int>& others = modes[by_class ? 0 : 1];
    const int slot = static_cast<int>(std::find(shown.begin(), shown.end(), career_idx_) - shown.begin());
    const int distances = static_cast<int>(shown.size());
    int want_career = career_idx_;
    if (in.subtab_prev) want_career = shown[static_cast<size_t>((slot + distances - 1) % distances)];
    if (in.subtab_next) want_career = shown[static_cast<size_t>((slot + 1) % distances)];
    if (!others.empty()) {
        const std::string label = std::string(in.using_gamepad ? "[Y]  " : "") + (by_class ? "POR CLASSES" : "SEM LIMITE");
        const Rectangle r{20.0f, 60.0f, 232.0f, 42.0f};
        if (DrawInteractiveButton(r, "", true, by_class ? Color{120, 62, 190, 255} : Color{40, 128, 104, 255}) || in.y_pressed) want_career = others[static_cast<size_t>(std::min(slot, static_cast<int>(others.size()) - 1))];
        DrawTextCentered(label, r.x + r.width * 0.5f, r.y + 5.0f, 19, r.width - 16.0f, RAYWHITE);
        DrawTextCentered(by_class ? "mudar para sem limite" : "mudar para classes", r.x + r.width * 0.5f, r.y + 25.0f, 13, r.width - 16.0f, Color{228, 220, 246, 255});
    }

    const float cw = 1000.0f / static_cast<float>(distances);
    for (int k = 0; k < distances; ++k) {
        const int c = shown[static_cast<size_t>(k)];
        const CareerDef& cd = careers[static_cast<size_t>(c)];
        const Rectangle r{260.0f + cw * static_cast<float>(k), 60.0f, cw - 8.0f, 42.0f};
        if (DrawInteractiveButton(r, "", career_idx_ == c, Color{186, 34, 62, 255})) want_career = c;
        const int won = static_cast<int>(std::count_if(cd.tiers.begin(), cd.tiers.end(), [&](const CareerTierDef& t) { return save.defeated_rivals.count(t.rivals.back().id) > 0; }));
        DrawText(cd.name.c_str(), static_cast<int>(r.x + 16.0f), static_cast<int>(r.y + 8.0f), 20, RAYWHITE);
        const std::string count = TextFormat("%d de %zu tiers", won, cd.tiers.size());
        DrawText(count.c_str(), static_cast<int>(r.x + r.width - 16.0f - MeasureText(count.c_str(), 16)), static_cast<int>(r.y + 10.0f), 16, Color{255, 226, 190, 255});
        DrawRectangleRec(Rectangle{r.x + 16.0f, r.y + 33.0f, r.width - 32.0f, 4.0f}, Color{255, 255, 255, 40});
        DrawRectangleRec(Rectangle{r.x + 16.0f, r.y + 33.0f, (r.width - 32.0f) * static_cast<float>(won) / static_cast<float>(cd.tiers.size()), 4.0f}, Color{255, 206, 72, 255});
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
        const bool done = save.defeated_rivals.count(career.tiers[static_cast<size_t>(t)].rivals.back().id) > 0;
        const Rectangle r{20.0f + tw * static_cast<float>(t), 108.0f, tw - 6.0f, 30.0f};
        const std::string& cls = career.tiers[static_cast<size_t>(t)].class_name;
        const RGBAColor k = ClassColor(ClassFromName(cls));
        const Color ac = cls.empty() ? Color{44, 128, 225, 255} : Color{static_cast<unsigned char>(k.r * 0.72f), static_cast<unsigned char>(k.g * 0.72f), static_cast<unsigned char>(k.b * 0.72f), 255};
        if (DrawInteractiveButton(r, cls.empty() ? TextFormat("Tier %d", t + 1) : TextFormat("%d  classe %s", t + 1, cls.c_str()), want_tier == t, open ? ac : Color{70, 72, 84, 255})) want_tier = t;
        if (!cls.empty()) DrawRectangleRounded(Rectangle{r.x + 5.0f, r.y + 6.0f, 6.0f, r.height - 12.0f}, 1.0f, 4, Color{k.r, k.g, k.b, 255});
        if (done) DrawRectangleRec(Rectangle{r.x + 10.0f, r.y + r.height - 4.0f, r.width - 20.0f, 3.0f}, Color{92, 236, 132, 255});
        if (!open) DrawRectangleRounded(r, 0.2f, 4, Color{8, 10, 16, 150});
    }
    const CareerTierDef& tier = career.tiers[static_cast<size_t>(want_tier)];
    const int rivals = static_cast<int>(tier.rivals.size());
    if (want_career != career_idx_ || want_tier != career_tier_idx_) {
        career_idx_ = want_career;
        career_tier_idx_ = want_tier;
        save.last_career = career.id;
        career_rival_idx_ = NextRival(save, career, tier);
        audio.TriggerUiClick();
    } else if (career_rival_idx_ < 0) {
        career_rival_idx_ = NextRival(save, career, tier);
    }
    career_rival_idx_ = std::clamp(career_rival_idx_, 0, rivals - 1);

    if (in.nav_up) { career_rival_idx_ = (career_rival_idx_ + rivals - 1) % rivals; audio.TriggerUiClick(); }
    if (in.nav_down) { career_rival_idx_ = (career_rival_idx_ + 1) % rivals; audio.TriggerUiClick(); }
    if (in.x_pressed) { career_pink_slips_ = !career_pink_slips_; audio.TriggerUiClick(); }

    const bool tier_open = tier.tier <= open_tier;
    const int beaten_here = BeatenIn(save, tier);
    const bool boss_ready = beaten_here >= career.boss_after;

    const RivalDef& rival = tier.rivals[static_cast<size_t>(career_rival_idx_)];
    const uint32_t day = DayOf(save, rival.id);
    const RaceConditions conditions = db.RollConditions(day);
    const OwnedCar rival_car = db.BuildRivalOnDay(rival, conditions);
    const ComputedCarStats r_stats = db.ComputeCarStats(rival_car);
    const ComputedCarStats my_stats = db.ComputeCarStats(*player_car);
    const CarDef* r_def = db.FindCar(rival_car.car_id);
    const CarDef* my_def = db.FindCar(player_car->car_id);
    const bool already_beaten = save.defeated_rivals.count(rival.id) > 0;
    const int prize = already_beaten ? rival.cash_reward / 2 : rival.cash_reward;
    const int my_index = IndexOf(db, *player_car);
    const CarClass tier_class = ClassFromName(tier.class_name);
    const bool right_class = tier.class_name.empty() || ClassOf(my_index) == tier_class;
    const bool rival_open = tier_open && (!rival.is_boss || boss_ready);
    const bool can_race = rival_open && right_class;
    const Color kMine{84, 226, 140, 255};
    const Color kTheirs{255, 104, 92, 255};

    // ---- The rivals of the tier, down the left side ----------------------------------------------------------------
    const Rectangle list{20.0f, 146.0f, 382.0f, 566.0f};
    DrawRectangleRounded(list, 0.05f, 6, Color{14, 18, 26, 240});
    DrawTextFit(tier.name, list.x + 16.0f, list.y + 10.0f, 19, list.width - 32.0f, Color{250, 205, 55, 255});
    const bool boss_down = save.defeated_rivals.count(tier.rivals.back().id) > 0;
    const std::string progress = boss_down ? std::string("Tier vencido") : boss_ready ? std::string("O boss está à tua espera") : std::string(TextFormat("Vence %d para chegares ao boss (tens %d)", career.boss_after, beaten_here));
    DrawTextFit(progress, list.x + 16.0f, list.y + 34.0f, 15, list.width - 32.0f, boss_ready ? Color{96, 240, 134, 255} : Color{170, 184, 210, 255});
    const float rh = (list.height - 64.0f) / static_cast<float>(rivals);
    for (int i = 0; i < rivals; ++i) {
        const RivalDef& rv = tier.rivals[static_cast<size_t>(i)];
        const bool beaten = save.defeated_rivals.count(rv.id) > 0;
        const bool locked = !tier_open || (rv.is_boss && !boss_ready);
        const CarDef* rc = db.FindCar(rv.car_id);
        const Rectangle b{list.x + 10.0f, list.y + 58.0f + rh * static_cast<float>(i), list.width - 20.0f, rh - 4.0f};
        const bool sel = career_rival_idx_ == i;
        const bool hover = !g_pointer_blocked && CheckCollisionPointRec(GetMousePosition(), b);
        const Color ac = rv.is_boss ? Color{226, 60, 50, 255} : (beaten ? Color{52, 150, 92, 255} : Color{44, 118, 226, 255});
        const unsigned char a = locked ? 110 : 255;
        DrawRectangleRounded(b, 0.18f, 5, sel ? Color{36, 58, 96, 255} : (hover ? Color{28, 36, 54, 250} : Color{20, 25, 37, 245}));
        DrawRectangleRounded(Rectangle{b.x, b.y, 6.0f, b.height}, 0.8f, 4, ac);
        if (sel) DrawRectangleRoundedLinesEx(b, 0.18f, 5, 2.0f, RAYWHITE);
        const char* const place = rv.is_boss ? "B" : TextFormat("%d", i + 1);
        DrawCircleV(Vector2{b.x + 27.0f, b.y + b.height * 0.5f}, 13.0f, Color{ac.r, ac.g, ac.b, a});
        DrawText(place, static_cast<int>(b.x + 27.0f - static_cast<float>(MeasureText(place, 16)) * 0.5f), static_cast<int>(b.y + b.height * 0.5f - 8.0f), 16, RAYWHITE);
        DrawTextFit(rv.name, b.x + 50.0f, b.y + 5.0f, 18, 200.0f, Color{245, 245, 245, a});
        DrawTextFit(rc ? rc->name : std::string(), b.x + 50.0f, b.y + 26.0f, 14, 210.0f, Color{186, 202, 230, a});
        const std::string money = FormatMoney(beaten ? rv.cash_reward / 2 : rv.cash_reward);
        DrawText(money.c_str(), static_cast<int>(b.x + b.width - 12.0f - MeasureText(money.c_str(), 17)), static_cast<int>(b.y + 5.0f), 17, Color{96, 240, 134, a});
        const char* tag = beaten ? "Vencido" : (locked ? "Fechado" : "");
        DrawText(tag, static_cast<int>(b.x + b.width - 12.0f - MeasureText(tag, 14)), static_cast<int>(b.y + 26.0f), 14, beaten ? Color{250, 208, 84, 255} : Color{160, 170, 190, 200});
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            career_rival_idx_ = i;
            audio.TriggerUiClick();
        }
    }

    // ---- Both cars on the strip where they will race ---------------------------------------------------------------
    const Rectangle card{412.0f, 146.0f, 848.0f, 566.0f};
    const Rectangle view{card.x, card.y, card.width, 206.0f};
    TrackRenderer::DrawPostcard(car_renderer, conditions, view, forecast_.rival_id == rival.id && forecast_.wait <= 0.0f);
    DrawRectangleGradientV(static_cast<int>(view.x), static_cast<int>(view.y), static_cast<int>(view.width), 64, Color{6, 9, 15, 215}, Color{6, 9, 15, 0});
    auto show = [&](const OwnedCar& c, const CarDef* def, float x) {
        CarRenderPose pose;
        const float len = def != nullptr ? def->visual.length_m : 4.4f;
        pose.px_per_meter = std::min(82.0f, 372.0f / len);
        pose.rear_bumper_screen_x = x + (400.0f - len * pose.px_per_meter) * 0.5f;
        pose.ground_screen_y = view.y + view.height - 14.0f;
        pose.beam = false;
        car_renderer.DrawCar(db, c, pose);
    };
    show(*player_car, my_def, view.x + 12.0f);
    show(rival_car, r_def, view.x + 436.0f);
    DrawTextFit("TU", view.x + 18.0f, view.y + 8.0f, 20, 60.0f, kMine);
    DrawTextFit(my_def != nullptr ? my_def->name : std::string(), view.x + 52.0f, view.y + 10.0f, 17, 350.0f, RAYWHITE);
    DrawTextFit(rival.name + ", " + rival.title, view.x + 446.0f, view.y + 8.0f, 20, 390.0f, rival.is_boss ? Color{255, 195, 35, 255} : kTheirs);
    DrawTextFit(r_def != nullptr ? r_def->name : std::string(), view.x + 446.0f, view.y + 32.0f, 16, 390.0f, RAYWHITE);
    DrawClassBadge(my_index, view.x + 18.0f, view.y + 35.0f, 25.0f);
    if (!tier.class_name.empty()) {
        const std::string rule = right_class ? std::string("Está na classe certa") : my_index > ClassLimit(tier_class) ? std::string(TextFormat("Passa o limite da classe %s, que é %d", tier.class_name.c_str(), ClassLimit(tier_class)))
                                                                                                                       : std::string(TextFormat("Falta-lhe índice: a classe %s começa em %d", tier.class_name.c_str(), ClassFloor(tier_class)));
        DrawTextFit(rule, view.x + 92.0f, view.y + 40.0f, 16, 320.0f, right_class ? kMine : Color{255, 176, 84, 255});
    }
    DrawClassBadge(IndexOf(db, db.BuildRivalOwnedCar(rival)), view.x + 446.0f, view.y + 54.0f, 25.0f);
    DrawRectangleRoundedLinesEx(view, 0.02f, 4, 1.6f, career_pink_slips_ ? Color{255, 48, 175, 240} : Color{75, 95, 130, 220});

    // ---- What each car has, side by side: the longer bar wins the row ----------------------------------------------
    const float stamp = CarStamp(*player_car, my_stats) + (save.traction_help ? 0.5f : 0.0f);
    if (forecast_.rival_id != rival.id || forecast_.day != day || forecast_.stamp != stamp) {
        forecast_ = Forecast{};
        forecast_.rival_id = rival.id;
        forecast_.day = day;
        forecast_.stamp = stamp;
        forecast_.wait = 0.22f;
    } else if (forecast_.wait > 0.0f) {
        forecast_.wait -= GetFrameTime();
        if (forecast_.wait <= 0.0f) {
            forecast_.mine = SimulateRun(db, *player_car, conditions, career.distance_m, save.traction_help).et_sec;
            forecast_.theirs = RivalTime(db, rival_car, conditions, career.distance_m, rival.ai_skill);
        }
    }
    const Rectangle table{card.x, view.y + view.height + 6.0f, card.width, 198.0f};
    DrawRectangleRounded(table, 0.05f, 6, Color{14, 18, 26, 242});
    const float mid = table.x + table.width * 0.5f;
    float y = table.y + 8.0f;
    auto compare = [&](const char* label, float mine, float theirs, const char* my_text, const char* their_text, bool less_is_better) {
        const std::string a = my_text;
        const std::string b = their_text;
        const float good_mine = less_is_better ? theirs : mine;
        const float good_theirs = less_is_better ? mine : theirs;
        const float top = std::max(1.0e-4f, std::max(good_mine, good_theirs));
        const bool tie = std::abs(good_mine - good_theirs) < top * 0.015f;
        const bool i_win = !tie && good_mine > good_theirs;
        const Color dim{112, 122, 144, 255};
        DrawTextCentered(label, mid, y + 7.0f, 16, 164.0f, Color{206, 218, 240, 255});
        const float room = 214.0f;
        // Differences count from half of the best value, otherwise every bar would look the same
        auto width = [&](float v) { return room * std::clamp((v / top - 0.45f) / 0.55f, 0.06f, 1.0f); };
        DrawRectangleRounded(Rectangle{mid - 88.0f - room, y + 9.0f, room, 12.0f}, 1.0f, 4, Color{28, 35, 50, 255});
        DrawRectangleRounded(Rectangle{mid + 88.0f, y + 9.0f, room, 12.0f}, 1.0f, 4, Color{28, 35, 50, 255});
        const float wa = width(good_mine);
        DrawRectangleRounded(Rectangle{mid - 88.0f - wa, y + 9.0f, wa, 12.0f}, 1.0f, 4, tie || i_win ? kMine : dim);
        DrawRectangleRounded(Rectangle{mid + 88.0f, y + 9.0f, width(good_theirs), 12.0f}, 1.0f, 4, tie || !i_win ? kTheirs : dim);
        DrawTextFit(a, mid - 98.0f - room - static_cast<float>(MeasureText(a.c_str(), 19)), y + 5.0f, 19, 120.0f, tie || i_win ? RAYWHITE : Color{150, 160, 182, 255});
        DrawTextFit(b, mid + 98.0f + room, y + 5.0f, 19, 116.0f, tie || !i_win ? RAYWHITE : Color{150, 160, 182, 255});
        y += 30.0f;
    };
    auto grip_today = [&](const ComputedCarStats& st) { return st.base_tire_grip * (1.0f + st.diff_gain) * conditions.WeatherGrip(st.wet_grip) * conditions.SurfaceGrip(); };
    const std::string my_power = TextFormat("%.0f CV", my_stats.peak_hp);
    const std::string my_weight = TextFormat("%.0f kg", my_stats.total_weight_kg);
    const float my_ratio = my_stats.peak_hp / my_stats.total_weight_kg * 1000.0f;
    const float r_ratio = r_stats.peak_hp / r_stats.total_weight_kg * 1000.0f;
    const std::string my_ratio_text = TextFormat("%.0f CV/t", my_ratio);
    const std::string my_torque = TextFormat("%.0f Nm", my_stats.peak_torque_nm);
    const std::string my_grip = TextFormat("%.2f %s", grip_today(my_stats), my_def != nullptr ? player_car->Drive(*my_def).c_str() : "");
    compare("Potência", my_stats.peak_hp, r_stats.peak_hp, my_power.c_str(), TextFormat("%.0f CV", r_stats.peak_hp), false);
    compare("Peso", my_stats.total_weight_kg, r_stats.total_weight_kg, my_weight.c_str(), TextFormat("%.0f kg", r_stats.total_weight_kg), true);
    compare("Potência por tonelada", my_ratio, r_ratio, my_ratio_text.c_str(), TextFormat("%.0f CV/t", r_ratio), false);
    compare("Binário", my_stats.peak_torque_nm, r_stats.peak_torque_nm, my_torque.c_str(), TextFormat("%.0f Nm", r_stats.peak_torque_nm), false);
    compare("Aderência e tração", grip_today(my_stats), grip_today(r_stats), my_grip.c_str(), TextFormat("%.2f %s", grip_today(r_stats), r_def != nullptr ? rival_car.Drive(*r_def).c_str() : ""), false);
    if (forecast_.wait > 0.0f || forecast_.theirs <= 0.0f) {
        DrawTextCentered("A calcular os tempos...", mid, y + 9.0f, 16, 400.0f, Color{170, 184, 210, 255});
    } else {
        const std::string mine = forecast_.mine > 0.0f ? TextFormat("%.2f s", forecast_.mine) : "não acaba";
        const std::string theirs = TextFormat("%.2f s", forecast_.theirs);
        const float gap = forecast_.mine > 0.0f ? forecast_.theirs - forecast_.mine : -99.0f;
        const char* const verdict = gap > 0.45f ? "És o favorito" : (gap > -0.30f ? "Corrida equilibrada" : (gap > -1.2f ? "Vai ser difícil" : "Precisas de mais carro"));
        const Color vc = gap > 0.45f ? kMine : (gap > -0.30f ? Color{255, 208, 84, 255} : kTheirs);
        DrawRectangleRounded(Rectangle{mid - 124.0f, y + 2.0f, 248.0f, 30.0f}, 0.5f, 6, Color{static_cast<unsigned char>(vc.r / 4), static_cast<unsigned char>(vc.g / 4), static_cast<unsigned char>(vc.b / 4), 255});
        DrawTextCentered(verdict, mid, y + 8.0f, 18, 236.0f, vc);
        DrawTextFit("Tempo previsto", table.x + 18.0f, y + 9.0f, 15, 120.0f, Color{170, 184, 210, 255});
        DrawTextFit(mine, mid - 140.0f - static_cast<float>(MeasureText(mine.c_str(), 22)), y + 6.0f, 22, 120.0f, RAYWHITE);
        DrawTextFit(theirs, mid + 140.0f, y + 6.0f, 22, 120.0f, RAYWHITE);
    }

    DrawConditions(conditions, Rectangle{card.x, table.y + table.height + 6.0f, card.width, 50.0f});

    // ---- Stakes ----------------------------------------------------------------------------------------------------
    y = table.y + table.height + 62.0f;
    if (DrawInteractiveButton(Rectangle{card.x, y, 420.0f, 38.0f}, TextFormat("Dinheiro: perdes %s / ganhas %s", FormatMoney(rival.cash_bet).c_str(), FormatMoney(prize).c_str()), !career_pink_slips_,
                              Color{38, 155, 85, 255})) {
        career_pink_slips_ = false;
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{card.x + 428.0f, y, 420.0f, 38.0f}, in.using_gamepad ? "[X] Pink slips: quem perder fica sem o carro" : "Pink slips: quem perder fica sem o carro", career_pink_slips_,
                              Color{215, 35, 145, 255})) {
        career_pink_slips_ = true;
        audio.TriggerUiClick();
    }
    std::string go = std::string(in.using_gamepad ? "[A] " : "") + "Ir para a pista";
    if (!tier_open) go = TextFormat("Tier fechado: vence o boss do tier %d", open_tier);
    else if (!rival_open) go = TextFormat("O boss só aceita depois de venceres mais %d", career.boss_after - beaten_here);
    else if (!right_class) go = std::string(in.using_gamepad ? "[A] " : "") + TextFormat("Escolher na Garagem um carro da classe %s (%d a %d)", tier.class_name.c_str(), ClassFloor(tier_class), ClassLimit(tier_class));
    else if (conditions.weather == Weather::RAIN && my_stats.wet_grip < 0.75f) go += "  (chove: os teus pneus não são para isto)";
    else if (already_beaten) go += "  (desforra: metade do prémio)";
    const bool start_clicked = DrawInteractiveButton(Rectangle{card.x, y + 44.0f, card.width, 44.0f}, go.c_str(), true, can_race ? Color{225, 65, 48, 255} : (rival_open ? Color{58, 92, 165, 255} : Color{75, 75, 85, 255}));

    if (in.confirm || start_clicked || wear_accepted_) {
        if (!rival_open) {
            ShowToast(go, Color{255, 180, 50, 255});
            return;
        }
        if (!right_class) {
            audio.TriggerUiClick();
            AskForClassCar(db, save, tier.class_name);
            return;
        }
        if (!career_pink_slips_ && save.money < rival.cash_bet && tier.tier > 1) {
            ShowToast("Não tens dinheiro para esta aposta. Escolhe um rival de um tier abaixo.", Color{255, 80, 80, 255});
            return;
        }
        if (HoldForWear(db, *player_car)) return;
        RaceRules rules;
        rules.conditions = conditions;
        rules.traction_help = save.traction_help;
        StartRun(db, save, race_session, particles, *player_car, &rival, career.distance_m, false, rules);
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

    if (free_bracket_) PrepareBracket(db, save, *player_car);
    CarRenderPose pose;
    pose.rear_bumper_screen_x = 80.0f;
    if (free_bracket_ && bracket_.rival_time > 0.0f) {
        pose.px_per_meter = 98.0f;
        pose.ground_screen_y = 330.0f;
        car_renderer.DrawCarShowroom(db, db.BuildRivalOwnedCar(bracket_.rival), pose);
        pose.ground_screen_y = 610.0f;
        car_renderer.DrawCarShowroom(db, *player_car, pose);
        DrawTextFit("RIVAL", 40.0f, 84.0f, 20, 200.0f, Color{255, 200, 72, 255});
        DrawTextFit("TU", 40.0f, 396.0f, 20, 200.0f, Color{104, 240, 140, 255});
    } else {
        pose.px_per_meter = 114.0f;
        pose.ground_screen_y = sh * 0.68f;
        car_renderer.DrawCarShowroom(db, *player_car, pose);
    }

    const Rectangle panel{690.0f, 64.0f, 570.0f, 642.0f};
    DrawRectangleRounded(panel, 0.05f, 6, Color{14, 18, 26, 240});
    DrawRectangleRoundedLinesEx(panel, 0.05f, 6, 1.8f, Color{65, 165, 245, 220});
    bool want = free_bracket_;
    if (in.tab_prev || in.tab_next) want = !free_bracket_;
    if (DrawInteractiveButton(Rectangle{panel.x + 20.0f, panel.y + 16.0f, 260.0f, 42.0f}, "Treino", !free_bracket_, Color{38, 138, 235, 255})) want = false;
    if (DrawInteractiveButton(Rectangle{panel.x + 290.0f, panel.y + 16.0f, 260.0f, 42.0f}, "Corrida com handicap", free_bracket_, Color{206, 118, 28, 255})) want = true;
    if (want != free_bracket_) {
        free_bracket_ = want;
        audio.TriggerUiClick();
    }

    if (in.nav_up) { free_run_dist_idx_ = (free_run_dist_idx_ + 2) % 3; audio.TriggerUiClick(); }
    if (in.nav_down) { free_run_dist_idx_ = (free_run_dist_idx_ + 1) % 3; audio.TriggerUiClick(); }
    const float records[3] = {player_car->best_quarter_sec, player_car->best_half_sec, player_car->best_mile_sec};
    for (int i = 0; i < 3; ++i) {
        const Rectangle b{panel.x + 20.0f, panel.y + 72.0f + static_cast<float>(i) * 50.0f, 350.0f, 44.0f};
        if (DrawInteractiveButton(b, kDistances[i].label, free_run_dist_idx_ == i, Color{38, 138, 235, 255})) {
            free_run_dist_idx_ = i;
            audio.TriggerUiClick();
        }
        DrawTextFit(records[i] > 0.0f ? TextFormat("recorde %.3f s", records[i]) : "sem recorde", b.x + b.width + 16.0f, b.y + 14.0f, 16, 170.0f, Color{185, 200, 225, 255});
    }

    if (free_day_ == 0) free_day_ = DayOf(save, "treino");
    const RaceConditions conditions = free_bracket_ ? bracket_.conditions : db.RollConditions(free_day_);
    DrawConditions(conditions, Rectangle{panel.x + 20.0f, panel.y + 230.0f, 530.0f, 54.0f});

    RaceRules rules;
    rules.conditions = conditions;
    rules.traction_help = save.traction_help;
    const FuelDef* fuel = db.FindFuel(player_car->tuning.fuel_id);
    const std::string fuel_line = fuel != nullptr ? TextFormat("%s: %s por corrida", fuel->name.c_str(), FormatMoney(fuel->run_price).c_str()) : "";
    const Rectangle go_box{panel.x + 20.0f, panel.y + panel.height - 74.0f, 530.0f, 58.0f};

    if (!free_bracket_) {
        if (DrawInteractiveButton(Rectangle{panel.x + 20.0f, panel.y + 296.0f, 530.0f, 40.0f}, in.using_gamepad ? "[Y] Outra pista e outro dia" : "Outra pista e outro dia", false, Color{58, 92, 165, 255}) || in.y_pressed) {
            free_day_ = free_day_ * 1664525u + 1013904223u;
            if (free_day_ == 0) free_day_ = 1;
            audio.TriggerUiClick();
        }
        DrawTextWrapped("Sem rival nem apostas. No fim tens a folha de tempos completa e uma dica sobre o que mais te atrasou.\nO carro gasta-se aqui como nas corridas a sério.",
                        Rectangle{panel.x + 24.0f, panel.y + 356.0f, 520.0f, 110.0f}, 17, Color{198, 212, 236, 255});
        DrawTextFit(fuel_line, panel.x + 24.0f, panel.y + 530.0f, 16, 520.0f, Color{250, 208, 84, 255});
        const bool go = DrawInteractiveButton(go_box, in.using_gamepad ? "[A] Ir para a pista" : "Ir para a pista", true, Color{36, 180, 92, 255});
        if ((in.confirm || go || wear_accepted_) && !HoldForWear(db, *player_car)) StartRun(db, save, race_session, particles, *player_car, nullptr, kDistances[free_run_dist_idx_].meters, false, rules);
        return;
    }

    if (bracket_.rival_time <= 0.0f || bracket_.expected <= 0.0f) {
        DrawTextWrapped("Este carro não chega ao fim desta distância. Vê o que ele precisa em Ajuda, O teu carro.", Rectangle{panel.x + 24.0f, panel.y + 310.0f, 520.0f, 80.0f}, 18, Color{255, 150, 120, 255});
        return;
    }
    // The time the player announces: hundredths with left and right
    const int prize = BracketPrize(save);
    const int entry = prize / 50 * 10;
    if (in.nav_left) bracket_.my_time -= 0.01f;
    if (in.nav_right) bracket_.my_time += 0.01f;
    const Rectangle dial{panel.x + 20.0f, panel.y + 298.0f, 530.0f, 96.0f};
    DrawRectangleRounded(dial, 0.12f, 6, Color{28, 35, 52, 250});
    DrawTextFit("O tempo que vais dizer", dial.x + 18.0f, dial.y + 10.0f, 17, 300.0f, Color{198, 212, 236, 255});
    if (DrawInteractiveButton(Rectangle{dial.x + 16.0f, dial.y + 38.0f, 60.0f, 46.0f}, "<", false, Color{58, 92, 165, 255})) bracket_.my_time -= 0.01f;
    if (DrawInteractiveButton(Rectangle{dial.x + 236.0f, dial.y + 38.0f, 60.0f, 46.0f}, ">", false, Color{58, 92, 165, 255})) bracket_.my_time += 0.01f;
    bracket_.my_time = std::clamp(bracket_.my_time, bracket_.expected * 0.85f, bracket_.expected * 1.30f);
    DrawTextCentered(TextFormat("%.2f s", bracket_.my_time), dial.x + 156.0f, dial.y + 44.0f, 34, 150.0f, RAYWHITE);
    DrawTextWrapped(TextFormat("O carro deve fazer %.2f s. Se andares mais depressa do que disseres, perdes.", bracket_.expected), Rectangle{dial.x + 316.0f, dial.y + 14.0f, 204.0f, 76.0f}, 16, Color{198, 212, 236, 255});

    const CarDef* rc = db.FindCar(bracket_.rival.car_id);
    const float wait = bracket_.my_time - bracket_.rival_time;
    DrawTextFit("Rival: " + bracket_.rival.name + ", " + (rc != nullptr ? rc->name : std::string()), panel.x + 24.0f, panel.y + 408.0f, 18, 520.0f, Color{255, 200, 72, 255});
    DrawTextFit(TextFormat("Tempo dele: %.2f s.  %s sai %.2f s primeiro.", bracket_.rival_time, wait > 0.0f ? "O teu carro" : "Ele", std::abs(wait)), panel.x + 24.0f, panel.y + 436.0f, 17, 520.0f, Color{214, 226, 246, 255});
    DrawTextFit(TextFormat("Vitórias seguidas: %d.  Inscrição %s, prémio %s.", save.bracket_round, FormatMoney(entry).c_str(), FormatMoney(prize).c_str()), panel.x + 24.0f, panel.y + 466.0f, 18, 520.0f, Color{104, 240, 140, 255});
    DrawTextFit("Cada vitória paga mais. Uma derrota volta ao início.", panel.x + 24.0f, panel.y + 494.0f, 16, 520.0f, Color{185, 200, 225, 255});
    DrawTextFit(fuel_line, panel.x + 24.0f, panel.y + 530.0f, 16, 520.0f, Color{250, 208, 84, 255});

    const bool go = DrawInteractiveButton(go_box, in.using_gamepad ? "[A] Inscrever e ir para a pista" : "Inscrever e ir para a pista", true, Color{206, 118, 28, 255});
    if (in.confirm || go || wear_accepted_) {
        if (save.money < entry) {
            wear_accepted_ = false;
            ShowToast("Não tens dinheiro para a inscrição.", Color{255, 80, 80, 255});
            return;
        }
        if (HoldForWear(db, *player_car)) return;
        save.money -= entry;
        rules.player_dial_sec = bracket_.my_time;
        rules.opponent_dial_sec = bracket_.rival_time;
        StartRun(db, save, race_session, particles, *player_car, &bracket_.rival, kDistances[free_run_dist_idx_].meters, false, rules);
    }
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

bool UiScreens::HoldForWear(const GameDatabase& db, const OwnedCar& car) {
    if (wear_accepted_) {
        wear_accepted_ = false;
        return false;
    }
    show_wear_warning_ = IsWornOut(CarCondition(db, car));
    return show_wear_warning_;
}

void UiScreens::DrawConditionPanel(const GameDatabase& db, const OwnedCar& car, Rectangle box) const {
    const std::vector<PartCondition> parts = CarCondition(db, car);
    const auto worst = std::min_element(parts.begin(), parts.end(), [](const PartCondition& a, const PartCondition& b) { return a.health < b.health; });
    const bool alarm = worst->health < kWornOut;
    const bool blink = alarm && std::fmod(GetTime(), 0.9) < 0.55;
    DrawRectangleRounded(box, 0.14f, 6, alarm ? Color{44, 14, 18, 240} : Color{14, 18, 26, 232});
    DrawRectangleRoundedLinesEx(box, 0.14f, 6, alarm ? 2.0f : 1.5f, blink ? Color{255, 74, 64, 255} : Color{65, 78, 102, 220});
    DrawTextFit("ESTADO DO CARRO", box.x + 16.0f, box.y + 9.0f, 16, 200.0f, Color{245, 205, 45, 255});
    const std::string verdict = alarm ? std::string(worst->name) + " no fim: repara antes de correres" : worst->health < 0.35f ? std::string(worst->name) + ": convém reparar" : worst->health < 0.65f ? std::string("Algum desgaste") : std::string("Em boa forma");
    DrawText(verdict.c_str(), static_cast<int>(box.x + box.width - 16.0f - static_cast<float>(MeasureText(verdict.c_str(), 16))), static_cast<int>(box.y + 9.0f), 16, ConditionColor(worst->health));
    const float w = (box.width - 32.0f + 14.0f) / static_cast<float>(parts.size());
    for (size_t i = 0; i < parts.size(); ++i) {
        const PartCondition& p = parts[i];
        const float x = box.x + 16.0f + w * static_cast<float>(i);
        const float room = w - 14.0f;
        const Color c = ConditionColor(p.health);
        const std::string pct = TextFormat("%.0f%%", p.health * 100.0f);
        const float pw = static_cast<float>(MeasureText(pct.c_str(), 16));
        DrawTextFit(p.name, x, box.y + 35.0f, 16, room - pw - 6.0f, Color{206, 218, 240, 255});
        DrawText(pct.c_str(), static_cast<int>(x + room - pw), static_cast<int>(box.y + 35.0f), 16, c);
        DrawRectangleRounded(Rectangle{x, box.y + 58.0f, room, 9.0f}, 1.0f, 5, Color{38, 45, 62, 255});
        if (p.health > 0.005f) DrawRectangleRounded(Rectangle{x, box.y + 58.0f, std::max(9.0f, room * std::min(1.0f, p.health)), 9.0f}, 1.0f, 5, c);
    }
}

void UiScreens::DrawWearWarning(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, int sw, int sh) {
    const OwnedCar* car = nullptr;
    for (const OwnedCar& c : save.garage) {
        if (c.uid == save.active_car_uid) car = &c;
    }
    if (car == nullptr) {
        show_wear_warning_ = false;
        return;
    }
    const std::vector<PartCondition> parts = CarCondition(db, *car);
    DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 190});
    const Rectangle md{sw * 0.5f - 300.0f, sh * 0.5f - 190.0f, 600.0f, 380.0f};
    DrawRectangleRounded(md, 0.07f, 6, Color{18, 18, 28, 253});
    DrawRectangleRoundedLinesEx(md, 0.07f, 6, 2.4f, Color{255, 74, 64, 255});
    DrawTextCentered("ESTE CARRO PODE NÃO CHEGAR AO FIM", md.x + 300.0f, md.y + 20.0f, 23, 550.0f, Color{255, 116, 96, 255});
    float y = md.y + 62.0f;
    for (const PartCondition& p : parts) {
        const Color c = ConditionColor(p.health);
        const bool bad = p.health < kWornOut;
        DrawTextFit(p.name, md.x + 40.0f, y, bad ? 20 : 17, 150.0f, bad ? RAYWHITE : Color{150, 162, 188, 255});
        DrawRectangleRounded(Rectangle{md.x + 200.0f, y + 5.0f, 280.0f, 11.0f}, 1.0f, 5, Color{38, 45, 62, 255});
        if (p.health > 0.005f) DrawRectangleRounded(Rectangle{md.x + 200.0f, y + 5.0f, std::max(11.0f, 280.0f * std::min(1.0f, p.health)), 11.0f}, 1.0f, 5, c);
        const std::string pct = TextFormat("%.0f%%", p.health * 100.0f);
        DrawText(pct.c_str(), static_cast<int>(md.x + 560.0f - static_cast<float>(MeasureText(pct.c_str(), 18))), static_cast<int>(y), 18, c);
        y += 28.0f;
    }
    g_pad_menu.Begin(in, 8, 0);
    const bool repair = DrawInteractiveButton(Rectangle{md.x + 40.0f, md.y + 216.0f, 520.0f, 46.0f}, "Ir reparar", false, Color{38, 155, 85, 255});
    const bool race = DrawInteractiveButton(Rectangle{md.x + 40.0f, md.y + 268.0f, 520.0f, 46.0f}, "Correr assim mesmo", false, Color{186, 60, 48, 255});
    const bool back = DrawInteractiveButton(Rectangle{md.x + 40.0f, md.y + 320.0f, 520.0f, 42.0f}, in.using_gamepad ? "[B] Voltar" : "Voltar", false, Color{62, 76, 102, 255});
    g_pad_menu.End();
    if (!repair && !race && !back && !in.cancel) return;
    audio.TriggerUiClick();
    show_wear_warning_ = false;
    if (race) {
        wear_accepted_ = true;
    } else if (repair) {
        garage_cursor_ = static_cast<int>(car - save.garage.data());
        garage_from_ = screen_;
        garage_class_.clear();
        show_repair_modal_ = true;
        screen_ = AppScreen::MY_CARS;
    }
}

std::string CareerProgress(const GameDatabase& db, const PlayerSaveData& save) {
    std::string open, classes;
    for (const CareerDef& c : db.Careers()) {
        std::string& to = c.ByClass() ? classes : open;
        to += (to.empty() ? "" : " / ") + std::to_string(save.UnlockedTier(c.id));
    }
    return "Tiers (1/4, 1/2, 1 milha)  por classes: " + classes + "  |  sem limite: " + open;
}

void UiScreens::AskForClassCar(const GameDatabase& db, const PlayerSaveData& save, const std::string& class_name) {
    const CarClass wanted = ClassFromName(class_name);
    int best = -1;
    int best_index = 0;
    for (size_t i = 0; i < save.garage.size(); ++i) {
        const int index = IndexOf(db, save.garage[i]);
        if (ClassOf(index) == wanted && index > best_index) {
            best = static_cast<int>(i);
            best_index = index;
        }
        if (best < 0 && save.garage[i].uid == save.active_car_uid) garage_cursor_ = static_cast<int>(i);
    }
    if (best >= 0) garage_cursor_ = best;
    else ShowToast("Nenhum dos teus carros está na classe " + class_name + ". Tira ou põe peças na Mecânica, ou compra um.", Color{255, 190, 90, 255});
    garage_class_ = class_name;
    screen_ = AppScreen::MY_CARS;
}

void UiScreens::DrawRepairWindow(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, int sw, int sh) {
    OwnedCar& car = save.garage[static_cast<size_t>(garage_cursor_)];
    const CarDef* cdef = db.FindCar(car.car_id);
    const std::vector<PartCondition> parts = CarCondition(db, car);
    int total = 0;
    int worn = 0;
    for (const PartCondition& p : parts) {
        total += p.price;
        worn += p.price > 0 ? 1 : 0;
    }

    DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 185});
    const float h = 206.0f + 62.0f * static_cast<float>(parts.size());
    const Rectangle md{sw * 0.5f - 350.0f, sh * 0.5f - h * 0.5f, 700.0f, h};
    DrawRectangleRounded(md, 0.05f, 6, Color{15, 20, 30, 252});
    DrawRectangleRoundedLinesEx(md, 0.05f, 6, 2.0f, Color{64, 196, 168, 245});
    DrawTextFit("REPARAR: " + (cdef != nullptr ? cdef->name : std::string()), md.x + 24.0f, md.y + 16.0f, 22, 450.0f, Color{250, 205, 55, 255});
    const std::string cash = "Tens " + FormatMoney(save.money);
    DrawText(cash.c_str(), static_cast<int>(md.x + md.width - 24.0f - static_cast<float>(MeasureText(cash.c_str(), 18))), static_cast<int>(md.y + 18.0f), 18, Color{96, 240, 134, 255});

    // The focus starts on "repair everything", or on the way out when there is nothing to do
    g_pad_menu.Begin(in, 9, static_cast<int>(parts.size()) + (total > 0 ? 0 : 1));
    int picked = -1;
    for (size_t i = 0; i < parts.size(); ++i) {
        const PartCondition& p = parts[i];
        const Rectangle r{md.x + 20.0f, md.y + 56.0f + 62.0f * static_cast<float>(i), md.width - 40.0f, 54.0f};
        if (DrawInteractiveButton(r, "", false, Color{34, 92, 84, 255})) picked = static_cast<int>(i);
        const Color c = ConditionColor(p.health);
        DrawTextFit(p.name, r.x + 16.0f, r.y + 7.0f, 19, 140.0f, RAYWHITE);
        DrawTextFit(p.why, r.x + 16.0f, r.y + 32.0f, 14, 420.0f, Color{178, 192, 218, 255});
        DrawRectangleRounded(Rectangle{r.x + 170.0f, r.y + 12.0f, 210.0f, 10.0f}, 1.0f, 5, Color{38, 45, 62, 255});
        if (p.health > 0.005f) DrawRectangleRounded(Rectangle{r.x + 170.0f, r.y + 12.0f, std::max(10.0f, 210.0f * std::min(1.0f, p.health)), 10.0f}, 1.0f, 5, c);
        DrawText(TextFormat("%.0f%%", p.health * 100.0f), static_cast<int>(r.x + 394.0f), static_cast<int>(r.y + 8.0f), 18, c);
        const std::string cost = p.price > 0 ? "Reparar  " + FormatMoney(p.price) : std::string("Em ordem");
        DrawText(cost.c_str(), static_cast<int>(r.x + r.width - 16.0f - static_cast<float>(MeasureText(cost.c_str(), 18))), static_cast<int>(r.y + 18.0f), 18,
                 p.price == 0 ? Color{140, 154, 182, 255} : (save.money >= p.price ? Color{116, 246, 150, 255} : Color{255, 150, 138, 255}));
    }
    const float by = md.y + md.height - 138.0f;
    const bool all = DrawInteractiveButton(Rectangle{md.x + 20.0f, by, md.width - 40.0f, 54.0f}, total > 0 ? ("Reparar tudo por " + FormatMoney(total)).c_str() : "Não há nada para reparar", total > 0, total > 0 ? Color{38, 155, 85, 255} : Color{60, 66, 80, 255});
    const bool back = DrawInteractiveButton(Rectangle{md.x + 20.0f, by + 62.0f, md.width - 40.0f, 46.0f}, in.using_gamepad ? "[B] Voltar" : "Voltar", false, Color{62, 76, 102, 255});
    g_pad_menu.End();

    if (back || in.cancel) {
        show_repair_modal_ = false;
        audio.TriggerUiClick();
        if (garage_from_ != AppScreen::GARAGE_HUB) {
            screen_ = garage_from_;
            garage_from_ = AppScreen::GARAGE_HUB;
        }
        return;
    }
    const int cost = all ? total : (picked >= 0 ? parts[static_cast<size_t>(picked)].price : 0);
    if (cost <= 0) return;
    if (save.money < cost) {
        ShowToast(worn > 1 && all ? "O dinheiro não chega para tudo. Começa pela peça pior." : "Não tens dinheiro para esta reparação.", Color{255, 80, 80, 255});
        return;
    }
    for (size_t i = 0; i < parts.size(); ++i) {
        if (parts[i].price > 0 && (all || static_cast<int>(i) == picked)) Repair(car, parts[i]);
    }
    save.money -= cost;
    draft_car_uid_ = -1;
    save_mgr.Save(save);
    audio.TriggerBackfire(0.4f);
    ShowToast((all ? std::string("Carro como novo") : std::string(parts[static_cast<size_t>(picked)].name) + ": reparação feita") + ". Pagaste " + FormatMoney(cost) + ".", Color{80, 245, 130, 255});
}

void UiScreens::DrawSellWindow(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, int sw, int sh) {
    const OwnedCar& car = save.garage[static_cast<size_t>(garage_cursor_)];
    const CarDef* cdef = db.FindCar(car.car_id);
    const std::string name = cdef != nullptr ? cdef->name : std::string("Carro");
    int base = 0, parts = 0;
    const int total = ComputeCarResaleValue(db, car, base, parts);

    DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 185});
    const Rectangle md{sw * 0.5f - 290.0f, sh * 0.5f - 145.0f, 580.0f, 290.0f};
    DrawRectangleRounded(md, 0.08f, 6, Color{15, 20, 30, 252});
    DrawRectangleRoundedLinesEx(md, 0.08f, 6, 2.0f, Color{235, 165, 55, 245});
    DrawText("VENDER ESTE CARRO?", static_cast<int>(md.x + 26), static_cast<int>(md.y + 18), 21, Color{250, 205, 55, 255});
    DrawTextFit(name, md.x + 26.0f, md.y + 54.0f, 20, 430.0f, RAYWHITE);
    DrawClassBadge(IndexOf(db, car), md.x + md.width - 98.0f, md.y + 20.0f, 28.0f);
    DrawTextFit("Carro (70%): " + FormatMoney(base) + "   +   peças e motor (50%): " + FormatMoney(parts), md.x + 26.0f, md.y + 94.0f, 16, 528.0f, Color{195, 212, 238, 255});
    DrawTextFit("Recebes " + FormatMoney(total) + "  |  ficas com " + FormatMoney(save.money + total), md.x + 26.0f, md.y + 130.0f, 19, 528.0f, Color{85, 245, 130, 255});
    DrawTextFit("A venda não tem volta: o carro sai da garagem com tudo o que tem.", md.x + 26.0f, md.y + 172.0f, 15, 528.0f, Color{240, 150, 145, 255});

    g_pad_menu.Begin(in, 1, 0);
    const bool keep = DrawInteractiveButton(Rectangle{md.x + 26.0f, md.y + 216.0f, 245.0f, 48.0f}, "Ficar com ele", false, Color{58, 76, 108, 255});
    const bool sell = DrawInteractiveButton(Rectangle{md.x + 308.0f, md.y + 216.0f, 246.0f, 48.0f}, ("Vender por " + FormatMoney(total)).c_str(), false, Color{38, 172, 86, 255});
    g_pad_menu.End();
    if (keep || in.cancel) {
        show_sell_modal_ = false;
        audio.TriggerUiClick();
    } else if (sell && save.garage.size() <= 1 && save.money + total < 6500) {
        show_sell_modal_ = false;
        ShowToast("É o teu último carro e o dinheiro não chegava para comprar outro.", Color{255, 80, 80, 255});
    } else if (sell) {
        const bool in_use = car.uid == save.active_car_uid;
        save.money += total;
        save.garage.erase(save.garage.begin() + garage_cursor_);
        garage_cursor_ = std::clamp(garage_cursor_, 0, std::max(0, static_cast<int>(save.garage.size()) - 1));
        if (in_use && !save.garage.empty()) save.active_car_uid = save.garage[static_cast<size_t>(garage_cursor_)].uid;
        draft_car_uid_ = -1;
        show_sell_modal_ = false;
        save_mgr.Save(save);
        audio.TriggerBackfire(0.65f);
        ShowToast("Vendido: " + name + " por " + FormatMoney(total) + ".", Color{80, 245, 130, 255});
    }
}

float UiScreens::DrawEngineFilters(const GameDatabase& db, const std::string& stock_id, const InputState& in, EngineAudioSynth& audio, Rectangle list) {
    constexpr int kTypes = static_cast<int>(std::size(kEngineTypes));
    constexpr int kTraits = static_cast<int>(std::size(kEngineTraits));
    std::array<int, kTypes> by_type{};
    std::array<int, kTraits> by_trait{};
    for (int t = 0; t < kTypes; ++t) by_type[static_cast<size_t>(t)] = static_cast<int>(FindSwapEngines(db, stock_id, t, 0).size());
    for (int t = 0; t < kTraits; ++t) by_trait[static_cast<size_t>(t)] = static_cast<int>(FindSwapEngines(db, stock_id, engine_type_, t).size());

    int type = engine_type_;
    int trait = engine_trait_;
    const int turn = in.nav_right ? 1 : (in.nav_left ? -1 : 0);
    if (turn != 0) {
        do type = (type + turn + kTypes) % kTypes;
        while (by_type[static_cast<size_t>(type)] == 0);
    }
    if (in.y_pressed) {
        do trait = (trait + 1) % kTraits;
        while (by_trait[static_cast<size_t>(trait)] == 0);
    }

    float y = list.y + 8.0f;
    auto chip = [&](Rectangle r, const char* name, int count, bool on, Color col) {
        const bool pressed = DrawInteractiveButton(r, TextFormat("%s (%d)", name, count), on, col);
        if (count == 0) DrawRectangleRounded(r, 0.22f, 6, Color{10, 13, 20, 170});
        return pressed && count > 0;
    };
    const float w = (list.width - 20.0f + 5.0f) / 5.0f;
    // Two rows of five: the types, and at the end of the second one the order of the list
    for (int t = 0; t < kTypes; ++t) {
        const Rectangle r{list.x + 10.0f + w * static_cast<float>(t % 5), y + 33.0f * static_cast<float>(t / 5), w - 5.0f, 28.0f};
        if (chip(r, kEngineTypes[t], by_type[static_cast<size_t>(t)], engine_type_ == t, Color{186, 100, 30, 255})) type = t;
    }
    const Rectangle order{list.x + 10.0f + w * 4.0f, y + 33.0f, w - 5.0f, 28.0f};
    if (DrawInteractiveButton(order, TextFormat(in.using_gamepad ? "[X] %s" : "Por %s", kEngineOrders[engine_sort_]), false, Color{58, 92, 165, 255}) || in.x_pressed) {
        engine_sort_ = (engine_sort_ + 1) % static_cast<int>(std::size(kEngineOrders));
        mech_item_idx_ = 0;
        audio.TriggerUiClick();
    }
    y += 70.0f;
    for (int t = 0; t < kTraits; ++t) {
        const Rectangle r{list.x + 10.0f + w * static_cast<float>(t), y, w - 5.0f, 28.0f};
        if (chip(r, kEngineTraits[t], by_trait[static_cast<size_t>(t)], engine_trait_ == t, Color{126, 62, 190, 255})) trait = t;
    }
    y += 33.0f;
    if (in.using_gamepad) {
        DrawTextFit("Esquerda e direita: tipo de motor   |   [Y]: característica   |   [X]: ordem", list.x + 14.0f, y, 13, list.width - 28.0f, Color{160, 176, 206, 255});
        y += 18.0f;
    }
    if (type != engine_type_ || trait != engine_trait_) {
        // A characteristic that the new type does not have would leave the list empty
        if (type != engine_type_ && FindSwapEngines(db, stock_id, type, trait).empty()) trait = 0;
        engine_type_ = type;
        engine_trait_ = trait;
        mech_item_idx_ = 0;
        audio.TriggerUiClick();
    }
    return y + 4.0f;
}

void UiScreens::HandleMyCars(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& raw_in,
                             EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, int sw, int sh) {
    const int count = static_cast<int>(save.garage.size());
    if (count == 0) {
        show_sell_modal_ = show_repair_modal_ = false;
        screen_ = AppScreen::DEALERSHIP;
        return;
    }
    const bool selling = show_sell_modal_ || show_repair_modal_;
    const InputState in = selling ? raw_in.WithoutMenu() : raw_in;
    g_pointer_blocked = selling;
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawRectangle(0, 54, sw, sh - 54, Color{6, 9, 15, 120});
    DrawTopHeader(db, save, garage_class_.empty() ? "GARAGEM" : TextFormat("GARAGEM: CLASSE %s", garage_class_.c_str()), in.using_gamepad, sw);
    const bool to_career = !garage_class_.empty();
    if (in.cancel || header_back_clicked_) {
        header_back_clicked_ = false;
        screen_ = to_career ? AppScreen::CAREER_SELECT : AppScreen::GARAGE_HUB;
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
        const bool hover = !selling && CheckCollisionPointRec(GetMousePosition(), r);
        const int index = IndexOf(db, car);
        const bool fits = !to_career || ClassOf(index) == ClassFromName(garage_class_);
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
        if (!fits) DrawRectangleRounded(r, 0.09f, 6, Color{8, 10, 16, 150});
        DrawClassBadge(index, r.x + 10.0f, r.y + 9.0f, 24.0f);
        float worst = 1.0f;
        for (const PartCondition& p : CarCondition(db, car)) worst = std::min(worst, p.health);
        if (worst < 0.65f) {
            const std::string state = TextFormat("pior peça: %.0f%%", worst * 100.0f);
            DrawText(state.c_str(), static_cast<int>(r.x + r.width - 14.0f - static_cast<float>(MeasureText(state.c_str(), 15))), static_cast<int>(r.y + 13.0f), 15, ConditionColor(worst));
        }
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (sel) chosen = true;
            garage_cursor_ = at;
            audio.TriggerUiClick();
        }
    }

    const bool use = DrawInteractiveButton(Rectangle{400.0f, 660.0f, 280.0f, 46.0f}, in.using_gamepad ? "[A] Usar este carro" : "Usar este carro", true, Color{38, 155, 85, 255});
    int repairs = 0;
    for (const PartCondition& p : CarCondition(db, save.garage[static_cast<size_t>(garage_cursor_)])) repairs += p.price;
    if (DrawInteractiveButton(Rectangle{690.0f, 660.0f, 230.0f, 46.0f}, (std::string(in.using_gamepad ? "[X] " : "") + "Reparar" + (repairs > 0 ? " (" + FormatMoney(repairs) + ")" : std::string())).c_str(), false, Color{40, 142, 122, 255}) || in.x_pressed) {
        show_repair_modal_ = true;
        audio.TriggerUiClick();
        g_pointer_blocked = false;
        return;
    }
    int base = 0, parts = 0;
    const int worth = ComputeCarResaleValue(db, save.garage[static_cast<size_t>(garage_cursor_)], base, parts);
    if (DrawInteractiveButton(Rectangle{930.0f, 660.0f, 230.0f, 46.0f}, ((in.using_gamepad ? "[+] Vender por " : "Vender por ") + FormatMoney(worth)).c_str(), false, Color{168, 56, 46, 255}) || in.plus_pressed) {
        show_sell_modal_ = true;
        audio.TriggerUiClick();
        g_pointer_blocked = false;
        return;
    }
    const std::string info = pages > 1 ? TextFormat("%d/%d", page + 1, pages) : (count == 1 ? "1 carro" : TextFormat("%d carros", count));
    DrawText(info.c_str(), sw - 24 - MeasureText(info.c_str(), 17), 674, 17, Color{180, 196, 222, 255});
    if (selling) {
        g_pointer_blocked = false;
        if (show_repair_modal_) DrawRepairWindow(db, save, save_mgr, raw_in, audio, sw, sh);
        else DrawSellWindow(db, save, save_mgr, raw_in, audio, sw, sh);
        return;
    }
    if (use || chosen || in.confirm) {
        save.active_car_uid = save.garage[static_cast<size_t>(garage_cursor_)].uid;
        draft_car_uid_ = -1;
        save_mgr.Save(save);
        screen_ = to_career ? AppScreen::CAREER_SELECT : AppScreen::GARAGE_HUB;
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
            const std::string line = TextFormat("Carros: %zu  |  Vitórias: %d  |  ", v.game.garage.size(), v.game.total_wins) + CareerProgress(db, v.game);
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
