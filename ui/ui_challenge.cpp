// Random challenges: two borrowed cars of the class the player asks for, and the one of the day
#include "ui_screens.h"
#include "../core/video.h"
#include "../physics/auto_tune.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace drag {

namespace {

uint32_t Roll(uint32_t& x) {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}

uint32_t Mix(uint32_t seed) {
    const uint32_t x = (seed + 1u) * 2654435761u;
    return x == 0 ? 1u : x;
}

}  // namespace

int Today() { return static_cast<int>(std::time(nullptr) / 86400); }

CarClass DailyClass() {
    uint32_t x = Mix(static_cast<uint32_t>(Today()));
    Roll(x);
    return static_cast<CarClass>(Roll(x) % 6u);
}

void UiScreens::OpenChallenge(const GameDatabase& db, bool daily) {
    challenge_.daily = daily;
    if (daily) {
        uint32_t x = Mix(static_cast<uint32_t>(Today()) * 31u);
        challenge_.car_class = static_cast<int>(DailyClass());
        challenge_.distance = static_cast<int>(Roll(x) % 3u);
        challenge_.seed = x;
    } else {
        challenge_.seed = static_cast<uint32_t>(std::time(nullptr)) + static_cast<uint32_t>(GetRandomValue(1, 1 << 20));
    }
    RollChallenge(db);
    screen_ = AppScreen::CHALLENGE_SETUP;
}

void UiScreens::RollChallenge(const GameDatabase& db) {
    // The rivals of the career by classes are cars already built up to the limit of each class, geared for each distance
    const float meters = kDistances[challenge_.distance].meters;
    const std::string wanted = ClassName(static_cast<CarClass>(challenge_.car_class));
    std::vector<const RivalDef*> pool;
    for (const CareerDef& c : db.Careers()) {
        if (!c.ByClass() || std::abs(c.distance_m - meters) > 1.0f) continue;
        for (const CareerTierDef& t : c.tiers) {
            if (t.class_name != wanted) continue;
            for (const RivalDef& r : t.rivals) pool.push_back(&r);
        }
    }
    challenge_.ready = false;
    if (pool.size() < 2) return;
    uint32_t x = Mix(challenge_.seed);
    challenge_.conditions = db.RollConditions(Roll(x));
    const RivalDef& mine = *pool[Roll(x) % pool.size()];
    challenge_.mine = mine;
    challenge_.my_car = db.BuildRivalOnDay(mine, challenge_.conditions);
    challenge_.my_time = RivalTime(db, challenge_.my_car, challenge_.conditions, meters, 0.85f);
    float closest = 1.0e9f;
    for (int k = 0; k < 10; ++k) {
        const RivalDef& other = *pool[Roll(x) % pool.size()];
        if (other.car_id == mine.car_id) continue;
        const float t = RivalTime(db, db.BuildRivalOnDay(other, challenge_.conditions), challenge_.conditions, meters, other.ai_skill);
        // As close as possible, and rather a little slower than the player: a rival out of reach is no fun
        const float gap = t - challenge_.my_time;
        const float apart = gap >= -0.05f ? std::abs(gap) : 0.5f - gap * 4.0f;
        if (t <= 0.0f || apart >= closest) continue;
        closest = apart;
        challenge_.rival = other;
        challenge_.rival_time = t;
        challenge_.ready = true;
        if (apart < 0.15f) break;
    }
    if (!challenge_.ready) return;
    // Pocket money next to the career: the car is borrowed, so this can be raced over and over
    static constexpr int kPrizes[kRacedClasses] = {300, 450, 650, 900, 1200, 1600, 2000};
    const int base = kPrizes[challenge_.car_class] * (4 + challenge_.distance) / 4;
    challenge_.prize = (challenge_.daily ? base * 3 : base) / 10 * 10;
}

void UiScreens::HandleChallenge(GameDatabase& db, PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawRectangleRec(Video::Across(54.0f, static_cast<float>(sh - 54)), Color{7, 9, 14, 172});
    DrawTopHeader(db, save, challenge_.daily ? "DESAFIO DO DIA" : "DESAFIO ALEATÓRIO", in.using_gamepad, sw);
    if (screen_ != AppScreen::CHALLENGE_SETUP) return;
    if (in.cancel) {
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    // ---- What the player chooses: the class and the distance -------------------------------------------------------
    int cls = challenge_.car_class;
    int distance = challenge_.distance;
    if (!challenge_.daily) {
        if (in.nav_left || in.tab_prev) cls = (cls + kRacedClasses - 1) % kRacedClasses;
        if (in.nav_right || in.tab_next) cls = (cls + 1) % kRacedClasses;
        if (in.nav_up || in.subtab_prev) distance = (distance + 2) % 3;
        if (in.nav_down || in.subtab_next) distance = (distance + 1) % 3;
    }
    const float cw = 92.0f;
    for (int c = 0; c < kRacedClasses; ++c) {
        const RGBAColor k = ClassColor(static_cast<CarClass>(c));
        const Rectangle r{28.0f + cw * static_cast<float>(c), 68.0f, cw - 8.0f, 58.0f};
        const bool on = challenge_.car_class == c;
        const float dim = on ? 1.0f : 0.42f;
        const bool over = !challenge_.daily && CheckCollisionPointRec(GetMousePosition(), r);
        DrawSlanted(r, 8.0f, Color{static_cast<unsigned char>(k.r * dim), static_cast<unsigned char>(k.g * dim), static_cast<unsigned char>(k.b * dim), 255});
        if (on) DrawSlanted(Rectangle{r.x - 2.0f, r.y + 60.0f, r.width, 5.0f}, 1.0f, tile::kAmber);
        DrawTextCentered(ClassName(static_cast<CarClass>(c)), r.x + r.width * 0.5f + 4.0f, r.y + 11.0f, 36, r.width - 10.0f, on ? RAYWHITE : Color{200, 206, 218, 255});
        if (over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) cls = c;
    }
    const char* const names[3] = {"1/4 de milha", "1/2 milha", "1 milha"};
    for (int d = 0; d < 3; ++d) {
        const Rectangle r{690.0f + 188.0f * static_cast<float>(d), 72.0f, 180.0f, 50.0f};
        if (DrawInteractiveButton(r, names[d], challenge_.distance == d, tile::kRed) && !challenge_.daily) distance = d;
    }
    if (cls != challenge_.car_class || distance != challenge_.distance) {
        challenge_.car_class = cls;
        challenge_.distance = distance;
        RollChallenge(db);
        audio.TriggerUiClick();
    }
    if (!challenge_.ready) {
        DrawTextCentered("Não há carros para esta classe e distância.", sw * 0.5f, 320.0f, 22, 900.0f, RAYWHITE);
        return;
    }

    // ---- The two cars ----------------------------------------------------------------------------------------------
    const OwnedCar theirs = db.BuildRivalOnDay(challenge_.rival, challenge_.conditions);
    auto card = [&](Rectangle r, const OwnedCar& car, const RivalDef& build, const char* who, Color ribbon, Color base, float time) {
        Tile t;
        t.rect = r;
        t.color = base;
        t.stage = true;
        DrawTileBack(t, false);
        const CarDef* def = db.FindCar(car.car_id);
        if (def == nullptr) return;
        CarRenderPose pose;
        pose.px_per_meter = std::min(118.0f, (r.width - 50.0f) / def->visual.length_m);
        pose.rear_bumper_screen_x = r.x + (r.width - def->visual.length_m * pose.px_per_meter) * 0.5f;
        pose.ground_screen_y = r.y + r.height * 0.74f;
        pose.beam = false;
        car_renderer.DrawCar(db, car, pose);
        const ComputedCarStats st = db.ComputeCarStats(car);
        DrawRibbon(who, r.x + 14.0f, r.y + 24.0f, 32.0f, ribbon);
        DrawClassBadge(IndexOf(db, db.BuildRivalOwnedCar(build)), r.x + r.width - 96.0f, r.y + 24.0f, 32.0f);
        DrawTextFit(def->name, r.x + 20.0f, r.y + r.height - 76.0f, 28, r.width - 40.0f, RAYWHITE);
        DrawTextFit(TextFormat("%.0f CV  |  %.0f Nm  |  %.0f kg  |  %s", st.peak_hp, st.peak_torque_nm, st.total_weight_kg, car.Drive(*def).c_str()), r.x + 20.0f, r.y + r.height - 38.0f, 17, r.width - 200.0f, Color{202, 214, 236, 255});
        const char* const s = TextFormat("%.2f s", time);
        DrawText(s, static_cast<int>(r.x + r.width - 20.0f) - MeasureText(s, 26), static_cast<int>(r.y + r.height - 44.0f), 26, tile::kAmber);
        DrawRectangleLinesEx(r, 1.0f, Color{255, 255, 255, 40});
    };
    const Rectangle left{28.0f, 142.0f, 606.0f, 372.0f};
    const Rectangle right{646.0f, 142.0f, 606.0f, 372.0f};
    card(left, challenge_.my_car, challenge_.mine, "TU LEVAS", tile::kAmber, tile::kSteel, challenge_.my_time);
    card(right, theirs, challenge_.rival, challenge_.rival.name.c_str(), Color{236, 98, 88, 255}, tile::kRed, challenge_.rival_time);

    DrawConditions(challenge_.conditions, Rectangle{28.0f, 526.0f, 606.0f, 50.0f});
    const bool paid = challenge_.daily && save.daily_done == Today();
    const Rectangle stake{646.0f, 526.0f, 606.0f, 50.0f};
    DrawPanel(stake);
    DrawTextFit(paid ? "Já ganhaste o de hoje. Podes repetir, mas sem prémio." : "Prémio: " + FormatMoney(challenge_.prize), stake.x + 16.0f, stake.y + 7.0f, 19, stake.width - 32.0f, paid ? Color{190, 204, 228, 255} : Color{104, 240, 140, 255});
    DrawTextFit("O carro é emprestado: não gastas nada nem perdes nada.", stake.x + 16.0f, stake.y + 29.0f, 15, stake.width - 32.0f, Color{190, 204, 228, 255});

    const bool pad = in.using_gamepad;
    if (!challenge_.daily && (DrawInteractiveButton(Rectangle{28.0f, 592.0f, 300.0f, 62.0f}, pad ? "[Y] Outros carros" : "Outros carros", false, tile::kSteel) || in.y_pressed)) {
        challenge_.seed = challenge_.seed * 1664525u + 1013904223u;
        RollChallenge(db);
        audio.TriggerUiClick();
        return;
    }
    const float gx = challenge_.daily ? 28.0f : 340.0f;
    const bool go = DrawInteractiveButton(Rectangle{gx, 592.0f, 1252.0f - gx, 62.0f}, pad ? "[A] Ir para a pista" : "Ir para a pista", true, tile::kRed);
    DrawTextCentered(challenge_.daily ? "O desafio é o mesmo para toda a gente e muda todos os dias." : (pad ? "Esquerda e direita: classe   |   Cima e baixo: distância" : "Toca na classe e na distância que queres."), sw * 0.5f, 672.0f, 16, 1200.0f, Color{182, 196, 222, 255});
    if (go || in.confirm) {
        RaceRules rules;
        rules.conditions = challenge_.conditions;
        rules.challenge = true;
        rules.traction_help = save.traction_help;
        StartRun(db, save, race_session, particles, challenge_.my_car, &challenge_.rival, kDistances[challenge_.distance].meters, true, rules);
        test_drive_ = false;
        active_race_is_career_ = false;
        active_race_is_challenge_ = true;
    }
}

bool UiScreens::SettleChallenge(PlayerSaveData& save, SaveManager& save_mgr, const DragRaceSession& race_session) {
    if (!active_race_is_challenge_) return false;
    const VehicleSimState& p = race_session.Player();
    if (reward_summary_.player_won) {
        ++save.total_wins;
        reward_summary_.cash_delta = ChallengePrize(save);
        save.money += reward_summary_.cash_delta;
        if (challenge_.daily) {
            if (save.daily_done != Today()) ++save.counters["daily_wins"];
            save.daily_done = Today();
        }
        reward_summary_.headline = challenge_.daily ? "DESAFIO DO DIA VENCIDO!" : "DESAFIO VENCIDO!";
    } else {
        ++save.total_losses;
        reward_summary_.headline = p.telemetry.false_start_red_light ? "PERDESTE POR FALSA PARTIDA!" : p.engine_blown ? "PERDESTE: O MOTOR ESTOUROU!" : p.tire_blown ? "PERDESTE: REBENTOU UM PNEU!" : "PERDESTE O DESAFIO";
    }
    save_mgr.Save(save);
    return true;
}

}  // namespace drag
