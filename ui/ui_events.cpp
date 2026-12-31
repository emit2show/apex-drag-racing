// Races with rules of their own: the tournament of eight cars, the night races and the rolling starts
#include "ui_screens.h"
#include "../core/video.h"
#include "../physics/auto_tune.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr Color kSoft{190, 204, 228, 255};
constexpr Color kGood{104, 240, 140, 255};
constexpr Color kBad{255, 112, 100, 255};
constexpr const char* kRoundNames[3] = {"QUARTOS DE FINAL", "MEIA-FINAL", "FINAL"};
constexpr float kRollKmh[2] = {60.0f, 100.0f};

uint32_t Roll(uint32_t& x) {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}

float Dice(uint32_t& x) { return static_cast<float>(Roll(x) >> 8) / 16777216.0f; }

// Rivals of the career by classes for a class and a distance. They are built up to the limit of their class, so a car
// that is still far from it finds a match in the class below
std::vector<const RivalDef*> ClassPool(const GameDatabase& db, CarClass cls, float meters) {
    std::vector<const RivalDef*> pool;
    cls = std::min(cls, CarClass::X);   // nobody has a car above that
    for (const CareerDef& c : db.Careers()) {
        if (!c.ByClass() || std::abs(c.distance_m - meters) > 1.0f) continue;
        for (const CareerTierDef& t : c.tiers) {
            const int below = static_cast<int>(cls) - static_cast<int>(ClassFromName(t.class_name));
            if (t.class_name.empty() || below < 0 || below > 1) continue;
            for (const RivalDef& r : t.rivals) pool.push_back(&r);
        }
    }
    return pool;
}

// How bad a match two times make: close ones are good, and a rival a little slower better than a little quicker
float Apart(float theirs, float mine) {
    const float gap = theirs - mine;
    return gap >= -0.08f ? std::abs(gap) : 0.4f - gap * 3.0f;
}

std::string CarName(const GameDatabase& db, const OwnedCar& car) {
    if (!car.nickname.empty()) return car.nickname;
    const CarDef* def = db.FindCar(car.car_id);
    return def != nullptr ? def->name : std::string();
}

// Side view of a car inside a box, standing on its lower part
void DrawCarIn(CarRenderer& renderer, const GameDatabase& db, const OwnedCar& car, Rectangle r, float ground, float most_ppm) {
    const CarDef* def = db.FindCar(car.car_id);
    if (def == nullptr) return;
    CarRenderPose pose;
    pose.px_per_meter = std::min(most_ppm, (r.width - 20.0f) / def->visual.length_m);
    pose.rear_bumper_screen_x = r.x + (r.width - def->visual.length_m * pose.px_per_meter) * 0.5f;
    pose.ground_screen_y = r.y + r.height * ground;
    pose.beam = false;
    renderer.DrawCar(db, car, pose);
}

}  // namespace

bool UiScreens::PageHeader(const GameDatabase& db, const PlayerSaveData& save, const char* title, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, int sw, int sh) {
    const AppScreen here = screen_;
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawRectangleRec(Video::Across(54.0f, static_cast<float>(sh - 54)), Color{7, 9, 14, 172});
    DrawTopHeader(db, save, title, in.using_gamepad, sw);
    if (screen_ != here) return false;
    if (in.cancel || header_back_clicked_) {
        header_back_clicked_ = false;
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return false;
    }
    return true;
}

void UiScreens::StartEvent(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles, RaceEvent event, const RivalDef& rival, float meters, RaceRules rules) {
    const OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) return;
    const OwnedCar mine = *car;
    const RivalDef driver = rival;
    rules.traction_help = save.traction_help;
    rules.prize_race = event != RaceEvent::STREET;
    StartRun(db, save, race_session, particles, mine, &driver, meters, false, rules);
    active_race_is_career_ = false;
    race_event_ = event;
}

AppScreen UiScreens::ScreenAfterRace(const PlayerSaveData& save) const {
    if (test_drive_ || save.garage.empty()) return AppScreen::DEALERSHIP;
    switch (race_event_) {
        case RaceEvent::CUP: return AppScreen::CUP;
        case RaceEvent::STREET: return AppScreen::STREET;
        case RaceEvent::ROLL: return AppScreen::ROLL;
        case RaceEvent::KING_NIGHT: return AppScreen::KING_NIGHT;
        case RaceEvent::NONE: break;
    }
    return active_race_is_career_ ? AppScreen::CAREER_SELECT : active_race_is_bracket_ ? AppScreen::FREE_RUN_SETUP : active_race_is_challenge_ ? AppScreen::CHALLENGE_SETUP : AppScreen::GARAGE_HUB;
}

// ---- What each one pays ------------------------------------------------------------------------------------------------

bool UiScreens::SettleEvent(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const DragRaceSession& race_session) {
    if (race_event_ == RaceEvent::NONE) return false;
    const VehicleSimState& p = race_session.Player();
    const bool won = reward_summary_.player_won;
    const char* const why = p.telemetry.false_start_red_light ? "PERDESTE POR FALSA PARTIDA!" : p.engine_blown ? "PERDESTE: O MOTOR ESTOUROU!" : p.tire_blown ? "PERDESTE: REBENTOU UM PNEU!" : nullptr;
    ++(won ? save.total_wins : save.total_losses);

    if (race_event_ == RaceEvent::CUP) {
        Cup& c = cup_;
        std::vector<int>& now = c.rounds[static_cast<size_t>(c.round)];
        std::vector<int>& next = c.rounds[static_cast<size_t>(c.round) + 1];
        uint32_t x = static_cast<uint32_t>(save.total_wins * 7919 + save.total_losses * 104729 + c.round * 31 + 17);
        next.clear();
        for (size_t i = 0; i + 1 < now.size(); i += 2) {
            const Cup::Entry& a = c.entries[static_cast<size_t>(now[i])];
            const Cup::Entry& b = c.entries[static_cast<size_t>(now[i + 1])];
            bool first;
            if (a.player || b.player) first = a.player == won;
            else first = a.time + Dice(x) * 0.30f <= b.time + Dice(x) * 0.30f;
            next.push_back(first ? now[i] : now[i + 1]);
        }
        // The car cools down between rounds, but not all the way, and nobody fills the bottles
        c.engine_c = 86.0f + std::max(0.0f, p.engine_temp_c - 86.0f) * 0.55f;
        c.tire_c = 30.0f + std::max(0.0f, p.tire_core_c - 30.0f) * 0.50f;
        c.bottles = p.nos_bottles;
        if (won && c.round == 2) {
            c.won = true;
            c.running = false;
            save.money += c.prize;
            ++save.counters["cups"];
            reward_summary_.cash_delta = c.prize;
            reward_summary_.headline = "GANHASTE O TORNEIO!";
            reward_summary_.note = "PRÉMIO: " + FormatMoney(c.prize);
        } else if (won) {
            ++c.round;
            reward_summary_.headline = c.round == 2 ? "ESTÁS NA FINAL!" : "PASSASTE ÀS MEIAS-FINAIS!";
            reward_summary_.note = TextFormat("O motor fica a %.0f °C para a próxima ronda.", c.engine_c);
        } else {
            c.lost = true;
            c.running = false;
            // The others go on without the player
            for (size_t r = static_cast<size_t>(c.round) + 1; r < 3; ++r) {
                c.rounds[r + 1].clear();
                for (size_t i = 0; i + 1 < c.rounds[r].size(); i += 2) {
                    const int a = c.rounds[r][i];
                    const int b = c.rounds[r][i + 1];
                    c.rounds[r + 1].push_back(c.entries[static_cast<size_t>(a)].time <= c.entries[static_cast<size_t>(b)].time ? a : b);
                }
            }
            reward_summary_.headline = why != nullptr ? why : "FICASTE PELO CAMINHO";
            reward_summary_.note = "Estás fora do torneio.";
        }
    } else if (race_event_ == RaceEvent::STREET) {
        if (won) {
            const bool first = save.defeated_rivals.insert(active_rival_.id).second;
            ++save.counters["street_wins"];
            if (first) ++save.counters["street_beaten"];
            const int bonus = first ? active_rival_.cash_bet : 0;
            reward_summary_.cash_delta = street_bet_ + bonus;
            save.money += reward_summary_.cash_delta;
            if (street_bet_ == 0) {
                OwnedCar prize = db.BuildRivalOwnedCar(active_rival_);
                prize.uid = save.next_uid++;
                save.garage.push_back(prize);
                save.defeated_rivals.insert(active_rival_.id + "_car");
                ++save.pinkslips_won;
                reward_summary_.headline = "O CARRO AGORA É TEU!";
                reward_summary_.note = "NA TUA GARAGEM: " + CarName(db, prize) + (bonus > 0 ? "  e mais " + FormatMoney(bonus) : std::string());
            } else {
                reward_summary_.headline = "VITÓRIA NA NOITE!";
                reward_summary_.note = "GANHASTE " + FormatMoney(reward_summary_.cash_delta);
            }
        } else if (street_bet_ == 0) {
            const int lost_uid = race_car_.uid;
            save.garage.erase(std::remove_if(save.garage.begin(), save.garage.end(), [lost_uid](const OwnedCar& c) { return c.uid == lost_uid; }), save.garage.end());
            ++save.pinkslips_lost;
            reward_summary_.headline = "PERDESTE O TEU CARRO!";
            reward_summary_.note = "Ficou com ele: " + active_rival_.name;
            save_mgr.EnsurePlayableState(db, save);
        } else {
            save.money = std::max<int64_t>(0, save.money - street_bet_);
            reward_summary_.cash_delta = -street_bet_;
            reward_summary_.headline = why != nullptr ? why : "PERDESTE A APOSTA";
            reward_summary_.note = "PAGASTE " + FormatMoney(street_bet_);
        }
    } else if (race_event_ == RaceEvent::KING_NIGHT) {
        koth_stamp_ = -1.0f;
        if (won) {
            ++save.koth_streak;
            save.koth_best_streak = std::max(save.koth_best_streak, save.koth_streak);
            save.koth_pot += koth_round_prize_;
            reward_summary_.cash_delta = 0;  // paid on Cash Out
            reward_summary_.headline = TextFormat("REI DA NOITE — %d SEGUIDA%s!", save.koth_streak, save.koth_streak == 1 ? "" : "S");
            reward_summary_.note = "POTE ACUMULADO: " + FormatMoney(save.koth_pot) + "  (Recolhe ou arrisca a próxima ronda!)";
        } else {
            const int lost_pot = save.koth_pot;
            save.koth_pot = 0;
            save.koth_streak = 0;
            reward_summary_.cash_delta = 0;
            reward_summary_.headline = why != nullptr ? why : "DESTRONADO NA NOITE!";
            reward_summary_.note = lost_pot > 0 ? "Perdeste o pote de " + FormatMoney(lost_pot) + "." : "A noite acabou cedo. Tenta outra série!";
        }
    } else {
        const LiveryDef* livery = db.FindLivery(active_rival_.livery);
        if (won) {
            ++save.counters["roll_wins"];
            reward_summary_.cash_delta = roll_.prize;
            save.money += roll_.prize;
            reward_summary_.note = "PRÉMIO: " + FormatMoney(roll_.prize);
        }
        reward_summary_.headline = won ? "VITÓRIA NO ARRANQUE LANÇADO!" : (why != nullptr ? why : "PERDESTE O ARRANQUE LANÇADO");
        if (won && livery != nullptr) {
            save.defeated_rivals.insert(active_rival_.id);
            if (save.liveries.insert(livery->id).second) {
                save.counters["liveries"] = static_cast<int>(save.liveries.size());
                reward_summary_.headline = "GANHASTE A PINTURA DELE!";
                reward_summary_.note = "«" + livery->name + "» já está em Pintura e Design  +  " + FormatMoney(roll_.prize);
            }
        }
        roll_.stamp = -1.0f;
        roll_seed_ = roll_seed_ * 1664525u + 1013904223u;
    }
    save_mgr.Save(save);
    return true;
}

void UiScreens::AbandonEvent(PlayerSaveData& save, SaveManager& save_mgr) {
    if (race_event_ == RaceEvent::CUP) {
        cup_.running = false;
        cup_.lost = true;
    } else if (race_event_ == RaceEvent::STREET) {
        save.money = std::max<int64_t>(0, save.money - street_bet_);
    } else if (race_event_ == RaceEvent::KING_NIGHT) {
        save.koth_pot = 0;
        save.koth_streak = 0;
        koth_stamp_ = -1.0f;
    }
    ++save.total_losses;
    save_mgr.Save(save);
}

// ---- Tournament --------------------------------------------------------------------------------------------------------

void UiScreens::PrepareCup(const GameDatabase& db, PlayerSaveData& save) {
    const OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) return;
    const float meters = kDistances[cup_.distance].meters;
    const CarClass cls = ClassOf(IndexOf(db, *car));
    const int distance = cup_.distance;
    cup_ = Cup{};
    cup_.distance = distance;
    cup_.car_uid = car->uid;
    uint32_t x = DayOf(save, "torneio") + static_cast<uint32_t>(distance) * 977u;
    if (x == 0) x = 1;
    cup_.conditions = db.RollConditions(Roll(x));
    static constexpr int kPrizes[kCarClasses] = {900, 1400, 2200, 3400, 5200, 7600, 10000, 13000, 17000, 22000};
    cup_.prize = kPrizes[static_cast<int>(cls)] * (4 + distance) / 4 / 10 * 10;
    cup_.fee = cup_.prize / 80 * 10;

    Cup::Entry me;
    me.player = true;
    me.car = *car;
    me.time = SimulateRun(db, *car, cup_.conditions, meters, save.traction_help).et_sec;
    if (me.time <= 0.0f) return;

    // Fourteen drivers want to come in: the seven that make the closest races do
    std::vector<const RivalDef*> pool = ClassPool(db, cls, meters);
    for (size_t i = pool.size(); i > 1; --i) std::swap(pool[i - 1], pool[Roll(x) % i]);
    std::vector<Cup::Entry> tried;
    for (const RivalDef* r : pool) {
        if (tried.size() >= 14) break;
        if (std::any_of(tried.begin(), tried.end(), [&](const Cup::Entry& e) { return e.driver.name == r->name; })) continue;
        Cup::Entry e;
        e.driver = *r;
        e.car = db.BuildRivalOnDay(*r, cup_.conditions);
        e.time = RivalTime(db, e.car, cup_.conditions, meters, r->ai_skill);
        if (e.time > 0.0f) tried.push_back(std::move(e));
    }
    if (tried.size() < 7) return;
    std::sort(tried.begin(), tried.end(), [&](const Cup::Entry& a, const Cup::Entry& b) { return Apart(a.time, me.time) < Apart(b.time, me.time); });
    tried.resize(7);
    cup_.entries.push_back(std::move(me));
    for (Cup::Entry& e : tried) cup_.entries.push_back(std::move(e));
    // The quickest rivals meet the player last
    std::sort(cup_.entries.begin() + 1, cup_.entries.end(), [](const Cup::Entry& a, const Cup::Entry& b) { return a.time > b.time; });
    static constexpr int kSeeds[8] = {0, 2, 1, 4, 3, 5, 6, 7};
    const int side = static_cast<int>(Roll(x) % 2u) * 4;
    for (int i = 0; i < 8; ++i) cup_.rounds[0].push_back(kSeeds[(i + side) % 8]);
}

void UiScreens::HandleCup(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                          DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    if (cup_.running && (in.cancel || header_back_clicked_)) {
        // The place in the tournament is kept, to change something in the car
        ShowToast("O torneio fica à tua espera.");
    }
    if (!PageHeader(db, save, "TORNEIO", in, audio, track_renderer, sw, sh)) return;
    const OwnedCar* active = GetActiveCar(save);
    if (active == nullptr) return;
    if (!cup_.running && !cup_.won && !cup_.lost && (cup_.entries.empty() || cup_.car_uid != active->uid || CarStamp(cup_.entries.front().car, db.ComputeCarStats(cup_.entries.front().car)) != CarStamp(*active, db.ComputeCarStats(*active)))) PrepareCup(db, save);
    const bool pad = in.using_gamepad;
    if (cup_.entries.size() < 8) {
        DrawTextWrapped("Não há adversários que cheguem para este carro nesta distância. Vê o que ele precisa em Conselhos, ou muda de carro na garagem.", Rectangle{240.0f, 300.0f, 800.0f, 90.0f}, 20, RAYWHITE);
        return;
    }

    // ---- Distance, while nobody has raced ----------------------------------------------------------------------------
    const bool open = !cup_.running && !cup_.won && !cup_.lost;
    const char* const names[3] = {"1/4 de milha", "1/2 milha", "1 milha"};
    int distance = cup_.distance;
    if (open && (in.nav_left || in.tab_prev)) distance = (distance + 2) % 3;
    if (open && (in.nav_right || in.tab_next)) distance = (distance + 1) % 3;
    for (int d = 0; d < 3; ++d) {
        if (DrawInteractiveButton(Rectangle{28.0f + 172.0f * static_cast<float>(d), 66.0f, 164.0f, 40.0f}, names[d], cup_.distance == d, tile::kRed) && open) distance = d;
    }
    if (distance != cup_.distance) {
        cup_.distance = distance;
        audio.TriggerUiClick();
        PrepareCup(db, save);
        return;
    }
    DrawConditions(cup_.conditions, Rectangle{560.0f, 62.0f, 692.0f, 50.0f});

    // ---- The draw: four columns, joined two by two ---------------------------------------------------------------------
    constexpr float kTop = 126.0f;
    constexpr float kBoxH = 54.0f;
    const float col_x[4] = {28.0f, 344.0f, 660.0f, 976.0f};
    auto centre = [&](int round, int i) {
        const float slot = 452.0f / static_cast<float>(8 >> round);
        return kTop + 22.0f + slot * (static_cast<float>(i) + 0.5f);
    };
    for (int r = 0; r < 4; ++r) {
        DrawTextCentered(r == 3 ? "VENCEDOR" : kRoundNames[r], col_x[r] + 138.0f, kTop - 4.0f, 16, 270.0f, !open && r == cup_.round && cup_.running ? tile::kAmber : kSoft);
        const int count = 8 >> r;
        const std::vector<int>& who = cup_.rounds[static_cast<size_t>(r)];
        for (int i = 0; i < count; ++i) {
            const float y = centre(r, i);
            const float h = r == 3 ? 96.0f : kBoxH - 4.0f;
            const Rectangle b{col_x[r], y - h * 0.5f, 276.0f, h};
            if (r < 3) {
                const float mid = centre(r + 1, i / 2);
                const float jx = b.x + b.width + 20.0f;
                DrawRectangleRec(Rectangle{b.x + b.width, y - 1.0f, 20.0f, 2.0f}, Color{90, 104, 134, 255});
                DrawRectangleRec(Rectangle{jx, std::min(y, mid) - 1.0f, 2.0f, std::abs(mid - y) + 2.0f}, Color{90, 104, 134, 255});
                if (i % 2 == 0) DrawRectangleRec(Rectangle{jx, mid - 1.0f, 20.0f, 2.0f}, Color{90, 104, 134, 255});
            }
            const bool known = i < static_cast<int>(who.size());
            const Cup::Entry* e = known ? &cup_.entries[static_cast<size_t>(who[static_cast<size_t>(i)])] : nullptr;
            const std::vector<int>* after = r < 3 ? &cup_.rounds[static_cast<size_t>(r) + 1] : nullptr;
            const bool decided = after != nullptr && !after->empty();
            const bool out = known && decided && std::find(after->begin(), after->end(), who[static_cast<size_t>(i)]) == after->end();
            DrawRectangleRec(b, e != nullptr && e->player ? Color{46, 78, 60, 250} : Color{22, 27, 39, 250});
            DrawRectangleRec(Rectangle{b.x, b.y, 5.0f, b.height}, e == nullptr ? Color{60, 70, 92, 255} : (e->player ? kGood : (out ? Color{90, 96, 110, 255} : tile::kRed)));
            if (r == 3) DrawRectangleLinesEx(b, 2.0f, tile::kAmber);
            if (e == nullptr) {
                DrawTextFit("?", b.x + 20.0f, b.y + b.height * 0.5f - 11.0f, 22, 40.0f, Color{110, 122, 150, 255});
                continue;
            }
            Rectangle pic{b.x + 8.0f, b.y, r == 3 ? 122.0f : 84.0f, b.height};
            DrawCarIn(car_renderer, db, e->car, pic, 0.86f, 40.0f);
            const Color ink = out ? Color{124, 134, 156, 255} : RAYWHITE;
            const float tx = pic.x + pic.width + 8.0f;
            DrawTextFit(e->player ? std::string("TU") : e->driver.name, tx, b.y + (r == 3 ? 24.0f : 7.0f), 18, b.x + b.width - tx - 6.0f, e->player ? kGood : ink);
            DrawTextFit(CarName(db, e->car), tx, b.y + (r == 3 ? 50.0f : 29.0f), 14, b.x + b.width - tx - 60.0f, out ? Color{104, 114, 136, 255} : kSoft);
            const char* const t = TextFormat("%.2f", e->time);
            DrawText(t, static_cast<int>(b.x + b.width - 8.0f) - MeasureText(t, 14), static_cast<int>(b.y + (r == 3 ? 50.0f : 29.0f)), 14, out ? Color{104, 114, 136, 255} : tile::kAmber);
        }
    }

    // ---- What is at stake, and the state of the car --------------------------------------------------------------------
    const Rectangle foot{28.0f, 604.0f, 760.0f, 100.0f};
    DrawPanel(foot);
    if (cup_.won) {
        DrawTextFit("O torneio é teu. " + FormatMoney(cup_.prize) + " no bolso.", foot.x + 18.0f, foot.y + 18.0f, 24, foot.width - 36.0f, kGood);
        DrawTextFit("Há outro à espera, com outros adversários.", foot.x + 18.0f, foot.y + 58.0f, 17, foot.width - 36.0f, kSoft);
    } else if (cup_.lost) {
        DrawTextFit("Ficaste pelo caminho.", foot.x + 18.0f, foot.y + 18.0f, 24, foot.width - 36.0f, kBad);
        DrawTextFit("Tenta outra vez: guarda o nitro para quando fizer falta e não aqueças demais o motor.", foot.x + 18.0f, foot.y + 58.0f, 17, foot.width - 36.0f, kSoft);
    } else {
        DrawTextFit("Prémio " + FormatMoney(cup_.prize) + "   |   Inscrição " + FormatMoney(cup_.fee) + "   |   Classe " + ClassName(ClassOf(IndexOf(db, cup_.entries.front().car))), foot.x + 18.0f, foot.y + 14.0f, 21, foot.width - 36.0f, kGood);
        if (cup_.running) {
            const std::string nitro = cup_.entries.front().car.nos_id == "nos_none" ? std::string("sem nitro") : cup_.bottles < 0 ? std::string("nitro por usar") : cup_.bottles == 0 ? std::string("sem nitro") : cup_.bottles == 1 ? std::string("uma garrafa de nitro cheia") : std::string(TextFormat("%d garrafas de nitro cheias", cup_.bottles));
            DrawTextFit(TextFormat("Motor a %.0f °C, pneus a %.0f °C, %s.", cup_.engine_c > 0.0f ? cup_.engine_c : 86.0f, cup_.tire_c > 0.0f ? cup_.tire_c : 30.0f, nitro.c_str()), foot.x + 18.0f, foot.y + 48.0f, 18, foot.width - 36.0f, cup_.engine_c > 108.0f ? Color{255, 190, 90, 255} : RAYWHITE);
        } else {
            DrawTextFit("Três corridas seguidas com o mesmo carro.", foot.x + 18.0f, foot.y + 48.0f, 18, foot.width - 36.0f, RAYWHITE);
        }
        DrawTextFit("O calor passa de uma ronda para a outra, e o nitro que gastares não volta.", foot.x + 18.0f, foot.y + 74.0f, 16, foot.width - 36.0f, kSoft);
    }

    const Rectangle go{800.0f, 604.0f, 452.0f, 100.0f};
    if (cup_.won || cup_.lost) {
        if (DrawInteractiveButton(go, pad ? "[A] Novo torneio" : "Novo torneio", true, tile::kRed) || in.confirm) {
            audio.TriggerUiClick();
            cup_.won = cup_.lost = false;
            PrepareCup(db, save);
        }
        return;
    }
    const std::string label = std::string(pad ? "[A] " : "") + (cup_.running ? std::string("Correr: ") + (cup_.round == 0 ? "quartos de final" : cup_.round == 1 ? "meia-final" : "final") : "Pagar a inscrição e correr");
    if (!DrawInteractiveButton(go, label.c_str(), true, tile::kRed) && !in.confirm) return;
    if (!cup_.running) {
        if (save.money < cup_.fee) {
            ShowToast("Não tens dinheiro para a inscrição.", Color{255, 80, 80, 255});
            return;
        }
        save.money -= cup_.fee;
        cup_.running = true;
        save_mgr.Save(save);
    }
    const std::vector<int>& now = cup_.rounds[static_cast<size_t>(cup_.round)];
    const Cup::Entry* rival = nullptr;
    for (size_t i = 0; i < now.size(); ++i) {
        if (cup_.entries[static_cast<size_t>(now[i])].player) rival = &cup_.entries[static_cast<size_t>(now[i ^ 1u])];
    }
    if (rival == nullptr) return;
    // It is always the car that was entered, whatever is in use now
    for (const OwnedCar& c : save.garage) {
        if (c.uid == cup_.car_uid) save.active_car_uid = c.uid;
    }
    RaceRules rules;
    rules.conditions = cup_.conditions;
    rules.start_engine_c = cup_.engine_c;
    rules.start_tire_c = cup_.tire_c;
    rules.start_bottles = cup_.bottles;
    StartEvent(db, save, race_session, particles, RaceEvent::CUP, rival->driver, kDistances[cup_.distance].meters, rules);
}

// ---- Night races -------------------------------------------------------------------------------------------------------

void UiScreens::HandleStreet(GameDatabase& db, PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                             DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    if (!PageHeader(db, save, "CORRIDAS CLANDESTINAS", in, audio, track_renderer, sw, sh)) return;
    const std::vector<RivalDef>& rivals = db.StreetRivals();
    const OwnedCar* mine = GetActiveCar(save);
    if (rivals.empty() || mine == nullptr) return;
    const int count = static_cast<int>(rivals.size());
    street_idx_ = std::clamp(street_idx_, 0, count - 1);
    if (in.nav_up) street_idx_ = (street_idx_ + count - 1) % count;
    if (in.nav_down) street_idx_ = (street_idx_ + 1) % count;
    if (in.nav_up || in.nav_down) audio.TriggerUiClick();

    // ---- Who is out tonight (scrollable 8-slot window so Street + BLOCKS CUP rivals all fit cleanly) ---------------------
    constexpr int kVis = 8;
    const int scroll = std::clamp(street_idx_ - 3, 0, std::max(0, count - kVis));
    const int end_i = std::min(count, scroll + kVis);
    for (int i = scroll; i < end_i; ++i) {
        const int slot = i - scroll;
        const RivalDef& r = rivals[static_cast<size_t>(i)];
        const bool is_blocks = r.id.rfind("blocks_", 0) == 0;
        const Rectangle b{28.0f, 70.0f + 79.0f * static_cast<float>(slot), 372.0f, 73.0f};
        const bool sel = i == street_idx_;
        const bool over = CheckCollisionPointRec(GetMousePosition(), b);
        const Color bg_sel = is_blocks ? Color{82, 46, 16, 252} : Color{58, 34, 92, 252};
        const Color bar_col = sel ? tile::kAmber : (is_blocks ? Color{245, 190, 36, 255} : Color{120, 70, 190, 255});
        DrawRectangleRec(b, sel ? bg_sel : (over ? Color{34, 34, 56, 250} : Color{19, 21, 33, 250}));
        DrawRectangleRec(Rectangle{b.x, b.y, 5.0f, b.height}, bar_col);
        const OwnedCar car = db.BuildRivalOwnedCar(r);
        DrawCarIn(car_renderer, db, car, Rectangle{b.x + 8.0f, b.y, 116.0f, b.height}, 0.80f, 40.0f);
        DrawTextFit(r.name, b.x + 134.0f, b.y + 11.0f, 20, 196.0f, is_blocks ? Color{255, 226, 130, 255} : RAYWHITE);
        DrawClassBadge(IndexOf(db, car), b.x + 134.0f, b.y + 38.0f, 24.0f);
        if (is_blocks) DrawText("BLOCKS CUP", static_cast<int>(b.x + 216.0f), static_cast<int>(b.y + 44.0f), 12, Color{255, 196, 48, 255});
        if (save.defeated_rivals.count(r.id) > 0) DrawOwnedTick(Vector2{b.x + b.width - 22.0f, b.y + 22.0f});
        if (over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !sel) {
            street_idx_ = i;
            audio.TriggerUiClick();
        }
    }
    if (count > kVis) {
        DrawText(TextFormat("%d/%d (▲▼)", street_idx_ + 1, count), 328, 52, 13, Color{190, 198, 214, 220});
    }

    // ---- The rival and his car -------------------------------------------------------------------------------------------
    const RivalDef& r = rivals[static_cast<size_t>(street_idx_)];
    RaceConditions day = db.RollConditions(DayOf(save, r.id));
    day.hour = Hour::NIGHT;
    const float meters = street_idx_ < 4 ? kQuarterMileM : kHalfMileM;
    const OwnedCar theirs = db.BuildRivalOnDay(r, day);
    const Rectangle stage{416.0f, 70.0f, 836.0f, 312.0f};
    TrackRenderer::DrawPostcard(car_renderer, day, stage, true);
    DrawRectangleGradientV(static_cast<int>(stage.x), static_cast<int>(stage.y), static_cast<int>(stage.width), 116, Color{6, 9, 15, 224}, Color{6, 9, 15, 0});
    DrawRectangleRec(stage, Color{8, 6, 20, 120});
    DrawCarIn(car_renderer, db, theirs, Rectangle{stage.x + 40.0f, stage.y, stage.width - 80.0f, stage.height}, 0.88f, 122.0f);
    DrawRibbon(CarName(db, theirs), stage.x + 14.0f, stage.y + 16.0f, 38.0f, Color{150, 92, 230, 255});
    DrawTextFit(r.name + ", " + r.title, stage.x + 24.0f, stage.y + 64.0f, 18, 560.0f, Color{222, 212, 246, 255});
    DrawClassBadge(IndexOf(db, theirs), stage.x + stage.width - 106.0f, stage.y + 16.0f, 34.0f);
    const ComputedCarStats st = db.ComputeCarStats(theirs);
    const CarDef* def = db.FindCar(theirs.car_id);
    const Rectangle spec{416.0f, 388.0f, 836.0f, 58.0f};
    DrawPanel(spec);
    DrawTextFit(def != nullptr ? def->name + ", " + theirs.Drive(*def) + TextFormat("  |  %.0f CV  |  %.0f kg", st.peak_hp, st.total_weight_kg) : std::string(), spec.x + 16.0f, spec.y + 8.0f, 19, spec.width - 260.0f, RAYWHITE);
    DrawTextFit("Só há um. Não se vende em lado nenhum.", spec.x + 16.0f, spec.y + 34.0f, 15, spec.width - 260.0f, kSoft);
    DrawTextFit(meters > 500.0f ? "1/2 milha" : "1/4 de milha", spec.x + spec.width - 220.0f, spec.y + 8.0f, 19, 100.0f, tile::kAmber);
    DrawTextFit("Tu:", spec.x + spec.width - 116.0f, spec.y + 20.0f, 16, 30.0f, kSoft);
    DrawClassBadge(IndexOf(db, *mine), spec.x + spec.width - 84.0f, spec.y + 15.0f, 28.0f);
    DrawConditions(day, Rectangle{416.0f, 452.0f, 836.0f, 50.0f});

    // ---- The stake -------------------------------------------------------------------------------------------------------
    const bool car_gone = save.defeated_rivals.count(r.id + "_car") > 0;
    const int stakes = car_gone ? 4 : 5;
    street_stake_ = std::clamp(street_stake_, 0, stakes - 1);
    static constexpr float kShares[4] = {0.5f, 1.0f, 2.0f, 4.0f};
    if (in.nav_left || in.tab_prev) street_stake_ = (street_stake_ + stakes - 1) % stakes;
    if (in.nav_right || in.tab_next) street_stake_ = (street_stake_ + 1) % stakes;
    for (int i = 0; i < 5; ++i) {
        const Rectangle b = i < 4 ? Rectangle{416.0f + 126.0f * static_cast<float>(i), 536.0f, 120.0f, 60.0f} : Rectangle{920.0f, 536.0f, 332.0f, 60.0f};
        const int bet = i < 4 ? static_cast<int>(static_cast<float>(r.cash_bet) * kShares[i]) : 0;
        const std::string label = i < 4 ? FormatMoney(bet) : (car_gone ? std::string("Já lhe ganhaste o carro") : std::string("Carro contra carro"));
        if (DrawInteractiveButton(b, label.c_str(), street_stake_ == i, i < 4 ? Color{36, 138, 84, 255} : Color{204, 52, 140, 255}) && i < stakes) {
            street_stake_ = i;
            audio.TriggerUiClick();
        }
    }
    const bool pink = street_stake_ == 4;
    const int bet = pink ? 0 : static_cast<int>(static_cast<float>(r.cash_bet) * kShares[street_stake_]);
    DrawTextFit("Quanto vale esta corrida?", 416.0f, 510.0f, 17, 500.0f, kSoft);
    DrawTextFit(pink ? "Quem perder fica a pé: se perderes, o " + CarName(db, *mine) + " vai com ele." : "Se perderes, pagas a aposta. A primeira vitória contra ele vale mais " + FormatMoney(r.cash_bet) + ".", 416.0f, 606.0f, 17, 836.0f, pink ? Color{255, 150, 200, 255} : RAYWHITE);

    const std::string label = std::string(in.using_gamepad ? "[A] " : "") + (pink ? "Pôr o carro em jogo" : "Apostar e correr");
    if (!DrawInteractiveButton(Rectangle{416.0f, 636.0f, 836.0f, 64.0f}, label.c_str(), true, pink ? Color{204, 52, 140, 255} : Color{120, 62, 200, 255}) && !in.confirm) return;
    if (save.money < bet) {
        ShowToast("Não tens dinheiro para essa aposta.", Color{255, 80, 80, 255});
        return;
    }
    audio.TriggerUiClick();
    street_bet_ = bet;
    RaceRules rules;
    rules.conditions = day;
    StartEvent(db, save, race_session, particles, RaceEvent::STREET, r, meters, rules);
}

// ---- Rolling start -----------------------------------------------------------------------------------------------------

void UiScreens::DrawRollBosses(GameDatabase& db, PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, DragRaceSession& race_session, ParticleSystem& particles) {
    const std::vector<RollClassDef>& classes = db.RollClasses();
    const OwnedCar* mine = GetActiveCar(save);
    if (classes.empty() || mine == nullptr) return;
    const int total = static_cast<int>(classes.size());
    const int my_index = IndexOf(db, *mine);
    auto beaten = [&](const RollBossDef& b) { return save.defeated_rivals.count(b.rival.id) > 0; };
    // They only accept a race from whoever has beaten the one before
    auto next_in = [&](int c) {
        const std::vector<RollBossDef>& all = classes[static_cast<size_t>(c)].bosses;
        const auto it = std::find_if_not(all.begin(), all.end(), beaten);
        return static_cast<int>(it - all.begin());
    };
    int want = roll_class_ < 0 ? std::clamp(static_cast<int>(ClassOf(my_index)), 0, total - 1) : roll_class_;
    if (in.tab_prev || in.nav_left) want = (want + total - 1) % total;
    if (in.tab_next || in.nav_right) want = (want + 1) % total;
    const float tw = 1224.0f / static_cast<float>(total);
    for (int c = 0; c < total; ++c) {
        const RollClassDef& k = classes[static_cast<size_t>(c)];
        const Rectangle b{28.0f + tw * static_cast<float>(c), 64.0f, tw - 6.0f, 46.0f};
        const Color ink = ClassColor(ClassFromName(k.class_name)).ToRaylib();
        if (DrawInteractiveButton(b, (k.class_name + ":  " + k.name).c_str(), want == c, ink)) want = c;
        DrawSteps(Rectangle{b.x + 6.0f, b.y + b.height - 7.0f, b.width - 12.0f, 3.0f}, next_in(c), static_cast<int>(k.bosses.size()), kGood);
    }
    const std::vector<RollBossDef>& bosses = classes[static_cast<size_t>(want)].bosses;
    const int count = static_cast<int>(bosses.size());
    const int open = std::min(next_in(want), count - 1);
    if (want != roll_class_) {
        if (roll_class_ >= 0) audio.TriggerUiClick();
        roll_class_ = want;
        roll_boss_ = open;
    }
    if (in.nav_up) roll_boss_ = (roll_boss_ + count - 1) % count;
    if (in.nav_down) roll_boss_ = (roll_boss_ + 1) % count;
    if (in.nav_up || in.nav_down) audio.TriggerUiClick();
    roll_boss_ = std::clamp(roll_boss_, 0, count - 1);

    // ---- The ladder ------------------------------------------------------------------------------------------------------
    for (int i = 0; i < count; ++i) {
        const RollBossDef& b = bosses[static_cast<size_t>(i)];
        const Rectangle r{28.0f, 120.0f + 53.8f * static_cast<float>(i), 372.0f, 49.0f};
        const bool sel = i == roll_boss_;
        const bool over = CheckCollisionPointRec(GetMousePosition(), r);
        DrawRectangleRec(r, sel ? Color{86, 60, 18, 252} : (over ? Color{38, 42, 56, 250} : Color{19, 23, 33, 250}));
        DrawRectangleRec(Rectangle{r.x, r.y, 5.0f, r.height}, i < open || beaten(b) ? kGood : (i == open ? tile::kAmber : Color{70, 78, 98, 255}));
        DrawCarIn(car_renderer, db, db.BuildRivalOwnedCar(b.rival), Rectangle{r.x + 6.0f, r.y, 104.0f, r.height}, 0.84f, 34.0f);
        if (i > open) DrawRectangleRec(Rectangle{r.x + 6.0f, r.y, 106.0f, r.height}, Color{19, 23, 33, 150});
        DrawTextFit(TextFormat("%d. %s", i + 1, b.rival.name.c_str()), r.x + 118.0f, r.y + 6.0f, 18, 214.0f, i > open ? Color{146, 156, 178, 255} : RAYWHITE);
        const LiveryDef* l = db.FindLivery(b.rival.livery);
        DrawTextFit(l != nullptr ? l->name : std::string(), r.x + 118.0f, r.y + 27.0f, 14, 214.0f, i > open ? Color{110, 120, 142, 255} : Color{250, 208, 84, 255});
        if (beaten(b)) DrawOwnedTick(Vector2{r.x + r.width - 20.0f, r.y + 24.0f});
        if (over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !sel) {
            roll_boss_ = i;
            audio.TriggerUiClick();
        }
    }

    // ---- The boss ----------------------------------------------------------------------------------------------------------
    const RollBossDef& boss = bosses[static_cast<size_t>(roll_boss_)];
    const RivalDef& r = boss.rival;
    const RollClassDef& cls = classes[static_cast<size_t>(roll_class_)];
    const CarClass needed = ClassFromName(cls.class_name);
    const bool right_class = InClass(my_index, needed);
    const float stamp = CarStamp(*mine, db.ComputeCarStats(*mine)) + 50000.0f + static_cast<float>(roll_class_ * 100 + roll_boss_) * 11.0f + static_cast<float>(save.total_wins + save.total_losses) * 0.37f;
    if (std::abs(stamp - roll_.stamp) > 0.001f) {
        roll_ = RollSetup{};
        roll_.stamp = stamp;
        roll_.rival = r;
        // Each class has its own roads. The last one is always waiting at night
        const uint32_t day = DayOf(save, r.id);
        const bool night = cls.night || roll_boss_ == count - 1;
        for (uint32_t i = 0; i < 400; ++i) {
            roll_.conditions = db.RollConditions(day + i * 977u);
            if (std::find(cls.places.begin(), cls.places.end(), roll_.conditions.scene) != cls.places.end() && (!night || roll_.conditions.hour == Hour::NIGHT)) break;
        }
        roll_.prize = beaten(boss) ? r.cash_reward / 2 : r.cash_reward;
        const float mps = boss.roll_kmh / 3.6f;
        roll_.theirs = RollTime(db, db.BuildRivalOnDay(r, roll_.conditions), roll_.conditions, boss.distance_m, r.ai_skill, mps);
        if (right_class) roll_.mine = RollTime(db, *mine, roll_.conditions, boss.distance_m, 0.88f, mps);
    }
    const OwnedCar theirs = db.BuildRivalOnDay(r, roll_.conditions);
    const Rectangle stage{416.0f, 120.0f, 836.0f, 286.0f};
    TrackRenderer::DrawPostcard(car_renderer, roll_.conditions, stage, true);
    DrawRectangleGradientV(static_cast<int>(stage.x), static_cast<int>(stage.y), static_cast<int>(stage.width), 116, Color{6, 9, 15, 224}, Color{6, 9, 15, 0});
    DrawRectangleRec(stage, Color{8, 8, 14, 96});
    DrawCarIn(car_renderer, db, theirs, Rectangle{stage.x + 60.0f, stage.y, stage.width - 120.0f, stage.height}, 0.82f, 112.0f);
    DrawRibbon(r.name, stage.x + 14.0f, stage.y + 14.0f, 36.0f, ClassColor(needed).ToRaylib());
    DrawTextFit(r.title, stage.x + 24.0f, stage.y + 58.0f, 17, 460.0f, Color{226, 232, 246, 255});
    DrawClassBadge(IndexOf(db, theirs), stage.x + stage.width - 104.0f, stage.y + 14.0f, 34.0f);
    const LiveryDef* livery = db.FindLivery(r.livery);
    DrawRectangleRec(Rectangle{stage.x, stage.y + stage.height - 36.0f, stage.width, 36.0f}, Color{8, 10, 16, 214});
    if (livery != nullptr) DrawTextFit((beaten(boss) ? "A pintura já é tua:  " : "Em jogo, a pintura:  ") + livery->name + ".  " + livery->text + ".", stage.x + 16.0f, stage.y + stage.height - 27.0f, 18, stage.width - 32.0f, beaten(boss) ? kGood : tile::kAmber);

    const Rectangle spec{416.0f, 412.0f, 836.0f, 92.0f};
    DrawPanel(spec);
    const ComputedCarStats st = db.ComputeCarStats(theirs);
    const CarDef* def = db.FindCar(theirs.car_id);
    if (def != nullptr) DrawTextFit(def->name + TextFormat("  |  %.0f CV  |  %.0f kg  |  %s", st.peak_hp, st.total_weight_kg, theirs.Drive(*def).c_str()), spec.x + 16.0f, spec.y + 10.0f, 19, spec.width - 32.0f, RAYWHITE);
    DrawTextFit(TextFormat("%s, a partir dos %.0f km/h", boss.distance_m > 1000.0f ? "1 milha" : "1/2 milha", boss.roll_kmh), spec.x + 16.0f, spec.y + 37.0f, 17, 330.0f, kSoft);
    DrawTextFit("Prémio: " + FormatMoney(roll_.prize) + (beaten(boss) ? "  (desforra: metade)" : ""), spec.x + 16.0f, spec.y + 62.0f, 18, 330.0f, kGood);
    DrawTextFit("Tu", spec.x + 372.0f, spec.y + 50.0f, 17, 30.0f, kSoft);
    DrawClassBadge(my_index, spec.x + 400.0f, spec.y + 43.0f, 30.0f);
    if (!right_class) {
        DrawTextFit(TextFormat("Esta escada é da classe %s, de %d a %d.", cls.class_name.c_str(), ClassFloor(needed), ClassLimit(needed)), spec.x + 494.0f, spec.y + 50.0f, 17, 330.0f, Color{255, 196, 96, 255});
    } else if (roll_.mine <= 0.0f) {
        DrawTextFit("O teu carro não chega ao fim desta distância.", spec.x + 494.0f, spec.y + 50.0f, 17, 330.0f, kBad);
    } else {
        const float gap = roll_.theirs - roll_.mine;
        const char* const verdict = gap > 0.45f ? "És o favorito" : (gap > -0.30f ? "Corrida equilibrada" : (gap > -1.2f ? "Vai ser difícil" : "Precisas de mais carro"));
        DrawTextFit(TextFormat("%.2f s contra %.2f s", roll_.mine, roll_.theirs), spec.x + 494.0f, spec.y + 38.0f, 20, 330.0f, RAYWHITE);
        DrawTextFit(verdict, spec.x + 494.0f, spec.y + 64.0f, 17, 330.0f, gap > 0.45f ? kGood : (gap > -0.30f ? Color{255, 208, 84, 255} : kBad));
    }
    DrawConditions(roll_.conditions, Rectangle{416.0f, 510.0f, 836.0f, 54.0f});

    std::string go = std::string(in.using_gamepad ? "[A] " : "") + "Ir para a estrada";
    const bool locked = roll_boss_ > open;
    if (locked) go = "Só aceita depois de venceres " + bosses[static_cast<size_t>(open)].rival.name;
    else if (!right_class) go = std::string(in.using_gamepad ? "[A] " : "") + "Escolher na Garagem um carro da classe " + cls.class_name;
    const Rectangle button{416.0f, 576.0f, 836.0f, 78.0f};
    if (!DrawInteractiveButton(button, go.c_str(), true, locked ? Color{75, 75, 85, 255} : (right_class ? tile::kRed : Color{58, 92, 165, 255})) && !in.confirm) return;
    if (locked) {
        ShowToast(go + ".", Color{255, 190, 90, 255});
        return;
    }
    audio.TriggerUiClick();
    if (!right_class) {
        AskForClassCar(db, save, cls.class_name);
        return;
    }
    RaceRules rules;
    rules.conditions = roll_.conditions;
    rules.roll_mps = boss.roll_kmh / 3.6f;
    StartEvent(db, save, race_session, particles, RaceEvent::ROLL, r, boss.distance_m, rules);
}

void UiScreens::HandleRoll(GameDatabase& db, PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                           DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    if (!PageHeader(db, save, "ARRANQUE LANÇADO", in, audio, track_renderer, sw, sh)) return;
    const OwnedCar* mine = GetActiveCar(save);
    if (mine == nullptr) return;

    // ---- The bosses, or a race with anybody --------------------------------------------------------------------------------
    bool quick = roll_quick_;
    for (int i = 0; i < 2; ++i) {
        const std::string label = std::string(in.using_gamepad && (i == 1) != roll_quick_ ? "[X] " : "") + (i == 0 ? "Bosses e pinturas" : "Corrida rápida");
        if (DrawInteractiveButton(Rectangle{28.0f + 616.0f * static_cast<float>(i), 664.0f, 608.0f, 42.0f}, label.c_str(), roll_quick_ == (i == 1), tile::kAmber)) quick = i == 1;
    }
    if (in.x_pressed) quick = !quick;
    if (quick != roll_quick_) {
        audio.TriggerUiClick();
        roll_quick_ = quick;
        roll_.stamp = -1.0f;
        return;
    }
    if (!roll_quick_) {
        DrawRollBosses(db, save, in, audio, car_renderer, race_session, particles);
        return;
    }

    int distance = roll_distance_;
    int speed = roll_speed_;
    if (in.nav_left || in.nav_right || in.tab_prev || in.tab_next) distance = distance == 1 ? 2 : 1;
    if (in.nav_up || in.nav_down) speed = 1 - speed;
    for (int d = 1; d < 3; ++d) {
        if (DrawInteractiveButton(Rectangle{28.0f + 196.0f * static_cast<float>(d - 1), 70.0f, 188.0f, 50.0f}, d == 1 ? "1/2 milha" : "1 milha", roll_distance_ == d, tile::kRed)) distance = d;
    }
    for (int v = 0; v < 2; ++v) {
        if (DrawInteractiveButton(Rectangle{646.0f + 306.0f * static_cast<float>(v), 70.0f, 300.0f, 50.0f}, v == 0 ? "A partir dos 60 km/h" : "A partir dos 100 km/h", roll_speed_ == v, tile::kSteel)) speed = v;
    }
    if (distance != roll_distance_ || speed != roll_speed_) audio.TriggerUiClick();
    roll_distance_ = distance;
    roll_speed_ = speed;
    const bool pad = in.using_gamepad;
    if (DrawInteractiveButton(Rectangle{28.0f, 592.0f, 300.0f, 62.0f}, pad ? "[Y] Outro rival" : "Outro rival", false, tile::kSteel) || in.y_pressed) {
        roll_seed_ = roll_seed_ * 1664525u + 1013904223u;
        audio.TriggerUiClick();
    }

    // ---- Somebody of the same class, as close as possible ------------------------------------------------------------------
    const float meters = kDistances[roll_distance_].meters;
    const float roll_mps = kRollKmh[roll_speed_] / 3.6f;
    if (roll_seed_ == 0) roll_seed_ = DayOf(save, "lancado") | 1u;
    const ComputedCarStats mine_stats = db.ComputeCarStats(*mine);
    const float stamp = CarStamp(*mine, mine_stats) + static_cast<float>(roll_distance_ * 2 + roll_speed_) * 1000.0f + static_cast<float>(roll_seed_ % 9973u) * 7.0f;
    if (std::abs(stamp - roll_.stamp) > 0.001f) {
        roll_ = RollSetup{};
        roll_.stamp = stamp;
        uint32_t x = roll_seed_;
        roll_.conditions = db.RollConditions(Roll(x));
        const CarClass cls = ClassOf(IndexOf(db, *mine));
        roll_.mine = RollTime(db, *mine, roll_.conditions, meters, 0.88f, roll_mps);
        const std::vector<const RivalDef*> pool = ClassPool(db, cls, meters);
        float closest = 1.0e9f;
        for (int k = 0; k < 9 && !pool.empty() && roll_.mine > 0.0f; ++k) {
            const RivalDef& r = *pool[Roll(x) % pool.size()];
            const float t = RollTime(db, db.BuildRivalOnDay(r, roll_.conditions), roll_.conditions, meters, r.ai_skill, roll_mps);
            if (t <= 0.0f || Apart(t, roll_.mine) >= closest) continue;
            closest = Apart(t, roll_.mine);
            roll_.rival = r;
            roll_.theirs = t;
        }
        static constexpr int kPrizes[kCarClasses] = {350, 550, 850, 1300, 2000, 2900, 3800, 4900, 6300, 8000};
        roll_.prize = kPrizes[static_cast<int>(cls)] * (3 + roll_distance_) / 4 / 10 * 10;
    }
    if (roll_.theirs <= 0.0f) {
        DrawTextWrapped("O teu carro não chega ao fim desta distância. Vê o que ele precisa em Conselhos.", Rectangle{240.0f, 300.0f, 800.0f, 80.0f}, 20, RAYWHITE);
        return;
    }

    auto card = [&](Rectangle b, const OwnedCar& car, const std::string& who, Color ribbon, Color base, float time) {
        Tile t;
        t.rect = b;
        t.color = base;
        t.stage = true;
        DrawTileBack(t, false);
        DrawCarIn(car_renderer, db, car, b, 0.74f, 118.0f);
        const ComputedCarStats s = db.ComputeCarStats(car);
        DrawRibbon(who, b.x + 14.0f, b.y + 24.0f, 32.0f, ribbon);
        DrawClassBadge(IndexOf(db, car), b.x + b.width - 96.0f, b.y + 24.0f, 32.0f);
        DrawTextFit(CarName(db, car), b.x + 20.0f, b.y + b.height - 76.0f, 28, b.width - 40.0f, RAYWHITE);
        const CarDef* def = db.FindCar(car.car_id);
        DrawTextFit(TextFormat("%.0f CV  |  %.0f kg  |  %s", s.peak_hp, s.total_weight_kg, def != nullptr ? car.Drive(*def).c_str() : ""), b.x + 20.0f, b.y + b.height - 38.0f, 17, b.width - 200.0f, Color{202, 214, 236, 255});
        const char* const v = TextFormat("%.2f s", time);
        DrawText(v, static_cast<int>(b.x + b.width - 20.0f) - MeasureText(v, 26), static_cast<int>(b.y + b.height - 44.0f), 26, tile::kAmber);
        DrawRectangleLinesEx(b, 1.0f, Color{255, 255, 255, 40});
    };
    card(Rectangle{28.0f, 134.0f, 606.0f, 366.0f}, *mine, "TU", tile::kAmber, tile::kSteel, roll_.mine);
    card(Rectangle{646.0f, 134.0f, 606.0f, 366.0f}, db.BuildRivalOnDay(roll_.rival, roll_.conditions), roll_.rival.name, Color{236, 98, 88, 255}, tile::kRed, roll_.theirs);
    DrawConditions(roll_.conditions, Rectangle{28.0f, 512.0f, 606.0f, 64.0f});
    const Rectangle tell{646.0f, 512.0f, 606.0f, 64.0f};
    DrawPanel(tell);
    DrawTextFit("Prémio: " + FormatMoney(roll_.prize), tell.x + 16.0f, tell.y + 8.0f, 20, tell.width - 32.0f, kGood);
    DrawTextFit("Vão lado a lado. À terceira buzina, a fundo. Escolhe a mudança antes.", tell.x + 16.0f, tell.y + 37.0f, 16, tell.width - 32.0f, kSoft);

    if (!DrawInteractiveButton(Rectangle{340.0f, 592.0f, 912.0f, 62.0f}, pad ? "[A] Ir para a estrada" : "Ir para a estrada", true, tile::kRed) && !in.confirm) return;
    audio.TriggerUiClick();
    RaceRules rules;
    rules.conditions = roll_.conditions;
    rules.roll_mps = roll_mps;
    StartEvent(db, save, race_session, particles, RaceEvent::ROLL, roll_.rival, meters, rules);
}

// ---- Rei da Noite (King of the Hill: Risk vs. Cash Out) ---------------------------------------------------------------

void UiScreens::HandleKingNight(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    if (!PageHeader(db, save, "REI DA NOITE", in, audio, track_renderer, sw, sh)) return;
    const OwnedCar* mine = GetActiveCar(save);
    if (mine == nullptr) return;

    static constexpr float kMult[5] = {1.0f, 1.5f, 2.2f, 3.5f, 5.0f};
    static constexpr const char* kMultLbl[5] = {"1.0x", "1.5x", "2.2x", "3.5x", "5.0x"};
    static constexpr int kBasePrize[kCarClasses] = {450, 750, 1200, 1900, 3000, 4600, 6200, 8200, 10800, 14000};

    const int round_idx = std::min(save.koth_streak, 4);
    const float mult = kMult[round_idx];
    const int my_idx = IndexOf(db, *mine);
    const CarClass cls = ClassOf(my_idx);
    const float stamp = CarStamp(*mine, db.ComputeCarStats(*mine)) + static_cast<float>(save.koth_streak) * 13.0f;

    if (koth_stamp_ != stamp || koth_prep_streak_ != save.koth_streak) {
        koth_stamp_ = stamp;
        koth_prep_streak_ = save.koth_streak;
        uint32_t x = DayOf(save, "koth") ^ static_cast<uint32_t>(save.koth_streak * 2654435761u + save.total_wins * 97u + 31u);
        if (x == 0) x = 7;
        koth_conditions_ = db.RollConditions(Roll(x));
        koth_conditions_.hour = Hour::NIGHT;
        // Pick a night rival scaled slightly harder each streak round
        const int target_cls = std::clamp(static_cast<int>(cls) + (save.koth_streak >= 3 ? 1 : 0), 0, kCarClasses - 1);
        std::vector<const RivalDef*> pool = ClassPool(db, static_cast<CarClass>(target_cls), kQuarterMileM);
        if (pool.empty()) pool = ClassPool(db, cls, kQuarterMileM);
        const float my_et = SimulateRun(db, *mine, koth_conditions_, kQuarterMileM, save.traction_help).et_sec;
        // Earlier rounds slightly softer, round 4-5 razor close
        const float target_gap = std::max(-0.04f, 0.22f - static_cast<float>(save.koth_streak) * 0.065f);
        float best_diff = 1.0e9f;
        RivalDef picked;
        if (!pool.empty()) picked = *pool[Roll(x) % pool.size()];
        for (int k = 0; k < 12 && !pool.empty(); ++k) {
            const RivalDef& cand = *pool[Roll(x) % pool.size()];
            const float cet = SimulateRun(db, db.BuildRivalOnDay(cand, koth_conditions_), koth_conditions_, kQuarterMileM, false).et_sec;
            if (cet <= 0.0f) continue;
            const float diff = std::abs((cet - my_et) - target_gap);
            if (diff < best_diff) {
                best_diff = diff;
                picked = cand;
            }
        }
        picked.ai_skill = std::clamp(0.78f + static_cast<float>(save.koth_streak) * 0.045f, 0.78f, 0.97f);
        koth_rival_ = picked;
        koth_round_prize_ = static_cast<int>(std::lround(static_cast<float>(kBasePrize[static_cast<int>(cls)]) * mult / 10.0f)) * 10;
    }

    const Color kNightAccent{196, 68, 178, 255};
    // ---- Top Escalating Multiplier Ladder (1.0x -> 1.5x -> 2.2x -> 3.5x -> 5.0x) ----
    const Rectangle ladder{24.0f, 64.0f, 1232.0f, 62.0f};
    look::Box(ladder, Color{12, 14, 24, 232}, kNightAccent, 1.6f, 8.0f);
    DrawRibbon("ESCALADA NOTURNA", ladder.x + 12.0f, ladder.y + 15.0f, 32.0f, kNightAccent);
    const float step_x0 = ladder.x + 286.0f;
    const float step_w = 112.0f;
    for (int i = 0; i < 5; ++i) {
        const Rectangle pill{step_x0 + static_cast<float>(i) * (step_w + 10.0f), ladder.y + 12.0f, step_w, 38.0f};
        const bool passed = i < save.koth_streak;
        const bool current = i == round_idx;
        const Color col = current ? look::kGold : (passed ? look::kGood : look::kEdge);
        if (current) look::Glow(pill, look::kGold, 0.65f, 6.0f);
        look::Box(pill, current ? Color{56, 42, 16, 242} : (passed ? Color{20, 52, 38, 232} : Color{18, 22, 34, 215}), col, current ? 2.0f : 1.2f, 6.0f);
        DrawTextCentered(kMultLbl[i], pill.x + pill.width * 0.5f, pill.y + 9.0f, 20, pill.width - 8.0f, current ? look::kGold : (passed ? look::kGood : look::kSoft));
    }
    // Accumulated pot & best streak on the right side of the ladder
    const Rectangle pot_box{ladder.x + ladder.width - 332.0f, ladder.y + 8.0f, 320.0f, 46.0f};
    look::Box(pot_box, save.koth_pot > 0 ? Color{26, 46, 36, 240} : Color{18, 22, 34, 220}, save.koth_pot > 0 ? look::kGood : look::kEdge, 1.4f, 6.0f);
    DrawTextFit(TextFormat("POTE: %s", FormatMoney(save.koth_pot).c_str()), pot_box.x + 12.0f, pot_box.y + 5.0f, 20, 296.0f, save.koth_pot > 0 ? look::kGood : RAYWHITE);
    DrawTextFit(TextFormat("Série atual: %d   |   Recorde: %d", save.koth_streak, save.koth_best_streak), pot_box.x + 12.0f, pot_box.y + 27.0f, 13, 296.0f, kSoft);

    // ---- Cars nose to nose on the night street ----
    const OwnedCar rival_car = db.BuildRivalOnDay(koth_rival_, koth_conditions_);
    const Rectangle view{24.0f, 134.0f, 1232.0f, 250.0f};
    DrawCarsOnStrip(db, car_renderer, koth_conditions_, view, *mine, &rival_car, true);
    look::Box(view, BLANK, kNightAccent, 1.6f, 8.0f);
    DrawRibbon("TU", view.x + 14.0f, view.y + 12.0f, 30.0f, look::kGood);
    DrawClassBadge(my_idx, view.x + 16.0f, view.y + 50.0f, 26.0f);
    DrawTextFit(CarName(db, *mine), view.x + 92.0f, view.y + 53.0f, 20, 480.0f, RAYWHITE);
    DrawRibbon(koth_rival_.name, view.x + view.width * 0.5f + 14.0f, view.y + 12.0f, 30.0f, kNightAccent);
    DrawClassBadge(IndexOf(db, rival_car), view.x + view.width * 0.5f + 16.0f, view.y + 50.0f, 26.0f);
    DrawTextFit(CarName(db, rival_car) + TextFormat("   (+%s se venceres)", FormatMoney(koth_round_prize_).c_str()),
                view.x + view.width * 0.5f + 92.0f, view.y + 53.0f, 19, 500.0f, look::kGold);

    // ---- Comparison table ----
    const Rectangle table{24.0f, 392.0f, 1232.0f, 196.0f};
    DrawCarsTable(db, table, koth_conditions_, *mine, rival_car);

    // ---- Action buttons: Risk next round OR Cash Out ----
    const bool pad = in.using_gamepad;
    g_pad_menu.Begin(in, 98, 0);
    bool race_now = false;
    bool cash_out = false;
    if (save.koth_pot > 0) {
        const std::string risk_lbl = TextFormat("%sARRISCAR RONDA %d (%s  ->  +%s)", pad ? "[A] " : "", save.koth_streak + 1, kMultLbl[round_idx], FormatMoney(koth_round_prize_).c_str());
        const std::string bank_lbl = TextFormat("RECOLHER POTE (%s)", FormatMoney(save.koth_pot).c_str());
        race_now = DrawInteractiveButton(Rectangle{24.0f, 600.0f, 754.0f, 60.0f}, risk_lbl.c_str(), true, kNightAccent);
        cash_out = DrawInteractiveButton(Rectangle{792.0f, 600.0f, 464.0f, 60.0f}, bank_lbl.c_str(), false, Color{36, 168, 92, 255});
    } else {
        const std::string start_lbl = TextFormat("%sENTRAR NA NOITE — RONDA 1 (%s  ->  +%s)", pad ? "[A] " : "", kMultLbl[0], FormatMoney(koth_round_prize_).c_str());
        race_now = DrawInteractiveButton(Rectangle{24.0f, 600.0f, 1232.0f, 60.0f}, start_lbl.c_str(), true, kNightAccent);
    }
    g_pad_menu.End();
    DrawTextCentered("1 derrota limpa o pote da noite. Recolhe quando quiseres ou arrisca até 5.0x!", static_cast<float>(sw) * 0.5f, 672.0f, 16, 1180.0f, kSoft);

    if (cash_out && save.koth_pot > 0) {
        const int banked = save.koth_pot;
        save.money += banked;
        save.koth_pot = 0;
        save.koth_streak = 0;
        koth_stamp_ = -1.0f;
        save_mgr.Save(save);
        audio.TriggerBackfire(0.9f);
        ShowToast("CASH OUT! Recolheste " + FormatMoney(banked) + " para a tua conta!", look::kGood);
        return;
    }
    if (race_now) {
        audio.TriggerUiClick();
        RaceRules rules;
        rules.conditions = koth_conditions_;
        StartEvent(db, save, race_session, particles, RaceEvent::KING_NIGHT, koth_rival_, kQuarterMileM, rules);
    }
}

}  // namespace drag
