// Trophies, the best run of every class and the codes to give a setup to somebody else
#include "ui_screens.h"
#include "../core/share_code.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace drag {

namespace {

constexpr Color kSoft{190, 204, 228, 255};
constexpr Color kGood{104, 240, 140, 255};
constexpr float kBannerSec = 3.6f;

void Least(std::map<std::string, int>& counters, const char* name, int value) {
    const auto it = counters.find(name);
    if (it == counters.end() || value < it->second) counters[name] = value;
}

void Most(std::map<std::string, int>& counters, const char* name, int value) {
    int& now = counters[name];
    now = std::max(now, value);
}

bool Reached(const TrophyDef& t, const std::map<std::string, int>& counters) {
    const auto it = counters.find(t.counter);
    if (it == counters.end()) return false;
    return t.at_most ? it->second < t.value : it->second >= t.value;
}

std::string RecordKey(int car_class, int distance) { return std::string(ClassName(static_cast<CarClass>(car_class))) + "/" + std::to_string(distance); }

// How far a trophy is, as the player reads it
std::string Progress(const TrophyDef& t, const std::map<std::string, int>& counters) {
    const auto it = counters.find(t.counter);
    if (t.at_most) {
        if (it == counters.end()) return "Ainda sem registo";
        return TextFormat("Melhor: %.3f s", static_cast<double>(it->second) / 1000.0);
    }
    const int now = it == counters.end() ? 0 : it->second;
    if (t.counter == "top_kmh") return TextFormat("Melhor: %d km/h", now);
    if (t.counter == "top_hp") return TextFormat("Melhor: %d CV", now);
    if (t.counter == "top_index") return TextFormat("Melhor: índice %d", now);
    if (t.counter == "peak_g") return TextFormat("Melhor: %.2f G", static_cast<double>(now) / 100.0);
    return TextFormat("%d de %d", std::min(now, t.value), t.value);
}

}  // namespace

void UiScreens::CountRun(const GameDatabase& db, PlayerSaveData& save, const DragRaceSession& session) {
    const VehicleSimState& p = session.Player();
    const TelemetryData& t = p.telemetry;
    if (test_drive_) return;
    std::map<std::string, int>& c = save.counters;
    // The mechanics work while the player races
    if (session.HasOpponent()) {
        for (WorkshopCar& w : save.workshop) w.races_left = std::max(0, w.races_left - 1);
    }
    const bool clean = p.finished && !t.false_start_red_light;
    const bool borrowed = active_race_is_challenge_;
    const bool roll = race_event_ == RaceEvent::ROLL;
    const CarDef* const mine = db.FindCar(race_car_.car_id);
    if (t.false_start_red_light) ++c["red_lights"];
    if (p.engine_blown) ++c["blown_engines"];
    if (!borrowed) {
        Most(c, "top_hp", static_cast<int>(std::lround(session.PlayerStats().peak_hp)));
        Most(c, "top_index", IndexOf(db, race_car_));
        Most(c, "peak_g", static_cast<int>(std::lround(t.peak_accel_g * 100.0f)));
    }
    if (clean) {
        if (!roll && t.reaction_time_sec > 0.0f) Least(c, "best_rt_ms", static_cast<int>(t.reaction_time_sec * 1000.0f));
        Most(c, "top_kmh", static_cast<int>(t.finish_speed_kmh));
        if (run_changes_ >= 3 && run_good_changes_ == run_changes_) ++c["perfect_runs"];
    }
    if (clean && !roll && !borrowed) {
        const std::pair<const char*, float> times[4] = {{"best_60ft_ms", t.time_60ft_sec}, {"best_quarter_ms", t.time_quarter_sec}, {"best_half_ms", t.time_half_sec}, {"best_mile_ms", t.time_mile_sec}};
        for (const auto& [name, sec] : times) {
            if (sec > 0.0f) Least(c, name, static_cast<int>(sec * 1000.0f));
        }
        for (int d = 0; d < 3; ++d) {
            if (std::abs(kDistances[d].meters - session.TargetDistanceM()) > 1.0f) continue;
            ClassRecord& r = save.records[RecordKey(static_cast<int>(ClassOf(IndexOf(db, race_car_))), d)];
            const float et = t.finish_time_sec - t.reaction_time_sec;
            if (r.et_sec > 0.0f && et >= r.et_sec) continue;
            const CarDef* def = db.FindCar(race_car_.car_id);
            r = ClassRecord{et, t.finish_speed_kmh, !race_car_.nickname.empty() ? race_car_.nickname : (def != nullptr ? def->name : std::string())};
        }
    }
    if (reward_summary_.player_won && session.HasOpponent()) {
        const RaceConditions& day = session.Rules().conditions;
        const bool rain = day.weather == Weather::RAIN;
        if (rain) ++c["rain_wins"];
        if (day.weather == Weather::FOG) ++c["fog_wins"];
        if (day.weather == Weather::SAND) ++c["sand_wins"];
        if (day.hour == Hour::NIGHT) ++c["night_wins"];
        if (day.altitude_m >= 1000.0f) ++c["high_wins"];
        if (!day.scene.empty()) c["track_" + day.scene] = 1;
        if (session.PlayerStats().diesel) ++c["diesel_wins"];
        if (session.PlayerStats().peak_hp < 120.0f) ++c["tiny_wins"];
        if (!roll && t.reaction_time_sec > 0.5f) ++c["late_wins"];
        if (!session.Rules().Handicap() && IndexOf(db, active_rival_car_) >= IndexOf(db, race_car_) + 40) ++c["giant_wins"];
        if (mine != nullptr) {
            const std::string& drive = race_car_.Drive(*mine);
            if (rain && drive == "RWD") ++c["rain_rwd_wins"];
            ++c[drive == "FWD" ? "fwd_wins" : drive == "RWD" ? "rwd_wins" : "awd_wins"];
            if (mine->year < 1980) ++c["classic_wins"];
            if (!borrowed && race_car_.engine_id != mine->stock_engine_id) ++c["swap_wins"];
            if (!borrowed && drive != mine->drivetrain) ++c["converted_wins"];
        }
        const TelemetryData& o = session.Opponent().telemetry;
        if (!session.Rules().Handicap() && session.Opponent().finished && !o.false_start_red_light && o.finish_time_sec > t.finish_time_sec) Least(c, "best_margin_ms", static_cast<int>((o.finish_time_sec - t.finish_time_sec) * 1000.0f));
    }
}

void UiScreens::CheckTrophies(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr) {
    if (save.choosing_starter) return;
    save.counters["wins"] = save.total_wins;
    save.counters["pinkslips"] = save.pinkslips_won;
    save.counters["garage_cars"] = static_cast<int>(save.garage.size());
    save.counters["losses"] = save.total_losses;
    save.counters["koth_best"] = save.koth_best_streak;
    save.counters["rivals"] = static_cast<int>(save.defeated_rivals.size());
    save.counters["respect"] = save.online_respect;
    save.counters["setups"] = static_cast<int>(save.setups.size());
    save.counters["own_liveries"] = static_cast<int>(save.own_liveries.size());
    int legends = 0, winners = 0, vinyls = 0;
    for (const OwnedCar& car : save.garage) {
        legends += car.IsLegend() ? 1 : 0;
        winners += car.wins > 0 ? 1 : 0;
        vinyls = std::max(vinyls, static_cast<int>(car.vinyls.size()));
    }
    save.counters["legends"] = legends;
    save.counters["winning_cars"] = winners;
    save.counters["max_vinyls"] = vinyls;
    save.counters["tracks_won"] = static_cast<int>(std::count_if(save.counters.begin(), save.counters.end(), [](const auto& c) { return c.first.rfind("track_", 0) == 0; }));
    bool changed = false;
    for (const TrophyDef& t : db.Trophies()) {
        if (save.trophies.count(t.id) > 0 || !Reached(t, save.counters)) continue;
        save.trophies.insert(t.id);
        save.money += t.prize;
        new_trophies_.push_back(t.name + "  +" + FormatMoney(t.prize));
        changed = true;
    }
    if (changed) save_mgr.Save(save);
}

void UiScreens::DrawTrophyBanner(float dt, int sw) {
    if (new_trophies_.empty()) return;
    if (banner_sec_ <= 0.0f) banner_sec_ = kBannerSec;
    const float in_out = std::min({1.0f, (kBannerSec - banner_sec_) * 5.0f, banner_sec_ * 5.0f});
    const float slide = 1.0f - (1.0f - in_out) * (1.0f - in_out);
    // Over the header, where there is nothing to press
    const Rectangle b{sw * 0.5f - 236.0f, -60.0f + 60.0f * slide, 472.0f, 56.0f};
    DrawSlanted(Rectangle{b.x - 5.0f, b.y, b.width + 10.0f, b.height}, 11.0f, tile::kAmber);
    DrawSlanted(b, 11.0f, Color{16, 20, 30, 255});
    DrawTileIcon(TileIcon::TROPHY, Vector2{b.x + 42.0f, b.y + 28.0f}, 48.0f);
    DrawTextFit("TROFÉU CONQUISTADO", b.x + 82.0f, b.y + 7.0f, 14, 360.0f, tile::kAmber);
    DrawTextFit(new_trophies_.front(), b.x + 80.0f, b.y + 26.0f, 20, 372.0f, RAYWHITE);
    banner_sec_ -= dt;
    if (banner_sec_ <= 0.0f) new_trophies_.erase(new_trophies_.begin());
}

void UiScreens::HandleRecords(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, int sw, int sh) {
    // The keypad of the codes uses B to rub out
    const bool typing = records_tab_ == 2 && !typed_code_.empty();
    InputState header = in;
    if (typing) header.cancel = false;
    if (!PageHeader(db, save, "TROFÉUS E PARTILHA", header, audio, track_renderer, sw, sh)) return;
    const char* const tabs[3] = {"Troféus", "Recordes por classe", "Códigos de setup"};
    int want = records_tab_;
    if (in.tab_prev) want = (want + 2) % 3;
    if (in.tab_next) want = (want + 1) % 3;
    for (int i = 0; i < 3; ++i) {
        if (DrawInteractiveButton(Rectangle{28.0f + 412.0f * static_cast<float>(i), 66.0f, 400.0f, 44.0f}, tabs[i], records_tab_ == i, tile::kRed)) want = i;
    }
    if (want != records_tab_) {
        records_tab_ = want;
        audio.TriggerUiClick();
        return;
    }

    if (records_tab_ == 0) {
        constexpr int kColumns = 3;
        constexpr int kRows = 5;
        const int count = static_cast<int>(db.Trophies().size());
        const int pages = (count + kColumns * kRows - 1) / (kColumns * kRows);
        if (in.nav_down || in.nav_right) records_scroll_ = std::min(pages - 1, records_scroll_ + 1);
        if (in.nav_up || in.nav_left) records_scroll_ = std::max(0, records_scroll_ - 1);
        for (int i = 0; i < kColumns * kRows; ++i) {
            const int n = records_scroll_ * kColumns * kRows + i;
            if (n >= count) break;
            const TrophyDef& t = db.Trophies()[static_cast<size_t>(n)];
            const bool won = save.trophies.count(t.id) > 0;
            const Rectangle b{28.0f + 412.0f * static_cast<float>(i % kColumns), 122.0f + 102.0f * static_cast<float>(i / kColumns), 400.0f, 94.0f};
            DrawRectangleRec(b, won ? Color{58, 48, 22, 250} : Color{20, 25, 37, 250});
            DrawRectangleRec(Rectangle{b.x, b.y, 5.0f, b.height}, won ? tile::kAmber : Color{74, 88, 120, 255});
            DrawTileIcon(TileIcon::TROPHY, Vector2{b.x + 50.0f, b.y + 47.0f}, 66.0f);
            if (!won) DrawRectangleRec(Rectangle{b.x + 6.0f, b.y, 88.0f, b.height}, Color{20, 25, 37, 200});
            DrawTextFit(t.name, b.x + 100.0f, b.y + 10.0f, 21, 290.0f, won ? tile::kAmber : RAYWHITE);
            DrawTextFit(t.text, b.x + 100.0f, b.y + 38.0f, 15, 290.0f, kSoft);
            DrawTextFit(won ? std::string("Conquistado") : Progress(t, save.counters), b.x + 100.0f, b.y + 64.0f, 16, 180.0f, won ? kGood : Color{160, 206, 255, 255});
            const std::string prize = FormatMoney(t.prize);
            DrawText(prize.c_str(), static_cast<int>(b.x + b.width - 12.0f) - MeasureText(prize.c_str(), 17), static_cast<int>(b.y + 63.0f), 17, won ? Color{150, 158, 178, 255} : kGood);
        }
        DrawTextFit(TextFormat("%zu de %d conquistados", save.trophies.size(), count), 32.0f, 660.0f, 20, 500.0f, RAYWHITE);
        if (DrawInteractiveButton(Rectangle{852.0f, 644.0f, 190.0f, 50.0f}, "< Anteriores", false, tile::kSteel)) records_scroll_ = std::max(0, records_scroll_ - 1);
        if (DrawInteractiveButton(Rectangle{1050.0f, 644.0f, 202.0f, 50.0f}, "Seguintes >", false, tile::kSteel)) records_scroll_ = std::min(pages - 1, records_scroll_ + 1);
        return;
    }

    if (records_tab_ == 1) {
        if (in.nav_left || in.nav_up) records_distance_ = (records_distance_ + 2) % 3;
        if (in.nav_right || in.nav_down) records_distance_ = (records_distance_ + 1) % 3;
        const char* const names[3] = {"1/4 de milha", "1/2 milha", "1 milha"};
        for (int d = 0; d < 3; ++d) {
            if (DrawInteractiveButton(Rectangle{28.0f + 206.0f * static_cast<float>(d), 124.0f, 198.0f, 46.0f}, names[d], records_distance_ == d, tile::kSteel)) records_distance_ = d;
        }
        for (int c = 0; c < kCarClasses; ++c) {
            const Rectangle b{28.0f, 180.0f + 48.0f * static_cast<float>(c), 1224.0f, 43.0f};
            const RGBAColor k = ClassColor(static_cast<CarClass>(c));
            DrawRectangleRec(b, Color{20, 25, 37, 250});
            DrawSlanted(Rectangle{b.x, b.y, 92.0f, b.height}, 8.0f, k.ToRaylib());
            DrawTextCentered(ClassName(static_cast<CarClass>(c)), b.x + 48.0f, b.y + 8.0f, 27, 74.0f, c == static_cast<int>(CarClass::APX) ? Color{16, 18, 24, 255} : RAYWHITE);
            const auto it = save.records.find(RecordKey(c, records_distance_));
            if (it == save.records.end() || it->second.et_sec <= 0.0f) {
                DrawTextFit("Ainda ninguém correu nesta classe", b.x + 126.0f, b.y + 12.0f, 18, 700.0f, Color{120, 132, 156, 255});
                continue;
            }
            DrawTextFit(it->second.car, b.x + 126.0f, b.y + 11.0f, 21, 560.0f, RAYWHITE);
            DrawTextFit(TextFormat("%.0f km/h", it->second.speed_kmh), b.x + 760.0f, b.y + 12.0f, 19, 180.0f, kSoft);
            const char* const et = TextFormat("%.3f s", it->second.et_sec);
            DrawText(et, static_cast<int>(b.x + b.width - 24.0f) - MeasureText(et, 26), static_cast<int>(b.y + 9.0f), 26, tile::kAmber);
        }
        return;
    }
    DrawSharePage(db, save, save_mgr, in, audio);
}

void UiScreens::DrawSharePage(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio) {
    const OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) return;
    const CarDef* def = db.FindCar(car->car_id);
    const bool pad = in.using_gamepad;

    // ---- Mine ------------------------------------------------------------------------------------------------------------
    const Rectangle mine{28.0f, 122.0f, 1224.0f, 122.0f};
    DrawPanel(mine);
    DrawTextFit("O código do teu " + (def != nullptr ? def->name : std::string("carro")) + ", com as peças e a afinação. Dá-o a um amigo.", mine.x + 20.0f, mine.y + 14.0f, 18, 900.0f, kSoft);
    const std::string code = EncodeSetup(db, *car);
    DrawTextFit(code, mine.x + 20.0f, mine.y + 52.0f, 36, mine.width - 40.0f, tile::kAmber);
#if !defined(__SWITCH__) && !defined(__ANDROID__)
    if (DrawInteractiveButton(Rectangle{mine.x + mine.width - 180.0f, mine.y + 10.0f, 164.0f, 34.0f}, "Copiar", false, tile::kSteel)) {
        SetClipboardText(code.c_str());
        ShowToast("Código copiado.");
        audio.TriggerUiClick();
    }
#endif

    // ---- Somebody else's ---------------------------------------------------------------------------------------------------
    const Rectangle theirs{28.0f, 256.0f, 1224.0f, 86.0f};
    DrawPanel(theirs);
    DrawTextFit("Escreve aqui o código de outra pessoa:", theirs.x + 20.0f, theirs.y + 10.0f, 17, 700.0f, kSoft);
    std::string shown;
    for (size_t i = 0; i < typed_code_.size(); ++i) {
        if (i > 0 && i % 5 == 0) shown += '-';
        shown += typed_code_[i];
    }
    if (std::fmod(GetTime(), 1.0) < 0.55) shown += '_';
    DrawTextFit(shown, theirs.x + 20.0f, theirs.y + 38.0f, 32, theirs.width - 40.0f, RAYWHITE);

    OwnedCar found;
    const bool ok = typed_code_.size() >= 16 && DecodeSetup(db, typed_code_, found);

    // Keys: four rows of eight, and the actions beside them
    const std::string keys = kShareAlphabet;
    constexpr int kColumns = 8;
    constexpr size_t kMaxCode = 80;
    if (in.nav_left) key_cursor_ = (key_cursor_ / kColumns) * kColumns + (key_cursor_ % kColumns + kColumns - 1) % kColumns;
    if (in.nav_right) key_cursor_ = (key_cursor_ / kColumns) * kColumns + (key_cursor_ % kColumns + 1) % kColumns;
    if (in.nav_up) key_cursor_ = (key_cursor_ + 32 - kColumns) % 32;
    if (in.nav_down) key_cursor_ = (key_cursor_ + kColumns) % 32;
    char typed = 0;
    for (int i = 0; i < 32; ++i) {
        const Rectangle b{28.0f + 100.0f * static_cast<float>(i % kColumns), 356.0f + 84.0f * static_cast<float>(i / kColumns), 92.0f, 76.0f};
        const char label[2] = {keys[static_cast<size_t>(i)], 0};
        if (DrawInteractiveButton(b, label, pad && key_cursor_ == i, tile::kSteel)) typed = label[0];
    }
    if (pad && in.confirm) typed = keys[static_cast<size_t>(key_cursor_)];
#if !defined(__SWITCH__) && !defined(__ANDROID__)
    const char* const board = DrawInteractiveButton(Rectangle{848.0f, 526.0f, 404.0f, 76.0f}, "Colar", false, tile::kSteel) ? GetClipboardText() : nullptr;
    if (board != nullptr) {
        typed_code_.clear();
        for (const char* p = board; *p != 0 && typed_code_.size() < kMaxCode; ++p) {
            char c = *p >= 'a' && *p <= 'z' ? static_cast<char>(*p - 'a' + 'A') : *p;
            c = c == 'O' ? '0' : (c == 'I' || c == 'L' ? '1' : c);
            if (keys.find(c) != std::string::npos) typed_code_ += c;
        }
        audio.TriggerUiClick();
    }
#endif
    if (typed != 0 && typed_code_.size() < kMaxCode) {
        typed_code_ += typed;
        audio.TriggerUiClick();
    }
    const bool rub = DrawInteractiveButton(Rectangle{848.0f, 440.0f, 404.0f, 76.0f}, pad ? "[B] Apagar a última" : "Apagar a última", false, tile::kCoal) || in.cancel;
    if (rub && !typed_code_.empty()) {
        typed_code_.pop_back();
        audio.TriggerUiClick();
    }
    if (in.y_pressed) typed_code_.clear();

    const Rectangle add{848.0f, 356.0f, 404.0f, 76.0f};
    const CarDef* fd = ok ? db.FindCar(found.car_id) : nullptr;
    const std::string label = ok && fd != nullptr ? std::string(pad ? "[+] " : "") + "Guardar: " + fd->name : (typed_code_.size() < 16 ? std::string("À espera do código") : std::string("Falta ou sobra um carácter"));
    if ((DrawInteractiveButton(add, label.c_str(), ok, ok ? Color{36, 150, 88, 255} : Color{70, 74, 84, 255}) || in.plus_pressed) && ok && fd != nullptr) {
        SavedSetup s;
        s.name = "Partilhado, " + fd->name;
        s.car = found;
        save.setups.push_back(std::move(s));
        save_mgr.Save(save);
        typed_code_.clear();
        audio.TriggerBackfire(0.5f);
        ShowToast("Guardado nos teus setups. Aplica-o num " + fd->name + ".");
    }
}

}  // namespace drag
