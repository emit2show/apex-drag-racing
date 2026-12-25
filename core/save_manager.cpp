#include "save_manager.h"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace drag {

namespace {

nlohmann::json ColorToJson(const RGBAColor& c) {
    return nlohmann::json::array({c.r, c.g, c.b, c.a});
}

RGBAColor JsonToColor(const nlohmann::json& j, RGBAColor fallback = RGBAColor{180, 180, 180, 255}) {
    if (!j.is_array() || j.size() < 3) return fallback;
    RGBAColor c = fallback;
    c.r = static_cast<uint8_t>(std::clamp(j[0].get<int>(), 0, 255));
    c.g = static_cast<uint8_t>(std::clamp(j[1].get<int>(), 0, 255));
    c.b = static_cast<uint8_t>(std::clamp(j[2].get<int>(), 0, 255));
    if (j.size() >= 4) c.a = static_cast<uint8_t>(std::clamp(j[3].get<int>(), 0, 255));
    return c;
}

}  // namespace

std::string SaveManager::GetSaveFilePath() {
#ifdef __SWITCH__
    return "sdmc:/switch/drag_racing/save.json";
#else
    return "save.json";
#endif
}

namespace {

void GrantStarterCollection(const GameDatabase& db, PlayerSaveData& save) {
    const char* starter_ids[] = {
        "car_001_r34",
        "car_004_supra_mk4",
        "car_006_rx7_fd",
        "car_010_civic_ek9",
        "car_021_charger_69",
        "car_036_m3_e30",
        "car_050_911_930",
        "car_061_saxo_cup"
    };
    for (const char* cid : starter_ids) {
        bool already_have = false;
        for (const auto& g : save.garage) {
            if (g.car_id == cid) { already_have = true; break; }
        }
        if (already_have) continue;
        const CarDef* cdef = db.FindCar(cid);
        if (cdef != nullptr) {
            OwnedCar oc = db.CreateStockOwnedCar(*cdef, save.next_uid++);
            save.garage.push_back(std::move(oc));
        }
    }
    if (save.garage.empty() && !db.Cars().empty()) {
        save.garage.push_back(db.CreateStockOwnedCar(db.Cars().front(), save.next_uid++));
    }
}

}  // namespace

void SaveManager::ResetToNewGame(const GameDatabase& db, PlayerSaveData& out_save) const {
    out_save = PlayerSaveData{};
    out_save.money = 125000;
    out_save.next_uid = 1;
    out_save.unlocked_tier = 1;
    out_save.starter_pack_granted = true;
    out_save.hud_style = HudStyle::ANALOG_CLASSIC;

    GrantStarterCollection(db, out_save);
    if (!out_save.garage.empty()) {
        out_save.active_car_uid = out_save.garage.front().uid;
    }
}

void SaveManager::EnsurePlayableState(const GameDatabase& db, PlayerSaveData& save_data) const {
    // Prevent soft-lock if player lost their last car in Pink Slips and cannot afford the cheapest car
    int cheapest_price = 5200;
    for (const auto& c : db.Cars()) {
        cheapest_price = std::min(cheapest_price, c.price);
    }
    if (save_data.garage.empty() && save_data.money < cheapest_price + 500) {
        save_data.money = cheapest_price + 800;
    }
    if (!save_data.garage.empty()) {
        bool found_active = false;
        for (const auto& c : save_data.garage) {
            if (c.uid == save_data.active_car_uid) {
                found_active = true;
                break;
            }
        }
        if (!found_active) {
            save_data.active_car_uid = save_data.garage.front().uid;
        }
    }
}

bool SaveManager::LoadOrInitialize(const GameDatabase& db, PlayerSaveData& out_save) {
    nlohmann::json j;
#ifdef __ANDROID__
    char* raw_txt = LoadFileText("save.json");
    if (raw_txt == nullptr) {
        ResetToNewGame(db, out_save);
        Save(out_save);
        return true;
    }
    try {
        j = nlohmann::json::parse(raw_txt);
        UnloadFileText(raw_txt);
#else
    std::string path = GetSaveFilePath();
    std::ifstream f(path);
    if (!f.is_open()) {
        ResetToNewGame(db, out_save);
        Save(out_save);
        return true;
    }

    try {
        f >> j;
#endif

        PlayerSaveData loaded;
        loaded.money = j.value("money", int64_t(18500));
        loaded.active_car_uid = j.value("active_car_uid", 1);
        loaded.next_uid = j.value("next_uid", 2);
        loaded.unlocked_tier = std::clamp(j.value("unlocked_tier", 1), 1, 6);
        loaded.total_wins = j.value("total_wins", 0);
        loaded.total_losses = j.value("total_losses", 0);
        loaded.pinkslips_won = j.value("pinkslips_won", 0);
        loaded.pinkslips_lost = j.value("pinkslips_lost", 0);
        loaded.hud_style = static_cast<HudStyle>(std::clamp(j.value("hud_style", 0), 0, 3));

        if (j.contains("defeated_rivals") && j["defeated_rivals"].is_array()) {
            for (const auto& r : j["defeated_rivals"]) {
                loaded.defeated_rivals.insert(r.get<std::string>());
            }
        }

        if (j.contains("garage") && j["garage"].is_array()) {
            for (const auto& jc : j["garage"]) {
                std::string cid = jc.value("car_id", "");
                const CarDef* cdef = db.FindCar(cid);
                if (cdef == nullptr) continue;

                OwnedCar oc = db.CreateStockOwnedCar(*cdef, jc.value("uid", loaded.next_uid++));
                std::string eid = jc.value("engine_id", cdef->stock_engine_id);
                if (db.FindEngine(eid) != nullptr) oc.engine_id = eid;

                oc.intake_id = jc.value("intake_id", oc.intake_id);
                oc.exhaust_id = jc.value("exhaust_id", oc.exhaust_id);
                oc.camshaft_id = jc.value("camshaft_id", oc.camshaft_id);
                oc.internals_id = jc.value("internals_id", oc.internals_id);
                oc.ecu_id = jc.value("ecu_id", oc.ecu_id);
                oc.weight_id = jc.value("weight_id", oc.weight_id);
                oc.brakes_id = jc.value("brakes_id", oc.brakes_id);
                oc.clutch_id = jc.value("clutch_id", oc.clutch_id);
                oc.tires_id = jc.value("tires_id", oc.tires_id);
                oc.fi_id = jc.value("fi_id", oc.fi_id);
                oc.nos_id = jc.value("nos_id", oc.nos_id);

                oc.bodykit_preset = std::clamp(jc.value("bodykit_preset", 0), 0, 4);
                oc.front_bumper_style = jc.value("front_bumper_style", 0);
                oc.rear_bumper_style = jc.value("rear_bumper_style", 0);
                oc.side_skirt_style = jc.value("side_skirt_style", 0);
                oc.hood_style = jc.value("hood_style", 0);
                oc.spoiler_style = jc.value("spoiler_style", oc.spoiler_style);
                oc.headlights_style = jc.value("headlights_style", 0);
                oc.taillights_style = jc.value("taillights_style", 0);
                oc.rims_style = jc.value("rims_style", 0);
                oc.exhaust_visual_style = jc.value("exhaust_visual_style", 0);
                oc.interior_style = jc.value("interior_style", 0);

                oc.rim_size_inch = std::clamp(jc.value("rim_size_inch", 17), 14, 21);
                oc.tire_profile = std::clamp(jc.value("tire_profile", 0.45f), 0.28f, 0.65f);
                if (jc.contains("rim_color")) oc.rim_color = JsonToColor(jc["rim_color"], oc.rim_color);
                if (jc.contains("paint_color")) oc.paint_color = JsonToColor(jc["paint_color"], oc.paint_color);
                if (jc.contains("pearl_color")) oc.pearl_color = JsonToColor(jc["pearl_color"], oc.pearl_color);
                oc.paint_finish = static_cast<PaintFinish>(std::clamp(jc.value("paint_finish", 1), 0, 3));
                oc.window_tint = std::clamp(jc.value("window_tint", 0.35f), 0.10f, 0.92f);
                oc.neon_enabled = jc.value("neon_enabled", false);
                if (jc.contains("neon_color")) oc.neon_color = JsonToColor(jc["neon_color"], oc.neon_color);

                if (jc.contains("vinyls") && jc["vinyls"].is_array()) {
                    oc.vinyls.clear();
                    for (const auto& jv : jc["vinyls"]) {
                        VinylLayer vl;
                        vl.shape = jv.value("shape", 0);
                        vl.pos_x = jv.value("pos_x", 0.5f);
                        vl.pos_y = jv.value("pos_y", 0.42f);
                        vl.scale_x = jv.value("scale_x", 0.35f);
                        vl.scale_y = jv.value("scale_y", 0.16f);
                        vl.rotation_deg = jv.value("rotation_deg", 0.0f);
                        if (jv.contains("color")) vl.color = JsonToColor(jv["color"], vl.color);
                        oc.vinyls.push_back(vl);
                    }
                }

                if (jc.contains("tuning")) {
                    const auto& jt = jc["tuning"];
                    if (jt.contains("gear_ratios") && jt["gear_ratios"].is_array() && !jt["gear_ratios"].empty()) {
                        oc.tuning.gear_ratios.clear();
                        for (const auto& gr : jt["gear_ratios"]) {
                            oc.tuning.gear_ratios.push_back(gr.get<float>());
                        }
                    }
                    oc.tuning.final_drive = jt.value("final_drive", oc.tuning.final_drive);
                    oc.tuning.ride_height_offset_mm = jt.value("ride_height_offset_mm", 0.0f);
                    oc.tuning.suspension_stiffness = jt.value("suspension_stiffness", 0.55f);
                    oc.tuning.tire_pressure_psi = jt.value("tire_pressure_psi", 28.0f);
                    oc.tuning.boost_target_bar = jt.value("boost_target_bar", oc.tuning.boost_target_bar);
                    oc.tuning.launch_control_rpm = jt.value("launch_control_rpm", oc.tuning.launch_control_rpm);
                }

                if (jc.contains("unlocked_items") && jc["unlocked_items"].is_array()) {
                    for (const auto& ui : jc["unlocked_items"]) {
                        oc.unlocked_items.insert(ui.get<std::string>());
                    }
                }

                oc.wins = jc.value("wins", 0);
                oc.losses = jc.value("losses", 0);
                oc.best_quarter_sec = jc.value("best_quarter_sec", 0.0f);
                oc.best_half_sec = jc.value("best_half_sec", 0.0f);
                oc.best_trap_kmh = jc.value("best_trap_kmh", 0.0f);

                loaded.next_uid = std::max(loaded.next_uid, oc.uid + 1);
                loaded.garage.push_back(std::move(oc));
            }
        }

        EnsurePlayableState(db, loaded);
        loaded.starter_pack_granted = j.value("starter_pack_granted", false);
        bool upgraded = false;
        if (!loaded.starter_pack_granted) {
            GrantStarterCollection(db, loaded);
            loaded.money = std::max<int64_t>(loaded.money, 125000);
            loaded.starter_pack_granted = true;
            upgraded = true;
        }
        out_save = std::move(loaded);
        if (upgraded) Save(out_save);
        return true;
    } catch (...) {
        ResetToNewGame(db, out_save);
        Save(out_save);
        return false;
    }
}

bool SaveManager::Save(const PlayerSaveData& save_data) const {
    try {
        std::string path = GetSaveFilePath();
        std::filesystem::path fs_path(path);
        if (fs_path.has_parent_path() && !fs_path.parent_path().empty()) {
            std::error_code ec;
            std::filesystem::create_directories(fs_path.parent_path(), ec);
        }

        nlohmann::json j;
        j["money"] = save_data.money;
        j["active_car_uid"] = save_data.active_car_uid;
        j["next_uid"] = save_data.next_uid;
        j["unlocked_tier"] = save_data.unlocked_tier;
        j["total_wins"] = save_data.total_wins;
        j["total_losses"] = save_data.total_losses;
        j["pinkslips_won"] = save_data.pinkslips_won;
        j["pinkslips_lost"] = save_data.pinkslips_lost;
        j["starter_pack_granted"] = save_data.starter_pack_granted;
        j["hud_style"] = static_cast<int>(save_data.hud_style);
        j["defeated_rivals"] = nlohmann::json::array();
        for (const auto& r : save_data.defeated_rivals) {
            j["defeated_rivals"].push_back(r);
        }

        j["garage"] = nlohmann::json::array();
        for (const auto& oc : save_data.garage) {
            nlohmann::json jc;
            jc["uid"] = oc.uid;
            jc["car_id"] = oc.car_id;
            jc["engine_id"] = oc.engine_id;
            jc["intake_id"] = oc.intake_id;
            jc["exhaust_id"] = oc.exhaust_id;
            jc["camshaft_id"] = oc.camshaft_id;
            jc["internals_id"] = oc.internals_id;
            jc["ecu_id"] = oc.ecu_id;
            jc["weight_id"] = oc.weight_id;
            jc["brakes_id"] = oc.brakes_id;
            jc["clutch_id"] = oc.clutch_id;
            jc["tires_id"] = oc.tires_id;
            jc["fi_id"] = oc.fi_id;
            jc["nos_id"] = oc.nos_id;

            jc["bodykit_preset"] = oc.bodykit_preset;
            jc["front_bumper_style"] = oc.front_bumper_style;
            jc["rear_bumper_style"] = oc.rear_bumper_style;
            jc["side_skirt_style"] = oc.side_skirt_style;
            jc["hood_style"] = oc.hood_style;
            jc["spoiler_style"] = oc.spoiler_style;
            jc["headlights_style"] = oc.headlights_style;
            jc["taillights_style"] = oc.taillights_style;
            jc["rims_style"] = oc.rims_style;
            jc["exhaust_visual_style"] = oc.exhaust_visual_style;
            jc["interior_style"] = oc.interior_style;

            jc["rim_size_inch"] = oc.rim_size_inch;
            jc["tire_profile"] = oc.tire_profile;
            jc["rim_color"] = ColorToJson(oc.rim_color);
            jc["paint_color"] = ColorToJson(oc.paint_color);
            jc["pearl_color"] = ColorToJson(oc.pearl_color);
            jc["paint_finish"] = static_cast<int>(oc.paint_finish);
            jc["window_tint"] = oc.window_tint;
            jc["neon_enabled"] = oc.neon_enabled;
            jc["neon_color"] = ColorToJson(oc.neon_color);

            jc["vinyls"] = nlohmann::json::array();
            for (const auto& vl : oc.vinyls) {
                nlohmann::json jv;
                jv["shape"] = vl.shape;
                jv["pos_x"] = vl.pos_x;
                jv["pos_y"] = vl.pos_y;
                jv["scale_x"] = vl.scale_x;
                jv["scale_y"] = vl.scale_y;
                jv["rotation_deg"] = vl.rotation_deg;
                jv["color"] = ColorToJson(vl.color);
                jc["vinyls"].push_back(jv);
            }

            nlohmann::json jt;
            jt["gear_ratios"] = oc.tuning.gear_ratios;
            jt["final_drive"] = oc.tuning.final_drive;
            jt["ride_height_offset_mm"] = oc.tuning.ride_height_offset_mm;
            jt["suspension_stiffness"] = oc.tuning.suspension_stiffness;
            jt["tire_pressure_psi"] = oc.tuning.tire_pressure_psi;
            jt["boost_target_bar"] = oc.tuning.boost_target_bar;
            jt["launch_control_rpm"] = oc.tuning.launch_control_rpm;
            jc["tuning"] = jt;

            jc["unlocked_items"] = nlohmann::json::array();
            for (const auto& ui : oc.unlocked_items) {
                jc["unlocked_items"].push_back(ui);
            }

            jc["wins"] = oc.wins;
            jc["losses"] = oc.losses;
            jc["best_quarter_sec"] = oc.best_quarter_sec;
            jc["best_half_sec"] = oc.best_half_sec;
            jc["best_trap_kmh"] = oc.best_trap_kmh;

            j["garage"].push_back(jc);
        }

        std::string dumped = j.dump(2);
#ifdef __ANDROID__
        return SaveFileText("save.json", dumped.data());
#else
        std::ofstream f(path, std::ios::trunc);
        if (!f.is_open()) return false;
        f << dumped;
        return true;
#endif
    } catch (...) {
        return false;
    }
}

}  // namespace drag
