// Used cars: six at a time, with whatever the last owner fitted, and other ones every few races
#include "ui_screens.h"
#include "mech_illustrations.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr int kOffers = 8;
constexpr int kWrecks = 3;         // the last ones of the list do not run
constexpr int kMostRaces = 10;     // the longest a wreck stays in the workshop
constexpr int kRacesPerWeek = 4;   // the market changes after this many races

uint32_t Roll(uint32_t& x) {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}

constexpr const char* kStories[] = {
    "Achado num celeiro, debaixo de uma lona.",
    "O dono teve gémeos e precisa de uma carrinha.",
    "Correu dois anos nas arrancadas do bairro.",
    "Só um dono, e gostava de mexer nele ao domingo.",
    "Vendido à pressa: a oficina quer o espaço.",
    "Veio de um projeto que ficou a meio.",
    "Esteve parado, mas pega à primeira.",
    "Traz as peças todas montadas e nenhuma fatura.",
};

constexpr const char* kWreckStories[] = {
    "Leva-o num reboque: por si não sai do sítio.",
    "Dez anos à chuva atrás de uma casa.",
    "O seguro deu-o como perdido.",
    "Partiu numa corrida e ninguém lhe pegou mais.",
};

}  // namespace

// Faded, rusty and scratched, less and less as the work goes on
OwnedCar UiScreens::WornCar(const OwnedCar& car, float wear) {
    OwnedCar out = car;
    if (wear <= 0.0f) return out;
    const float k = 0.20f + 0.35f * std::min(1.0f, wear);
    const auto fade = [k](unsigned char c, float to) { return static_cast<unsigned char>(static_cast<float>(c) * (1.0f - k) + to * k); };
    out.paint_color = RGBAColor{fade(car.paint_color.r, 104.0f), fade(car.paint_color.g, 88.0f), fade(car.paint_color.b, 74.0f), 255};
    out.paint_finish = PaintFinish::MATTE;
    out.neon_enabled = false;
    // The same marks for the same car every time: rust low on the body, a panel in primer and long scratches
    struct Mark {
        const char* shape;
        float x, y, w, h;
        RGBAColor color;
    };
    static constexpr RGBAColor kRust{112, 54, 24, 235};
    static constexpr RGBAColor kDeepRust{70, 36, 22, 245};
    static constexpr RGBAColor kPrimer{128, 130, 132, 255};
    static constexpr RGBAColor kScratch{206, 204, 198, 210};
    static constexpr Mark kMarks[] = {
        {"spray", 0.50f, 0.24f, 0.34f, 0.16f, kRust}, {"splat", 0.24f, 0.30f, 0.13f, 0.26f, kRust}, {"splat", 0.80f, 0.32f, 0.12f, 0.24f, kDeepRust}, {"rounded", 0.55f, 0.42f, 0.17f, 0.24f, kPrimer},
        {"claws", 0.36f, 0.45f, 0.20f, 0.18f, kScratch}, {"splat", 0.90f, 0.42f, 0.08f, 0.18f, kRust}, {"spray", 0.12f, 0.46f, 0.18f, 0.18f, kDeepRust}, {"splat", 0.46f, 0.30f, 0.09f, 0.18f, kDeepRust},
    };
    uint32_t x = 2166136261u;
    for (char c : car.car_id) x = (x ^ static_cast<unsigned char>(c)) * 16777619u;
    x |= 1u;
    const int count = std::clamp(static_cast<int>(std::ceil(wear * static_cast<float>(std::size(kMarks)))), 1, static_cast<int>(std::size(kMarks)));
    for (int i = 0; i < count; ++i) {
        const Mark& m = kMarks[i];
        const auto shake = [&x](float range) { return (static_cast<float>(Roll(x) % 1000u) / 999.0f - 0.5f) * range; };
        VinylLayer v;
        v.shape = m.shape;
        v.pos_x = m.x + shake(0.06f);
        v.pos_y = m.y + shake(0.04f);
        v.scale_x = m.w * (1.0f + shake(0.4f));
        v.scale_y = m.h * (1.0f + shake(0.4f));
        v.rotation_deg = m.color.r == kPrimer.r ? 0.0f : shake(50.0f);
        v.color = m.color;
        out.vinyls.push_back(v);
    }
    return out;
}

void UiScreens::DeliverRepairs(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr) {
    for (size_t i = 0; i < save.workshop.size(); ++i) {
        if (save.workshop[i].races_left > 0) continue;
        const CarDef* def = db.FindCar(save.workshop[i].car.car_id);
        save.garage.push_back(std::move(save.workshop[i].car));
        save.workshop.erase(save.workshop.begin() + static_cast<std::ptrdiff_t>(i));
        ++save.counters["restored"];
        save_mgr.Save(save);
        ShowToast((def != nullptr ? def->name : std::string("O carro")) + " saiu da oficina. Já o tens na Garagem.");
        return;
    }
}

void UiScreens::FillMarket(const GameDatabase& db, const PlayerSaveData& save) {
    const std::string key = std::to_string((save.total_wins + save.total_losses) / kRacesPerWeek);
    if (market_key_ == key && !market_.empty()) return;
    market_key_ = key;
    market_.clear();
    market_idx_ = 0;
    uint32_t x = (static_cast<uint32_t>(std::stoi(key)) + 11u) * 2654435761u;
    // Prices around what this player deals with: one out of reach now and then, to dream
    int best = 1;
    for (const auto& [id, tier] : save.career_tier) best = std::max(best, tier);
    const float reach = 9000.0f * std::pow(1.55f, static_cast<float>(best - 1));
    // The wrecks can be cars that would cost too much in one piece
    std::vector<const CarDef*> pool, wrecks;
    for (const CarDef& c : db.Cars()) {
        const float price = static_cast<float>(c.price);
        if (price < reach * 3.0f && price > reach * 0.10f) pool.push_back(&c);
        if (price < reach * 4.0f && price > reach * 0.40f) wrecks.push_back(&c);
    }
    static const char* const kCategories[] = {"intake", "exhaust", "camshaft", "ecu", "weight_reduction", "brakes", "clutch", "tires", "intercooler", "suspension", "differential", "internals"};
    static std::string OwnedCar::*const kParts[] = {&OwnedCar::intake_id, &OwnedCar::exhaust_id, &OwnedCar::camshaft_id, &OwnedCar::ecu_id, &OwnedCar::weight_id, &OwnedCar::brakes_id, &OwnedCar::clutch_id,
                                                    &OwnedCar::tires_id, &OwnedCar::intercooler_id, &OwnedCar::suspension_id, &OwnedCar::diff_id, &OwnedCar::internals_id};
    // Whoever is starting finds cars with a part or two, not whole builds
    const int most_level = std::min(3, 1 + best / 3);
    for (int n = 0; n < kOffers; ++n) {
        const bool wreck = n >= kOffers - kWrecks;
        if (wreck) pool.swap(wrecks);
        if (pool.empty()) break;
        // Every other one is among the cheapest, so there is always something within reach
        std::sort(pool.begin(), pool.end(), [](const CarDef* a, const CarDef* b) { return a->price != b->price ? a->price < b->price : a->id < b->id; });
        const size_t pick = Roll(x) % (n % 2 == 0 ? std::max<size_t>(1, pool.size() / 4) : pool.size());
        const CarDef& def = *pool[pick];
        pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(pick));
        if (wreck) {
            pool.swap(wrecks);
            wrecks.erase(std::remove_if(wrecks.begin(), wrecks.end(), [&](const CarDef* c) { return std::any_of(market_.begin(), market_.end(), [&](const UsedCar& u) { return u.car.car_id == c->id; }); }), wrecks.end());
        }
        UsedCar u;
        u.key = key + "/" + std::to_string(n);
        u.car = db.CreateStockOwnedCar(def, 0);
        // Between a couple of parts and a whole build
        const int level = 1 + static_cast<int>(Roll(x) % static_cast<uint32_t>(most_level));
        const int chance = most_level == 1 ? 6 + static_cast<int>(Roll(x) % 16u) : 25 + static_cast<int>(Roll(x) % 45u);
        for (size_t i = 0; i < std::size(kCategories); ++i) {
            if (static_cast<int>(Roll(x) % 100u) >= chance) continue;
            const MechPartDef* fitted = db.FindMechPart(u.car.*kParts[i]);
            for (const MechPartDef* p : db.GetMechPartsByCategory(kCategories[i])) {
                if (p->stage <= level && (fitted == nullptr || p->stage > fitted->stage)) {
                    u.car.*kParts[i] = p->id;
                    fitted = p;
                }
            }
        }
        if (Roll(x) % 100u < (most_level == 1 ? 8u : 30u)) {
            static const char* const kTurbos[] = {"fi_single_street", "fi_twin_street", "fi_sc_roots", "fi_single_sport"};
            u.car.fi_id = kTurbos[Roll(x) % (level > 1 ? 4u : 3u)];
            const ComputedCarStats st = db.ComputeCarStats(u.car);
            u.car.tuning.boost_target_bar = st.max_boost_bar * 0.6f;
            while (u.car.tuning.boost_target_bar > 0.1f && db.KnockExcess(u.car, u.car.tuning.boost_target_bar, false, 30.0f, 105.0f) > 0.0f) u.car.tuning.boost_target_bar -= 0.05f;
        }
        const std::vector<NamedColor>& colors = db.Palette();
        if (!colors.empty()) u.car.paint_color = colors[Roll(x) % colors.size()].color;
        u.car.paint_finish = static_cast<PaintFinish>(Roll(x) % 4u);
        if (Roll(x) % 100u < 45u) u.car.rims_style = 1 + static_cast<int>(Roll(x) % 110u);
        if (Roll(x) % 100u < 35u) u.car.bodykit_preset = static_cast<int>(Roll(x) % 5u);
        if (def.visual.kits.count(u.car.bodykit_preset) == 0) u.car.bodykit_preset = 0;
        for (const std::string& id : {u.car.weight_id, u.car.brakes_id, u.car.clutch_id, u.car.tires_id, u.car.suspension_id, u.car.diff_id}) u.car.unlocked_items.insert(id);
        for (const std::string& id : {u.car.intake_id, u.car.exhaust_id, u.car.camshaft_id, u.car.ecu_id, u.car.internals_id, u.car.fi_id, u.car.intercooler_id}) u.car.unlocked_items.insert(OwnedCar::EnginePartKey(u.car.engine_id, id));

        // Cheaper than new with the same parts, and always dearer than what the garage pays for it
        int base = 0, parts = 0;
        const int resale = ComputeCarResaleValue(db, u.car, base, parts);
        u.worth = def.price + parts * 2;
        const float cut = 0.60f + static_cast<float>(Roll(x) % 22u) * 0.01f;
        u.price = std::max(static_cast<int>(static_cast<float>(u.worth) * cut), resale + resale / 14 + 100) / 50 * 50;
        u.story = kStories[Roll(x) % std::size(kStories)];
        if (wreck) {
            // One thing or several, and each one takes its time
            const bool boosted = db.ComputeCarStats(u.car).max_boost_bar > 0.05f;
            const int most = 1 + static_cast<int>(Roll(x) % 3u);
            for (int tries = 0; tries < 12 && static_cast<int>(u.faults.size()) < most; ++tries) {
                const FaultDef& f = db.Faults()[Roll(x) % db.Faults().size()];
                if ((f.needs_boost && !boosted) || u.races + f.races > kMostRaces || std::find(u.faults.begin(), u.faults.end(), f.id) != u.faults.end()) continue;
                u.faults.push_back(f.id);
                u.races += f.races;
            }
            // The repair is in the price, and the longer the wait the less it costs
            u.price = std::max(300, static_cast<int>(static_cast<float>(resale) * (0.95f - 0.045f * static_cast<float>(u.races)))) / 50 * 50;
            u.story = kWreckStories[Roll(x) % std::size(kWreckStories)];
        }
        market_.push_back(std::move(u));
    }
}

void UiScreens::HandleUsedCars(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, float dt, int sw, int sh) {
    FillMarket(db, save);
    if (!PageHeader(db, save, "CARROS USADOS", in, audio, track_renderer, sw, sh) || market_.empty()) return;
    const int count = static_cast<int>(market_.size());
    market_idx_ = std::clamp(market_idx_, 0, count - 1);
    const int before = market_idx_;
    if (in.nav_up) market_idx_ = (market_idx_ + count - 1) % count;
    if (in.nav_down) market_idx_ = (market_idx_ + 1) % count;

    for (int i = 0; i < count; ++i) {
        const UsedCar& u = market_[static_cast<size_t>(i)];
        const CarDef* def = db.FindCar(u.car.car_id);
        if (def == nullptr) continue;
        const bool gone = save.market_bought.count(u.key) > 0;
        const bool sel = i == market_idx_;
        const Rectangle b{28.0f, 70.0f + 79.0f * static_cast<float>(i), 440.0f, 73.0f};
        const bool over = CheckCollisionPointRec(GetMousePosition(), b);
        DrawRectangleRec(b, sel ? Color{52, 66, 98, 252} : (over ? Color{34, 42, 62, 250} : Color{20, 25, 37, 250}));
        DrawRectangleRec(Rectangle{b.x, b.y, 5.0f, b.height}, sel ? tile::kAmber : Color{74, 88, 120, 255});
        CarRenderPose mini;
        mini.px_per_meter = std::min(31.0f, 142.0f / def->visual.length_m);
        mini.rear_bumper_screen_x = b.x + 86.0f - def->visual.length_m * mini.px_per_meter * 0.5f;
        mini.ground_screen_y = b.y + 61.0f;
        mini.headlights_on = false;
        car_renderer.DrawCar(db, WornCar(u.car, u.races > 0 ? 1.0f : 0.0f), mini);
        DrawTextFit(def->name, b.x + 172.0f, b.y + 8.0f, 19, 258.0f, gone ? Color{130, 140, 162, 255} : RAYWHITE);
        DrawClassBadge(IndexOf(db, u.car), b.x + 172.0f, b.y + 38.0f, 25.0f);
        if (u.races > 0 && !gone) DrawTextFit(TextFormat("%d corrida%s", u.races, u.races == 1 ? "" : "s"), b.x + 256.0f, b.y + 43.0f, 15, 84.0f, tile::kAmber);
        const std::string price = gone ? std::string("VENDIDO") : FormatMoney(u.price);
        DrawText(price.c_str(), static_cast<int>(b.x + b.width - 14.0f) - MeasureText(price.c_str(), 22), static_cast<int>(b.y + 39.0f), 22, gone ? Color{150, 158, 178, 255} : (save.money >= u.price ? Color{104, 240, 140, 255} : Color{255, 130, 116, 255}));
        if (over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) market_idx_ = i;
    }
    if (market_idx_ != before) audio.TriggerUiClick();

    // ---- The car ---------------------------------------------------------------------------------------------------------
    const UsedCar& u = market_[static_cast<size_t>(market_idx_)];
    const CarDef* def = db.FindCar(u.car.car_id);
    if (def == nullptr) return;
    const ComputedCarStats st = db.ComputeCarStats(u.car);
    const bool wreck = u.races > 0;
    if (!wreck) RevEngine(db, u.car, st, in, audio, dt, false);
    const Rectangle stage{484.0f, 70.0f, 768.0f, 330.0f};
    Tile t;
    t.rect = stage;
    t.color = tile::kSteel;
    t.stage = true;
    DrawTileBack(t, false);
    CarRenderPose pose;
    pose.px_per_meter = std::min(132.0f, 700.0f / def->visual.length_m);
    pose.rear_bumper_screen_x = stage.x + (stage.width - def->visual.length_m * pose.px_per_meter) * 0.5f;
    pose.ground_screen_y = stage.y + 278.0f;
    pose.beam = false;
    pose.headlights_on = !wreck;
    car_renderer.DrawCar(db, WornCar(u.car, wreck ? 1.0f : 0.0f), pose);
    DrawRibbon(def->name, stage.x + 14.0f, stage.y + 16.0f, 36.0f);
    DrawClassBadge(IndexOf(db, u.car), stage.x + stage.width - 104.0f, stage.y + 16.0f, 34.0f);
    DrawTextFit(u.story, stage.x + 22.0f, stage.y + 60.0f, 17, 700.0f, Color{214, 226, 246, 255});
    DrawTextFit(TextFormat("%.0f CV  |  %.0f Nm  |  %.0f kg  |  %s", st.peak_hp, st.peak_torque_nm, st.total_weight_kg, u.car.Drive(*def).c_str()), stage.x + 22.0f, stage.y + 298.0f, 19, 720.0f, RAYWHITE);

    // Only what is not as it left the factory
    const Rectangle list{484.0f, 410.0f, 768.0f, 170.0f};
    DrawPanel(list);
    const float parts_x = list.x + (wreck ? 392.0f : 18.0f);
    if (wreck) {
        DrawTextFit("O que está estragado", list.x + 18.0f, list.y + 12.0f, 18, 340.0f, Color{255, 130, 116, 255});
        float y = list.y + 42.0f;
        for (const FaultDef& f : db.Faults()) {
            if (std::find(u.faults.begin(), u.faults.end(), f.id) == u.faults.end()) continue;
            DrawTextWrapped(f.text, Rectangle{list.x + 18.0f, y, 250.0f, 38.0f}, 15, Color{214, 226, 246, 255});
            const std::string time = TextFormat("%d corrida%s", f.races, f.races == 1 ? "" : "s");
            DrawText(time.c_str(), static_cast<int>(list.x + 366.0f) - MeasureText(time.c_str(), 15), static_cast<int>(y), 15, tile::kAmber);
            y += 40.0f;
        }
    }
    DrawTextFit("O que traz montado", parts_x, list.y + 12.0f, 18, 360.0f, tile::kAmber);
    const OwnedCar stock = db.CreateStockOwnedCar(*def, 0);
    int shown = 0;
    for (const CartLineItem& item : CollectCartItems(db, stock, u.car)) {
        if (shown >= (wreck ? 6 : 12)) break;
        const int column = wreck ? 0 : shown % 2;
        DrawTextFit(item.label, parts_x + 374.0f * static_cast<float>(column), list.y + 40.0f + 21.0f * static_cast<float>(wreck ? shown : shown / 2), 15, 360.0f, Color{214, 226, 246, 255});
        ++shown;
    }
    if (shown == 0) DrawTextFit("Nada: está como saiu da fábrica.", parts_x, list.y + 44.0f, 17, 360.0f, Color{190, 204, 228, 255});

    const bool gone = save.market_bought.count(u.key) > 0;
    const int left = kRacesPerWeek - (save.total_wins + save.total_losses) % kRacesPerWeek;
    if (wreck) DrawTextFit(TextFormat("O arranjo está no preço: fica pronto depois de %d corrida%s com outro carro. Oficina: %zu de %d lugares ocupados.", u.races, u.races == 1 ? "" : "s", save.workshop.size(), kWorkshopBays), 484.0f, 592.0f, 17, 768.0f, Color{190, 204, 228, 255});
    else DrawTextFit(TextFormat("Novo e com as mesmas peças ficava por %s.  A montra muda daqui a %d corrida%s.", FormatMoney(u.worth).c_str(), left, left == 1 ? "" : "s"), 484.0f, 592.0f, 17, 768.0f, Color{190, 204, 228, 255});
    const std::string label = gone ? std::string("Já foi vendido") : std::string(in.using_gamepad ? "[A] " : "") + (wreck ? "Comprar para arranjar por " : "Comprar por ") + FormatMoney(u.price);
    if (!DrawInteractiveButton(Rectangle{484.0f, 624.0f, 768.0f, 72.0f}, label.c_str(), !gone, gone ? Color{70, 74, 84, 255} : Color{36, 150, 88, 255}) && !in.confirm) return;
    if (gone) return;
    if (save.money < u.price) {
        ShowToast("Faltam-te " + FormatMoney(u.price - save.money) + ".", Color{255, 80, 80, 255});
        return;
    }
    if (wreck && static_cast<int>(save.workshop.size()) >= kWorkshopBays) {
        ShowToast("A oficina está cheia. Acaba primeiro um dos carros que lá tens.", Color{255, 190, 90, 255});
        return;
    }
    save.money -= u.price;
    OwnedCar bought = u.car;
    bought.uid = save.next_uid++;
    if (wreck) {
        save.workshop.push_back(WorkshopCar{std::move(bought), u.faults, u.races, u.races});
    } else {
        save.active_car_uid = bought.uid;
        save.garage.push_back(std::move(bought));
    }
    // Only this week's sales are worth remembering
    for (auto it = save.market_bought.begin(); it != save.market_bought.end();) it = it->rfind(market_key_ + "/", 0) == 0 ? std::next(it) : save.market_bought.erase(it);
    save.market_bought.insert(u.key);
    ++save.counters["used_bought"];
    save_mgr.Save(save);
    audio.TriggerBackfire(0.7f);
    ShowToast(wreck ? def->name + TextFormat(" na oficina: fica pronto depois de %d corrida%s.", u.races, u.races == 1 ? "" : "s") : def->name + " comprado. Já está em uso.");
}

}  // namespace drag
