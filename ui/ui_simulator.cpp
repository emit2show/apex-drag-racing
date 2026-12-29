// Builds that cost nothing: a car of the dealer to change, tune and take to the strip with money that is not real
#include "ui_screens.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "mech_illustrations.h"
#include "ui_widgets.h"

#include <algorithm>
#include <utility>

namespace drag {

namespace {

constexpr int64_t kPretendMoney = 999999999;
constexpr int kSimUid = 1;
constexpr size_t kMaxSetups = 40;

int WorthOf(const GameDatabase& db, const OwnedCar& car, std::vector<CartLineItem>& parts) {
    const CarDef* def = db.FindCar(car.car_id);
    if (def == nullptr) return 0;
    parts = CollectCartItems(db, db.CreateStockOwnedCar(*def, car.uid), car);
    int total = def->price;
    for (const CartLineItem& it : parts) total += it.price;
    return total;
}

}  // namespace

void UiScreens::OpenSimulator(const PlayerSaveData& save, SaveManager& save_mgr, const OwnedCar& car) {
    sim_on_ = true;
    sim_save_ = save;
    sim_save_.garage = {car};
    sim_save_.garage.front().uid = kSimUid;
    sim_save_.active_car_uid = kSimUid;
    sim_save_.money = kPretendMoney;
    sim_ghosts_ = std::exchange(ghosts_, {});
    draft_car_uid_ = -1;
    tune_car_uid_ = -1;
    free_day_ = 0;
    // Nothing of this is written anywhere
    save_mgr.SetPaused(true);
}

void UiScreens::CloseSimulator(PlayerSaveData& save, SaveManager& save_mgr) {
    save_mgr.SetPaused(false);
    sim_on_ = false;
    // Only what is not part of the game comes out of here
    save.settings = sim_save_.settings;
    save.hud_style = sim_save_.hud_style;
    save.traction_help = sim_save_.traction_help;
    save.setups = std::move(sim_save_.setups);
    sim_save_ = PlayerSaveData{};
    ghosts_ = std::move(sim_ghosts_);
    sim_ghosts_.clear();
    draft_car_uid_ = -1;
    tune_car_uid_ = -1;
    free_day_ = 0;
    save_mgr.Save(save);
}

void UiScreens::FitForFree(const GameDatabase& db, OwnedCar& car) {
    for (const CartLineItem& it : CollectCartItems(db, car, draft_car_)) {
        if (!it.unlock_key.empty()) draft_car_.unlocked_items.insert(it.unlock_key);
    }
    car = draft_car_;
}

void UiScreens::HandleSimulator(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                DynoSimulator& dyno_sim, float dt, int sw, int sh) {
    OwnedCar& car = sim_save_.garage.front();
    const CarDef* def = db.FindCar(car.car_id);
    if (def == nullptr) {
        CloseSimulator(save, save_mgr);
        screen_ = AppScreen::DEALERSHIP;
        return;
    }
    screen_ = AppScreen::UPGRADES_HUB;
    show_setups_ = show_auto_build_ = false;
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, sim_save_, "SIMULADOR", in.using_gamepad, sw);

    const ComputedCarStats stats = db.ComputeCarStats(car);
    CarRenderPose pose;
    pose.px_per_meter = std::min(150.0f, 640.0f / def->visual.length_m);
    pose.rear_bumper_screen_x = 60.0f;
    pose.ground_screen_y = 470.0f;
    car_renderer.DrawCarShowroom(db, car, pose);
    RevEngine(db, car, stats, in, audio, dt, Rectangle{40.0f, 74.0f, 300.0f, 50.0f});

    std::vector<CartLineItem> parts;
    const int worth = WorthOf(db, car, parts);
    const Rectangle info{24.0f, 520.0f, 740.0f, 176.0f};
    look::Box(info, Color{12, 17, 27, 236}, Color{66, 104, 150, 210}, 1.4f);
    DrawClassBadge(IndexOf(db, car), info.x + 18.0f, info.y + 14.0f, 30.0f);
    DrawTextFit(def->name, info.x + 130.0f, info.y + 16.0f, 24, 590.0f, RAYWHITE);
    DrawTextFit(TextFormat("%.0f CV  |  %.0f Nm  |  %.0f kg  |  %s", stats.peak_hp, stats.peak_torque_nm, stats.total_weight_kg, car.Drive(*def).c_str()), info.x + 18.0f, info.y + 58.0f, 19, 700.0f, Color{198, 212, 236, 255});
    DrawTextFit(TextFormat("O carro %s, mais %zu %s. Esta build custava ao todo %s.", FormatMoney(def->price).c_str(), parts.size(), parts.size() == 1 ? "peça" : "peças", FormatMoney(worth).c_str()), info.x + 18.0f, info.y + 88.0f, 18, 700.0f, tile::kAmber);
    DrawTextFit("Tens " + FormatMoney(save.money) + ". Aqui dentro nada é a sério: o dinheiro só sai se comprares.", info.x + 18.0f, info.y + 116.0f, 17, 700.0f, Color{160, 176, 206, 255});
    DrawRatingsLine(db, car, info.x + 18.0f, info.y + 146.0f, 700.0f, false);

    const bool pad = in.using_gamepad;
    const Rectangle panel{790.0f, 74.0f, 466.0f, 622.0f};
    look::Box(panel, Color{14, 18, 26, 240}, Color{65, 165, 245, 220}, 1.8f);
    DrawTextCentered("MONTA À VONTADE", panel.x + panel.width * 0.5f, panel.y + 20.0f, 24, 430.0f, Color{250, 210, 60, 255});
    DrawTextCentered("Peças, pintura e afinação sem gastar nada", panel.x + panel.width * 0.5f, panel.y + 52.0f, 16, 430.0f, Color{190, 204, 228, 255});
    g_pad_menu.Begin(in, 31, 0);
    float y = panel.y + 86.0f;
    const auto button = [&](const std::string& text, bool lit, Color c, float h = 54.0f) {
        const bool hit = DrawInteractiveButton(Rectangle{panel.x + 22.0f, y, panel.width - 44.0f, h}, text.c_str(), lit, c);
        y += h + 10.0f;
        return hit;
    };
    const bool mech = button("Mecânica e conversões", true, Color{38, 138, 235, 255});
    const bool paint = button("Pintura, vinis e jantes", false, Color{58, 92, 165, 255});
    const bool tune = button("Afinação", false, Color{58, 92, 165, 255});
    const bool dyno = button("Dyno", false, Color{58, 92, 165, 255});
    const bool drive = button("Testar na pista", true, Color{36, 180, 92, 255});
    const bool keep = button("Guardar como setup", false, Color{62, 76, 102, 255}, 48.0f);
    const bool buy = button("Comprar o carro assim: " + FormatMoney(worth), false, save.money >= worth ? Color{206, 118, 28, 255} : Color{92, 62, 60, 255}, 48.0f);
    const bool leave = button(pad ? "[B] Sair do simulador" : "Sair do simulador", false, Color{62, 76, 102, 255}, 48.0f);
    g_pad_menu.End();
    header_back_clicked_ = false;

    if (leave || in.cancel) {
        audio.TriggerUiClick();
        CloseSimulator(save, save_mgr);
        screen_ = AppScreen::DEALERSHIP;
        return;
    }
    if (mech || paint || tune || dyno || drive) audio.TriggerUiClick();
    if (mech) {
        OpenShop(car, -1, -1, AppScreen::UPGRADES_HUB);
    } else if (paint) {
        vis_tab_idx_ = vis_row_idx_ = 0;
        draft_car_uid_ = -1;
        parent_ = AppScreen::UPGRADES_HUB;
        screen_ = AppScreen::VISUAL_SHOP;
    } else if (tune) {
        tune_tab_ = tune_row_idx_ = 0;
        screen_ = AppScreen::TUNING_MENU;
    } else if (dyno) {
        parent_ = AppScreen::UPGRADES_HUB;
        dyno_sim.Configure(db, car, false);
        dyno_sim.StartPull();
        screen_ = AppScreen::DYNO_ROOM;
    } else if (drive) {
        free_bracket_ = false;
        screen_ = AppScreen::FREE_RUN_SETUP;
    } else if (keep) {
        if (sim_save_.setups.size() >= kMaxSetups) {
            ShowToast("Já tens 40 setups guardados. Apaga um primeiro.", Color{255, 170, 90, 255});
            return;
        }
        SavedSetup s;
        s.name = def->name + "  simulador #" + std::to_string(sim_save_.setups.size() + 1);
        s.car = car;
        sim_save_.setups.push_back(std::move(s));
        audio.TriggerBackfire(0.4f);
        ShowToast("Guardado. Encontras a build em Setups guardados, para a montares num carro igual.");
    } else if (buy && save.money < worth) {
        ShowToast("Faltam " + FormatMoney(worth - save.money) + " para este carro com estas peças.", Color{255, 80, 80, 255});
    } else if (buy) {
        OwnedCar mine = car;
        for (const CartLineItem& it : parts) {
            if (!it.unlock_key.empty()) mine.unlocked_items.insert(it.unlock_key);
        }
        CloseSimulator(save, save_mgr);
        mine.uid = save.next_uid++;
        mine.wins = mine.losses = 0;
        mine.best_quarter_sec = mine.best_half_sec = mine.best_mile_sec = mine.best_two_mile_sec = mine.best_trap_kmh = 0.0f;
        mine.mastery_sub_et = mine.mastery_speed = mine.mastery_giant_killer = false;
        save.money -= worth;
        save.garage.push_back(std::move(mine));
        if (save.garage.size() == 1) save.active_car_uid = save.garage.back().uid;
        save_mgr.Save(save);
        audio.TriggerBackfire(0.7f);
        ShowToast("Comprado: " + def->name + ", com tudo montado!");
        garage_cursor_ = static_cast<int>(save.garage.size()) - 1;
        garage_class_.clear();
        screen_ = AppScreen::MY_CARS;
    }
}

}  // namespace drag
