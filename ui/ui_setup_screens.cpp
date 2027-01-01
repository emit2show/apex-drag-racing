// Screens that lead to the strip: careers, free run and the choice of gauges
#include "ui_screens.h"
#include "../core/video.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "mech_illustrations.h"
#include "ui_widgets.h"
#include "../physics/auto_tune.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>
#include <cstdio>
#include <iterator>

namespace drag {

namespace {

constexpr Color kMine{84, 226, 140, 255};
constexpr Color kTheirs{255, 104, 92, 255};

// The car with a saved setup on it. What it already owns, its records and the wear stay its own
OwnedCar WithSetup(const OwnedCar& car, const OwnedCar& setup, bool looks_too) {
    OwnedCar out = looks_too ? setup : car;
    out.uid = car.uid;
    out.engine_kits = car.engine_kits;
    if (setup.engine_id != car.engine_id) out.engine_kits[car.engine_id] = car.Kit();
    out.unlocked_items = car.unlocked_items;
    out.wins = car.wins;
    out.losses = car.losses;
    out.best_quarter_sec = car.best_quarter_sec;
    out.best_half_sec = car.best_half_sec;
    out.best_mile_sec = car.best_mile_sec;
    out.best_two_mile_sec = car.best_two_mile_sec;
    out.best_trap_kmh = car.best_trap_kmh;

    out.engine_id = setup.engine_id;
    out.SetKit(setup.Kit());
    for (const MechSlot& slot : kMechSlots) out.*slot.car = setup.*slot.car;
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

}  // namespace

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

uint32_t UiScreens::DayOf(const PlayerSaveData& save, const std::string& rival_id) {
    uint32_t h = 2166136261u;
    for (char c : rival_id) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
    return h ^ (static_cast<uint32_t>(save.total_wins * 31 + save.total_losses * 17 + 7) * 2654435761u);
}

float UiScreens::CarStamp(const OwnedCar& car, const ComputedCarStats& stats) {
    const CarTuning& t = car.tuning;
    float s = stats.peak_hp * 1.7f + stats.total_weight_kg * 0.13f + stats.base_tire_grip * 31.0f + stats.wet_grip * 17.0f + stats.shift_duration_sec * 101.0f + stats.diff_gain * 211.0f + t.final_drive * 7.0f +
              t.launch_control_rpm * 0.011f + t.stall_rpm * 0.013f + t.tire_pressure_psi * 0.7f + t.suspension_stiffness * 9.0f + t.damper_front * 5.0f + t.damper_rear * 3.0f + static_cast<float>(car.uid) * 3.3f + stats.vtec_rpm * 0.019f + stats.traction_control * 37.0f;
    for (float g : t.gear_ratios) s += g * 2.3f;
    return s;
}

void UiScreens::DrawConditions(const RaceConditions& c, Rectangle box) {
    look::Box(box, Color{12, 17, 27, 236}, Color{66, 104, 150, 210}, 1.3f);
    const float grip = (c.SurfaceGrip() * c.WeatherGrip(0.86f) - 1.0f) * 100.0f;
    const float air = (c.AirDensity() - 1.0f) * 100.0f;
    const bool rough = c.weather == Weather::RAIN || c.weather == Weather::SAND || c.weather == Weather::FOG;
    const float split = box.x + box.width * 0.58f;
    const Color sky = rough ? look::kWarn : Color{150, 218, 255, 255};
    if (rough) look::Stripes(Rectangle{split + 8.0f, box.y + 2.0f, box.x + box.width - split - 12.0f, box.height - 4.0f}, Color{255, 176, 72, 14});
    DrawTextFit(c.place + "  -  " + c.where, box.x + 14.0f, box.y + 7.0f, 17, split - box.x - 28.0f, RAYWHITE);
    DrawTextFit(TextFormat("Ar %.0f°C   asfalto %.0f°C   %.0f m", c.air_c, c.track_c, c.altitude_m), box.x + 14.0f, box.y + 29.0f, 15, (split - box.x) * 0.60f, look::kSoft);
    const std::string power = TextFormat("Potência %+.0f%%", air);
    const float pw = static_cast<float>(MeasureText(power.c_str(), 15));
    if (air < -4.0f) look::DrawSign(look::Sign::WARNING, Vector2{split - pw - 32.0f, box.y + 36.0f}, 15.0f, look::kWarn);
    DrawText(power.c_str(), static_cast<int>(split - pw - 18.0f), static_cast<int>(box.y + 29.0f), 15, air < -4.0f ? look::kWarn : look::kGood);
    DrawRectangleRec(Rectangle{split, box.y + 9.0f, 1.4f, box.height - 18.0f}, look::kEdge);
    const look::Sign sign = c.weather == Weather::RAIN ? look::Sign::RAIN : c.weather == Weather::FOG ? look::Sign::FOG : c.weather == Weather::SAND ? look::Sign::SAND : c.weather == Weather::CLOUDY ? look::Sign::CLOUD : c.hour == Hour::NIGHT ? look::Sign::NIGHT : look::Sign::SUN;
    look::DrawSign(sign, Vector2{split + 36.0f, box.y + box.height * 0.5f}, 36.0f, c.weather == Weather::CLEAR && c.hour != Hour::NIGHT ? look::kGold : Color{196, 212, 236, 255});
    const float tx = split + 68.0f, room = box.x + box.width - tx - (grip < -5.0f ? 48.0f : 12.0f);
    DrawTextFit(std::string(WeatherName(c.weather)) + ", " + HourName(c.hour), tx, box.y + 7.0f, 17, room, sky);
    DrawTextFit(TextFormat("Aderência %+.0f%%", grip), tx, box.y + 29.0f, 15, room, grip < -5.0f ? look::kWarn : look::kGood);
    if (grip < -5.0f) look::DrawSign(look::Sign::SLIPPERY, Vector2{box.x + box.width - 28.0f, box.y + box.height * 0.5f}, 34.0f, look::kWarn);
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
                         float distance_m, bool test, const RaceRules& asked, const OwnedCar* custom_opp) {
    // What the player chose in the options, and the parachute of the quickest classes
    RaceRules rules = asked;
    const auto carries_chute = [&](const OwnedCar& c) { return save.settings.chutes && ClassOf(IndexOf(db, c)) >= CarClass::S1; };
    rules.manual_staging = save.settings.manual_staging && !rules.coached && rules.roll_mps <= 0.0f;
    rules.player_chute = carries_chute(car);
    race_event_ = RaceEvent::NONE;
    versus_racing_ = false;
    race_car_ = car;
    test_drive_ = test;
    if (!test) save.played_at = static_cast<int64_t>(std::time(nullptr));
    active_race_is_bracket_ = rules.Handicap();
    active_race_is_career_ = rival != nullptr && !active_race_is_bracket_;
    active_race_is_challenge_ = false;
    const bool has_custom = (rival == nullptr && custom_opp != nullptr);
    if (rival != nullptr || has_custom || test) race_ghost_on_ = false;
    if (!test) save.money = std::max<int64_t>(0, save.money - db.FuelOf(car).run_price);
    if (rival != nullptr) {
        active_rival_ = *rival;
        active_rival_car_ = db.BuildRivalOnDay(*rival, rules.conditions);
        rules.opponent_chute = carries_chute(active_rival_car_);
    } else if (has_custom) {
        active_rival_ = RivalDef{};
        const CarDef* cdef = db.FindCar(custom_opp->car_id);
        active_rival_.name = !custom_opp->nickname.empty() ? custom_opp->nickname : (cdef != nullptr ? cdef->name : std::string("Carro da Garagem"));
        active_rival_.title = "TUA GARAGEM";
        active_rival_.car_id = custom_opp->car_id;
        active_rival_.ai_skill = 0.90f;
        active_rival_car_ = *custom_opp;
        rules.opponent_chute = carries_chute(active_rival_car_);
    }
    nemesis_active_ = rival != nullptr && !test && !save.nemesis_rival_id.empty() && save.nemesis_rival_id == rival->id;
    legend_bonus_paid_ = 0;
    rival_post_quote_.clear();
    faceoff_quote_.clear();
    faceoff_sec_ = 0.0f;
    if (rival != nullptr && !test) {
        faceoff_sec_ = 1.55f;
        if (nemesis_active_) {
            faceoff_quote_ = "\"Voltaste para apanhar outra vez? Hoje vale o dobro!\"";
        } else {
            static constexpr const char* kQuotes[] = {
                "\"Espero que tenhas aquecido bem esses pneus.\"",
                "\"400 metros chegam para te deixar no espelho.\"",
                "\"Bonito carro... pena ir ficar para trás no verde.\"",
                "\"Não falhes a segunda mudança, senão nem me vês.\"",
                "\"Vamos ver se esses cavalos existem mesmo no asfalto.\"",
                "\"Prepara-te: o meu arranque não perdoa.\""
            };
            size_t h = 0;
            for (char c : rival->id) h = h * 31u + static_cast<size_t>(static_cast<unsigned char>(c));
            faceoff_quote_ = rival->is_boss ? "\"Chegaste ao topo, mas a coroa continua a ser minha.\"" : kQuotes[(h + static_cast<size_t>(save.total_wins + save.total_losses)) % std::size(kQuotes)];
        }
    }
    reward_summary_ = RaceRewardSummary{};
    race_paused_ = false;
    ResetTrace();
    end_tapped_ = false;
    particles.Clear();
    const float skill = rival != nullptr ? std::min(0.99f, rival->ai_skill + (nemesis_active_ ? 0.04f : 0.0f)) : (has_custom ? 0.90f : 0.8f);
    const OwnedCar* opp_ptr = (rival != nullptr || has_custom) ? &active_rival_car_ : nullptr;
    race_session.Initialize(db, race_car_, opp_ptr, skill, distance_m, rules);
    screen_ = AppScreen::RACE_ACTIVE;
}

void UiScreens::RestartRun(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles) {
    particles.Clear();
    ResetTrace();
    const bool keep_opp = race_session.HasOpponent() && !active_race_is_career_ && !active_race_is_bracket_ && !active_race_is_challenge_ && race_event_ == RaceEvent::NONE;
    if (!keep_opp) {
        if (const GhostRun* g = use_ghost_ && GhostRace(race_session) ? FindGhost(race_car_.uid, race_session.TargetDistanceM()) : nullptr) {
            race_ghost_ = *g;
            race_ghost_on_ = true;
        }
    }
    reward_summary_ = RaceRewardSummary{};
    if (const OwnedCar* now = GetActiveCar(save); !test_drive_ && now != nullptr && now->uid == race_car_.uid) {
        race_car_.best_quarter_sec = now->best_quarter_sec;
        race_car_.best_half_sec = now->best_half_sec;
        race_car_.best_mile_sec = now->best_mile_sec;
        race_car_.best_two_mile_sec = now->best_two_mile_sec;
    }
    if (!test_drive_) save.money = std::max<int64_t>(0, save.money - db.FuelOf(race_car_).run_price);
    RaceRules rules = race_session.Rules();
    rules.traction_help = save.traction_help;
    rules.manual_staging = save.settings.manual_staging && !rules.coached;
    race_session.Initialize(db, race_car_, keep_opp ? &active_rival_car_ : nullptr, keep_opp ? 0.90f : 0.8f, rules.endless ? kEndlessM : race_session.TargetDistanceM(), rules);
}

// Two cars standing on the strip where they will race. The second one may not be there yet
void UiScreens::DrawCarsOnStrip(const GameDatabase& db, CarRenderer& car_renderer, const RaceConditions& conditions, const Rectangle& view, const OwnedCar& mine, const OwnedCar* theirs, bool settled) const {
    TrackRenderer::DrawPostcard(car_renderer, conditions, view, settled);
    DrawRectangleGradientV(static_cast<int>(view.x), static_cast<int>(view.y), static_cast<int>(view.width), 52, Color{6, 9, 15, 236}, Color{6, 9, 15, 196});
    DrawRectangleGradientV(static_cast<int>(view.x), static_cast<int>(view.y) + 52, static_cast<int>(view.width), 34, Color{6, 9, 15, 196}, Color{6, 9, 15, 0});
    const float half = view.width * 0.5f;
    auto show = [&](const OwnedCar& c, float x) {
        const CarDef* const def = db.FindCar(c.car_id);
        CarRenderPose pose;
        const float len = def != nullptr ? def->visual.length_m : 4.4f;
        pose.px_per_meter = std::min(view.height * 0.4f, (half - 52.0f) / len);
        pose.rear_bumper_screen_x = x + (half - 24.0f - len * pose.px_per_meter) * 0.5f;
        pose.ground_screen_y = view.y + view.height - 14.0f;
        pose.beam = false;
        car_renderer.DrawCar(db, c, pose);
    };
    show(mine, view.x + 12.0f);
    if (theirs != nullptr) show(*theirs, view.x + half + 12.0f);
}

// What each car has, side by side: the longer bar wins the row. The times come from forecast_
void UiScreens::DrawCarsTable(const GameDatabase& db, const Rectangle& table, const RaceConditions& conditions, const OwnedCar& mine_car, const OwnedCar& their_car) const {
    const CarDef* const my_def = db.FindCar(mine_car.car_id);
    const CarDef* const r_def = db.FindCar(their_car.car_id);
    const ComputedCarStats my_stats = db.ComputeCarStats(mine_car);
    const ComputedCarStats r_stats = db.ComputeCarStats(their_car);
    look::Box(table);
    const float mid = table.x + table.width * 0.5f;
    float y = table.y + 6.0f;
    int row = 0;
    auto compare = [&](const char* label, float mine, float theirs, const char* my_text, const char* their_text, bool less_is_better) {
        const std::string a = my_text;
        const std::string b = their_text;
        const float good_mine = less_is_better ? theirs : mine;
        const float good_theirs = less_is_better ? mine : theirs;
        const float top = std::max(1.0e-4f, std::max(good_mine, good_theirs));
        const bool tie = std::abs(good_mine - good_theirs) < top * 0.015f;
        const bool i_win = !tie && good_mine > good_theirs;
        const Color rest{150, 160, 182, 255};
        if (++row % 2 == 0) DrawRectangleRec(Rectangle{table.x + 8.0f, y, table.width - 16.0f, 30.0f}, Color{255, 255, 255, 9});
        DrawTextCentered(label, mid, y + 7.0f, 16, 156.0f, Color{206, 218, 240, 255});
        const float room = table.width * 0.5f - 224.0f;
        // Differences count from half of the best value, otherwise every bar would look the same
        auto part = [&](float v) { return std::clamp((v / top - 0.45f) / 0.55f, 0.06f, 1.0f); };
        const bool a_good = tie || i_win, b_good = tie || !i_win;
        DrawMeter(Rectangle{mid - 90.0f - room, y + 8.0f, room, 14.0f}, part(good_mine), kMine, true, !a_good);
        DrawMeter(Rectangle{mid + 90.0f, y + 8.0f, room, 14.0f}, part(good_theirs), kTheirs, false, !b_good);
        DrawTextFit(a, mid - 104.0f - room - static_cast<float>(MeasureText(a.c_str(), 20)), y + 5.0f, 20, 122.0f, a_good ? RAYWHITE : rest);
        DrawTextFit(b, mid + 104.0f + room, y + 5.0f, 20, 118.0f, b_good ? RAYWHITE : rest);
        y += 30.0f;
    };
    auto grip_today = [&](const ComputedCarStats& st) { return st.base_tire_grip * (1.0f + st.diff_gain) * conditions.WeatherGrip(st.wet_grip) * conditions.SurfaceGrip(); };
    const std::string my_power = TextFormat("%.0f CV", my_stats.peak_hp);
    const std::string my_weight = TextFormat("%.0f kg", my_stats.total_weight_kg);
    const float my_ratio = my_stats.peak_hp / my_stats.total_weight_kg * 1000.0f;
    const float r_ratio = r_stats.peak_hp / r_stats.total_weight_kg * 1000.0f;
    const std::string my_ratio_text = TextFormat("%.0f CV/t", my_ratio);
    const std::string my_torque = TextFormat("%.0f Nm", my_stats.peak_torque_nm);
    const std::string my_grip = TextFormat("%.2f %s", grip_today(my_stats), my_def != nullptr ? mine_car.Drive(*my_def).c_str() : "");
    compare("Potência", my_stats.peak_hp, r_stats.peak_hp, my_power.c_str(), TextFormat("%.0f CV", r_stats.peak_hp), false);
    compare("Peso", my_stats.total_weight_kg, r_stats.total_weight_kg, my_weight.c_str(), TextFormat("%.0f kg", r_stats.total_weight_kg), true);
    compare("Potência por tonelada", my_ratio, r_ratio, my_ratio_text.c_str(), TextFormat("%.0f CV/t", r_ratio), false);
    compare("Binário", my_stats.peak_torque_nm, r_stats.peak_torque_nm, my_torque.c_str(), TextFormat("%.0f Nm", r_stats.peak_torque_nm), false);
    compare("Aderência e tração", grip_today(my_stats), grip_today(r_stats), my_grip.c_str(), TextFormat("%.2f %s", grip_today(r_stats), r_def != nullptr ? their_car.Drive(*r_def).c_str() : ""), false);
    if (forecast_.wait > 0.0f || forecast_.theirs <= 0.0f) {
        DrawTextCentered("A calcular os tempos...", mid, y + 9.0f, 16, 400.0f, Color{170, 184, 210, 255});
    } else {
        const std::string mine = forecast_.mine > 0.0f ? TextFormat("%.2f s", forecast_.mine) : "não acaba";
        const std::string theirs = forecast_.theirs < 900.0f ? TextFormat("%.2f s", forecast_.theirs) : "não acaba";
        const float gap = forecast_.mine > 0.0f ? forecast_.theirs - forecast_.mine : -99.0f;
        const char* const verdict = gap > 0.45f ? "ÉS O FAVORITO" : (gap > -0.30f ? "EQUILIBRADA" : (gap > -1.2f ? "VAI SER DIFÍCIL" : "FALTA CARRO"));
        const Color vc = gap > 0.45f ? kMine : (gap > -0.30f ? Color{255, 208, 84, 255} : kTheirs);
        const Rectangle plate{mid - 104.0f, y + 2.0f, 208.0f, 28.0f};
        look::Glow(plate, vc, 0.8f, 6.0f);
        look::Box(plate, look::Mix(Color{16, 20, 28, 250}, vc, 0.16f), vc, 1.6f, 6.0f);
        look::Chevrons(plate.x - 12.0f, plate.y + 3.0f, 22.0f, 3, look::kGold, false);
        look::Chevrons(plate.x + plate.width + 12.0f, plate.y + 3.0f, 22.0f, 3, look::kGold);
        DrawTextCentered(verdict, mid, y + 7.0f, 18, 196.0f, vc.r > 240 && vc.g > 200 ? vc : look::Mix(vc, look::kGold, 0.35f));
        DrawTextFit("Tempo previsto", table.x + 18.0f, y + 9.0f, 15, 120.0f, Color{170, 184, 210, 255});
        DrawTextFit(mine, mid - 160.0f - static_cast<float>(MeasureText(mine.c_str(), 22)), y + 6.0f, 22, 120.0f, RAYWHITE);
        DrawTextFit(theirs, mid + 160.0f, y + 6.0f, 22, 120.0f, RAYWHITE);
    }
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
        DrawSteps(Rectangle{r.x + 16.0f, r.y + 32.0f, r.width - 32.0f, 4.0f}, won, static_cast<int>(cd.tiers.size()), Color{255, 206, 72, 255});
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
        const bool chosen = want_tier == t;
        const Rectangle tab{r.x, r.y, tw + 1.0f, r.height};
        const bool over = CheckCollisionPointRec(GetMousePosition(), r);
        const Color ink = chosen && cls.empty() ? look::kIce : look::Readable(ac);
        if (over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) want_tier = t;
        look::ArrowTab(tab, chosen ? look::Mix(Color{16, 24, 38, 250}, ac, 0.55f) : over ? Color{36, 45, 64, 250} : Color{23, 29, 42, 244}, chosen ? ink : look::kEdge, chosen ? 2.2f : 1.3f);
        if (chosen) look::ArrowTab(Rectangle{tab.x - 2.0f, tab.y - 2.0f, tab.width + 4.0f, tab.height + 4.0f}, BLANK, look::Faint(ink, 0.30f), 3.0f);
        const std::string label = cls.empty() ? TextFormat("Tier %d", t + 1) : TextFormat("%d  classe %s", t + 1, cls.c_str());
        DrawTextCentered(label, tab.x + tab.width * 0.5f + 2.0f, r.y + 7.0f, 16, tab.width - 34.0f, chosen ? RAYWHITE : open ? Color{206, 218, 240, 255} : Color{108, 120, 146, 255});
        if (!cls.empty()) DrawRectangleRounded(Rectangle{r.x + 15.0f, r.y + 8.0f, 5.0f, r.height - 16.0f}, 1.0f, 3, Color{k.r, k.g, k.b, 255});
        if (done) DrawRectangleRounded(Rectangle{r.x + 18.0f, r.y + r.height - 5.0f, r.width - 36.0f, 3.0f}, 1.0f, 3, look::kGood);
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
    const ComputedCarStats my_stats = db.ComputeCarStats(*player_car);
    const CarDef* r_def = db.FindCar(rival_car.car_id);
    const CarDef* my_def = db.FindCar(player_car->car_id);
    const bool already_beaten = save.defeated_rivals.count(rival.id) > 0;
    const int prize = already_beaten ? rival.cash_reward / 2 : rival.cash_reward;
    const int my_index = IndexOf(db, *player_car);
    const CarClass tier_class = ClassFromName(tier.class_name);
    const bool right_class = tier.class_name.empty() || InClass(my_index, tier_class);
    const bool rival_open = tier_open && (!rival.is_boss || boss_ready);
    const bool can_race = rival_open && right_class;

    // ---- The rivals of the tier, down the left side ----------------------------------------------------------------
    const Rectangle list{20.0f, 146.0f, 382.0f, 566.0f};
    look::Box(list);
    DrawTextFit(tier.name, list.x + 16.0f, list.y + 9.0f, 20, list.width - 76.0f, RAYWHITE);
    look::DrawSign(look::Sign::FLAG, Vector2{list.x + list.width - 32.0f, list.y + 29.0f}, 40.0f, Color{206, 218, 240, 255});
    const bool boss_down = save.defeated_rivals.count(tier.rivals.back().id) > 0;
    const std::string progress = boss_down ? std::string("Tier vencido") : boss_ready ? std::string("O boss está à tua espera") : std::string(TextFormat("Vence %d para chegares ao boss (tens %d)", career.boss_after, beaten_here));
    DrawTextFit(progress, list.x + 16.0f, list.y + 34.0f, 15, list.width - 76.0f, boss_ready ? Color{96, 240, 134, 255} : Color{170, 184, 210, 255});
    const float rh = (list.height - 64.0f) / static_cast<float>(rivals);
    for (int i = 0; i < rivals; ++i) {
        const RivalDef& rv = tier.rivals[static_cast<size_t>(i)];
        const bool beaten = save.defeated_rivals.count(rv.id) > 0;
        const bool locked = !tier_open || (rv.is_boss && !boss_ready);
        const CarDef* rc = db.FindCar(rv.car_id);
        const Rectangle b{list.x + 10.0f, list.y + 58.0f + rh * static_cast<float>(i), list.width - 20.0f, rh - 4.0f};
        const bool sel = career_rival_idx_ == i;
        const bool hover = CheckCollisionPointRec(GetMousePosition(), b);
        const Color ac = rv.is_boss ? look::kBad : (beaten ? look::kGood : Color{84, 156, 240, 255});
        const float dim = locked ? 0.62f : 1.0f;
        const Color light = rv.is_boss ? look::kBad : look::kIce;
        if (sel) look::Glow(b, light, 1.0f);
        look::Box(b, sel ? look::Mix(Color{18, 25, 38, 252}, light, 0.20f) : rv.is_boss ? Color{58, 24, 32, 246} : hover ? Color{34, 43, 62, 250} : Color{25, 32, 46, 246}, sel ? light : look::Faint(rv.is_boss ? look::kBad : look::kEdge, 0.8f), sel ? 2.0f : 1.2f);
        if (rv.is_boss) look::Stripes(Rectangle{b.x + 3.0f, b.y + 2.0f, b.width - 6.0f, b.height - 4.0f}, Color{255, 90, 84, 20});
        const Vector2 seat{b.x + 27.0f, b.y + b.height * 0.5f};
        if (rv.is_boss && locked) {
            look::DrawSign(look::Sign::LOCK, seat, 24.0f, look::kBad);
        } else {
            const char* const place = rv.is_boss ? "B" : TextFormat("%d", i + 1);
            DrawCircleV(seat, 13.0f, Color{14, 19, 30, 255});
            DrawRing(seat, 11.6f, 13.4f, 0.0f, 360.0f, 28, look::Faint(sel ? light : ac, dim));
            DrawText(place, static_cast<int>(seat.x - static_cast<float>(MeasureText(place, 16)) * 0.5f), static_cast<int>(seat.y - 8.0f), 16, look::Faint(RAYWHITE, dim));
        }
        const std::string money = FormatMoney(beaten ? rv.cash_reward / 2 : rv.cash_reward);
        const char* const tag = beaten ? "Vencido" : (locked ? "Fechado" : "");
        const float right = b.x + b.width - 12.0f;
        float room = 200.0f;
        if (sel && !locked) {
            // Between two arrows: this is the one in front of you
            const float w = 92.0f, x = right - static_cast<float>(MeasureText(money.c_str(), 17)) - w - 16.0f, cy = b.y + b.height * 0.5f;
            look::Box(Rectangle{x, cy - 11.0f, w, 22.0f}, Color{12, 40, 58, 235}, light, 1.3f, 5.0f);
            DrawTextCentered("EM CONFRONTO", x + w * 0.5f, cy - 6.5f, 13, w - 10.0f, Color{220, 246, 255, 255});
            room = x - b.x - 60.0f;
        }
        DrawTextFit(rv.name, b.x + 50.0f, b.y + 5.0f, 18, room, look::Faint(Color{245, 247, 252, 255}, dim));
        DrawTextFit(rc ? rc->name : std::string(), b.x + 50.0f, b.y + 26.0f, 14, std::min(210.0f, room + 10.0f), look::Faint(look::kSoft, dim));
        DrawText(money.c_str(), static_cast<int>(right) - MeasureText(money.c_str(), 17), static_cast<int>(b.y + 5.0f), 17, rv.is_boss && locked ? look::kBad : look::Faint(look::kGood, dim));
        DrawText(tag, static_cast<int>(right) - MeasureText(tag, 14), static_cast<int>(b.y + 26.0f), 14, beaten ? look::kGold : Color{160, 170, 190, 200});
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            career_rival_idx_ = i;
            audio.TriggerUiClick();
        }
    }

    // ---- Both cars on the strip where they will race ---------------------------------------------------------------
    const Rectangle card{412.0f, 146.0f, 848.0f, 566.0f};
    const Rectangle view{card.x, card.y, card.width, 206.0f};
    DrawCarsOnStrip(db, car_renderer, conditions, view, *player_car, &rival_car, forecast_.rival_id == rival.id && forecast_.wait <= 0.0f);
    DrawTextFit("TU", view.x + 18.0f, view.y + 8.0f, 20, 60.0f, kMine);
    look::DisplayFit(my_def != nullptr ? my_def->name : std::string(), view.x + 52.0f, view.y + 8.0f, 21, 350.0f, RAYWHITE, 13, true);
    look::DisplayFit(rival.name + ", " + rival.title, view.x + 446.0f, view.y + 6.0f, 22, 390.0f, rival.is_boss ? look::kVolt : look::kCrimson, 13, true);
    DrawTextFit(r_def != nullptr ? r_def->name : std::string(), view.x + 446.0f, view.y + 32.0f, 15, 390.0f, Color{216, 220, 232, 255});
    // Kinetic Street skewed VS crest (Acid Volt Lime + Magenta shadow)
    const Rectangle vs_crest{view.x + view.width * 0.5f - 26.0f, view.y + view.height * 0.5f - 17.0f, 52.0f, 34.0f};
    look::SkewBlade(vs_crest, 10.0f, look::kVolt, BLANK, 0.0f, look::kCrimson);
    look::DisplayCentered("VS", vs_crest.x + vs_crest.width * 0.5f, vs_crest.y + 5.0f, 23, 38.0f, look::kInk, false);
    DrawClassBadge(my_index, view.x + 18.0f, view.y + 35.0f, 25.0f);
    if (!tier.class_name.empty()) {
        const std::string rule = right_class ? std::string("Está na classe certa") : my_index > ClassLimit(tier_class) ? std::string(TextFormat("Passa o limite da classe %s, que é %d", tier.class_name.c_str(), ClassLimit(tier_class)))
                                                                                                                       : std::string(TextFormat("Falta-lhe índice: a classe %s começa em %d", tier.class_name.c_str(), ClassFloor(tier_class)));
        DrawTextFit(rule, view.x + 96.0f, view.y + 40.0f, 15, 316.0f, right_class ? look::kVolt : look::kCrimson);
    }
    DrawClassBadge(IndexOf(db, db.BuildRivalOwnedCar(rival)), view.x + 446.0f, view.y + 54.0f, 25.0f);
    DrawRectangleLinesEx(view, 1.6f, career_pink_slips_ ? look::kCrimson : Color{255, 255, 255, 110});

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
    DrawCarsTable(db, table, conditions, *player_car, rival_car);

    DrawConditions(conditions, Rectangle{card.x, table.y + table.height + 6.0f, card.width, 50.0f});

    // ---- Stakes ----------------------------------------------------------------------------------------------------
    const float y = table.y + table.height + 62.0f;
    if (DrawSignButton(Rectangle{card.x, y, 420.0f, 38.0f}, look::Sign::COINS, TextFormat("Dinheiro: perdes %s / ganhas %s", FormatMoney(rival.cash_bet).c_str(), FormatMoney(prize).c_str()), !career_pink_slips_,
                              Color{38, 155, 85, 255})) {
        career_pink_slips_ = false;
        audio.TriggerUiClick();
    }
    if (DrawSignButton(Rectangle{card.x + 428.0f, y, 420.0f, 38.0f}, look::Sign::KEY, in.using_gamepad ? "[X] Pink slips: quem perder fica sem o carro" : "Pink slips: quem perder fica sem o carro", career_pink_slips_,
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

    if (in.confirm || start_clicked) {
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
        RaceRules rules;
        rules.conditions = conditions;
        rules.traction_help = save.traction_help;
        StartRun(db, save, race_session, particles, *player_car, &rival, career.distance_m, false, rules);
    }
}

namespace {

struct Difference {
    std::string what;
    std::string then;
    std::string now;
};

// What the car of the ghost had that this one does not, the parts first and then how it was set up
std::vector<Difference> Compare(const GameDatabase& db, const OwnedCar& then, const OwnedCar& now) {
    std::vector<Difference> out;
    const CarDef* def = db.FindCar(now.car_id);
    if (def == nullptr) return out;
    const auto part = [&](const char* what, const std::string& a, const std::string& b) {
        if (a != b) out.push_back({what, a, b});
    };
    const auto named = [](const auto* p) { return p != nullptr ? p->name : std::string("-"); };
    part("Motor", named(db.FindEngine(then.engine_id)), named(db.FindEngine(now.engine_id)));
    part("Tração", then.Drive(*def), now.Drive(*def));
    part("Caixa", named(db.FindGearbox(then.gearbox_id)), named(db.FindGearbox(now.gearbox_id)));
    part("Turbo", named(db.FindForcedInduction(then.fi_id)), named(db.FindForcedInduction(now.fi_id)));
    part("Nitro", named(db.FindNitrous(then.nos_id)), named(db.FindNitrous(now.nos_id)));
    for (const MechSlot& slot : kMechSlots) part(slot.label, named(db.FindMechPart(then.*slot.car)), named(db.FindMechPart(now.*slot.car)));

    const CarTuning& a = then.tuning;
    const CarTuning& b = now.tuning;
    const auto number = [&](const char* what, float x, float y, const char* fmt) { part(what, TextFormat(fmt, x), TextFormat(fmt, y)); };
    const TuningLimits lim = TuningLimits::Of(db, now);
    if (lim.stall_max > 0.0f) number("Launch control (conversor)", a.stall_rpm, b.stall_rpm, "%.0f RPM");
    else number("Launch control", a.launch_control_rpm, b.launch_control_rpm, "%.0f RPM");
    number("Diferencial final", a.final_drive, b.final_drive, "%.2f");
    const auto gears = [](const CarTuning& t) {
        std::string s;
        for (float r : t.gear_ratios) s += (s.empty() ? "" : " ") + std::string(TextFormat("%.2f", r));
        return s;
    };
    part("Relações da caixa", gears(a), gears(b));
    number("Pressão do turbo", a.boost_target_bar, b.boost_target_bar, "%.2f bar");
    part("Combustível", db.FuelOf(then).name, db.FuelOf(now).name);
    number("Avanço da ignição", a.ignition_deg, b.ignition_deg, "%+.1f graus");
    number("Mistura (lambda)", a.lambda, b.lambda, "%.2f");
    number("Anti-lag", static_cast<float>(a.antilag), static_cast<float>(b.antilag), "%.0f");
    number("Ponto do VTEC", a.vtec_rpm, b.vtec_rpm, "%.0f RPM");
    number("Pressão dos pneus", a.tire_pressure_psi, b.tire_pressure_psi, "%.1f PSI");
    number("Dureza das molas", a.suspension_stiffness, b.suspension_stiffness, "%.2f");
    number("Altura", a.ride_height_offset_mm, b.ride_height_offset_mm, "%+.0f mm");
    number("Amortecedores da frente", a.damper_front, b.damper_front, "%.2f");
    number("Amortecedores de trás", a.damper_rear, b.damper_rear, "%.2f");
    number("Aperto do diferencial", a.diff_lock, b.diff_lock, "%.2f");
    return out;
}

}  // namespace

void UiScreens::DrawGhostCar(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, OwnedCar& car, const GhostRun& ghost, const InputState& in, EngineAudioSynth& audio, int sw, int sh) {
    const std::vector<Difference> all = Compare(db, ghost.car, car);
    const OwnedCar same = WithSetup(car, ghost.car, false);
    const auto missing = CollectCartItems(db, car, same);
    int price = 0;
    for (const auto& it : missing) price += it.price;

    g_pad_menu.Begin(in, 1, 0);
    DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 8, 14, 195});
    const Rectangle md{sw * 0.5f - 450.0f, 56.0f, 900.0f, 608.0f};
    look::Box(md, Color{15, 20, 30, 252}, Color{80, 155, 245, 245}, 2.0f);
    DrawTextCentered(TextFormat("O FANTASMA DE %.3f s", ghost.et_sec), md.x + 450.0f, md.y + 18.0f, 24, 840.0f, Color{250, 210, 60, 255});
    DrawTextCentered(all.empty() ? "O teu carro está exatamente como estava nessa corrida." : "O que mudou no carro desde essa corrida:", md.x + 450.0f, md.y + 52.0f, 18, 840.0f, Color{190, 204, 228, 255});
    if (!all.empty()) {
        DrawText("Fantasma", static_cast<int>(md.x + 300.0f), static_cast<int>(md.y + 84.0f), 16, Color{160, 210, 255, 255});
        DrawText("Agora", static_cast<int>(md.x + 600.0f), static_cast<int>(md.y + 84.0f), 16, Color{160, 176, 206, 255});
    }
    constexpr int kRows = 14;
    const int count = static_cast<int>(all.size());
    for (int i = 0; i < std::min(count, kRows); ++i) {
        const Difference& d = all[static_cast<size_t>(i)];
        const Rectangle r{md.x + 24.0f, md.y + 106.0f + static_cast<float>(i) * 29.0f, md.width - 48.0f, 27.0f};
        DrawRectangleRec(r, i % 2 == 0 ? Color{24, 31, 46, 240} : Color{19, 25, 38, 240});
        DrawTextFit(d.what, r.x + 12.0f, r.y + 6.0f, 16, 252.0f, RAYWHITE);
        DrawTextFit(d.then, md.x + 300.0f, r.y + 6.0f, 16, 288.0f, Color{160, 210, 255, 255});
        DrawTextFit(d.now, md.x + 600.0f, r.y + 6.0f, 16, 268.0f, Color{198, 210, 232, 255});
    }
    if (count > kRows) DrawText(TextFormat("... e mais %d", count - kRows), static_cast<int>(md.x + 36.0f), static_cast<int>(md.y + 516.0f), 16, Color{170, 184, 210, 255});

    const float by = md.y + md.height - 66.0f;
    const bool back = DrawInteractiveButton(Rectangle{md.x + 24.0f, by, 260.0f, 48.0f}, in.using_gamepad ? "[B] Voltar" : "Voltar", false, Color{62, 76, 102, 255});
    const std::string label = price > 0 ? "Montar como o fantasma: " + FormatMoney(price) : std::string("Montar como o fantasma");
    const bool fit = !all.empty() && DrawInteractiveButton(Rectangle{md.x + 300.0f, by, 576.0f, 48.0f}, label.c_str(), true, save.money >= price ? Color{38, 155, 85, 255} : Color{110, 50, 50, 255});
    g_pad_menu.End();
    if (back || in.cancel) {
        show_ghost_car_ = false;
        audio.TriggerUiClick();
    } else if (fit && save.money < price) {
        ShowToast("Faltam " + FormatMoney(price - save.money) + " para as peças que já não tens.", Color{255, 80, 80, 255});
    } else if (fit) {
        OwnedCar done = same;
        for (const auto& it : missing) {
            if (!it.unlock_key.empty()) done.unlocked_items.insert(it.unlock_key);
        }
        save.money -= price;
        car = done;
        draft_car_uid_ = -1;
        save_mgr.Save(save);
        show_ghost_car_ = false;
        audio.TriggerBackfire(0.8f);
        ShowToast("O carro ficou como estava na corrida do fantasma.");
    }
}

void UiScreens::HandleFreeRunSetup(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& real_in,
                                   EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                   DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    OwnedCar* player_car = GetActiveCar(save);
    if (player_car == nullptr) return;
    const GhostRun* const ghost = FindGhost(player_car->uid, kDistances[free_run_dist_idx_].meters);
    if (free_bracket_ || ghost == nullptr) show_ghost_car_ = false;
    const bool window = show_ghost_car_;
    const InputState in = window ? real_in.WithoutMenu() : real_in;
    g_pointer_blocked = window;

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, "PISTA LIVRE", in.using_gamepad, sw);

    if (!window && (in.cancel || header_back_clicked_)) {
        header_back_clicked_ = false;
        free_day_ = 0;
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    if (free_bracket_) PrepareBracket(db, save, *player_car);
    // Optional 2nd car from player's own garage for head-to-head Free Run Duel!
    std::vector<const OwnedCar*> garage_rivals;
    const OwnedCar* garage_opp = nullptr;
    for (const OwnedCar& g : save.garage) {
        if (g.uid == player_car->uid) continue;
        garage_rivals.push_back(&g);
        if (g.uid == free_garage_rival_uid_) garage_opp = &g;
    }
    if (garage_opp == nullptr) free_garage_rival_uid_ = 0;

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
    } else if (!free_bracket_ && garage_opp != nullptr && free_run_dist_idx_ < kTimedDistances) {
        pose.px_per_meter = 98.0f;
        pose.ground_screen_y = 330.0f;
        car_renderer.DrawCarShowroom(db, *garage_opp, pose);
        pose.ground_screen_y = 610.0f;
        car_renderer.DrawCarShowroom(db, *player_car, pose);
        const CarDef* od = db.FindCar(garage_opp->car_id);
        const ComputedCarStats ost = db.ComputeCarStats(*garage_opp);
        const ComputedCarStats pst = db.ComputeCarStats(*player_car);
        DrawTextFit("RIVAL (TUA GARAGEM)  //  " + (!garage_opp->nickname.empty() ? garage_opp->nickname : (od ? od->name : std::string())), 40.0f, 84.0f, 18, 610.0f, look::kIce);
        DrawText(TextFormat("%.0f CV  |  %.0f kg", ost.peak_hp, ost.total_weight_kg), 40, 108, 15, look::kSoft);
        DrawTextFit(TextFormat("TU  //  %.0f CV  |  %.0f kg", pst.peak_hp, pst.total_weight_kg), 40.0f, 396.0f, 18, 610.0f, look::kVolt);
    } else {
        pose.px_per_meter = 114.0f;
        pose.ground_screen_y = sh * 0.68f;
        car_renderer.DrawCarShowroom(db, *player_car, pose);
    }

    const Rectangle panel{690.0f, 64.0f, 570.0f, 642.0f};
    look::Box(panel, Color{14, 18, 26, 240}, Color{65, 165, 245, 220}, 1.8f);
    bool want = free_bracket_;
    if (in.tab_prev || in.tab_next) want = !free_bracket_;
    if (DrawInteractiveButton(Rectangle{panel.x + 20.0f, panel.y + 16.0f, 260.0f, 42.0f}, "Treino", !free_bracket_, Color{38, 138, 235, 255})) want = false;
    if (DrawInteractiveButton(Rectangle{panel.x + 290.0f, panel.y + 16.0f, 260.0f, 42.0f}, "Corrida com handicap", free_bracket_, Color{206, 118, 28, 255})) want = true;
    if (want != free_bracket_) {
        free_bracket_ = want;
        audio.TriggerUiClick();
    }

    // The long ones are only for training, so there they go two by two
    const int lengths = free_bracket_ ? kRaceDistances : static_cast<int>(std::size(kDistances));
    if (free_run_dist_idx_ >= lengths) free_run_dist_idx_ = 0;
    if (in.nav_up) { free_run_dist_idx_ = (free_run_dist_idx_ + lengths - 1) % lengths; audio.TriggerUiClick(); }
    if (in.nav_down) { free_run_dist_idx_ = (free_run_dist_idx_ + 1) % lengths; audio.TriggerUiClick(); }
    const float records[kTimedDistances] = {player_car->best_quarter_sec, player_car->best_half_sec, player_car->best_mile_sec, player_car->best_two_mile_sec};
    const auto record = [&](int i) { return std::string(i >= kTimedDistances ? "até quereres sair" : records[i] > 0.0f ? TextFormat("recorde %.3f s", records[i]) : "sem recorde"); };
    for (int i = 0; i < lengths; ++i) {
        const bool last = i == kTimedDistances;
        const Rectangle b = free_bracket_ ? Rectangle{panel.x + 20.0f, panel.y + 72.0f + static_cast<float>(i) * 50.0f, 350.0f, 44.0f}
                                          : Rectangle{panel.x + 20.0f + (i % 2) * 270.0f, panel.y + 72.0f + static_cast<float>(i / 2) * 51.0f, last ? 530.0f : 260.0f, 46.0f};
        if (DrawInteractiveButton(b, free_bracket_ ? kDistances[i].label : "", free_run_dist_idx_ == i, Color{38, 138, 235, 255})) {
            free_run_dist_idx_ = i;
            audio.TriggerUiClick();
        }
        if (free_bracket_) {
            DrawTextFit(record(i), b.x + b.width + 16.0f, b.y + 14.0f, 16, 170.0f, Color{185, 200, 225, 255});
        } else {
            DrawTextCentered(last ? std::string(kDistances[i].label) + ", " + record(i) : std::string(kDistances[i].label), b.x + b.width * 0.5f, b.y + (last ? 15.0f : 7.0f), 16, b.width - 16.0f, RAYWHITE);
            if (!last) DrawTextCentered(record(i), b.x + b.width * 0.5f, b.y + 27.0f, 14, b.width - 16.0f, Color{198, 212, 236, 255});
        }
    }

    // Training is always on the same good strip, or on the one of the ghost, so that only the car makes the difference
    constexpr uint32_t kTrainingDay = 59;
    const bool ghost_strip = ghost != nullptr && use_ghost_ && !ghost->conditions.place.empty();
    const RaceConditions conditions = free_bracket_ ? bracket_.conditions : free_day_ != 0 ? db.RollConditions(free_day_) : ghost_strip ? ghost->conditions : db.RollConditions(kTrainingDay);
    DrawConditions(conditions, Rectangle{panel.x + 20.0f, panel.y + 230.0f, 530.0f, 54.0f});

    RaceRules rules;
    rules.conditions = conditions;
    rules.traction_help = save.traction_help;
    rules.endless = !free_bracket_ && free_run_dist_idx_ >= kTimedDistances;
    const FuelDef& fuel = db.FuelOf(*player_car);
    const std::string fuel_line = TextFormat("%s: %s por corrida", fuel.name.c_str(), FormatMoney(fuel.run_price).c_str());
    const Rectangle go_box{panel.x + 20.0f, panel.y + panel.height - 74.0f, 530.0f, 58.0f};

    if (!free_bracket_) {
        if (DrawInteractiveButton(Rectangle{panel.x + 20.0f, panel.y + 296.0f, 530.0f, 40.0f}, in.using_gamepad ? "[Y] Outra pista e outro dia" : "Outra pista e outro dia", false, Color{58, 92, 165, 255}) || in.y_pressed) {
            free_day_ = (free_day_ != 0 ? free_day_ : DayOf(save, "treino")) * 1664525u + 1013904223u;
            if (free_day_ == 0) free_day_ = 1;
            audio.TriggerUiClick();
        }
        if (rules.endless) {
            DrawTextWrapped("Para veres até onde o carro vai: marca o tempo aos 50, 100, 200, 300, 400, 500 e 600 km/h, e a velocidade máxima. Aqui nada parte. Quando quiseres, carregas em Terminar.",
                            Rectangle{panel.x + 24.0f, panel.y + 346.0f, 520.0f, 90.0f}, 17, Color{198, 212, 236, 255});
        } else if (!garage_rivals.empty()) {
            // Head-to-head Duel against any other car in your own Garage!
            const Rectangle gbox{panel.x + 20.0f, panel.y + 344.0f, 530.0f, 58.0f};
            DrawRectangleRec(gbox, garage_opp != nullptr ? Color{18, 34, 48, 248} : Color{20, 24, 34, 240});
            DrawRectangleLinesEx(gbox, 1.5f, garage_opp != nullptr ? look::kIce : Color{66, 78, 106, 220});
            DrawText("CORRER CONTRA A TUA GARAGEM (PISTA 2)", static_cast<int>(gbox.x + 12.0f), static_cast<int>(gbox.y + 7.0f), 12, look::kSoft);
            std::string opp_name = "Nenhum (Treino Solo / Fantasma)";
            if (garage_opp != nullptr) {
                const CarDef* od = db.FindCar(garage_opp->car_id);
                const ComputedCarStats ost = db.ComputeCarStats(*garage_opp);
                opp_name = (!garage_opp->nickname.empty() ? garage_opp->nickname : (od != nullptr ? od->name : std::string("Carro"))) +
                           std::string(TextFormat("  (%.0f CV)", ost.peak_hp));
            }
            DrawTextFit(opp_name, gbox.x + 12.0f, gbox.y + 27.0f, 17, gbox.width - 110.0f, garage_opp != nullptr ? look::kIce : RAYWHITE);
            int gstep = (in.nav_right ? 1 : 0) - (in.nav_left ? 1 : 0);
            if (DrawInteractiveButton(Rectangle{gbox.x + gbox.width - 88.0f, gbox.y + 12.0f, 36.0f, 34.0f}, "<", false)) gstep = -1;
            if (DrawInteractiveButton(Rectangle{gbox.x + gbox.width - 46.0f, gbox.y + 12.0f, 36.0f, 34.0f}, ">", false)) gstep = +1;
            if (gstep != 0) {
                const int total = static_cast<int>(garage_rivals.size()) + 1;  // 0 = none, 1..N = garage cars
                int idx = 0;
                if (free_garage_rival_uid_ != 0) {
                    for (size_t k = 0; k < garage_rivals.size(); ++k) {
                        if (garage_rivals[k]->uid == free_garage_rival_uid_) { idx = static_cast<int>(k) + 1; break; }
                    }
                }
                idx = (idx + gstep + total) % total;
                free_garage_rival_uid_ = idx == 0 ? 0 : garage_rivals[static_cast<size_t>(idx - 1)]->uid;
                garage_opp = idx == 0 ? nullptr : garage_rivals[static_cast<size_t>(idx - 1)];
                audio.TriggerUiClick();
            }
        } else {
            DrawTextWrapped("Sem rival nem apostas. O teu melhor tempo fica guardado como fantasma: corre contra ele na mesma pista e vê se a afinação ajudou.",
                            Rectangle{panel.x + 24.0f, panel.y + 346.0f, 520.0f, 66.0f}, 17, Color{198, 212, 236, 255});
        }
        DrawTextFit(fuel_line, panel.x + 24.0f, panel.y + 530.0f, 16, 520.0f, Color{250, 208, 84, 255});
        if (!rules.endless) {
            const std::string ghost_line = garage_opp != nullptr ? std::string("Fantasma: desligado (Duelo)")
                                         : (ghost == nullptr ? std::string("Fantasma: ainda não há")
                                                             : (use_ghost_ ? std::string(TextFormat("Fantasma: %.3f s", ghost->et_sec)) : std::string("Fantasma: desligado")));
            if (DrawInteractiveButton(Rectangle{panel.x + 20.0f, panel.y + 414.0f, 260.0f, 40.0f}, (std::string(in.using_gamepad ? "[X] " : "") + ghost_line).c_str(), garage_opp == nullptr && ghost != nullptr && use_ghost_, Color{58, 116, 190, 255}) || in.x_pressed) {
                use_ghost_ = !use_ghost_;
                audio.TriggerUiClick();
            }
            const bool compare = DrawInteractiveButton(Rectangle{panel.x + 290.0f, panel.y + 414.0f, 260.0f, 40.0f}, in.using_gamepad ? "[-] Ver o carro dele" : "Ver o carro dele", false, ghost != nullptr ? Color{58, 116, 190, 255} : Color{60, 64, 74, 255});
            if (ghost != nullptr) {
                const RaceConditions& at = ghost->conditions;
                const float grip = (at.SurfaceGrip() * at.WeatherGrip(0.86f) - 1.0f) * 100.0f;
                DrawTextFit(at.place.empty() ? std::string("Feito numa versão antiga, não se sabe em que pista") : "Feito em " + at.place + TextFormat(", aderência %+.0f%%", grip), panel.x + 24.0f, panel.y + 461.0f, 16, 520.0f, Color{160, 210, 255, 255});
                if (compare || in.minus_pressed) {
                    show_ghost_car_ = true;
                    audio.TriggerUiClick();
                }
            }
        }
        if (DrawInteractiveButton(Rectangle{panel.x + 20.0f, panel.y + 484.0f, 530.0f, 38.0f}, in.using_gamepad ? "[+] Corrida guiada" : "Corrida guiada", false, Color{58, 92, 165, 255}) || in.plus_pressed) {
            StartGuidedRun(db, save, race_session, particles);
            return;
        }
        const OwnedCar* duel_opp = (!rules.endless) ? garage_opp : nullptr;
        const bool go = DrawInteractiveButton(go_box, duel_opp != nullptr ? (in.using_gamepad ? "[A] Iniciar Duelo da Garagem" : "Iniciar Duelo da Garagem") : (in.using_gamepad ? "[A] Ir para a pista" : "Ir para a pista"), true, duel_opp != nullptr ? look::kIce : Color{36, 180, 92, 255});
        if (in.confirm || go) {
            race_ghost_on_ = duel_opp == nullptr && ghost != nullptr && use_ghost_;
            if (race_ghost_on_) race_ghost_ = *ghost;
            StartRun(db, save, race_session, particles, *player_car, nullptr, kDistances[free_run_dist_idx_].meters, false, rules, duel_opp);
        } else if (window) {
            g_pointer_blocked = false;
            DrawGhostCar(db, save, save_mgr, *player_car, *ghost, real_in, audio, sw, sh);
        }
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
    DrawRectangleRec(dial, Color{28, 35, 52, 250});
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
    if (in.confirm || go) {
        if (save.money < entry) {
            ShowToast("Não tens dinheiro para a inscrição.", Color{255, 80, 80, 255});
            return;
        }
        save.money -= entry;
        rules.player_dial_sec = bracket_.my_time;
        rules.opponent_dial_sec = bracket_.rival_time;
        StartRun(db, save, race_session, particles, *player_car, &bracket_.rival, kDistances[free_run_dist_idx_].meters, false, rules);
    }
}

int UiScreens::LastCareer(const GameDatabase& db, const PlayerSaveData& save) {
    for (size_t i = 0; i < db.Careers().size(); ++i) {
        if (db.Careers()[i].id == save.last_career) return static_cast<int>(i);
    }
    return 0;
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
        if (InClass(index, wanted) && index > best_index) {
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

void UiScreens::DrawSellWindow(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, int sw, int sh) {
    const OwnedCar& car = save.garage[static_cast<size_t>(garage_cursor_)];
    const CarDef* cdef = db.FindCar(car.car_id);
    const std::string name = cdef != nullptr ? cdef->name : std::string("Carro");
    int base = 0, parts = 0;
    const int total = ComputeCarResaleValue(db, car, base, parts);

    DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 8, 14, 185});
    const Rectangle md{sw * 0.5f - 290.0f, sh * 0.5f - 145.0f, 580.0f, 290.0f};
    look::Box(md, Color{15, 20, 30, 252}, Color{235, 165, 55, 245}, 2.0f);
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
        if (count == 0) DrawRectangleRec(r, Color{10, 13, 20, 170});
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
    const float tw = (list.width - 15.0f) / static_cast<float>(kTraits);
    for (int t = 0; t < kTraits; ++t) {
        const Rectangle r{list.x + 10.0f + tw * static_cast<float>(t), y, tw - 5.0f, 28.0f};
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
                             EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                             DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    // The wrecks that are being repaired come after the cars that can be used
    const int cars = static_cast<int>(save.garage.size());
    const int count = cars + static_cast<int>(save.workshop.size());
    if (cars == 0) {
        show_sell_modal_ = false;
        show_compare_modal_ = false;
        screen_ = AppScreen::DEALERSHIP;
        return;
    }
    const bool modal = show_sell_modal_ || show_compare_modal_;
    const bool selling = show_sell_modal_;
    const InputState in = modal ? raw_in.WithoutMenu() : raw_in;
    g_pointer_blocked = modal;
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawRectangleRec(Video::Across(54.0f, static_cast<float>(sh - 54)), Color{6, 9, 15, 120});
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
    if (in.tab_prev || in.subtab_prev) turn = -1;
    if (in.tab_next || in.subtab_next) turn = 1;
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
        const WorkshopCar* repair = at >= cars ? &save.workshop[static_cast<size_t>(at - cars)] : nullptr;
        const OwnedCar& car = repair != nullptr ? repair->car : save.garage[static_cast<size_t>(at)];
        const CarDef* cd = db.FindCar(car.car_id);
        if (cd == nullptr) continue;
        const Rectangle r{20.0f + static_cast<float>(i % kCols) * cw, 66.0f + static_cast<float>(i / kCols) * ch, cw - 10.0f, ch - 9.0f};
        const bool sel = at == garage_cursor_;
        const bool in_use = car.uid == save.active_car_uid;
        const bool hover = !selling && CheckCollisionPointRec(GetMousePosition(), r);
        const int index = IndexOf(db, car);
        const bool fits = !to_career || InClass(index, ClassFromName(garage_class_));
        DrawRectangleRec(r, sel ? Color{30, 62, 112, 250} : (hover ? Color{26, 34, 52, 248} : Color{14, 18, 28, 244}));
        DrawRectangleLinesEx(r, sel ? 2.6f : 1.2f, sel ? RAYWHITE : Color{66, 78, 106, 220});
        CarRenderPose mini;
        mini.px_per_meter = std::min(54.0f, 262.0f / cd->visual.length_m);
        mini.rear_bumper_screen_x = r.x + r.width * 0.5f - cd->visual.length_m * mini.px_per_meter * 0.5f;
        mini.ground_screen_y = r.y + 114.0f;
        mini.headlights_on = false;
        car_renderer.DrawCar(db, repair != nullptr ? WornCar(car, static_cast<float>(repair->races_left) / static_cast<float>(repair->races_total)) : car, mini);
        const ComputedCarStats st = db.ComputeCarStats(car);
        if (repair != nullptr) {
            const int done = repair->races_total - repair->races_left;
            DrawSteps(Rectangle{r.x + 14.0f, r.y + 174.0f, r.width - 28.0f, 5.0f}, done, repair->races_total, Color{92, 226, 134, 255});
            const char* const tag = "NA OFICINA";
            DrawText(tag, static_cast<int>(r.x + r.width - 14.0f) - MeasureText(tag, 16), static_cast<int>(r.y + 14.0f), 16, Color{250, 176, 84, 255});
        }
        DrawTextFit(car.nickname.empty() ? cd->name : car.nickname + ", " + cd->name, r.x + 14.0f, r.y + 126.0f, 19, r.width - 28.0f, RAYWHITE);
        DrawTextFit(repair != nullptr ? TextFormat("Pronto daqui a %d corrida%s", repair->races_left, repair->races_left == 1 ? "" : "s") : TextFormat("%.0f CV  |  %.0f kg  |  %s", st.peak_hp, st.total_weight_kg, car.Drive(*cd).c_str()), r.x + 14.0f, r.y + (repair != nullptr ? 150.0f : 153.0f), 15, r.width - (repair != nullptr ? 28.0f : 110.0f), Color{180, 196, 222, 255});
        const std::string best = repair != nullptr ? std::string() : in_use ? std::string("EM USO")
            : (car.best_quarter_sec > 0.0f
                ? (car.best_trap_kmh > 0.0f ? std::string(TextFormat("%.2fs | %.0f", car.best_quarter_sec, car.best_trap_kmh))
                                            : std::string(TextFormat("%.2f s", car.best_quarter_sec)))
                : std::string());
        DrawText(best.c_str(), static_cast<int>(r.x + r.width - 14.0f - MeasureText(best.c_str(), 15)), static_cast<int>(r.y + 153.0f), 15, in_use ? Color{250, 208, 84, 255} : Color{96, 240, 134, 255});
        if (!fits) DrawRectangleRec(r, Color{8, 10, 16, 150});
        DrawClassBadge(index, r.x + 10.0f, r.y + 9.0f, 24.0f);
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (sel) chosen = true;
            garage_cursor_ = at;
            audio.TriggerUiClick();
        }
    }

    const std::string info = pages > 1 ? TextFormat("%d/%d", page + 1, pages) : (cars == 1 ? "1 carro" : TextFormat("%d carros", cars));
    DrawText(info.c_str(), sw - 24 - MeasureText(info.c_str(), 17), 674, 17, Color{180, 196, 222, 255});
    if (garage_cursor_ >= cars) {
        // Nothing to do with it but wait: what it still needs
        const WorkshopCar& w = save.workshop[static_cast<size_t>(garage_cursor_ - cars)];
        std::string faults;
        for (const FaultDef& f : db.Faults()) {
            if (std::find(w.faults.begin(), w.faults.end(), f.id) != w.faults.end()) faults += (faults.empty() ? "" : "  |  ") + f.text;
        }
        DrawTextFit("Na oficina  |  " + faults, 450.0f, 663.0f, 17, 690.0f, Color{250, 176, 84, 255});
        DrawTextFit("Faz corridas com outro carro, de qualquer tipo, e ele vem ter à garagem.", 450.0f, 687.0f, 15, 690.0f, Color{190, 204, 228, 255});
        return;
    }
    const bool use = DrawInteractiveButton(Rectangle{416.0f, 660.0f, 250.0f, 46.0f}, in.using_gamepad ? "[A] Usar este carro" : "Usar este carro", true, Color{38, 155, 85, 255});
    if (cars >= 2) {
        if (DrawInteractiveButton(Rectangle{678.0f, 660.0f, 200.0f, 46.0f}, in.using_gamepad ? "[Y] Comparar" : "Comparar", false, Color{48, 108, 186, 255}) || in.y_pressed) {
            show_compare_modal_ = true;
            audio.TriggerUiClick();
            g_pointer_blocked = false;
            return;
        }
    }
    int base = 0, parts = 0;
    const int worth = ComputeCarResaleValue(db, save.garage[static_cast<size_t>(garage_cursor_)], base, parts);
    if (DrawInteractiveButton(Rectangle{890.0f, 660.0f, 240.0f, 46.0f}, ((in.using_gamepad ? "[+] Vender " : "Vender ") + FormatMoney(worth)).c_str(), false, Color{168, 56, 46, 255}) || in.plus_pressed) {
        show_sell_modal_ = true;
        audio.TriggerUiClick();
        g_pointer_blocked = false;
        return;
    }
    if (selling) {
        g_pointer_blocked = false;
        DrawSellWindow(db, save, save_mgr, raw_in, audio, sw, sh);
        return;
    }
    if (show_compare_modal_ && cars >= 2) {
        g_pointer_blocked = false;
        const OwnedCar* active_ptr = GetActiveCar(save);
        const OwnedCar& car_a = active_ptr != nullptr ? *active_ptr : save.garage[0];
        const OwnedCar* car_b_ptr = &save.garage[static_cast<size_t>(garage_cursor_)];
        if (car_b_ptr->uid == car_a.uid) {
            for (const OwnedCar& c : save.garage) {
                if (c.uid != car_a.uid) { car_b_ptr = &c; break; }
            }
        }
        const OwnedCar& car_b = *car_b_ptr;
        const CarDef* da = db.FindCar(car_a.car_id);
        const CarDef* db_def = db.FindCar(car_b.car_id);
        const ComputedCarStats sa = db.ComputeCarStats(car_a);
        const ComputedCarStats sb = db.ComputeCarStats(car_b);
        const VehicleSetup va = VehicleSetup::Build(db, car_a, sa);
        const VehicleSetup vb = VehicleSetup::Build(db, car_b, sb);

        DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 7, 13, 210});
        const Rectangle md{sw * 0.5f - 450.0f, 64.0f, 900.0f, 592.0f};
        look::Box(md, Color{12, 16, 25, 252}, look::kIce, 2.0f);
        DrawRibbon("COMPARADOR DA GARAGEM", md.x + 20.0f, md.y + 16.0f, 34.0f, look::kIce);

        auto draw_header_car = [&](const OwnedCar& oc, const CarDef* def, float rx, Color accent) {
            const Rectangle box{rx, md.y + 62.0f, 412.0f, 132.0f};
            DrawRectangleRec(box, Color{18, 23, 34, 240});
            DrawRectangleLinesEx(box, 1.5f, accent);
            if (def != nullptr) {
                CarRenderPose p;
                p.px_per_meter = std::min(56.0f, 340.0f / def->visual.length_m);
                p.rear_bumper_screen_x = box.x + (box.width - def->visual.length_m * p.px_per_meter) * 0.5f;
                p.ground_screen_y = box.y + 92.0f;
                p.headlights_on = false;
                car_renderer.DrawCar(db, oc, p);
            }
            DrawClassBadge(IndexOf(db, oc), box.x + 10.0f, box.y + 8.0f, 24.0f);
            const std::string nm = !oc.nickname.empty() ? oc.nickname : (def != nullptr ? def->name : std::string());
            DrawTextFit(nm, box.x + 12.0f, box.y + 104.0f, 17, box.width - 24.0f, RAYWHITE);
        };
        draw_header_car(car_a, da, md.x + 24.0f, look::kVolt);
        draw_header_car(car_b, db_def, md.x + md.width - 436.0f, look::kIce);
        look::DisplayCentered("VS", md.x + md.width * 0.5f, md.y + 114.0f, 24, 48.0f, look::kCrimson, true);

        auto cmp_row = [&](int idx, const char* label, const std::string& la, const std::string& lb, float a_val, float b_val, bool lower_better, bool valid_a = true, bool valid_b = true) {
            const float ry = md.y + 206.0f + static_cast<float>(idx) * 38.0f;
            DrawRectangleRec(Rectangle{md.x + 24.0f, ry, md.width - 48.0f, 32.0f}, (idx % 2 == 0) ? Color{18, 22, 32, 225} : Color{14, 18, 27, 225});
            const bool both = valid_a && valid_b && std::abs(a_val - b_val) > 0.005f;
            const bool a_wins = both && (lower_better ? a_val < b_val : a_val > b_val);
            const bool b_wins = both && (lower_better ? b_val < a_val : b_val > a_val);
            const Color ca = a_wins ? look::kGood : (b_wins ? Color{255, 118, 98, 255} : RAYWHITE);
            const Color cb = b_wins ? look::kGood : (a_wins ? Color{255, 118, 98, 255} : RAYWHITE);
            DrawTextFit(la, md.x + 40.0f, ry + 7.0f, 17, 280.0f, ca);
            DrawTextCentered(label, md.x + md.width * 0.5f, ry + 8.0f, 15, 220.0f, Color{178, 192, 220, 255});
            const int tw = MeasureText(lb.c_str(), 17);
            DrawText(lb.c_str(), static_cast<int>(md.x + md.width - 40.0f - tw), static_cast<int>(ry + 7.0f), 17, cb);
        };
        cmp_row(0, "POTÊNCIA", TextFormat("%.0f CV", sa.peak_hp), TextFormat("%.0f CV", sb.peak_hp), sa.peak_hp, sb.peak_hp, false);
        cmp_row(1, "BINÁRIO", TextFormat("%.0f Nm", sa.peak_torque_nm), TextFormat("%.0f Nm", sb.peak_torque_nm), sa.peak_torque_nm, sb.peak_torque_nm, false);
        cmp_row(2, "PESO", TextFormat("%.0f kg", sa.total_weight_kg), TextFormat("%.0f kg", sb.total_weight_kg), sa.total_weight_kg, sb.total_weight_kg, true);
        cmp_row(3, "EQUILÍBRIO", TextFormat("%.0f%% FR / %.0f%% TR", va.front_share * 100.0f, (1.0f - va.front_share) * 100.0f),
                TextFormat("%.0f%% FR / %.0f%% TR", vb.front_share * 100.0f, (1.0f - vb.front_share) * 100.0f), 0.0f, 0.0f, false, false, false);
        cmp_row(4, "DOWNFORCE @250", TextFormat("%+.0f kgf", va.DownforceKgAt250()), TextFormat("%+.0f kgf", vb.DownforceKgAt250()), va.DownforceKgAt250(), vb.DownforceKgAt250(), false);
        cmp_row(5, "0–100 KM/H", car_a.best_0_100_sec > 0.0f ? TextFormat("%.2f s", car_a.best_0_100_sec) : "--",
                car_b.best_0_100_sec > 0.0f ? TextFormat("%.2f s", car_b.best_0_100_sec) : "--", car_a.best_0_100_sec, car_b.best_0_100_sec, true, car_a.best_0_100_sec > 0.0f, car_b.best_0_100_sec > 0.0f);
        cmp_row(6, "1/4 MILHA", car_a.best_quarter_sec > 0.0f ? TextFormat("%.3f s", car_a.best_quarter_sec) : "--",
                car_b.best_quarter_sec > 0.0f ? TextFormat("%.3f s", car_b.best_quarter_sec) : "--", car_a.best_quarter_sec, car_b.best_quarter_sec, true, car_a.best_quarter_sec > 0.0f, car_b.best_quarter_sec > 0.0f);
        cmp_row(7, "VELOCIDADE MÁX.", car_a.best_trap_kmh > 0.0f ? TextFormat("%.0f km/h", car_a.best_trap_kmh) : "--",
                car_b.best_trap_kmh > 0.0f ? TextFormat("%.0f km/h", car_b.best_trap_kmh) : "--", car_a.best_trap_kmh, car_b.best_trap_kmh, false, car_a.best_trap_kmh > 0.0f, car_b.best_trap_kmh > 0.0f);

        const bool duel = DrawInteractiveButton(Rectangle{md.x + 24.0f, md.y + md.height - 62.0f, 440.0f, 44.0f},
                                                raw_in.using_gamepad ? "[A] CORRER CONTRA ESTE (1/4 MILHA)" : "CORRER CONTRA ESTE (1/4 MILHA)", true, look::kVolt);
        const bool close_cmp = DrawInteractiveButton(Rectangle{md.x + md.width - 244.0f, md.y + md.height - 62.0f, 220.0f, 44.0f},
                                                     raw_in.using_gamepad ? "[B] FECHAR" : "FECHAR", false, Color{72, 82, 108, 255});
        if (duel || raw_in.confirm) {
            show_compare_modal_ = false;
            RaceRules rules;
            rules.traction_help = save.traction_help;
            StartRun(db, save, race_session, particles, car_a, nullptr, kQuarterMileM, true, rules, &car_b);
            audio.TriggerBackfire(0.6f);
            return;
        }
        if (close_cmp || raw_in.cancel) {
            show_compare_modal_ = false;
            audio.TriggerUiClick();
        }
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

    DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{6, 9, 15, 150});
    const float after_title = DrawPageTitle("SETUPS GUARDADOS") + 18.0f;
    DrawTextFit("Carro atual: " + car_name, after_title, 18.0f, 19, static_cast<float>(sw) - after_title - 24.0f, Color{190, 204, 228, 255});

    if (!asking) {
        if (in.nav_up) { setup_cursor_ = (setup_cursor_ + rows - 1) % rows; audio.TriggerUiClick(); }
        if (in.nav_down) { setup_cursor_ = (setup_cursor_ + 1) % rows; audio.TriggerUiClick(); }
    }
    bool pressed = false;
    auto row_box = [&](int row, Rectangle r) {
        const bool sel = setup_cursor_ == row;
        const bool hover = !asking && CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRec(r, sel ? Color{30, 62, 112, 250} : (hover ? Color{26, 34, 52, 248} : Color{14, 18, 28, 244}));
        DrawRectangleLinesEx(r, sel ? 2.4f : 1.2f, sel ? RAYWHITE : Color{66, 78, 106, 220});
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
        DrawClassBadge(IndexOf(db, s.car), r.x + 230.0f, r.y + 9.0f, 26.0f);
        DrawTextFit(s.name, r.x + 322.0f, r.y + 11.0f, 22, r.width - 560.0f, ink);
        const EngineDef* e = db.FindEngine(s.car.engine_id);
        const ComputedCarStats st = db.ComputeCarStats(s.car);
        DrawTextFit(TextFormat("%s  |  %s  |  %.0f CV  |  %.0f kg", e != nullptr ? e->code.c_str() : "", s.car.Drive(*sd).c_str(), st.peak_hp, st.total_weight_kg), r.x + 230.0f, r.y + 41.0f, 16,
                    r.width - 460.0f, fits ? Color{190, 204, 228, 255} : Color{110, 120, 140, 255});
        DrawRatingsLine(db, s.car, r.x + 230.0f, r.y + 66.0f, 680.0f, !fits);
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
        g_pad_menu.Begin(in, 7, 0, true);
        DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 8, 14, 195});
        const Rectangle md{sw * 0.5f - 390.0f, 70.0f, 780.0f, 590.0f};
        look::Box(md, Color{15, 20, 30, 252}, Color{80, 155, 245, 245}, 2.0f);
        DrawTextCentered("APLICAR: " + s.name, md.x + 390.0f, md.y + 20.0f, 24, 500.0f, Color{250, 210, 60, 255});
        DrawClassBadge(IndexOf(db, *car), md.x + 22.0f, md.y + 18.0f, 28.0f);
        DrawClassBadge(IndexOf(db, s.car), md.x + md.width - 107.0f, md.y + 18.0f, 28.0f);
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
    slot_copy_ = save_mgr.HasCopy(save_mgr.Slot());
    show_saves_ = true;
}

void UiScreens::DrawSaves(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh) {
    constexpr int kSlots = SaveManager::kSlots;
    const bool pad = in.using_gamepad;
    const bool asking = slot_delete_ >= 0;
    g_pointer_blocked = asking;
    DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{6, 9, 15, 150});
    const float after_title = DrawPageTitle("JOGOS GUARDADOS") + 18.0f;
    DrawTextFit("Cada um tem os seus carros, dinheiro e carreiras. O jogo grava sozinho.", after_title, 19.0f, 17, static_cast<float>(sw) - after_title - 24.0f, Color{190, 204, 228, 255});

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
        DrawRectangleRec(r, sel ? Color{30, 62, 112, 250} : (hover ? Color{26, 34, 52, 248} : Color{14, 18, 28, 244}));
        DrawRectangleLinesEx(r, sel ? 2.4f : 1.2f, sel ? RAYWHITE : Color{66, 78, 106, 220});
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
    const bool copy_here = slot_copy_ && slot_cursor_ == save_mgr.Slot();
    const bool open = DrawInteractiveButton(Rectangle{140.0f, by, copy_here ? 220.0f : 330.0f, 54.0f}, (std::string(pad ? "[A] " : "") + (chosen.used ? "Jogar este" : "Começar jogo novo")).c_str(), true, Color{38, 155, 85, 255});
    const bool swap = copy_here && DrawInteractiveButton(Rectangle{370.0f, by, 230.0f, 54.0f}, pad ? "[+] Recuperar o anterior" : "Recuperar o anterior", false, Color{200, 112, 30, 255});
    const bool pass = DrawInteractiveButton(Rectangle{copy_here ? 610.0f : 480.0f, by, copy_here ? 220.0f : 290.0f, 54.0f}, pad ? "[X] Passar o jogo" : "Passar o jogo", false, Color{44, 118, 226, 255});
    const bool wipe = DrawInteractiveButton(Rectangle{copy_here ? 840.0f : 780.0f, by, copy_here ? 140.0f : 170.0f, 54.0f}, pad ? "[Y] Apagar" : "Apagar", false, chosen.used ? Color{176, 46, 50, 255} : Color{60, 64, 74, 255});
    const bool back = DrawInteractiveButton(Rectangle{copy_here ? 990.0f : 960.0f, by, copy_here ? 150.0f : 180.0f, 54.0f}, pad ? "[B] Voltar" : "Voltar", false, Color{62, 76, 102, 255});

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
        home_tab_ = 1;
        show_saves_ = false;
        screen_ = save.choosing_starter ? AppScreen::STARTER_SELECT : (save.garage.empty() ? AppScreen::DEALERSHIP : AppScreen::GARAGE_HUB);
        audio.TriggerBackfire(0.5f);
    };

    if (asking) {
        g_pointer_blocked = false;
        g_pad_menu.Begin(in, 6, 0);
        DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 8, 14, 190});
        const Rectangle md{sw * 0.5f - 310.0f, sh * 0.5f - 115.0f, 620.0f, 230.0f};
        look::Box(md, Color{15, 20, 30, 252}, Color{235, 72, 72, 245}, 2.0f);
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
    } else if (swap || (copy_here && in.plus_pressed)) {
        if (save_mgr.SwapWithCopy(db, save)) {
            ghosts_slot_ = -1;
            draft_car_uid_ = -1;
            career_rival_idx_ = -1;
            career_tier_idx_ = 0;
            OpenSaves(db, save, save_mgr);
            ShowToast("Voltou o jogo que aqui estava. O outro ficou na cópia.");
        } else {
            ShowToast("Não consegui ler a cópia. O teu jogo ficou como estava.", Color{255, 190, 90, 255});
        }
        audio.TriggerBackfire(0.4f);
    } else if (pass || in.x_pressed) {
        OpenSync(save, save_mgr);
        audio.TriggerUiClick();
    } else if ((wipe || in.y_pressed) && chosen.used) {
        slot_delete_ = slot_cursor_;
        audio.TriggerUiClick();
    } else if (back || in.cancel) {
        show_saves_ = false;
        audio.TriggerUiClick();
    }
}

}  // namespace drag
