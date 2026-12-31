#include "game_db.h"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace drag {

namespace {

// A mono wave of 16 bits, read by hand: the raylib of the Switch comes without its audio half
std::vector<float> ReadWave(const std::string& path, float& rate) {
    std::vector<float> out;
    int size = 0;
    unsigned char* const file = LoadFileData(path.c_str(), &size);
    const auto number = [&](int at, int bytes) {
        unsigned int v = 0;
        for (int i = 0; i < bytes; ++i) v |= static_cast<unsigned int>(file[at + i]) << (8 * i);
        return v;
    };
    const auto named = [&](int at, const char* id) { return std::equal(id, id + 4, file + at); };
    bool plain = false;
    if (file != nullptr && size > 12 && named(0, "RIFF") && named(8, "WAVE")) {
        for (int at = 12; at + 8 <= size;) {
            const int body = at + 8;
            const int length = static_cast<int>(std::min(number(at + 4, 4), static_cast<unsigned int>(size - body)));
            if (named(at, "fmt ") && length >= 16) {
                plain = number(body, 2) == 1 && number(body + 2, 2) == 1 && number(body + 14, 2) == 16;
                rate = static_cast<float>(number(body + 4, 4));
            } else if (named(at, "data") && plain) {
                out.reserve(static_cast<size_t>(length / 2));
                for (int i = 0; i + 1 < length; i += 2) out.push_back(static_cast<float>(static_cast<int16_t>(number(body + i, 2))) / 32768.0f);
            }
            at = body + length + (length & 1);
        }
    }
    UnloadFileData(file);
    return out;
}

PaintFinish ParsePaintFinish(const std::string& s) {
    if (s == "SOLID") return PaintFinish::SOLID;
    if (s == "PEARL") return PaintFinish::PEARL;
    if (s == "MATTE") return PaintFinish::MATTE;
    return PaintFinish::METALLIC;
}

RGBAColor ParseRGBArray(const nlohmann::json& arr, uint8_t default_a = 255) {
    RGBAColor c{180, 180, 180, default_a};
    if (arr.is_array() && arr.size() >= 3) {
        c.r = static_cast<uint8_t>(std::clamp(arr[0].get<int>(), 0, 255));
        c.g = static_cast<uint8_t>(std::clamp(arr[1].get<int>(), 0, 255));
        c.b = static_cast<uint8_t>(std::clamp(arr[2].get<int>(), 0, 255));
        if (arr.size() >= 4) {
            c.a = static_cast<uint8_t>(std::clamp(arr[3].get<int>(), 0, 255));
        }
    }
    return c;
}

// "245/40R18" -> 18 inch rim, 0.40 aspect ratio. Classic sizes such as "6.00-13" have tall sidewalls.
void ReadTireSize(const std::string& size, float& rim_inch, float& aspect) {
    float width = 0.0f, ratio = 0.0f, rim = 0.0f;
    if (std::sscanf(size.c_str(), "%f/%f%*[^0-9]%f", &width, &ratio, &rim) == 3) {
        aspect = ratio / 100.0f;
        rim_inch = rim;
        return;
    }
    const size_t mark = size.find_last_of("R-");
    if (mark != std::string::npos && std::sscanf(size.c_str() + mark + 1, "%f", &rim) == 1) {
        aspect = 0.78f;
        rim_inch = rim;
    }
}

RivalDef ParseRival(const nlohmann::json& jr) {
    RivalDef r;
    r.id = jr.at("id").get<std::string>();
    r.name = jr.at("name").get<std::string>();
    r.title = jr.at("title").get<std::string>();
    r.is_boss = jr.at("is_boss").get<bool>();
    r.car_id = jr.at("car_id").get<std::string>();
    r.engine_swap_id = jr.value("engine_swap_id", std::string(""));
    r.mech_stage = jr.at("mech_stage").get<int>();
    r.gearbox_id = jr.value("gearbox_id", "");
    r.final_drive = jr.value("final_drive", 0.0f);
    r.fi_id = jr.at("fi_id").get<std::string>();
    r.nos_id = jr.at("nos_id").get<std::string>();
    r.boost_bar = jr.at("boost_bar").get<float>();
    if (jr.contains("paint")) {
        r.paint_color = ParseRGBArray(jr.at("paint").at("color"));
        r.paint_finish = ParsePaintFinish(jr.at("paint").value("finish", "METALLIC"));
    }
    if (jr.contains("neon_color")) {
        r.neon_color = ParseRGBArray(jr.at("neon_color"), 0);
    }
    if (jr.contains("visuals")) {
        const auto& jvis = jr.at("visuals");
        r.rims_style = jvis.value("rims", 0);
        r.spoiler_style = jvis.value("spoiler", 0);
        r.exhaust_style = jvis.value("exhaust", 0);
        r.hood_style = jvis.value("hood", 0);
        r.front_bumper_style = jvis.value("front_bumper", 0);
        r.bodykit = jvis.value("bodykit", 0);
    }
    r.cash_bet = jr.at("cash_bet").get<int>();
    r.cash_reward = jr.at("cash_reward").get<int>();
    r.ai_skill = jr.at("ai_skill").get<float>();
    r.car_name = jr.value("car_name", "");
    r.livery = jr.value("livery", "");
    return r;
}

}  // namespace

std::string GameDatabase::ResolveDataFilePath(const std::string& filename) const {
    std::vector<std::string> candidates;
#ifdef __SWITCH__
    candidates.push_back("romfs:/data/" + filename);
    candidates.push_back("romfs:/" + filename);
#endif
    candidates.push_back("data/" + filename);
    candidates.push_back("../data/" + filename);
    candidates.push_back("../../data/" + filename);

    const char* app_dir = GetApplicationDirectory();
    if (app_dir != nullptr && app_dir[0] != '\0') {
        std::string base(app_dir);
        candidates.push_back(base + "data/" + filename);
        candidates.push_back(base + "../data/" + filename);
    }

    for (const auto& path : candidates) {
        std::ifstream test(path);
        if (test.good()) {
            return path;
        }
    }
    return "data/" + filename;
}

bool GameDatabase::LoadAll(std::string& out_error) {
    cars_.clear();
    engines_.clear();
    mech_parts_.clear();
    forced_inductions_.clear();
    nitrous_kits_.clear();
    gearboxes_.clear();
    visual_parts_.clear();
    body_kits_.clear();
    vinyls_ = VinylCatalog{};
    liveries_.clear();
    roll_classes_.clear();
    palette_.clear();
    drivetrains_.clear();
    bottle_prices_.clear();
    fuels_.clear();
    places_.clear();
    help_.clear();
    trophies_.clear();
    faults_.clear();
    street_rivals_.clear();
    careers_.clear();
    starters_.clear();
    wheel_art_ = WheelArtSheet{};
    car_index_.clear();
    engine_index_.clear();
    mech_index_.clear();
    fi_index_.clear();
    nos_index_.clear();

    auto load_json_doc = [&](const std::string& filename, nlohmann::json& out_j) -> bool {
#ifdef __ANDROID__
        for (const auto& cand : {std::string("data/") + filename, filename}) {
            char* txt = LoadFileText(cand.c_str());
            if (txt != nullptr) {
                out_j = nlohmann::json::parse(txt, nullptr, false);
                UnloadFileText(txt);
                if (out_j.is_object()) return true;
            }
        }
        out_error = "Falha ao abrir asset Android: " + filename;
        return false;
#else
        std::string path = ResolveDataFilePath(filename);
        std::ifstream f(path);
        if (!f.is_open()) {
            out_error = "Falha ao abrir " + path;
            return false;
        }
        f >> out_j;
        return true;
#endif
    };

    try {
        // 1. Load engines.json
        {
            nlohmann::json j;
            if (!load_json_doc("engines.json", j)) return false;
            for (const auto& je : j.at("engines")) {
                EngineDef e;
                e.id = je.at("id").get<std::string>();
                e.code = je.at("code").get<std::string>();
                e.name = je.at("name").get<std::string>();
                e.layout = je.at("layout").get<std::string>();
                e.displacement_l = je.at("displacement_l").get<float>();
                e.weight_kg = je.at("weight_kg").get<float>();
                e.idle_rpm = je.at("idle_rpm").get<float>();
                e.redline_rpm = je.at("redline_rpm").get<float>();
                e.max_rpm = je.at("max_rpm").get<float>();
                e.stock_aspiration = je.at("stock_aspiration").get<std::string>();
                e.stock_boost_bar = je.at("stock_boost_bar").get<float>();
                e.peak_torque_nm = je.at("peak_torque_nm").get<float>();
                e.peak_hp = je.at("peak_hp").get<float>();
                e.thermal_capacity = je.at("thermal_capacity").get<float>();
                e.max_temp_c = je.at("max_temp_c").get<float>();
                e.swappable = je.at("swappable").get<bool>();
                e.swap_price = je.at("swap_price").get<int>();
                e.vtec_rpm = je.value("vtec_rpm", 0.0f);
                e.vtec_step = je.value("vtec_step", 0.0f);
                e.diesel = je.value("fuel", "") == "diesel";
                e.smoke = je.value("smoke", 0.0f);
                constexpr float kStrongHp = 430.0f;   // what a strong one makes without a turbo
                e.shortfall = std::log(std::max(1.0f, kStrongHp * (1.0f + 0.58f * e.stock_boost_bar) / std::max(20.0f, e.peak_hp)));

                for (const auto& pt : je.at("torque_curve")) {
                    e.torque_curve.emplace_back(pt[0].get<float>(), pt[1].get<float>());
                }
                const auto& js = je.at("sound_profile");
                e.sound.cylinders = js.at("cylinders").get<int>();
                e.sound.unevenness = js.at("unevenness").get<float>();
                e.sound.rasp = js.at("rasp").get<float>();
                e.sound.displacement_l = e.displacement_l;
                e.sound.diesel = e.diesel;
                const std::string injection = je.value("injection", "rail");
                e.sound.injection = injection == "pump" ? Injection::PUMP : injection == "unit" ? Injection::UNIT : Injection::RAIL;
                e.sound.seed = 2166136261u;
                for (char ch : e.id) e.sound.seed = (e.sound.seed ^ static_cast<unsigned char>(ch)) * 16777619u;
                if (e.layout == "BOXER4") e.sound.layout = EngineLayout::BOXER4;
                else if (e.layout == "ROTARY") e.sound.layout = EngineLayout::ROTARY;
                else if (e.layout == "V8") e.sound.layout = EngineLayout::V8_CROSS;
                else if (e.layout == "V10" && e.displacement_l > 7.5f) e.sound.layout = EngineLayout::V10_ODD;
                else if (e.layout[0] == 'I') e.sound.layout = EngineLayout::INLINE;
                else e.sound.layout = EngineLayout::BANKED;

                engine_index_[e.id] = engines_.size();
                engines_.push_back(std::move(e));
            }
        }

        {
            nlohmann::json j;
            if (!load_json_doc("tracks.json", j)) return false;
            for (const auto& jp : j.at("places")) {
                const auto air = jp.at("air_c").get<std::vector<float>>();
                const auto prep = jp.at("prep").get<std::vector<float>>();
                if (air.size() != 2 || prep.size() != 2) continue;
                TrackPlace p;
                p.id = jp.at("id").get<std::string>();
                p.name = jp.at("name").get<std::string>();
                p.where = jp.at("where").get<std::string>();
                p.altitude_m = jp.at("altitude_m").get<float>();
                p.air_min_c = air[0];
                p.air_max_c = air[1];
                p.prep_min = prep[0];
                p.prep_max = prep[1];
                const auto& jw = jp.at("weather");
                p.weather = {jw.at("clear").get<int>(), jw.at("cloudy").get<int>(), jw.at("rain").get<int>(), jw.at("fog").get<int>(), jw.at("sand").get<int>()};
                const auto& jh = jp.at("hours");
                p.hours = {jh.at("day").get<int>(), jh.at("sunset").get<int>(), jh.at("night").get<int>()};
                const auto& jd = jp.at("depth");
                p.depth.tile_px = jd.at("tile").get<float>();
                for (const auto& lamp : jd.at("lamps")) p.depth.lamps.push_back({lamp.at(0).get<float>(), lamp.at(1).get<float>()});
                for (const auto& jl : jd.at("layers")) {
                    p.depth.layers.push_back({jl.at("src").at(0).get<float>(), jl.at("src").at(1).get<float>(), jl.value("fast", -1.0f), jl.at("y").get<float>(), jl.at("h").get<float>(), jl.at("speed").get<float>()});
                    if (const auto light = jl.find("light"); light != jl.end()) {
                        p.depth.layers.back().light_y = light->at(0).get<float>();
                        p.depth.layers.back().light_h = light->at(1).get<float>();
                    }
                }
                places_.push_back(std::move(p));
            }
        }

        {
            nlohmann::json j;
            if (!load_json_doc("online.json", j)) return false;
            online_server_ = j.value("server", "");
        }
        {
            nlohmann::json j;
            if (!load_json_doc("sounds.json", j)) return false;
            starts_ = StartSounds{};
#ifdef __ANDROID__
            const std::string sheet = "data/" + j.at("sheet").get<std::string>();
#else
            const std::string sheet = ResolveDataFilePath(j.at("sheet").get<std::string>());
#endif
            starts_.samples = ReadWave(sheet, starts_.rate);
            if (!starts_.samples.empty()) {
                for (const auto& js : j.at("starts")) {
                    const auto& loop = js.at("loop");
                    starts_.list.push_back({js.at("id").get<std::string>(), js.at("diesel").get<bool>(), js.at("beat_hz").get<float>(), js.at("from").get<int>(), loop.at(0).get<int>(), loop.at(1).get<int>(), js.at("catch").get<int>(), js.at("to").get<int>()});
                }
            }
        }
        {
            nlohmann::json j;
            if (!load_json_doc("help.json", j)) return false;
            for (const auto& js : j.at("sections")) {
                HelpSection section;
                section.title = js.at("title").get<std::string>();
                for (const auto& jt : js.at("topics")) section.topics.push_back(HelpTopic{jt.at("title").get<std::string>(), jt.at("text").get<std::string>()});
                help_.push_back(std::move(section));
            }
        }

        {
            nlohmann::json j;
            if (!load_json_doc("events.json", j)) return false;
            for (const auto& jt : j.at("trophies")) {
                TrophyDef t;
                t.id = jt.at("id").get<std::string>();
                t.name = jt.at("name").get<std::string>();
                t.text = jt.at("text").get<std::string>();
                t.counter = jt.at("counter").get<std::string>();
                t.at_most = jt.contains("at_most");
                t.value = jt.at(t.at_most ? "at_most" : "at_least").get<int>();
                t.prize = jt.at("prize").get<int>();
                trophies_.push_back(std::move(t));
            }
            for (const auto& jf : j.at("faults")) faults_.push_back(FaultDef{jf.at("id").get<std::string>(), jf.at("text").get<std::string>(), jf.at("races").get<int>(), jf.contains("needs")});
            for (const auto& jr : j.at("street")) street_rivals_.push_back(ParseRival(jr));
        }

        // 2. Load parts.json
        {
            nlohmann::json j;
            if (!load_json_doc("parts.json", j)) return false;
            for (const auto& jm : j.at("mechanical")) {
                MechPartDef m;
                m.id = jm.at("id").get<std::string>();
                m.category = jm.at("category").get<std::string>();
                m.name = jm.at("name").get<std::string>();
                m.stage = jm.at("stage").get<int>();
                m.price = jm.at("price").get<int>();
                m.min_class = jm.value("min_class", std::string());
                m.torque_mult = jm.value("torque_mult", 1.0f);
                m.catch_up = jm.value("catch_up", 0.0f);
                m.light_share = jm.value("light_share", 0.0f);
                m.weight_delta_kg = jm.value("weight_delta_kg", 0.0f);
                m.weight_mult = jm.value("weight_mult", 1.0f);
                m.rpm_bonus = jm.value("rpm_bonus", 0.0f);
                m.heat_mult = jm.value("heat_mult", 1.0f);
                m.max_temp_bonus_c = jm.value("max_temp_bonus_c", 0.0f);
                m.shift_time_mult = jm.value("shift_time_mult", 1.0f);
                m.grip_bonus = jm.value("grip_bonus", 0.0f);
                m.opt_temp_c = jm.value("opt_temp_c", 70.0f);
                m.brake_force_mult = jm.value("brake_force_mult", 1.0f);
                m.clutch_capacity_mult = jm.value("clutch_capacity_mult", 1.0f);
                m.clutch_min_nm = jm.value("clutch_min_nm", 0.0f);
                m.flywheel_mult = jm.value("flywheel_mult", 1.0f);
                m.traction_control = jm.value("traction_control", 0.0f);
                m.slip_peak = jm.value("slip_peak", 0.10f);
                m.slide_ratio = jm.value("slide_ratio", 0.78f);
                m.width_mult = jm.value("width_mult", 1.0f);
                m.tread_mult = jm.value("tread_mult", 1.0f);
                m.boost_heat_mult = jm.value("boost_heat_mult", 1.0f);
                m.boost_torque = jm.value("boost_torque", 0.0f);
                m.airflow_mult = jm.value("airflow_mult", 1.0f);
                m.diff_lock = jm.value("diff_lock", 0.0f);
                m.wet_grip = jm.value("wet_grip", 0.80f);
                m.slide_bonus = jm.value("slide_bonus", 0.0f);
                m.spool_mult = jm.value("spool_mult", 1.0f);
                m.spool_lag = jm.value("spool_lag", 1.0f);
                m.octane_bonus = jm.value("octane_bonus", 0.0f);
                m.drag_mult = jm.value("drag_mult", 1.0f);
                m.driveline_mult = jm.value("driveline_mult", 1.0f);
                m.gear_whine = jm.value("gear_whine", 0.0f);
                m.power_cut_mult = jm.value("power_cut_mult", 1.0f);
                m.text = jm.value("text", "");
                if (jm.contains("caliper_color")) {
                    m.caliper_color = ParseRGBArray(jm.at("caliper_color"));
                }
                m.exhaust_bass = jm.value("exhaust_bass", 0.0f);

                mech_index_[m.id] = mech_parts_.size();
                mech_parts_.push_back(std::move(m));
            }

            for (const auto& jf : j.at("forced_induction")) {
                ForcedInductionDef fi;
                fi.id = jf.at("id").get<std::string>();
                fi.name = jf.at("name").get<std::string>();
                fi.type = jf.at("type").get<std::string>();
                fi.price = jf.at("price").get<int>();
                fi.max_boost_bar = jf.at("max_boost_bar").get<float>();
                fi.spool_rate = jf.at("spool_rate").get<float>();
                fi.min_spool_rpm_ratio = jf.at("min_spool_rpm_ratio").get<float>();
                fi.efficiency = jf.at("efficiency").get<float>();
                fi.weight_kg = jf.at("weight_kg").get<float>();
                fi.heat_factor = jf.at("heat_factor").get<float>();
                fi.whistle_gain = jf.at("whistle_gain").get<float>();
                fi.max_hp = jf.value("max_hp", 0.0f);

                fi_index_[fi.id] = forced_inductions_.size();
                forced_inductions_.push_back(std::move(fi));
            }

            for (const auto& jg : j.at("gearboxes")) {
                GearboxDef g;
                g.id = jg.at("id").get<std::string>();
                g.name = jg.at("name").get<std::string>();
                g.type = jg.at("type").get<std::string>();
                g.description = jg.value("description", "");
                g.gears = jg.value("gears", 0);
                g.price = jg.value("price", 0);
                g.shift_time_sec = jg.value("shift_time_sec", 0.28f);
                g.power_cut = jg.value("power_cut", 1.0f);
                g.efficiency = jg.value("efficiency", 0.91f);
                g.weight_kg = jg.value("weight_kg", 0.0f);
                g.top_speed_gear = jg.value("top_speed_gear", g.gears);
                g.stall_max = jg.value("stall_max", 0.0f);
                g.transbrake = jg.value("transbrake", false);
                g.ratios = jg.at("ratios").get<std::vector<float>>();
                gearboxes_.push_back(g);
            }
            for (const auto& jd : j.at("drivetrains")) {
                drivetrains_.push_back(DrivetrainDef{jd.at("type").get<std::string>(), jd.at("name").get<std::string>(), jd.at("description").get<std::string>(),
                                                     jd.at("price").get<int>(), jd.at("weight_kg").get<float>(), jd.at("front_pct").get<float>(),
                                                     jd.at("efficiency").get<float>()});
            }
            for (const auto& jf : j.at("fuels")) {
                fuels_.push_back(FuelDef{jf.at("id").get<std::string>(), jf.at("name").get<std::string>(), jf.at("description").get<std::string>(),
                                         jf.at("octane").get<float>(), jf.at("power").get<float>(), jf.at("heat").get<float>(),
                                         jf.at("run_price").get<int>(), jf.at("min_ecu").get<int>(), jf.value("diesel", false)});
            }
            for (const auto& jb : j.at("nitrous_bottles")) bottle_prices_.emplace_back(jb.at("count").get<int>(), jb.at("price").get<int>());
            for (const auto& jn : j.at("nitrous")) {
                NitrousDef n;
                n.id = jn.at("id").get<std::string>();
                n.name = jn.at("name").get<std::string>();
                n.price = jn.at("price").get<int>();
                n.power_kw_bonus = jn.at("power_kw_bonus").get<float>();
                n.torque_nm_bonus = jn.at("torque_nm_bonus").get<float>();
                n.capacity_sec = jn.at("capacity_sec").get<float>();
                n.heat_per_sec = jn.at("heat_per_sec").get<float>();
                n.weight_kg = jn.at("weight_kg").get<float>();

                nos_index_[n.id] = nitrous_kits_.size();
                nitrous_kits_.push_back(std::move(n));
            }

            for (auto it = j.at("visual").begin(); it != j.at("visual").end(); ++it) {
                std::string cat = it.key();
                std::vector<VisualPartDef> list;
                for (const auto& jv : it.value()) {
                    VisualPartDef vp;
                    vp.id = jv.at("id").get<std::string>();
                    vp.category = cat;
                    vp.style_index = jv.at("style_index").get<int>();
                    vp.name = jv.at("name").get<std::string>();
                    vp.price = jv.at("price").get<int>();
                    list.push_back(std::move(vp));
                }
                visual_parts_[cat] = std::move(list);
            }
        }

        // 2b. Body kits
        {
            nlohmann::json j;
            if (!load_json_doc("bodykits.json", j)) return false;
            for (const auto& jk : j.at("kits")) {
                body_kits_.push_back(BodyKitDef{jk.at("style").get<int>(), jk.at("name").get<std::string>(), jk.at("price").get<int>()});
            }
        }

        // 2c. Vinyl catalogue, icons and the ready-made colours
        {
            nlohmann::json j;
            if (!load_json_doc("vinyls.json", j)) return false;
            vinyls_.cell = j.at("cell").get<int>();
            vinyls_.columns = j.at("columns").get<int>();
            vinyls_.margin = j.at("margin").get<int>();
            for (const auto& jc : j.at("categories")) vinyls_.categories.emplace_back(jc.at("id").get<std::string>(), jc.at("name").get<std::string>());
            for (const auto& js : j.at("shapes")) {
                vinyls_.shapes.push_back(VinylShapeDef{js.at("id").get<std::string>(), js.at("name").get<std::string>(), js.at("category").get<std::string>(),
                                                       js.at("cell").get<int>(), js.at("width_m").get<float>(), js.at("height_m").get<float>()});
            }
            // The shapes made by the player, only in games compiled with some
            const std::string error_before = out_error;
            nlohmann::json jo;
            if (load_json_doc("vinyls_custom.json", jo)) {
                const int first = j.at("rows").get<int>() * vinyls_.columns;
                for (const auto& js : jo.at("shapes")) {
                    vinyls_.shapes.push_back(VinylShapeDef{js.at("id").get<std::string>(), js.at("name").get<std::string>(), "custom",
                                                           first + js.at("cell").get<int>(), js.at("width_m").get<float>(), js.at("height_m").get<float>()});
                }
                vinyls_.categories.emplace_back("custom", "Customizados");
                vinyls_.has_custom = true;
            }
            out_error = error_before;
            nlohmann::json jl;
            if (!load_json_doc("liveries.json", jl)) return false;
            for (const auto& jp : jl.at("liveries")) {
                LiveryDef l;
                l.id = jp.at("id").get<std::string>();
                l.name = jp.at("name").get<std::string>();
                l.text = jp.at("text").get<std::string>();
                l.paint = ParseRGBArray(jp.at("color"));
                l.finish = ParsePaintFinish(jp.at("finish").get<std::string>());
                l.pearl = ParseRGBArray(jp.at("pearl"));
                l.free = jp.value("free", false);
                l.pack = jp.value("pack", std::string());
                for (const auto& jv : jp.at("layers")) {
                    VinylLayer v;
                    v.shape = jv.at(0).get<std::string>();
                    v.pos_x = jv.at(1).get<float>();
                    v.pos_y = jv.at(2).get<float>();
                    v.scale_x = jv.at(3).get<float>();
                    v.scale_y = jv.at(4).get<float>();
                    v.rotation_deg = jv.at(5).get<float>();
                    v.mirrored = jv.at(6).get<int>() != 0;
                    v.color = ParseRGBArray(jv.at(7));
                    l.layers.push_back(v);
                }
                liveries_.push_back(std::move(l));
            }
            nlohmann::json jr;
            if (!load_json_doc("roll.json", jr)) return false;
            for (const auto& jc : jr.at("classes")) {
                RollClassDef c{jc.at("class").get<std::string>(), jc.at("name").get<std::string>(), jc.at("description").get<std::string>(), jc.at("places").get<std::vector<std::string>>(), jc.at("night").get<bool>(), {}};
                for (const auto& jb : jc.at("bosses")) c.bosses.push_back(RollBossDef{ParseRival(jb), jb.at("distance_m").get<float>(), jb.at("roll_kmh").get<float>()});
                roll_classes_.push_back(std::move(c));
            }
            nlohmann::json ji;
            if (!load_json_doc("icons.json", ji)) return false;
            icons_.cell = ji.at("cell").get<int>();
            icons_.columns = ji.at("columns").get<int>();
            for (const auto& name : ji.at("icons")) icons_.index.emplace(name.get<std::string>(), static_cast<int>(icons_.index.size()));
            {
                const std::string err_before = out_error;
                nlohmann::json jb;
                brands_ = BrandSheet{};
                if (load_json_doc("brands.json", jb)) {
                    brands_.cell_w = jb.value("cell_w", 256);
                    brands_.cell_h = jb.value("cell_h", 160);
                    brands_.columns = jb.value("columns", 6);
                    for (const auto& bname : jb.at("brands")) {
                        brands_.index.emplace(bname.get<std::string>(), static_cast<int>(brands_.index.size()));
                    }
                }
                auto load_sheet = [&](const char* fname, SpoilerSheet& target) {
                    nlohmann::json js;
                    target = SpoilerSheet{};
                    if (load_json_doc(fname, js)) {
                        target.cell_w = js.value("cell_w", 240);
                        target.cell_h = js.value("cell_h", 160);
                        target.columns = js.value("columns", 10);
                        if (js.contains("groups")) {
                            for (auto it = js.at("groups").begin(); it != js.at("groups").end(); ++it) {
                                std::vector<SpoilerItem> list;
                                for (const auto& item : it.value()) {
                                    SpoilerItem si;
                                    si.style = item.at("style").get<int>();
                                    si.cell = item.at("cell").get<int>();
                                    si.name = item.at("name").get<std::string>();
                                    si.price = item.at("price").get<int>();
                                    si.ax = item.value("ax", 0.5f);
                                    si.ay = item.value("ay", 0.92f);
                                    si.box = item.value("box", si.box);
                                    si.flush = item.value("flush", false);
                                    si.painted = item.value("painted", false);
                                    list.push_back(std::move(si));
                                }
                                target.groups[it.key()] = std::move(list);
                            }
                        }
                    }
                };
                load_sheet("spoilers.json", spoilers_);
                load_sheet("aero_parts.json", aero_parts_);
                out_error = err_before;
            }
            nlohmann::json jh;
            if (!load_json_doc("hud.json", jh)) return false;
            for (const auto& [name, r] : jh.at("cases").items()) {
                hud_.cases[name] = {r.at(0).get<float>(), r.at(1).get<float>(), r.at(2).get<float>(), r.at(3).get<float>()};
                if (r.size() > 4) hud_.sheet[name] = r.at(4).get<int>();
            }
            for (const auto& [name, r] : jh.at("parts").items()) hud_.parts[name] = r.get<std::array<float, 4>>();
            for (const auto& [name, f] : jh.at("fonts").items()) {
                HudFont& font = hud_.fonts[name];
                font.tall = f.at("tall").get<float>();
                for (const auto& [letter, g] : f.at("glyphs").items()) {
                    const std::array<float, 11> v = g.get<std::array<float, 11>>();
                    int bytes = 0;
                    font.glyphs[GetCodepointNext(letter.c_str(), &bytes)] = HudGlyph{v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10]};
                }
            }
            nlohmann::json jp;
            if (!load_json_doc("palette.json", jp)) return false;
            for (const auto& c : jp.at("colors")) palette_.push_back(NamedColor{c.at("name").get<std::string>(), ParseRGBArray(c.at("rgb"))});
        }

        // 3. Load cars.json (at least 60 cars required)
        nlohmann::json versions;
        {
            nlohmann::json j;
            if (!load_json_doc("cars.json", j)) return false;
            versions = j.value("versions", nlohmann::json::array());
            for (const auto& jc : j.at("cars")) {
                CarDef c;
                c.number = jc.at("number").get<int>();
                c.id = jc.at("id").get<std::string>();
                c.name = jc.at("name").get<std::string>();
                c.manufacturer = jc.value("manufacturer", std::string());
                c.category = jc.at("category").get<std::string>();
                c.year = jc.at("year").get<int>();
                c.drivetrain = jc.at("drivetrain").get<std::string>();
                c.weight_kg = jc.at("weight_kg").get<float>();
                c.stock_engine_id = jc.at("stock_engine_id").get<std::string>();
                c.price = jc.at("price").get<int>();
                c.stock_tires_id = jc.value("stock_tires_id", c.stock_tires_id);
                c.drag_cd = jc.at("drag_cd").get<float>();
                c.traction_control = jc.value("traction_control", 0.0f);
                if (jc.contains("chassis")) {
                    const auto& ch = jc.at("chassis");
                    c.chassis.tire = ch.value("tire", c.chassis.tire);
                    ReadTireSize(c.chassis.tire, c.chassis.rim_inch, c.chassis.tire_aspect);
                    c.chassis.tire_width_mm = ch.value("tire_width_mm", c.chassis.tire_width_mm);
                    c.chassis.tire_radius_m = ch.value("tire_radius_m", c.chassis.tire_radius_m);
                    c.chassis.wheelbase_m = ch.value("wheelbase_m", c.chassis.wheelbase_m);
                    c.chassis.front_weight_pct = ch.value("front_weight_pct", c.chassis.front_weight_pct);
                    c.chassis.width_m = ch.value("width_m", c.chassis.width_m);
                    c.chassis.height_m = ch.value("height_m", c.chassis.height_m);
                    c.chassis.gearbox_type = ch.value("gearbox_type", c.chassis.gearbox_type);
                    c.chassis.shift_time_sec = ch.value("shift_time_sec", c.chassis.shift_time_sec);
                }
                for (const auto& gr : jc.at("gear_ratios")) {
                    c.gear_ratios.push_back(gr.get<float>());
                }
                c.final_drive = jc.at("final_drive").get<float>();
                c.default_color = ParseRGBArray(jc.at("default_color"));

                const auto& jv = jc.at("visual_profile");
                c.visual.archetype = jv.at("archetype").get<std::string>();
                c.visual.length_m = jv.at("length_m").get<float>();
                c.visual.height_m = jv.at("height_m").get<float>();
                c.visual.front_axle_x = jv.at("front_axle_x").get<float>();
                c.visual.rear_axle_x = jv.at("rear_axle_x").get<float>();
                c.visual.wheel_radius_m = jv.at("wheel_radius_m").get<float>();
                c.visual.default_spoiler_style = jv.at("default_spoiler_style").get<int>();
                c.visual.has_side_scoop = jv.at("has_side_scoop").get<bool>();
                c.visual.has_popup_headlights = jv.at("has_popup_headlights").get<bool>();
                for (const auto& bp : jv.at("body_points")) {
                    c.visual.body_points.push_back(Vector2{bp[0].get<float>(), bp[1].get<float>()});
                }
                for (const auto& wp : jv.at("window_points")) {
                    c.visual.window_points.push_back(Vector2{wp[0].get<float>(), wp[1].get<float>()});
                }

                car_index_[c.id] = cars_.size();
                cars_.push_back(std::move(c));
            }
            if (cars_.size() < 60) {
                out_error = "cars.json tem menos de 60 carros (" + std::to_string(cars_.size()) + ")";
                return false;
            }
        }

        // 4. Load career.json
        {
            nlohmann::json j;
            if (!load_json_doc("career.json", j)) return false;
            for (const auto& js : j.at("new_game").at("starters")) {
                starters_.push_back(StarterDef{js.at("car_id").get<std::string>(), js.value("tagline", ""), js.value("money", 2500)});
            }
            for (const auto& jc : j.at("careers")) {
                CareerDef career;
                career.id = jc.at("id").get<std::string>();
                career.name = jc.at("name").get<std::string>();
                career.description = jc.at("description").get<std::string>();
                career.distance_m = jc.at("distance_m").get<float>();
                career.boss_after = jc.at("boss_after").get<int>();
                for (const auto& jt : jc.at("tiers")) {
                    CareerTierDef t;
                    t.tier = jt.at("tier").get<int>();
                    t.name = jt.at("name").get<std::string>();
                    t.description = jt.at("description").get<std::string>();
                    t.class_name = jt.value("class", "");
                    for (const auto& jr : jt.at("rivals")) {
                        t.rivals.push_back(ParseRival(jr));
                    }
                    career.tiers.push_back(std::move(t));
                }
                careers_.push_back(std::move(career));
            }
        }
        // Optional artwork anchors: cars without an entry fall back to the vector renderer
        {
            nlohmann::json j;
            std::string anchor_error = out_error;
            if (load_json_doc("car_anchors.json", j)) {
                for (auto& c : cars_) {
                    auto it = j.at("cars").find(c.id);
                    if (it == j.at("cars").end()) continue;
                    CarAnchors& a = c.visual.anchors;
                    a.top = it->at("top").get<std::vector<float>>();
                    a.hood_x0 = it->at("hood_x0").get<float>();
                    a.front_bottom = it->at("front_bottom").get<float>();
                    a.rear_bottom = it->at("rear_bottom").get<float>();
                    a.sill = it->at("sill").get<float>();
                    auto g = it->at("glass").get<std::vector<float>>();
                    if (g.size() == 4) std::copy(g.begin(), g.end(), a.glass.begin());
                    a.has_oem_wing = it->at("wing").get<bool>();
                    a.arch = it->value("arch", a.arch);
                    const auto head = it->value("head", std::vector<float>{});
                    const auto tail = it->value("tail", std::vector<float>{});
                    if (head.size() == 2) a.head = {head[0], head[1]};
                    if (tail.size() == 2) a.tail = {tail[0], tail[1]};
                    const auto kits = it->find("kits");
                    if (kits == it->end()) continue;
                    for (auto k = kits->begin(); k != kits->end(); ++k) {
                        CarAnchors ka = a;
                        ka.has_oem_wing = false;
                        ka.arch = k->value("arch", a.arch);
                        ka.sill = k->value("sill", a.sill);
                        const auto kg = k->value("glass", std::vector<float>{});
                        const auto kh = k->value("head", std::vector<float>{});
                        const auto kt = k->value("tail", std::vector<float>{});
                        if (kg.size() == 4) std::copy(kg.begin(), kg.end(), ka.glass.begin());
                        if (kh.size() == 2) ka.head = {kh[0], kh[1]};
                        if (kt.size() == 2) ka.tail = {kt[0], kt[1]};
                        c.visual.kits[std::stoi(k.key())] = std::move(ka);
                    }
                }
            } else {
                out_error = anchor_error;
            }
        }
        // Factory wheels: every one of them can also be bought for any other car
        {
            nlohmann::json j;
            std::string wheel_error = out_error;
            if (load_json_doc("wheels.json", j)) {
                wheel_art_.cell = j.at("cell").get<int>();
                wheel_art_.columns = j.at("columns").get<int>();
                wheel_art_.rim_px = j.at("rim_px").get<int>();
                for (const auto& jw : j.at("wheels")) {
                    const size_t number = jw.at("car").get<size_t>();
                    if (wheel_art_.wheels.size() < number) wheel_art_.wheels.resize(number);
                    WheelArtDef& w = wheel_art_.wheels[number - 1];
                    w.valid = true;
                    w.metal = jw.at("metal").get<float>();
                    w.average = ParseRGBArray(jw.at("average"));
                }
                auto& rims = visual_parts_["rims"];
                for (const auto& c : cars_) {
                    if (c.number < 1 || static_cast<size_t>(c.number) > wheel_art_.wheels.size()) continue;
                    if (!wheel_art_.wheels[static_cast<size_t>(c.number) - 1].valid) continue;
                    VisualPartDef vp;
                    vp.style_index = 9 + c.number;
                    vp.id = "rm_" + std::to_string(vp.style_index);
                    vp.category = "rims";
                    vp.name = "Jante " + c.name;
                    vp.price = std::clamp((300 + c.price / 40) / 50 * 50, 350, 4500);
                    rims.push_back(std::move(vp));
                }
            } else {
                out_error = wheel_error;
            }
        }
        // The same cars with other engines: everything that is not said comes from the car they are a version of
        base_cars_ = cars_.size();
        for (const auto& jv : versions) {
            const CarDef* base = FindCar(jv.at("of").get<std::string>());
            if (base == nullptr) continue;
            CarDef c = *base;
            c.version_of = base->id;
            c.id = jv.at("id").get<std::string>();
            c.name = jv.at("name").get<std::string>();
            c.stock_engine_id = jv.at("engine").get<std::string>();
            c.price = jv.at("price").get<int>();
            c.weight_kg = jv.at("weight_kg").get<float>();
            c.final_drive = jv.at("final_drive").get<float>();
            c.drivetrain = jv.value("drivetrain", c.drivetrain);
            c.traction_control = jv.value("traction_control", c.traction_control);
            c.default_color = ParseRGBArray(jv.at("color"));
            car_index_[c.id] = cars_.size();
            cars_.push_back(std::move(c));
        }
    } catch (const std::exception& ex) {
        out_error = std::string("Erro JSON: ") + ex.what();
        return false;
    }

    return true;
}

const CarDef* GameDatabase::FindCar(const std::string& id) const {
    auto it = car_index_.find(id);
    if (it == car_index_.end()) return nullptr;
    return &cars_[it->second];
}

const EngineDef* GameDatabase::FindEngine(const std::string& id) const {
    auto it = engine_index_.find(id);
    if (it == engine_index_.end()) return nullptr;
    return &engines_[it->second];
}

const MechPartDef* GameDatabase::FindMechPart(const std::string& id) const {
    auto it = mech_index_.find(id);
    if (it == mech_index_.end()) return nullptr;
    return &mech_parts_[it->second];
}

const ForcedInductionDef* GameDatabase::FindForcedInduction(const std::string& id) const {
    auto it = fi_index_.find(id);
    if (it == fi_index_.end()) return nullptr;
    return &forced_inductions_[it->second];
}

const GearboxDef* GameDatabase::FindGearbox(const std::string& id) const {
    for (const auto& g : gearboxes_) {
        if (g.id == id) return &g;
    }
    return nullptr;
}

void GameDatabase::InstallGearbox(OwnedCar& car, const std::string& gearbox_id) const {
    const CarDef* def = FindCar(car.car_id);
    const GearboxDef* box = FindGearbox(gearbox_id);
    if (def == nullptr || box == nullptr) return;
    car.gearbox_id = gearbox_id;
    if (box->ratios.empty()) {
        car.tuning.gear_ratios = def->gear_ratios;
        car.tuning.final_drive = def->final_drive;
        return;
    }
    car.tuning.gear_ratios = box->ratios;

    // Aim the gear that sets top speed at the speed the engine can actually push through the air
    const ComputedCarStats st = ComputeCarStats(car);
    if (box->stall_max > 0.0f) car.tuning.stall_rpm = std::round(std::clamp(st.peak_torque_rpm * 0.88f, 2200.0f, box->stall_max) / 50.0f) * 50.0f;
    const float area = 0.82f * def->chassis.width_m * def->chassis.height_m;
    const float watts = st.peak_hp * 735.5f * st.driveline_efficiency;
    const float v_max = std::cbrt(watts / (0.5f * 1.20f * def->drag_cd * st.drag_mult * area)) * 0.97f;
    const size_t g = static_cast<size_t>(std::clamp(box->top_speed_gear, 1, static_cast<int>(box->ratios.size())) - 1);
    const float wheel_rpm = v_max / def->chassis.tire_radius_m * 9.5492966f;
    car.tuning.final_drive = std::clamp(st.peak_hp_rpm / std::max(1.0f, wheel_rpm * box->ratios[g]), kLongestFinal, 6.5f);
}

const NitrousDef* GameDatabase::FindNitrous(const std::string& id) const {
    auto it = nos_index_.find(id);
    if (it == nos_index_.end()) return nullptr;
    return &nitrous_kits_[it->second];
}

int GameDatabase::BodyKitOn(const CarDef& car, int kit) const {
    constexpr int kTimeAttack = 2;
    if (car.visual.kits.count(kit) > 0) return kit;
    return kit > 0 && car.visual.kits.count(kTimeAttack) > 0 ? kTimeAttack : 0;
}

const BodyKitDef* GameDatabase::FindBodyKit(int style) const {
    for (const auto& k : body_kits_) {
        if (k.style == style) return &k;
    }
    return nullptr;
}

const std::vector<VisualPartDef>& GameDatabase::VisualParts(const std::string& category) const {
    static const std::vector<VisualPartDef> kNone;
    auto it = visual_parts_.find(category);
    return it == visual_parts_.end() ? kNone : it->second;
}

const VisualPartDef* GameDatabase::FindVisualPart(const std::string& category, int style_index) const {
    auto it = visual_parts_.find(category);
    if (it == visual_parts_.end()) return nullptr;
    for (const auto& vp : it->second) {
        if (vp.style_index == style_index) return &vp;
    }
    return it->second.empty() ? nullptr : &it->second.front();
}

const SpoilerItem* GameDatabase::FindSpoilerFor(const CarDef& car, int style) const {
    const auto it = spoilers_.groups.find(SpoilerGroupFor(car.visual.archetype));
    if (it == spoilers_.groups.end()) return nullptr;
    for (const auto& s : it->second) {
        if (s.style == style) return &s;
    }
    return nullptr;
}

const SpoilerItem* GameDatabase::FindAeroPart(const std::string& group, int style) const {
    const auto it = aero_parts_.groups.find(group);
    if (it == aero_parts_.groups.end()) return nullptr;
    for (const auto& s : it->second) {
        if (s.style == style) return &s;
    }
    return nullptr;
}

std::vector<const MechPartDef*> GameDatabase::GetMechPartsByCategory(const std::string& category) const {
    std::vector<const MechPartDef*> out;
    for (const auto& m : mech_parts_) {
        if (m.category == category) out.push_back(&m);
    }
    return out;
}

const std::vector<VisualPartDef>& GameDatabase::GetVisualParts(const std::string& category) const {
    static const std::vector<VisualPartDef> kEmpty;
    auto it = visual_parts_.find(category);
    return it == visual_parts_.end() ? kEmpty : it->second;
}

OwnedCar GameDatabase::CreateStockOwnedCar(const CarDef& car_def, int uid) const {
    OwnedCar oc;
    oc.uid = uid;
    oc.car_id = car_def.id;
    oc.engine_id = car_def.stock_engine_id;
    oc.tires_id = car_def.stock_tires_id;
    oc.unlocked_items.insert("tires_stock");
    oc.rim_size_inch = static_cast<int>(std::clamp(car_def.chassis.rim_inch, 10.0f, 21.0f));
    oc.tire_profile = car_def.chassis.tire_aspect;
    oc.spoiler_style = 0; // 0 = authentic OEM spoiler (from HD sprite or default_spoiler_style fallback)
    oc.paint_color = car_def.default_color;
    oc.pearl_color = RGBAColor{
        static_cast<uint8_t>(std::min(255, car_def.default_color.r + 45)),
        static_cast<uint8_t>(std::min(255, car_def.default_color.g + 45)),
        static_cast<uint8_t>(std::min(255, car_def.default_color.b + 55)),
        255
    };
    oc.paint_finish = PaintFinish::METALLIC;

    oc.tuning.gear_ratios = car_def.gear_ratios;
    oc.tuning.final_drive = car_def.final_drive;
    oc.tuning.ride_height_offset_mm = 0.0f;
    oc.tuning.suspension_stiffness = 0.55f;
    oc.tuning.tire_pressure_psi = 28.0f;

    const EngineDef* eng = FindEngine(oc.engine_id);
    if (eng != nullptr) {
        oc.tuning.boost_target_bar = eng->stock_boost_bar;
        oc.tuning.launch_control_rpm = std::round((eng->idle_rpm + (eng->redline_rpm - eng->idle_rpm) * 0.52f) / 100.0f) * 100.0f;
    }

    oc.unlocked_items.insert(oc.engine_id);
    oc.unlocked_items.insert(oc.weight_id);
    oc.unlocked_items.insert(oc.brakes_id);
    oc.unlocked_items.insert(oc.clutch_id);
    oc.unlocked_items.insert(oc.tires_id);
    oc.unlocked_items.insert(oc.nos_id);
    oc.unlocked_items.insert(oc.gearbox_id);
    return oc;
}

const LiveryDef* GameDatabase::FindLivery(const std::string& id) const {
    const auto it = std::find_if(liveries_.begin(), liveries_.end(), [&](const LiveryDef& l) { return l.id == id; });
    return it != liveries_.end() ? &*it : nullptr;
}

void GameDatabase::PaintWith(OwnedCar& car, const LiveryDef& livery) {
    car.paint_color = livery.paint;
    car.paint_finish = livery.finish;
    car.pearl_color = livery.pearl;
    car.vinyls = livery.layers;
}

OwnedCar GameDatabase::BuildRivalOwnedCar(const RivalDef& rival) const {
    const CarDef* cdef = FindCar(rival.car_id);
    if (cdef == nullptr && !cars_.empty()) {
        cdef = &cars_.front();
    }
    OwnedCar oc = CreateStockOwnedCar(*cdef, 0);
    if (!rival.engine_swap_id.empty() && FindEngine(rival.engine_swap_id) != nullptr) {
        oc.engine_id = rival.engine_swap_id;
    }

    int st = std::clamp(rival.mech_stage, 0, 3);
    auto pick_stage = [&](const std::string& cat, int stage) -> std::string {
        auto list = GetMechPartsByCategory(cat);
        std::string best = list.empty() ? "" : list.front()->id;
        for (const auto* p : list) {
            if (p->stage <= stage) best = p->id;
        }
        return best;
    };

    oc.intake_id = pick_stage("intake", st);
    oc.exhaust_id = pick_stage("exhaust", st);
    oc.camshaft_id = pick_stage("camshaft", st);
    oc.internals_id = pick_stage("internals", st);
    oc.ecu_id = pick_stage("ecu", st);
    oc.weight_id = pick_stage("weight_reduction", st);
    oc.brakes_id = pick_stage("brakes", st);
    oc.clutch_id = pick_stage("clutch", st);
    oc.tires_id = pick_stage("tires", std::max(PartStage(cdef->stock_tires_id), rival.is_boss ? std::min(4, st + 1) : st));

    if (FindForcedInduction(rival.fi_id) != nullptr) oc.fi_id = rival.fi_id;
    if (FindNitrous(rival.nos_id) != nullptr) oc.nos_id = rival.nos_id;

    oc.paint_color = rival.paint_color;
    oc.paint_finish = rival.paint_finish;
    oc.neon_enabled = rival.neon_color.a > 10;
    oc.neon_color = rival.neon_color;
    oc.rims_style = rival.rims_style;
    oc.spoiler_style = rival.spoiler_style;
    oc.exhaust_visual_style = rival.exhaust_style;
    oc.hood_style = rival.hood_style;
    oc.front_bumper_style = rival.front_bumper_style;
    if (const CarDef* car = FindCar(oc.car_id)) oc.bodykit_preset = BodyKitOn(*car, rival.bodykit);
    oc.interior_style = st >= 2 ? 5 : 2;
    oc.window_tint = 0.72f;

    oc.nickname = rival.car_name;
    if (const LiveryDef* livery = FindLivery(rival.livery)) {
        PaintWith(oc, *livery);
    } else if (rival.is_boss) {
        VinylLayer stripe;
        stripe.shape = "bolt";
        stripe.pos_x = 0.50f;
        stripe.pos_y = 0.42f;
        stripe.scale_x = 0.55f;
        stripe.scale_y = 0.18f;
        stripe.color = RGBAColor{245, 215, 45, 220};
        oc.vinyls.push_back(stripe);
    }

    ComputedCarStats stats = ComputeCarStats(oc);
    oc.tuning.boost_target_bar = std::clamp(rival.boost_bar, 0.0f, stats.max_boost_bar);
    oc.tuning.tire_pressure_psi = st >= 2 ? 18.5f : 24.0f;
    oc.tuning.ride_height_offset_mm = -18.0f;
    oc.tuning.launch_control_rpm = std::round((stats.idle_rpm + (stats.redline_rpm - stats.idle_rpm) * 0.62f) / 100.0f) * 100.0f;
    if (!rival.gearbox_id.empty()) InstallGearbox(oc, rival.gearbox_id);
    if (rival.final_drive > 0.1f) oc.tuning.final_drive = rival.final_drive;
    oc.tuning.fuel_id = "race";
    oc.tuning.antilag = st >= 3 ? 2 : (st == 2 ? 1 : 0);
    return oc;
}

OwnedCar GameDatabase::BuildRivalOnDay(const RivalDef& rival, const RaceConditions& day) const {
    OwnedCar oc = BuildRivalOwnedCar(rival);
    if (day.weather != Weather::RAIN) return oc;
    auto grip_now = [this](const OwnedCar& c) {
        const ComputedCarStats st = ComputeCarStats(c);
        return st.base_tire_grip * st.wet_grip;
    };
    OwnedCar wet = oc;
    wet.tires_id = "tires_wet";
    wet.tuning.tire_pressure_psi = 26.0f;
    return grip_now(wet) > grip_now(oc) ? wet : oc;
}

const FuelDef& GameDatabase::FuelOf(const OwnedCar& owned) const {
    const EngineDef* eng = FindEngine(owned.engine_id);
    const bool diesel = eng != nullptr && eng->diesel;
    const FuelDef* chosen = FindFuel(owned.tuning.fuel_id);
    if (chosen != nullptr && chosen->diesel == diesel) return *chosen;
    // Rivals ask for the best there is, the others start with the ordinary one
    const FuelDef* first = nullptr;
    const FuelDef* last = nullptr;
    for (const FuelDef& f : fuels_) {
        if (f.diesel != diesel) continue;
        if (first == nullptr || f.id == "gas98") first = &f;
        last = &f;
    }
    const FuelDef* const found = chosen != nullptr && chosen->id == "race" ? last : first;
    return found != nullptr ? *found : fuels_.front();
}

float GameDatabase::PartTorque(const EngineDef& eng, const MechPartDef& part) {
    // The big blocks and heads are made to measure: the weaker the engine was, the more there is to win
    const float made_up = part.catch_up > 0.0f ? std::exp(part.catch_up * eng.shortfall) : 1.0f;
    if (!eng.diesel) return part.torque_mult * made_up;
    // A Diesel has no spark plugs and gets little from a hotter cam, but a lot from the map that decides how much is injected
    const float share = part.category == "ignition" ? 0.0f : (part.category == "camshaft" ? 0.4f : (part.category == "ecu" ? 1.9f : 1.0f));
    return (1.0f + (part.torque_mult - 1.0f) * share) * made_up;
}

float GameDatabase::InterpolateRawTorque(const EngineDef& eng, float rpm) const {
    if (eng.torque_curve.empty()) return 150.0f;
    if (rpm <= eng.torque_curve.front().first) return eng.torque_curve.front().second;
    if (rpm >= eng.torque_curve.back().first) return eng.torque_curve.back().second;

    for (size_t i = 0; i + 1 < eng.torque_curve.size(); ++i) {
        float r0 = eng.torque_curve[i].first;
        float r1 = eng.torque_curve[i + 1].first;
        if (rpm >= r0 && rpm <= r1) {
            float t = (rpm - r0) / std::max(1.0f, r1 - r0);
            return eng.torque_curve[i].second * (1.0f - t) + eng.torque_curve[i + 1].second * t;
        }
    }
    return eng.torque_curve.back().second;
}

ComputedCarStats GameDatabase::ComputeCarStats(const OwnedCar& owned) const {
    ComputedCarStats st;
    const CarDef* car = FindCar(owned.car_id);
    const EngineDef* eng = FindEngine(owned.engine_id);
    if (car == nullptr || eng == nullptr) return st;

    const EngineDef* stock_eng = FindEngine(car->stock_engine_id);
    float stock_eng_weight = stock_eng ? stock_eng->weight_kg : eng->weight_kg;

    float weight = car->weight_kg - stock_eng_weight + eng->weight_kg;
    float weight_mult = 1.0f;
    float rpm_bonus = 0.0f;
    float max_temp_bonus = 0.0f;
    float shift_mult = 1.0f;
    float grip_bonus = 0.0f;
    float opt_temp = 68.0f;
    float brake_mult = 1.0f;
    float exhaust_bass = 0.0f;
    float clutch_mult = 1.0f;
    float flywheel_mult = 1.0f;

    float diff_lock = 0.0f;
    float slide_bonus = 0.0f;
    float driveline_mult = 1.0f;
    float power_cut_mult = 1.0f;
    float light_share = 0.0f;

    for (const MechSlot& slot : kMechSlots) {
        const MechPartDef* mp = FindMechPart(owned.*slot.car);
        if (mp == nullptr) continue;
        weight += mp->weight_delta_kg;
        weight_mult *= mp->weight_mult;
        rpm_bonus += PartRevs(*eng, *mp);
        max_temp_bonus += mp->max_temp_bonus_c;
        shift_mult *= mp->shift_time_mult;
        grip_bonus += mp->grip_bonus;
        if (mp->category == "tires") {
            opt_temp = mp->opt_temp_c;
            st.tire_slip_peak = mp->slip_peak;
            st.tire_slide_ratio = mp->slide_ratio;
            st.tire_width_mm = car->chassis.tire_width_mm * mp->width_mult;
            st.wet_grip = mp->wet_grip;
            st.tire_tread_mult = mp->tread_mult;
        }
        st.boost_heat_mult *= mp->boost_heat_mult;
        st.airflow_mult *= mp->airflow_mult;
        st.drag_mult *= mp->drag_mult;
        st.spool_mult *= mp->spool_mult;
        st.spool_lag *= mp->spool_lag;
        slide_bonus += mp->slide_bonus;
        driveline_mult *= mp->driveline_mult;
        power_cut_mult *= mp->power_cut_mult;
        st.gear_whine = std::max(st.gear_whine, mp->gear_whine);
        flywheel_mult *= mp->flywheel_mult;
        if (mp->category == "differential") diff_lock = mp->diff_lock * (mp->stage >= 3 ? 1.0f : std::clamp(owned.tuning.diff_lock, 0.0f, 1.0f));
        // It takes an open exhaust to hear it, and a remapped ECU to throw fuel at it
        if (mp->category == "exhaust") st.crackle += mp->exhaust_bass * 0.62f;
        if (mp->category == "ecu") {
            st.traction_control = std::max(mp->traction_control, car->traction_control);
            st.crackle += static_cast<float>(mp->stage) * 0.16f;
            st.hard_cut = mp->stage >= 1;
        }
        light_share = std::max(light_share, mp->light_share);
        if (mp->category == "clutch") clutch_mult = mp->clutch_capacity_mult;
        brake_mult *= mp->brake_force_mult;
        exhaust_bass += mp->exhaust_bass;
    }

    const ForcedInductionDef* fi = FindForcedInduction(owned.fi_id);
    const NitrousDef* nos = FindNitrous(owned.nos_id);
    if (fi != nullptr) weight += fi->weight_kg;
    if (nos != nullptr) weight += nos->weight_kg * (1.0f + 0.75f * static_cast<float>(std::max(1, owned.nos_bottles) - 1));
    float shift_time = car->chassis.shift_time_sec;
    float power_cut = (car->chassis.gearbox_type == "DCT") ? 0.30f : ((car->chassis.gearbox_type == "AUTO") ? 0.35f : 1.0f);
    float box_eff = (car->chassis.gearbox_type == "AUTO") ? 0.87f : 0.91f;
    if (const GearboxDef* box = FindGearbox(owned.gearbox_id); box != nullptr && box->type != "STOCK") {
        shift_time = box->shift_time_sec;
        power_cut = box->power_cut;
        box_eff = box->efficiency;
        weight += box->weight_kg;
        st.torque_converter = (box->type == "AUTO");
        st.transbrake = box->transbrake;
        // Racing gearboxes come with straight teeth, and so do the ones made for drag strips
        if (box->type == "SEQ") st.gear_whine = std::max(st.gear_whine, 0.80f);
        else if (box->type == "DOG") st.gear_whine = std::max(st.gear_whine, 0.70f);
        else if (box->transbrake) st.gear_whine = std::max(st.gear_whine, 0.35f);
    } else {
        st.torque_converter = (car->chassis.gearbox_type == "AUTO");
    }

    const DrivetrainDef* drive_now = FindDrivetrain(owned.Drive(*car));
    const DrivetrainDef* drive_stock = FindDrivetrain(car->drivetrain);
    if (drive_now != nullptr && drive_stock != nullptr) {
        weight += drive_now->weight_kg - drive_stock->weight_kg;
        box_eff *= drive_now->efficiency;
        st.front_weight_shift = drive_now->front_pct - drive_stock->front_pct;
    }

    // Tying both wheels together stops one of them from spinning alone. At the front it also fights the steering
    const std::string& drive = owned.Drive(*car);
    if (drive == "FWD") st.diff_gain = 0.065f * std::max(0.0f, 1.0f - (diff_lock - 0.5f) * (diff_lock - 0.5f) * 4.0f);
    else st.diff_gain = (drive == "AWD" ? 0.050f : 0.075f) * diff_lock;

    // With the engine it carries, what a car of tubes and a skin of carbon would weigh
    const float bare = 430.0f + eng->weight_kg;
    weight *= weight_mult;
    if (weight > bare) weight -= (weight - bare) * light_share;
    st.total_weight_kg = std::max(520.0f, weight);
    st.idle_rpm = eng->idle_rpm;
    st.redline_rpm = eng->redline_rpm + rpm_bonus;
    st.max_rpm = eng->max_rpm + rpm_bonus;
    st.max_safe_temp_c = eng->max_temp_c + max_temp_bonus;
    st.shift_duration_sec = std::max(0.03f, shift_time * shift_mult);
    st.shift_power_cut = power_cut * power_cut_mult;
    st.driveline_efficiency = std::min(0.985f, box_eff * driveline_mult);
    st.tire_slide_ratio = std::min(0.95f, st.tire_slide_ratio + slide_bonus);
    st.base_tire_grip = 0.97f + grip_bonus;

    // A factory clutch carries the factory engine with a safety margin; upgraded clutches match the swapped engine too
    const float stock_tq = stock_eng ? stock_eng->peak_torque_nm : eng->peak_torque_nm;
    const MechPartDef* clutch = FindMechPart(owned.clutch_id);
    const float ref_tq = (clutch != nullptr && clutch->stage > 0) ? std::max(stock_tq, eng->peak_torque_nm) : stock_tq;
    st.clutch_capacity_nm = std::max(std::max(140.0f, ref_tq) * 1.70f * clutch_mult, clutch != nullptr ? clutch->clutch_min_nm : 0.0f);
    st.engine_inertia = (0.055f + 0.046f * eng->displacement_l) * flywheel_mult;
    st.optimal_tire_temp_c = opt_temp;
    st.brake_force_n = 13500.0f * brake_mult;
    st.exhaust_bass = std::clamp(exhaust_bass, 0.0f, 1.0f);
    if (const MechPartDef* ex = FindMechPart(owned.exhaust_id); ex == nullptr || ex->stage == 0) st.crackle *= 0.15f;
    st.crackle = std::clamp(st.crackle, 0.0f, 1.0f);
    if (eng->diesel) {
        // Nothing goes off in the exhaust. What gets out is soot: more fuel, a bigger turbo that wakes up later and no filter
        st.crackle = 0.0f;
        st.diesel = true;
        const float cleaner = 0.06f * static_cast<float>(PartStage(owned.intercooler_id)) + 0.05f * static_cast<float>(PartStage(owned.water_id));
        st.smoke = std::clamp(eng->smoke + 0.17f * static_cast<float>(PartStage(owned.ecu_id)) + 0.05f * static_cast<float>(PartStage(owned.exhaust_id)) + (fi != nullptr && fi->type != "STOCK" ? 0.12f : 0.0f) +
                                  (0.84f - owned.tuning.lambda) * 4.5f - cleaner, 0.0f, 1.0f);
        st.engine_inertia *= 1.30f;
    }

    if (fi != nullptr && fi->type != "STOCK") {
        st.max_boost_bar = fi->max_boost_bar;
        st.has_turbo = (fi->type == "SINGLE_TURBO" || fi->type == "TWIN_TURBO");
        st.has_supercharger = (fi->type == "SUPERCHARGER");
    } else {
        st.has_turbo = (eng->stock_aspiration == "TURBO" || eng->stock_aspiration == "TWIN_TURBO" || eng->stock_aspiration == "QUAD_TURBO");
        st.has_supercharger = (eng->stock_aspiration == "SUPERCHARGER");
        st.max_boost_bar = (st.has_turbo || st.has_supercharger) ? std::max(0.3f, eng->stock_boost_bar * 1.35f) : 0.0f;
    }

    float target_boost = std::clamp(owned.tuning.boost_target_bar, 0.0f, st.max_boost_bar);

    st.vtec_rpm = VtecPoint(owned);

    // Scan curve at full target boost (without nitrous) to report dyno peak HP & Torque
    st.peak_hp = 0.0f;
    st.peak_torque_nm = 0.0f;
    for (float rpm = st.idle_rpm; rpm <= st.redline_rpm; rpm += 50.0f) {
        float tq = SampleEngineTorqueNm(owned, rpm, target_boost, false);
        float hp = (tq * rpm) / 7127.0f;
        if (tq > st.peak_torque_nm) {
            st.peak_torque_nm = tq;
            st.peak_torque_rpm = rpm;
        }
        if (hp > st.peak_hp) {
            st.peak_hp = hp;
            st.peak_hp_rpm = rpm;
        }
    }

    // Road cars creep off the line with a tight converter; the ones made for the strip let the engine rev first
    const GearboxDef* fitted = FindGearbox(owned.gearbox_id);
    if (fitted != nullptr && fitted->stall_max > 0.0f) st.stall_rpm = std::clamp(owned.tuning.stall_rpm, 1800.0f, std::max(fitted->stall_max, st.LimiterRpm()));
    else st.stall_rpm = std::clamp(st.idle_rpm + (st.peak_torque_rpm - st.idle_rpm) * 0.75f, 2200.0f, 3200.0f);
    return st;
}

float GameDatabase::VtecPoint(const OwnedCar& owned) const {
    const EngineDef* eng = FindEngine(owned.engine_id);
    if (eng == nullptr || eng->vtec_rpm <= 0.0f) return 0.0f;
    float rpm_bonus = 0.0f;
    for (const std::string* id : {&owned.intake_id, &owned.exhaust_id, &owned.camshaft_id, &owned.internals_id, &owned.ecu_id, &owned.clutch_id}) {
        if (const MechPartDef* mp = FindMechPart(*id)) rpm_bonus += mp->rpm_bonus;
    }
    // An engine that revs higher has its whole curve moved up with it
    const float factory = eng->vtec_rpm * (eng->redline_rpm + rpm_bonus) / eng->redline_rpm;
    const bool free_choice = PartStage(owned.ecu_id) >= 2 && owned.tuning.vtec_rpm > 0.0f;
    return free_choice ? std::clamp(owned.tuning.vtec_rpm, factory * 0.60f, factory * 1.25f) : factory;
}

float GameDatabase::CamFactor(const EngineDef& eng, float lookup_rpm, bool hot) {
    const float change = eng.vtec_rpm;
    // The hot cam breathes at the top and is lazy below; the mild one is the other way round
    if (hot) return 1.0f - 0.55f * std::max(0.0f, 0.92f - lookup_rpm / change);
    const float choke = std::max(0.0f, (lookup_rpm - change * 0.60f) / (change * 0.40f));
    if (choke <= 1.0f) return 1.0f - eng.vtec_step * std::pow(choke, 1.5f);
    return std::max(0.45f, 1.0f - eng.vtec_step - 0.38f * (lookup_rpm - change) / std::max(500.0f, eng.redline_rpm - change));
}

float GameDatabase::SampleEngineTorqueNm(const OwnedCar& owned, float rpm, float current_boost_bar, bool nitro_active, float air_density, CamProfile cam) const {
    const EngineDef* eng = FindEngine(owned.engine_id);
    if (eng == nullptr) return 150.0f;

    float mech_torque_mult = 1.0f;
    float rpm_bonus = 0.0f;
    float denser = 0.0f;
    // Runs for every step of a race: the stock parts change nothing, so they are not even looked up
    const auto stock = [](const std::string& id) { return id.size() > 6 && id.compare(id.size() - 6, 6, "_stock") == 0; };
    for (const MechSlot& slot : kMechSlots) {
        const std::string& id = owned.*slot.car;
        if ((slot.kit == nullptr && slot.car != &OwnedCar::clutch_id) || stock(id)) continue;
        const MechPartDef* mp = FindMechPart(id);
        if (mp != nullptr) {
            denser += mp->boost_torque;
            mech_torque_mult *= PartTorque(*eng, *mp);
            rpm_bonus += PartRevs(*eng, *mp);
        }
    }

    // Scale RPM back into stock engine curve domain when cams/ECU raise redline
    float rpm_scale = eng->redline_rpm / std::max(1000.0f, eng->redline_rpm + rpm_bonus);
    float lookup_rpm = std::clamp(rpm * rpm_scale, eng->idle_rpm, eng->max_rpm);
    float raw_tq = InterpolateRawTorque(*eng, lookup_rpm);
    if (eng->vtec_rpm > 0.0f) raw_tq *= CamFactor(*eng, lookup_rpm, cam == CamProfile::HOT || (cam == CamProfile::AUTO && rpm >= VtecPoint(owned)));

    // Normalize out stock boost if aftermarket forced induction replaces stock turbo/blower,
    // or adjust proportionally around stock boost when using stock forced induction.
    const ForcedInductionDef* fi = FindForcedInduction(owned.fi_id);
    float na_base_tq = raw_tq / (1.0f + eng->stock_boost_bar * 0.58f);

    float fi_mult = 1.0f;
    if (fi != nullptr && fi->type != "STOCK") {
        fi_mult = 1.0f + std::max(0.0f, current_boost_bar) * (0.58f + fi->efficiency * 0.35f);
    } else if (eng->stock_boost_bar > 0.01f) {
        fi_mult = 1.0f + std::max(0.0f, current_boost_bar) * 0.58f;
    }

    fi_mult *= 1.0f + denser * std::clamp(current_boost_bar, 0.0f, 1.5f);
    float final_tq = na_base_tq * fi_mult * mech_torque_mult;

    // Spark and mixture: each has one best point, and the factory map stays short of it to be safe
    const CarTuning& t = owned.tuning;
    if (eng->diesel) {
        // Any amount of fuel burns while there is air for it: more of it is more torque, more heat and more smoke
        final_tq *= (1.0f - 0.0014f * (t.ignition_deg - 5.0f) * (t.ignition_deg - 5.0f)) / 0.965f * (1.0f + (0.84f - t.lambda) * 1.4f);
    } else {
        const float best_lambda = (current_boost_bar > 0.15f) ? 0.82f : 0.88f;
        const float spark = (1.0f - 0.0014f * (t.ignition_deg - 5.0f) * (t.ignition_deg - 5.0f)) / 0.965f;
        const float mixture = (1.0f - 7.0f * (t.lambda - best_lambda) * (t.lambda - best_lambda)) / (1.0f - 7.0f * (0.84f - best_lambda) * (0.84f - best_lambda));
        final_tq *= std::max(0.5f, spark * mixture);
    }
    final_tq *= FuelOf(owned).power;
    // A turbo makes up for part of the air that is missing
    const bool boosted = current_boost_bar > 0.15f;
    final_tq *= boosted ? 1.0f + (air_density - 1.0f) * 0.55f : air_density;

    // A compressor can only move so much air: power flattens out as it nears its limit
    float hp_limit = 0.0f;
    constexpr float kMostHp = 3300.0f;   // no fuel system feeds more than this
    if (fi != nullptr && fi->type != "STOCK") hp_limit = std::min(kMostHp, std::max(fi->max_hp, eng->peak_hp * mech_torque_mult));
    else if (eng->stock_boost_bar > 0.01f) hp_limit = eng->peak_hp * 1.55f;
    if (hp_limit > 1.0f) {
        if (eng->diesel) {
            // Cylinder pressure caps peak low-RPM diesel torque realistically relative to its airflow ceiling
            const float tq_limit = std::max(eng->peak_torque_nm * 2.2f, hp_limit * 1.40f);
            const float tr = final_tq / tq_limit;
            final_tq /= std::pow(1.0f + tr * tr * tr * tr * tr * tr, 1.0f / 6.0f);
        }
        const float ratio = (final_tq * rpm / 7127.0f) / hp_limit;
        final_tq /= std::pow(1.0f + ratio * ratio * ratio * ratio * ratio * ratio, 1.0f / 6.0f);
    }

    if (nitro_active) {
        const NitrousDef* nos = FindNitrous(owned.nos_id);
        if (nos != nullptr && nos->power_kw_bonus > 0.0f) {
            // Power = Torque * omega => Torque_bonus = P_watts / (rpm * 2pi / 60)
            float omega = std::max(150.0f, rpm * 0.104719755f);
            float nos_tq = (nos->power_kw_bonus * 1000.0f) / omega;
            final_tq += std::min(nos->torque_nm_bonus * 1.35f, nos_tq);
        }
    }

    return std::max(25.0f, final_tq);
}

}  // namespace drag
