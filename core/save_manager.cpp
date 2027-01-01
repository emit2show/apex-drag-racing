#include "save_manager.h"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace drag {

namespace {

constexpr std::pair<const char*, float SoundLevels::*> kSoundKeys[] = {
    {"master", &SoundLevels::master}, {"music", &SoundLevels::music}, {"engine", &SoundLevels::engine}, {"pops", &SoundLevels::pops}, {"gears", &SoundLevels::gears},
    {"turbo", &SoundLevels::turbo}, {"tires", &SoundLevels::tires}, {"world", &SoundLevels::world}, {"effects", &SoundLevels::effects}};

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

nlohmann::json VinylsToJson(const std::vector<VinylLayer>& layers) {
    nlohmann::json out = nlohmann::json::array();
    for (const VinylLayer& vl : layers) {
        nlohmann::json jv;
        jv["shape"] = vl.shape;
        jv["mirrored"] = vl.mirrored;
        jv["group"] = vl.group;
        jv["erase"] = vl.erase;
        jv["erase_group"] = vl.erase_group;
        jv["pos_x"] = vl.pos_x;
        jv["pos_y"] = vl.pos_y;
        jv["scale_x"] = vl.scale_x;
        jv["scale_y"] = vl.scale_y;
        jv["rotation_deg"] = vl.rotation_deg;
        jv["color"] = ColorToJson(vl.color);
        if (!vl.corners.Square()) {
            jv["corners_x"] = vl.corners.dx;
            jv["corners_y"] = vl.corners.dy;
        }
        if (vl.painting != nullptr) {
            // Each stroke in one list of numbers: brush, size, whether it rubs, the first point and the steps to the others
            nlohmann::json strokes = nlohmann::json::array();
            for (const BrushStroke& s : vl.painting->strokes) {
                nlohmann::json n = {s.brush, s.size, s.rub ? 1 : 0};
                std::array<int16_t, 2> last{0, 0};
                for (const auto& p : s.path) {
                    n.push_back(p[0] - last[0]);
                    n.push_back(p[1] - last[1]);
                    last = p;
                }
                strokes.push_back(std::move(n));
            }
            jv["painting"] = std::move(strokes);
        }
        out.push_back(jv);
    }
    return out;
}

std::vector<VinylLayer> JsonToVinyls(const nlohmann::json& list) {
    std::vector<VinylLayer> out;
    for (const auto& jv : list) {
        VinylLayer vl;
        const auto shape = jv.find("shape");
        if (shape != jv.end() && shape->is_number_integer()) {
            // The first eight vinyls, from before the catalogue
            static const char* const kOld[8] = {"bar", "twin", "bolt", "tribal_a", "numberdisc", "checker", "sun", "chevrons"};
            vl.shape = kOld[std::clamp(shape->get<int>(), 0, 7)];
        } else {
            vl.shape = jv.value("shape", std::string("bar"));
        }
        vl.mirrored = jv.value("mirrored", false);
        vl.group = std::clamp(jv.value("group", 0), 0, VinylLayer::kMaxGroups);
        vl.erase = jv.value("erase", false);
        vl.erase_group = std::clamp(jv.value("erase_group", 0), 0, VinylLayer::kMaxGroups);
        vl.pos_x = jv.value("pos_x", 0.5f);
        vl.pos_y = jv.value("pos_y", 0.42f);
        vl.scale_x = jv.value("scale_x", 0.35f);
        vl.scale_y = jv.value("scale_y", 0.16f);
        vl.rotation_deg = jv.value("rotation_deg", 0.0f);
        if (jv.contains("color")) vl.color = JsonToColor(jv["color"], vl.color);
        if (jv.contains("corners_x") && jv.contains("corners_y")) {
            VinylCorners c;
            for (size_t i = 0; i < c.dx.size() && i < jv["corners_x"].size() && i < jv["corners_y"].size(); ++i) {
                c.dx[i] = std::clamp(jv["corners_x"][i].get<float>(), -VinylCorners::kFarthest, VinylCorners::kFarthest);
                c.dy[i] = std::clamp(jv["corners_y"][i].get<float>(), -VinylCorners::kFarthest, VinylCorners::kFarthest);
            }
            vl.corners = c;
        }
        if (vl.shape == VinylLayer::kByHand) {
            auto painting = std::make_shared<HandPainting>();
            painting->id = HandPainting::NewId();
            size_t points = 0;
            for (const auto& n : jv.value("painting", nlohmann::json::array())) {
                if (!n.is_array() || n.size() < 5 || painting->strokes.size() >= HandPainting::kMaxStrokes) continue;
                BrushStroke s;
                s.brush = std::max(0, n[0].get<int>());
                s.size = std::clamp(n[1].get<int>(), 2, HandPainting::kTall);
                s.rub = n[2].get<int>() != 0;
                int x = 0, y = 0;
                for (size_t i = 3; i + 1 < n.size() && points < HandPainting::kMaxPoints; i += 2, ++points) {
                    x = std::clamp(x + n[i].get<int>(), -4096, 8192);
                    y = std::clamp(y + n[i + 1].get<int>(), -4096, 8192);
                    s.path.push_back({static_cast<int16_t>(x), static_cast<int16_t>(y)});
                }
                painting->strokes.push_back(std::move(s));
            }
            vl.painting = std::move(painting);
        }
        out.push_back(vl);
    }
    return out;
}

nlohmann::json AeroMasksToJson(const std::vector<AeroMaskLayer>& masks) {
    nlohmann::json jam = nlohmann::json::array();
    for (const auto& m : masks) {
        jam.push_back({{"target", m.target}, {"shape", m.shape}, {"x", m.pos_x}, {"y", m.pos_y},
                       {"sx", m.scale_x}, {"sy", m.scale_y}, {"rot", m.rotation_deg}, {"pos", m.positive}});
    }
    return jam;
}

std::vector<AeroMaskLayer> JsonToAeroMasks(const nlohmann::json& list) {
    std::vector<AeroMaskLayer> out;
    for (const auto& jm : list) {
        AeroMaskLayer m;
        m.target = std::clamp(jm.value("target", 0), 0, 4);
        m.shape = jm.value("shape", std::string("rect"));
        m.pos_x = std::clamp(jm.value("x", 0.5f), -0.35f, 1.35f);
        m.pos_y = std::clamp(jm.value("y", 0.25f), -0.25f, 1.50f);
        m.scale_x = std::clamp(jm.value("sx", 0.16f), 0.02f, 1.20f);
        m.scale_y = std::clamp(jm.value("sy", 0.16f), 0.02f, 1.20f);
        m.rotation_deg = std::clamp(jm.value("rot", 0.0f), -180.0f, 180.0f);
        m.positive = jm.value("pos", false);
        out.push_back(std::move(m));
    }
    return out;
}

nlohmann::json LookToJson(const VisualLook& lk) {
    nlohmann::json j;
    j["saved"] = lk.saved;
    if (!lk.saved) return j;
    j["bodykit_preset"] = lk.bodykit_preset;
    j["front_bumper_style"] = lk.front_bumper_style;
    if (lk.front_dx != 0.0f) j["front_dx"] = lk.front_dx;
    if (lk.front_dy != 0.0f) j["front_dy"] = lk.front_dy;
    if (lk.front_scale != 1.0f) j["front_scale"] = lk.front_scale;
    j["rear_bumper_style"] = lk.rear_bumper_style;
    if (lk.rear_dx != 0.0f) j["rear_dx"] = lk.rear_dx;
    if (lk.rear_dy != 0.0f) j["rear_dy"] = lk.rear_dy;
    if (lk.rear_scale != 1.0f) j["rear_scale"] = lk.rear_scale;
    j["side_skirt_style"] = lk.side_skirt_style;
    if (lk.skirt_dx != 0.0f) j["skirt_dx"] = lk.skirt_dx;
    if (lk.skirt_dy != 0.0f) j["skirt_dy"] = lk.skirt_dy;
    if (lk.skirt_scale != 1.0f) j["skirt_scale"] = lk.skirt_scale;
    j["hood_style"] = lk.hood_style;
    j["spoiler_style"] = lk.spoiler_style;
    if (lk.spoiler_dx != 0.0f) j["spoiler_dx"] = lk.spoiler_dx;
    if (lk.spoiler_dy != 0.0f) j["spoiler_dy"] = lk.spoiler_dy;
    if (lk.spoiler_scale != 1.0f) j["spoiler_scale"] = lk.spoiler_scale;
    if (lk.spoiler_rot != 0.0f) j["spoiler_rot"] = lk.spoiler_rot;
    j["headlights_style"] = lk.headlights_style;
    j["taillights_style"] = lk.taillights_style;
    j["rims_style"] = lk.rims_style;
    j["exhaust_visual_style"] = lk.exhaust_visual_style;
    if (lk.exhaust_dx != 0.0f) j["exhaust_dx"] = lk.exhaust_dx;
    if (lk.exhaust_dy != 0.0f) j["exhaust_dy"] = lk.exhaust_dy;
    if (lk.exhaust_scale != 1.0f) j["exhaust_scale"] = lk.exhaust_scale;
    if (lk.exhaust_rot != 0.0f) j["exhaust_rot"] = lk.exhaust_rot;
    if (lk.spoiler_paint != 0) j["spoiler_paint"] = lk.spoiler_paint;
    if (lk.front_paint != 0) j["front_paint"] = lk.front_paint;
    if (lk.rear_paint != 0) j["rear_paint"] = lk.rear_paint;
    if (lk.skirt_paint != 0) j["skirt_paint"] = lk.skirt_paint;
    if (lk.exhaust_paint != 0) j["exhaust_paint"] = lk.exhaust_paint;
    if (lk.aero_behind_mask != 0) j["aero_behind_mask"] = lk.aero_behind_mask;
    if (lk.headlight_color != 0) j["headlight_color"] = lk.headlight_color;
    if (lk.caliper_style != 0) j["caliper_style"] = lk.caliper_style;
    if (lk.neon_mode != 0) j["neon_mode"] = lk.neon_mode;
    if (lk.flame_style != 0) j["flame_style"] = lk.flame_style;
    if (lk.drop_mm > 0.0f) j["drop_mm"] = lk.drop_mm;
    j["rim_size_inch"] = lk.rim_size_inch;
    j["tire_profile"] = lk.tire_profile;
    j["tire_style"] = lk.tire_style;
    j["rim_painted"] = lk.rim_painted;
    j["rim_color"] = ColorToJson(lk.rim_color);
    j["paint_color"] = ColorToJson(lk.paint_color);
    j["pearl_color"] = ColorToJson(lk.pearl_color);
    j["paint_finish"] = static_cast<int>(lk.paint_finish);
    j["window_tint"] = lk.window_tint;
    j["neon_enabled"] = lk.neon_enabled;
    j["neon_color"] = ColorToJson(lk.neon_color);
    if (!lk.vinyls.empty()) j["vinyls"] = VinylsToJson(lk.vinyls);
    if (!lk.aero_masks.empty()) j["aero_masks"] = AeroMasksToJson(lk.aero_masks);
    return j;
}

VisualLook JsonToLook(const nlohmann::json& j, const ChassisDef& ch) {
    VisualLook lk;
    if (!j.is_object() || !j.value("saved", false)) return lk;
    lk.saved = true;
    lk.bodykit_preset = std::max(0, j.value("bodykit_preset", 0));
    lk.front_bumper_style = j.value("front_bumper_style", 0);
    lk.front_dx = std::clamp(j.value("front_dx", 0.0f), -2.00f, 2.00f);
    lk.front_dy = std::clamp(j.value("front_dy", 0.0f), -0.90f, 0.90f);
    lk.front_scale = std::clamp(j.value("front_scale", 1.0f), 0.35f, 2.40f);
    lk.rear_bumper_style = j.value("rear_bumper_style", 0);
    lk.rear_dx = std::clamp(j.value("rear_dx", 0.0f), -2.00f, 2.00f);
    lk.rear_dy = std::clamp(j.value("rear_dy", 0.0f), -0.90f, 0.90f);
    lk.rear_scale = std::clamp(j.value("rear_scale", 1.0f), 0.35f, 2.40f);
    lk.side_skirt_style = j.value("side_skirt_style", 0);
    lk.skirt_dx = std::clamp(j.value("skirt_dx", 0.0f), -2.00f, 2.00f);
    lk.skirt_dy = std::clamp(j.value("skirt_dy", 0.0f), -0.90f, 0.90f);
    lk.skirt_scale = std::clamp(j.value("skirt_scale", 1.0f), 0.35f, 2.40f);
    lk.hood_style = j.value("hood_style", 0);
    lk.spoiler_style = j.value("spoiler_style", 0);
    lk.spoiler_dx = std::clamp(j.value("spoiler_dx", 0.0f), -1.80f, 2.80f);
    lk.spoiler_dy = std::clamp(j.value("spoiler_dy", 0.0f), -0.80f, 0.80f);
    lk.spoiler_scale = std::clamp(j.value("spoiler_scale", 1.0f), 0.35f, 2.40f);
    lk.spoiler_rot = std::clamp(j.value("spoiler_rot", 0.0f), -60.0f, 60.0f);
    lk.headlights_style = j.value("headlights_style", 0);
    lk.taillights_style = j.value("taillights_style", 0);
    lk.rims_style = j.value("rims_style", 0);
    lk.exhaust_visual_style = j.value("exhaust_visual_style", 0);
    lk.exhaust_dx = std::clamp(j.value("exhaust_dx", 0.0f), -7.0f, 7.0f);
    lk.exhaust_dy = std::clamp(j.value("exhaust_dy", 0.0f), -1.60f, 1.60f);
    lk.exhaust_scale = std::clamp(j.value("exhaust_scale", 1.0f), 0.35f, 2.40f);
    lk.exhaust_rot = std::clamp(j.value("exhaust_rot", 0.0f), -180.0f, 180.0f);
    lk.spoiler_paint = std::clamp(j.value("spoiler_paint", 0), 0, 7);
    lk.front_paint = std::clamp(j.value("front_paint", 0), 0, 7);
    lk.rear_paint = std::clamp(j.value("rear_paint", 0), 0, 7);
    lk.skirt_paint = std::clamp(j.value("skirt_paint", 0), 0, 7);
    lk.exhaust_paint = std::clamp(j.value("exhaust_paint", 0), 0, 7);
    lk.aero_behind_mask = j.value("aero_behind_mask", 0) & 31;
    lk.headlight_color = std::clamp(j.value("headlight_color", 0), 0, 6);
    lk.caliper_style = std::clamp(j.value("caliper_style", 0), 0, 7);
    lk.neon_mode = std::clamp(j.value("neon_mode", 0), 0, 3);
    lk.flame_style = std::clamp(j.value("flame_style", 0), 0, 4);
    lk.drop_mm = std::clamp(j.value("drop_mm", 0.0f), 0.0f, 250.0f);
    lk.rim_size_inch = std::min(std::clamp(j.value("rim_size_inch", 17), 10, 21), ch.MaxRim());
    lk.tire_profile = std::clamp(j.value("tire_profile", 0.45f), ch.MinProfile(lk.rim_size_inch), ch.MaxProfile(lk.rim_size_inch));
    lk.tire_style = std::clamp(j.value("tire_style", 0), 0, 8);
    lk.rim_painted = j.value("rim_painted", false);
    if (j.contains("rim_color")) lk.rim_color = JsonToColor(j["rim_color"], lk.rim_color);
    if (j.contains("paint_color")) lk.paint_color = JsonToColor(j["paint_color"], lk.paint_color);
    if (j.contains("pearl_color")) lk.pearl_color = JsonToColor(j["pearl_color"], lk.pearl_color);
    lk.paint_finish = static_cast<PaintFinish>(std::clamp(j.value("paint_finish", 1), 0, 3));
    lk.window_tint = std::clamp(j.value("window_tint", 0.72f), 0.10f, 0.92f);
    lk.neon_enabled = j.value("neon_enabled", false);
    if (j.contains("neon_color")) lk.neon_color = JsonToColor(j["neon_color"], lk.neon_color);
    if (j.contains("vinyls") && j["vinyls"].is_array()) lk.vinyls = JsonToVinyls(j["vinyls"]);
    if (j.contains("aero_masks") && j["aero_masks"].is_array()) lk.aero_masks = JsonToAeroMasks(j["aero_masks"]);
    return lk;
}

bool CarFromJson(const GameDatabase& db, const nlohmann::json& jc, int default_uid, OwnedCar& oc) {
    std::string cid = jc.value("car_id", "");
    const CarDef* cdef = db.FindCar(cid);
    if (cdef == nullptr) return false;

    oc = db.CreateStockOwnedCar(*cdef, jc.value("uid", default_uid));
    oc.nickname = jc.value("nickname", "");
    std::string eid = jc.value("engine_id", cdef->stock_engine_id);
    if (db.FindEngine(eid) != nullptr) oc.engine_id = eid;

    for (const MechSlot& m : kMechSlots) oc.*m.car = jc.value(m.key, oc.*m.car);
    oc.fi_id = jc.value("fi_id", oc.fi_id);
    oc.nos_id = jc.value("nos_id", oc.nos_id);
    oc.nos_bottles = std::clamp(jc.value("nos_bottles", 1), 1, GameDatabase::kMaxBottles);
    const bool has_gearbox = jc.contains("gearbox_id");
    oc.gearbox_id = jc.value("gearbox_id", oc.gearbox_id);
    oc.drive = jc.value("drive", oc.drive);
    if (db.FindDrivetrain(oc.drive) == nullptr) oc.drive.clear();
    if (db.FindGearbox(oc.gearbox_id) == nullptr) oc.gearbox_id = "gearbox_stock";

    oc.bodykit_preset = db.BodyKitOn(*cdef, jc.value("bodykit_preset", 0));
    oc.front_bumper_style = jc.value("front_bumper_style", 0);
    oc.front_dx = std::clamp(jc.value("front_dx", 0.0f), -2.00f, 2.00f);
    oc.front_dy = std::clamp(jc.value("front_dy", 0.0f), -0.90f, 0.90f);
    oc.front_scale = std::clamp(jc.value("front_scale", 1.0f), 0.35f, 2.40f);
    oc.rear_bumper_style = jc.value("rear_bumper_style", 0);
    oc.rear_dx = std::clamp(jc.value("rear_dx", 0.0f), -2.00f, 2.00f);
    oc.rear_dy = std::clamp(jc.value("rear_dy", 0.0f), -0.90f, 0.90f);
    oc.rear_scale = std::clamp(jc.value("rear_scale", 1.0f), 0.35f, 2.40f);
    oc.side_skirt_style = jc.value("side_skirt_style", 0);
    oc.skirt_dx = std::clamp(jc.value("skirt_dx", 0.0f), -2.00f, 2.00f);
    oc.skirt_dy = std::clamp(jc.value("skirt_dy", 0.0f), -0.90f, 0.90f);
    oc.skirt_scale = std::clamp(jc.value("skirt_scale", 1.0f), 0.35f, 2.40f);
    oc.hood_style = jc.value("hood_style", 0);
    oc.spoiler_style = jc.value("spoiler_style", oc.spoiler_style);
    oc.spoiler_dx = std::clamp(jc.value("spoiler_dx", 0.0f), -1.80f, 2.80f);
    oc.spoiler_dy = std::clamp(jc.value("spoiler_dy", 0.0f), -0.80f, 0.80f);
    oc.spoiler_scale = std::clamp(jc.value("spoiler_scale", 1.0f), 0.35f, 2.40f);
    oc.spoiler_rot = std::clamp(jc.value("spoiler_rot", 0.0f), -60.0f, 60.0f);
    oc.headlights_style = jc.value("headlights_style", 0);
    oc.taillights_style = jc.value("taillights_style", 0);
    oc.rims_style = jc.value("rims_style", 0);
    oc.exhaust_visual_style = jc.value("exhaust_visual_style", 0);
    oc.exhaust_dx = std::clamp(jc.value("exhaust_dx", 0.0f), -7.0f, 7.0f);
    oc.exhaust_dy = std::clamp(jc.value("exhaust_dy", 0.0f), -1.60f, 1.60f);
    oc.exhaust_scale = std::clamp(jc.value("exhaust_scale", 1.0f), 0.35f, 2.40f);
    oc.exhaust_rot = std::clamp(jc.value("exhaust_rot", 0.0f), -180.0f, 180.0f);
    oc.spoiler_paint = std::clamp(jc.value("spoiler_paint", 0), 0, 7);
    oc.front_paint = std::clamp(jc.value("front_paint", 0), 0, 7);
    oc.rear_paint = std::clamp(jc.value("rear_paint", 0), 0, 7);
    oc.skirt_paint = std::clamp(jc.value("skirt_paint", 0), 0, 7);
    oc.exhaust_paint = std::clamp(jc.value("exhaust_paint", 0), 0, 7);
    oc.aero_behind_mask = jc.value("aero_behind_mask", 0) & 31;
    oc.headlight_color = std::clamp(jc.value("headlight_color", 0), 0, 6);
    oc.caliper_style = std::clamp(jc.value("caliper_style", 0), 0, 7);
    oc.neon_mode = std::clamp(jc.value("neon_mode", 0), 0, 3);
    oc.flame_style = std::clamp(jc.value("flame_style", 0), 0, 4);
    oc.drop_mm = std::clamp(jc.value("drop_mm", 0.0f), 0.0f, 250.0f);
    if (jc.contains("aero_masks") && jc["aero_masks"].is_array()) {
        oc.aero_masks = JsonToAeroMasks(jc["aero_masks"]);
    }
    if (jc.contains("looks") && jc["looks"].is_array()) {
        for (size_t li = 0; li < std::min(oc.looks.size(), jc["looks"].size()); ++li) {
            oc.looks[li] = JsonToLook(jc["looks"][li], cdef->chassis);
            oc.looks[li].bodykit_preset = db.BodyKitOn(*cdef, oc.looks[li].bodykit_preset);
        }
    }
    oc.interior_style = jc.value("interior_style", 0);

    oc.rim_size_inch = std::clamp(jc.value("rim_size_inch", 17), 10, 21);
    oc.rim_size_inch = std::min(oc.rim_size_inch, cdef->chassis.MaxRim());
    oc.tire_profile = std::clamp(jc.value("tire_profile", 0.45f), cdef->chassis.MinProfile(oc.rim_size_inch), cdef->chassis.MaxProfile(oc.rim_size_inch));
    oc.tire_style = std::clamp(jc.value("tire_style", 0), 0, 8);
    oc.rim_painted = jc.value("rim_painted", false);
    if (jc.contains("rim_color")) oc.rim_color = JsonToColor(jc["rim_color"], oc.rim_color);
    if (jc.contains("paint_color")) oc.paint_color = JsonToColor(jc["paint_color"], oc.paint_color);
    if (jc.contains("pearl_color")) oc.pearl_color = JsonToColor(jc["pearl_color"], oc.pearl_color);
    oc.paint_finish = static_cast<PaintFinish>(std::clamp(jc.value("paint_finish", 1), 0, 3));
    oc.window_tint = std::clamp(jc.value("window_tint", 0.35f), 0.10f, 0.92f);
    oc.neon_enabled = jc.value("neon_enabled", false);
    if (jc.contains("neon_color")) oc.neon_color = JsonToColor(jc["neon_color"], oc.neon_color);

    // Before V1.4.8 the outlets of the side started from the front wing: those that were moved stay where the player left them
    if (!jc.contains("side_pipes")) {
        const auto keep = [&](int style, int preset, float& dx, float& dy) {
            if (!ExhaustPlace::OnSkirt(style) || (dx == 0.0f && dy == 0.0f)) return;
            const auto kit = cdef->visual.kits.find(preset);
            const CarAnchors& an = kit != cdef->visual.kits.end() ? kit->second : cdef->visual.anchors;
            const ExhaustPlace was = ExhaustPlace::OnWing(cdef->visual, an), now = ExhaustPlace::Of(cdef->visual, an, style);
            dx += (was.x - now.x) * cdef->visual.length_m;
            dy += (was.y - now.y) * cdef->visual.height_m;
        };
        keep(oc.exhaust_visual_style, oc.bodykit_preset, oc.exhaust_dx, oc.exhaust_dy);
        for (VisualLook& lk : oc.looks) keep(lk.exhaust_visual_style, lk.bodykit_preset, lk.exhaust_dx, lk.exhaust_dy);
    }
    // Up to V1.4.8 the spoilers were drawn at an angle and had to be moved about to look right: the new ones start in their place
    if (!jc.contains("spoilers")) {
        const auto home = [](float& dx, float& dy, float& scale, float& rot) {
            dx = dy = rot = 0.0f;
            scale = 1.0f;
        };
        home(oc.spoiler_dx, oc.spoiler_dy, oc.spoiler_scale, oc.spoiler_rot);
        for (VisualLook& lk : oc.looks) home(lk.spoiler_dx, lk.spoiler_dy, lk.spoiler_scale, lk.spoiler_rot);
    }

    if (const auto jv = jc.find("vinyls"); jv != jc.end() && jv->is_array()) oc.vinyls = JsonToVinyls(*jv);

    if (jc.contains("tuning")) {
        const auto& jt = jc["tuning"];
        // Saves made before the real gearboxes keep the car but start from its corrected ratios
        if (has_gearbox && jt.contains("gear_ratios") && jt["gear_ratios"].is_array() && !jt["gear_ratios"].empty()) {
            oc.tuning.gear_ratios.clear();
            for (const auto& gr : jt["gear_ratios"]) {
                oc.tuning.gear_ratios.push_back(gr.get<float>());
            }
        }
        if (has_gearbox) oc.tuning.final_drive = jt.value("final_drive", oc.tuning.final_drive);
        oc.tuning.ride_height_offset_mm = jt.value("ride_height_offset_mm", 0.0f);
        oc.tuning.suspension_stiffness = jt.value("suspension_stiffness", 0.55f);
        oc.tuning.tire_pressure_psi = jt.value("tire_pressure_psi", 28.0f);
        oc.tuning.boost_target_bar = jt.value("boost_target_bar", oc.tuning.boost_target_bar);
        oc.tuning.launch_control_rpm = jt.value("launch_control_rpm", oc.tuning.launch_control_rpm);
        CarTuning& t = oc.tuning;
        t.stall_rpm = jt.value("stall_rpm", t.stall_rpm);
        t.vtec_rpm = jt.value("vtec_rpm", t.vtec_rpm);
        t.ignition_deg = std::clamp(jt.value("ignition_deg", 0.0f), -10.0f, 10.0f);
        t.lambda = std::clamp(jt.value("lambda", 0.84f), 0.70f, 1.05f);
        t.antilag = std::clamp(jt.value("antilag", 0), 0, 2);
        t.bov_style = std::clamp(jt.value("bov_style", 0), 0, 2);
        t.damper_front = jt.value("damper_front", t.damper_front);
        t.damper_rear = jt.value("damper_rear", t.damper_rear);
        t.diff_lock = jt.value("diff_lock", t.diff_lock);
        t.wheelie_bar = jt.value("wheelie_bar", t.wheelie_bar);
        t.weight_balance = std::clamp(jt.value("weight_balance", 0), 0, 5);
        if (jt.contains("fuel_id")) {
            t.fuel_id = jt["fuel_id"].get<std::string>();
            if (db.FindFuel(t.fuel_id) == nullptr) t.fuel_id = "gas98";
        } else if (db.KnockExcess(oc, t.boost_target_bar, false) > 0.0f) {
            // From before there was a choice of fuel: start with one that suits the pressure this car had
            t.fuel_id = "race";
        }
        oc.tuning.shift_light_custom = jt.value("shift_light_custom", false);
        oc.tuning.shift_yellow_rpm = jt.value("shift_yellow_rpm", oc.tuning.shift_yellow_rpm);
        oc.tuning.shift_green_rpm = jt.value("shift_green_rpm", oc.tuning.shift_green_rpm);
        oc.tuning.shift_red_rpm = jt.value("shift_red_rpm", oc.tuning.shift_red_rpm);
    }

    if (jc.contains("unlocked_items") && jc["unlocked_items"].is_array()) {
        for (const auto& ui : jc["unlocked_items"]) {
            std::string key = ui.get<std::string>();
            // Engine parts used to belong to the car; now they belong to the engine that is fitted
            const MechPartDef* mp = db.FindMechPart(key);
            const bool engine_part = db.FindForcedInduction(key) != nullptr ||
                                     (mp != nullptr && (mp->category == "intake" || mp->category == "exhaust" || mp->category == "camshaft" ||
                                                        mp->category == "internals" || mp->category == "ecu"));
            if (engine_part) key = OwnedCar::EnginePartKey(oc.engine_id, key);
            if (key.rfind("bodykit_", 0) == 0) key = "bodykit_" + std::to_string(db.BodyKitOn(*cdef, std::atoi(key.c_str() + 8)));
            oc.unlocked_items.insert(key);
        }
    }
    if (jc.contains("engine_kits") && jc["engine_kits"].is_object()) {
        for (const auto& [engine, jk] : jc["engine_kits"].items()) {
            if (db.FindEngine(engine) == nullptr) continue;
            EngineKit k;
            k.fi_id = jk.value("fi_id", k.fi_id);
            for (const MechSlot& m : kMechSlots) {
                if (m.kit != nullptr) k.*m.kit = jk.value(m.key, k.*m.kit);
            }
            oc.engine_kits[engine] = k;
        }
    }

    oc.wins = jc.value("wins", 0);
    oc.losses = jc.value("losses", 0);
    oc.best_quarter_sec = jc.value("best_quarter_sec", 0.0f);
    oc.best_half_sec = jc.value("best_half_sec", 0.0f);
    oc.best_mile_sec = jc.value("best_mile_sec", 0.0f);
    oc.best_two_mile_sec = jc.value("best_two_mile_sec", 0.0f);
    oc.best_0_100_sec = jc.value("best_0_100_sec", 0.0f);
    oc.best_trap_kmh = jc.value("best_trap_kmh", 0.0f);
    oc.mastery_sub_et = jc.value("mastery_sub_et", false);
    oc.mastery_speed = jc.value("mastery_speed", false);
    oc.mastery_giant_killer = jc.value("mastery_giant_killer", false);
    return true;
}

nlohmann::json CarToJson(const OwnedCar& oc) {
    nlohmann::json jc;
    jc["uid"] = oc.uid;
    jc["car_id"] = oc.car_id;
    if (!oc.nickname.empty()) jc["nickname"] = oc.nickname;
    jc["engine_id"] = oc.engine_id;
    for (const MechSlot& m : kMechSlots) jc[m.key] = oc.*m.car;
    jc["fi_id"] = oc.fi_id;
    jc["nos_id"] = oc.nos_id;
    jc["nos_bottles"] = oc.nos_bottles;
    jc["gearbox_id"] = oc.gearbox_id;
    jc["drive"] = oc.drive;

    jc["bodykit_preset"] = oc.bodykit_preset;
    jc["front_bumper_style"] = oc.front_bumper_style;
    if (oc.front_dx != 0.0f) jc["front_dx"] = oc.front_dx;
    if (oc.front_dy != 0.0f) jc["front_dy"] = oc.front_dy;
    if (oc.front_scale != 1.0f) jc["front_scale"] = oc.front_scale;
    jc["rear_bumper_style"] = oc.rear_bumper_style;
    if (oc.rear_dx != 0.0f) jc["rear_dx"] = oc.rear_dx;
    if (oc.rear_dy != 0.0f) jc["rear_dy"] = oc.rear_dy;
    if (oc.rear_scale != 1.0f) jc["rear_scale"] = oc.rear_scale;
    jc["side_skirt_style"] = oc.side_skirt_style;
    if (oc.skirt_dx != 0.0f) jc["skirt_dx"] = oc.skirt_dx;
    if (oc.skirt_dy != 0.0f) jc["skirt_dy"] = oc.skirt_dy;
    if (oc.skirt_scale != 1.0f) jc["skirt_scale"] = oc.skirt_scale;
    jc["hood_style"] = oc.hood_style;
    jc["spoiler_style"] = oc.spoiler_style;
    if (oc.spoiler_dx != 0.0f) jc["spoiler_dx"] = oc.spoiler_dx;
    if (oc.spoiler_dy != 0.0f) jc["spoiler_dy"] = oc.spoiler_dy;
    if (oc.spoiler_scale != 1.0f) jc["spoiler_scale"] = oc.spoiler_scale;
    if (oc.spoiler_rot != 0.0f) jc["spoiler_rot"] = oc.spoiler_rot;
    jc["headlights_style"] = oc.headlights_style;
    jc["taillights_style"] = oc.taillights_style;
    jc["rims_style"] = oc.rims_style;
    jc["exhaust_visual_style"] = oc.exhaust_visual_style;
    if (oc.exhaust_dx != 0.0f) jc["exhaust_dx"] = oc.exhaust_dx;
    jc["side_pipes"] = "skirt";  // where the outlets of the side start from
    jc["spoilers"] = "side";     // drawn from the side, like the cars
    if (oc.exhaust_dy != 0.0f) jc["exhaust_dy"] = oc.exhaust_dy;
    if (oc.exhaust_scale != 1.0f) jc["exhaust_scale"] = oc.exhaust_scale;
    if (oc.exhaust_rot != 0.0f) jc["exhaust_rot"] = oc.exhaust_rot;
    if (oc.spoiler_paint != 0) jc["spoiler_paint"] = oc.spoiler_paint;
    if (oc.front_paint != 0) jc["front_paint"] = oc.front_paint;
    if (oc.rear_paint != 0) jc["rear_paint"] = oc.rear_paint;
    if (oc.skirt_paint != 0) jc["skirt_paint"] = oc.skirt_paint;
    if (oc.exhaust_paint != 0) jc["exhaust_paint"] = oc.exhaust_paint;
    if (oc.aero_behind_mask != 0) jc["aero_behind_mask"] = oc.aero_behind_mask;
    if (oc.headlight_color != 0) jc["headlight_color"] = oc.headlight_color;
    if (oc.caliper_style != 0) jc["caliper_style"] = oc.caliper_style;
    if (oc.neon_mode != 0) jc["neon_mode"] = oc.neon_mode;
    if (oc.flame_style != 0) jc["flame_style"] = oc.flame_style;
    if (oc.drop_mm > 0.0f) jc["drop_mm"] = oc.drop_mm;
    if (!oc.aero_masks.empty()) jc["aero_masks"] = AeroMasksToJson(oc.aero_masks);
    if (std::any_of(oc.looks.begin(), oc.looks.end(), [](const VisualLook& lk) { return lk.saved; })) {
        nlohmann::json jlk = nlohmann::json::array();
        for (const auto& lk : oc.looks) jlk.push_back(LookToJson(lk));
        jc["looks"] = jlk;
    }
    jc["interior_style"] = oc.interior_style;

    jc["rim_size_inch"] = oc.rim_size_inch;
    jc["tire_profile"] = oc.tire_profile;
    jc["tire_style"] = oc.tire_style;
    jc["rim_painted"] = oc.rim_painted;
    jc["rim_color"] = ColorToJson(oc.rim_color);
    jc["paint_color"] = ColorToJson(oc.paint_color);
    jc["pearl_color"] = ColorToJson(oc.pearl_color);
    jc["paint_finish"] = static_cast<int>(oc.paint_finish);
    jc["window_tint"] = oc.window_tint;
    jc["neon_enabled"] = oc.neon_enabled;
    jc["neon_color"] = ColorToJson(oc.neon_color);

    jc["vinyls"] = VinylsToJson(oc.vinyls);

    nlohmann::json jt;
    jt["gear_ratios"] = oc.tuning.gear_ratios;
    jt["final_drive"] = oc.tuning.final_drive;
    jt["ride_height_offset_mm"] = oc.tuning.ride_height_offset_mm;
    jt["suspension_stiffness"] = oc.tuning.suspension_stiffness;
    jt["tire_pressure_psi"] = oc.tuning.tire_pressure_psi;
    jt["boost_target_bar"] = oc.tuning.boost_target_bar;
    jt["launch_control_rpm"] = oc.tuning.launch_control_rpm;
    jt["stall_rpm"] = oc.tuning.stall_rpm;
    jt["vtec_rpm"] = oc.tuning.vtec_rpm;
    jt["fuel_id"] = oc.tuning.fuel_id;
    jt["ignition_deg"] = oc.tuning.ignition_deg;
    jt["lambda"] = oc.tuning.lambda;
    jt["antilag"] = oc.tuning.antilag;
    if (oc.tuning.bov_style != 0) jt["bov_style"] = oc.tuning.bov_style;
    jt["damper_front"] = oc.tuning.damper_front;
    jt["damper_rear"] = oc.tuning.damper_rear;
    jt["diff_lock"] = oc.tuning.diff_lock;
    jt["wheelie_bar"] = oc.tuning.wheelie_bar;
    if (oc.tuning.weight_balance != 0) jt["weight_balance"] = oc.tuning.weight_balance;
    jt["shift_light_custom"] = oc.tuning.shift_light_custom;
    jt["shift_yellow_rpm"] = oc.tuning.shift_yellow_rpm;
    jt["shift_green_rpm"] = oc.tuning.shift_green_rpm;
    jt["shift_red_rpm"] = oc.tuning.shift_red_rpm;
    jc["tuning"] = jt;

    jc["unlocked_items"] = nlohmann::json::array();
    for (const auto& ui : oc.unlocked_items) {
        jc["unlocked_items"].push_back(ui);
    }

    jc["engine_kits"] = nlohmann::json::object();
    for (const auto& [engine, k] : oc.engine_kits) {
        nlohmann::json& jk = jc["engine_kits"][engine];
        jk["fi_id"] = k.fi_id;
        for (const MechSlot& m : kMechSlots) {
            if (m.kit != nullptr) jk[m.key] = k.*m.kit;
        }
    }

    jc["wins"] = oc.wins;
    jc["losses"] = oc.losses;
    jc["best_quarter_sec"] = oc.best_quarter_sec;
    jc["best_half_sec"] = oc.best_half_sec;
    jc["best_mile_sec"] = oc.best_mile_sec;
    if (oc.best_two_mile_sec > 0.0f) jc["best_two_mile_sec"] = oc.best_two_mile_sec;
    if (oc.best_0_100_sec > 0.0f) jc["best_0_100_sec"] = oc.best_0_100_sec;
    jc["best_trap_kmh"] = oc.best_trap_kmh;
    if (oc.mastery_sub_et) jc["mastery_sub_et"] = true;
    if (oc.mastery_speed) jc["mastery_speed"] = true;
    if (oc.mastery_giant_killer) jc["mastery_giant_killer"] = true;
    return jc;
}

}  // namespace

namespace {

// Android keeps these in the private folder of the app, reached through raylib
bool ReadText(const std::string& path, std::string& out) {
#ifdef __ANDROID__
    char* text = LoadFileText(path.c_str());
    if (text == nullptr) return false;
    out = text;
    UnloadFileText(text);
    return true;
#else
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
#endif
}

bool WriteText(const std::string& path, std::string text) {
#ifdef __ANDROID__
    return SaveFileText(path.c_str(), text.data());
#else
    const std::filesystem::path fs_path(path);
    if (fs_path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(fs_path.parent_path(), ec);
    }
    std::ofstream f(path, std::ios::trunc | std::ios::binary);
    if (!f.is_open()) return false;
    f << text;
    return static_cast<bool>(f);
#endif
}

std::string InSaveFolder(const std::string& name) {
#ifdef __SWITCH__
    return "sdmc:/switch/drag_racing/" + name;
#else
    return name;
#endif
}

}  // namespace

std::string SaveManager::SlotPath(int slot) { return InSaveFolder(slot == 0 ? std::string("save.json") : "save_" + std::to_string(slot + 1) + ".json"); }

std::string SaveManager::GhostPath(int slot) { return InSaveFolder("fantasmas_" + std::to_string(slot + 1) + ".json"); }

std::vector<GhostRun> SaveManager::LoadGhosts(const GameDatabase& db) const {
    std::vector<GhostRun> out;
    std::string text;
    if (!ReadText(GhostPath(slot_), text) || text.empty()) return out;
    try {
        for (const auto& jg : nlohmann::json::parse(text)) {
            GhostRun g;
            if (!CarFromJson(db, jg.at("car"), jg.at("uid").get<int>(), g.car)) continue;
            g.car.uid = jg.at("uid").get<int>();
            g.distance_m = jg.at("distance").get<float>();
            g.et_sec = jg.at("et").get<float>();
            if (const auto at = jg.find("track"); at != jg.end()) {
                RaceConditions& c = g.conditions;
                c.place = at->at("place").get<std::string>();
                c.where = at->at("where").get<std::string>();
                c.scene = at->at("scene").get<std::string>();
                c.weather = static_cast<Weather>(std::clamp(at->at("weather").get<int>(), 0, 4));
                c.hour = static_cast<Hour>(std::clamp(at->at("hour").get<int>(), 0, 2));
                c.air_c = at->at("air_c").get<float>();
                c.altitude_m = at->at("altitude_m").get<float>();
                c.track_c = at->at("track_c").get<float>();
                c.prep = at->at("prep").get<float>();
            }
            for (const auto& v : jg.at("cm")) g.position_m.push_back(static_cast<float>(v.get<int>()) * 0.01f);
            for (const auto& v : jg.at("pitch")) g.pitch_deg.push_back(static_cast<float>(v.get<int>()) * 0.1f);
            if (g.position_m.size() >= 10 && g.pitch_deg.size() == g.position_m.size()) out.push_back(std::move(g));
        }
    } catch (...) {
        out.clear();   // a broken file only costs the ghosts
    }
    return out;
}

bool SaveManager::SaveGhosts(const std::vector<GhostRun>& ghosts) const {
    if (paused_) return true;
    nlohmann::json j = nlohmann::json::array();
    for (const GhostRun& g : ghosts) {
        nlohmann::json cm = nlohmann::json::array();
        nlohmann::json pitch = nlohmann::json::array();
        for (float v : g.position_m) cm.push_back(static_cast<int>(std::lround(v * 100.0f)));
        for (float v : g.pitch_deg) pitch.push_back(static_cast<int>(std::lround(v * 10.0f)));
        j.push_back({{"uid", g.car.uid}, {"distance", g.distance_m}, {"et", g.et_sec}, {"car", CarToJson(g.car)}, {"cm", std::move(cm)}, {"pitch", std::move(pitch)}});
        const RaceConditions& c = g.conditions;
        if (!c.place.empty()) {
            j.back()["track"] = {{"place", c.place}, {"where", c.where}, {"scene", c.scene}, {"weather", static_cast<int>(c.weather)}, {"hour", static_cast<int>(c.hour)},
                                 {"air_c", c.air_c}, {"altitude_m", c.altitude_m}, {"track_c", c.track_c}, {"prep", c.prep}};
        }
    }
    return WriteText(GhostPath(slot_), j.dump());
}

void SaveManager::SelectSlot(int slot) {
    slot_ = std::clamp(slot, 0, kSlots - 1);
    WriteText(InSaveFolder("slot.txt"), std::to_string(slot_));
}

bool SaveManager::HasGame(int slot) const {
    std::string text;
    return ReadText(SlotPath(slot), text) && text.size() > 2;
}

void SaveManager::DeleteSlot(int slot) const {
    std::string ghosts;
    if (ReadText(GhostPath(slot), ghosts)) WriteText(GhostPath(slot), "");
#ifdef __ANDROID__
    WriteText(SlotPath(slot), "");
#else
    std::error_code ec;
    std::filesystem::remove(SlotPath(slot), ec);
#endif
}

bool SaveManager::LoadOrInitialize(const GameDatabase& db, PlayerSaveData& out_save) {
    std::string text;
    if (ReadText(InSaveFolder("slot.txt"), text) && !text.empty() && text[0] >= '0' && text[0] < '0' + kSlots) slot_ = text[0] - '0';
    if (LoadSlot(db, slot_, out_save)) return true;
    if (HasGame(slot_) && ReadText(SlotPath(slot_), text)) WriteText(SlotPath(slot_) + ".danificado", text);  // unreadable: keep a copy before starting again
    ResetToNewGame(out_save);
    Save(out_save);
    return false;
}

void SaveManager::ResetToNewGame(PlayerSaveData& out_save) const {
    out_save = PlayerSaveData{};
    out_save.money = 0;
    out_save.next_uid = 1;
    out_save.choosing_starter = true;
}

void SaveManager::StartNewGame(const GameDatabase& db, const StarterDef& starter, PlayerSaveData& out_save) const {
    const CarDef* def = db.FindCar(starter.car_id);
    if (def == nullptr) return;
    // How the player likes the screen is not part of a career
    const HudStyle hud = out_save.hud_style;
    const int theme = out_save.garage_theme;
    const GameSettings settings = out_save.settings;
    out_save = PlayerSaveData{};
    out_save.hud_style = hud;
    out_save.garage_theme = theme;
    out_save.settings = settings;
    out_save.money = starter.money;
    out_save.next_uid = 2;
    out_save.active_car_uid = 1;
    out_save.garage.push_back(db.CreateStockOwnedCar(*def, 1));
    SaveGhosts({});
}

void SaveManager::EnsurePlayableState(const GameDatabase& db, PlayerSaveData& save_data) const {
    if (save_data.choosing_starter) return;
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

bool SaveManager::LoadSlot(const GameDatabase& db, int slot, PlayerSaveData& out_save) const {
    std::string text;
    return ReadText(SlotPath(slot), text) && ReadGame(db, text, out_save);
}

std::string SaveManager::CopyPath(int slot) { return InSaveFolder("copia_" + std::to_string(slot + 1) + ".json"); }

std::string SaveManager::CarText(const OwnedCar& car) { return CarToJson(car).dump(); }

bool SaveManager::ReadCarText(const GameDatabase& db, const std::string& text, OwnedCar& out) {
    // It comes from another device: whatever is wrong with it stays outside
    try {
        const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
        return j.is_object() && CarFromJson(db, j, 0, out);
    } catch (const nlohmann::json::exception&) {
        return false;
    }
}

std::string SaveManager::Pack(int slot) const {
    std::string game, ghosts;
    if (!ReadText(SlotPath(slot), game)) return std::string();
    ReadText(GhostPath(slot), ghosts);
    return nlohmann::json{{"game", game}, {"ghosts", ghosts}}.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

bool SaveManager::ReadPack(const GameDatabase& db, const std::string& pack, PlayerSaveData& out_save) const {
    const nlohmann::json j = nlohmann::json::parse(pack, nullptr, false);
    return j.is_object() && j.contains("game") && j["game"].is_string() && ReadGame(db, j["game"].get<std::string>(), out_save);
}

bool SaveManager::Replace(const GameDatabase& db, const std::string& pack, PlayerSaveData& current) const {
    PlayerSaveData arrived;
    if (!ReadPack(db, pack, arrived)) return false;
    if (!current.choosing_starter && (!Save(current) || !WriteText(CopyPath(slot_), Pack(slot_)))) return false;  // without a copy nothing is replaced
    arrived.hud_style = current.hud_style;
    arrived.garage_theme = current.garage_theme;
    arrived.settings = current.settings;
    EnsurePlayableState(db, arrived);
    const nlohmann::json j = nlohmann::json::parse(pack);
    if (!Save(arrived)) return false;
    WriteText(GhostPath(slot_), j.contains("ghosts") && j["ghosts"].is_string() ? j["ghosts"].get<std::string>() : std::string());
    current = std::move(arrived);
    return true;
}

bool SaveManager::HasCopy(int slot) const {
    std::string text;
    return ReadText(CopyPath(slot), text) && text.size() > 2;
}

bool SaveManager::SwapWithCopy(const GameDatabase& db, PlayerSaveData& current) const {
    std::string text;
    return ReadText(CopyPath(slot_), text) && Replace(db, text, current);
}

bool SaveManager::ReadGame(const GameDatabase& db, const std::string& text, PlayerSaveData& out_save) const {
    if (text.empty()) return false;
    try {
        const nlohmann::json j = nlohmann::json::parse(text);

        PlayerSaveData loaded;
        loaded.money = j.value("money", int64_t(18500));
        loaded.played_at = j.value("played_at", int64_t(0));
        loaded.active_car_uid = j.value("active_car_uid", 1);
        loaded.next_uid = j.value("next_uid", 2);
        if (j.contains("career_tier") && j["career_tier"].is_object()) {
            for (const auto& [id, tier] : j["career_tier"].items()) loaded.career_tier[id] = std::max(1, tier.get<int>());
        } else if (!db.Careers().empty()) {
            // Saves from before the three careers: six long tiers became ten shorter ones
            static constexpr int kNewTier[7] = {1, 1, 4, 6, 7, 8, 9};
            loaded.career_tier[db.Careers().front().id] = kNewTier[std::clamp(j.value("unlocked_tier", 1), 1, 6)];
        }
        loaded.total_wins = j.value("total_wins", 0);
        loaded.total_losses = j.value("total_losses", 0);
        loaded.pinkslips_won = j.value("pinkslips_won", 0);
        loaded.pinkslips_lost = j.value("pinkslips_lost", 0);
        loaded.traction_help = j.value("traction_help", false);
        loaded.garage_theme = std::clamp(j.value("garage_theme", 0), 0, 3);
        loaded.last_career = j.value("last_career", loaded.last_career);
        if (const auto js = j.find("settings"); js != j.end() && js->is_object()) {
            GameSettings& s = loaded.settings;
            s.pilot = js->value("pilot", s.pilot).substr(0, 12);
            s.language = js->value("language", s.language);
            if (const auto jl = js->find("sound"); jl != js->end() && jl->is_object()) {
                for (const auto& [key, level] : kSoundKeys) s.sound.*level = std::clamp(jl->value(key, 1.0f), 0.0f, SoundLevels::kMost);
                s.sound.gear_whine = jl->value("gear_whine", true);
            } else if (!js->value("music", true)) {
                s.sound.music = 0.0f;  // it used to be a switch
            }
            s.vibration = js->value("vibration", s.vibration);
            s.chutes = js->value("chutes", s.chutes);
            s.manual_staging = js->value("manual_staging", s.manual_staging);
            s.versus_kid = {js->value("kid_1", s.versus_kid[0]), js->value("kid_2", s.versus_kid[1])};
            if (const auto jt = js->find("touch"); jt != js->end() && jt->is_array() && jt->size() == s.touch.size()) {
                for (size_t i = 0; i < s.touch.size(); ++i) {
                    s.touch[i] = TouchSpot{jt->at(i).value("dx", 0.0f), jt->at(i).value("dy", 0.0f), std::clamp(jt->at(i).value("scale", 1.0f), 0.6f, 1.6f)};
                }
            }
        }
        if (const auto js = j.find("counters"); js != j.end() && js->is_object()) {
            for (const auto& [name, count] : js->items()) loaded.counters[name] = count.get<int>();
        }
        if (const auto js = j.find("trophies"); js != j.end() && js->is_array()) {
            for (const auto& id : *js) loaded.trophies.insert(id.get<std::string>());
        }
        if (const auto js = j.find("market_bought"); js != j.end() && js->is_array()) {
            for (const auto& id : *js) loaded.market_bought.insert(id.get<std::string>());
        }
        if (const auto js = j.find("records"); js != j.end() && js->is_object()) {
            for (const auto& [key, r] : js->items()) loaded.records[key] = ClassRecord{r.value("et", 0.0f), r.value("kmh", 0.0f), r.value("car", std::string())};
        }
        loaded.daily_done = j.value("daily_done", 0);
        loaded.bracket_round = std::max(0, j.value("bracket_round", 0));
        loaded.koth_best_streak = std::max(0, j.value("koth_best_streak", 0));
        loaded.koth_streak = std::max(0, j.value("koth_streak", 0));
        loaded.koth_pot = std::max(0, j.value("koth_pot", 0));
        loaded.nemesis_rival_id = j.value("nemesis_rival_id", std::string());
        if (const auto jrl = j.find("rival_losses"); jrl != j.end() && jrl->is_object()) {
            for (const auto& [rid, cnt] : jrl->items()) loaded.rival_losses[rid] = std::max(0, cnt.get<int>());
        }
        loaded.online_respect = std::max(0, j.value("online_respect", 0));
        if (const auto jh = j.find("hud"); jh != j.end() && jh->is_object()) {
            HudSettings& h = loaded.settings.hud;
            loaded.hud_style = static_cast<HudStyle>(std::clamp(jh->value("style", 0), 0, kHudStyles - 1));
            h.light_style = static_cast<LightStyle>(std::clamp(jh->value("light_style", 0), 0, kLightStyles - 1));
            h.shown = static_cast<LightsShown>(std::clamp(jh->value("lights_shown", 0), 0, 2));
            h.light_colors = std::max(0, jh->value("light_colors", 0));
            h.cam_color = std::max(0, jh->value("cam_color", 0));
            auto spot = [&](const char* name, HudSpot& to) {
                const auto it = jh->find(name);
                if (it == jh->end() || !it->is_object()) return;
                to = HudSpot{it->value("moved", false), it->value("x", 0.0f), it->value("y", 0.0f), std::clamp(it->value("scale", 1.0f), kHudMinScale, kHudMaxScale)};
            };
            spot("gauge", h.gauge);
            spot("lights", h.lights);
            spot("cam", h.cam);
            if (const auto jc = jh->find("colors"); jc != jh->end() && jc->is_array()) {
                for (size_t i = 0; i < std::min(jc->size(), h.colors.size()); ++i) {
                    const std::array<int, 3> c = jc->at(i).get<std::array<int, 3>>();
                    h.colors[i] = HudColors{std::max(0, c[0]), std::max(0, c[1]), std::max(0, c[2])};
                }
            }
        } else if (j.value("hud_style", 0) == 11) {
            loaded.hud_style = HudStyle::EIGHTIES;  // the only gauge of the old versions that is still here
        }

        if (const auto jl = j.find("liveries"); jl != j.end() && jl->is_array()) {
            for (const auto& l : *jl) loaded.liveries.insert(l.get<std::string>());
        }
        if (const auto jl = j.find("own_liveries"); jl != j.end() && jl->is_array()) {
            for (const auto& jp : *jl) {
                LiveryDef l;
                l.id = "own";
                l.name = jp.value("name", std::string("Pintura"));
                l.free = true;
                if (jp.contains("color")) l.paint = JsonToColor(jp["color"]);
                if (jp.contains("pearl")) l.pearl = JsonToColor(jp["pearl"]);
                l.finish = static_cast<PaintFinish>(std::clamp(jp.value("finish", 1), 0, 3));
                if (jp.contains("vinyls") && jp["vinyls"].is_array()) l.layers = JsonToVinyls(jp["vinyls"]);
                loaded.own_liveries.push_back(std::move(l));
            }
        }
        if (j.contains("defeated_rivals") && j["defeated_rivals"].is_array()) {
            for (const auto& r : j["defeated_rivals"]) {
                loaded.defeated_rivals.insert(r.get<std::string>());
            }
        }

        if (j.contains("garage") && j["garage"].is_array()) {
            for (const auto& jc : j["garage"]) {
                OwnedCar oc;
                if (!CarFromJson(db, jc, loaded.next_uid++, oc)) continue;
                loaded.next_uid = std::max(loaded.next_uid, oc.uid + 1);
                loaded.garage.push_back(std::move(oc));
            }
        }

        if (const auto js = j.find("workshop"); js != j.end() && js->is_array()) {
            for (const auto& jw : *js) {
                WorkshopCar w;
                if (!jw.contains("car") || !CarFromJson(db, jw["car"], loaded.next_uid++, w.car)) continue;
                loaded.next_uid = std::max(loaded.next_uid, w.car.uid + 1);
                for (const auto& f : jw.at("faults")) w.faults.push_back(f.get<std::string>());
                w.races_total = std::max(1, jw.value("total", 1));
                w.races_left = std::clamp(jw.value("left", 0), 0, w.races_total);
                loaded.workshop.push_back(std::move(w));
            }
        }

        if (j.contains("setups") && j["setups"].is_array()) {
            for (const auto& js : j["setups"]) {
                SavedSetup setup;
                setup.name = js.value("name", "Setup");
                if (js.contains("car") && CarFromJson(db, js["car"], 0, setup.car)) loaded.setups.push_back(std::move(setup));
            }
        }

        loaded.choosing_starter = j.value("choosing_starter", false);
        EnsurePlayableState(db, loaded);
        out_save = std::move(loaded);
        return true;
    } catch (...) {
        return false;
    }
}

bool SaveManager::Save(const PlayerSaveData& save_data) const {
    if (paused_) return true;
    try {
        nlohmann::json j;
        j["money"] = save_data.money;
        j["played_at"] = save_data.played_at;
        j["active_car_uid"] = save_data.active_car_uid;
        j["next_uid"] = save_data.next_uid;
        j["career_tier"] = save_data.career_tier;
        j["total_wins"] = save_data.total_wins;
        j["total_losses"] = save_data.total_losses;
        j["pinkslips_won"] = save_data.pinkslips_won;
        j["pinkslips_lost"] = save_data.pinkslips_lost;
        j["choosing_starter"] = save_data.choosing_starter;
        j["traction_help"] = save_data.traction_help;
        if (save_data.garage_theme != 0) j["garage_theme"] = save_data.garage_theme;
        j["last_career"] = save_data.last_career;
        const GameSettings& s = save_data.settings;
        j["settings"] = {{"pilot", s.pilot}, {"language", s.language}, {"vibration", s.vibration}, {"chutes", s.chutes}, {"manual_staging", s.manual_staging}, {"kid_1", s.versus_kid[0]}, {"kid_2", s.versus_kid[1]}, {"touch", nlohmann::json::array()}};
        for (const auto& [key, level] : kSoundKeys) j["settings"]["sound"][key] = s.sound.*level;
        j["settings"]["sound"]["gear_whine"] = s.sound.gear_whine;
        for (const TouchSpot& t : s.touch) j["settings"]["touch"].push_back({{"dx", t.dx}, {"dy", t.dy}, {"scale", t.scale}});
        j["counters"] = save_data.counters;
        j["trophies"] = save_data.trophies;
        j["market_bought"] = save_data.market_bought;
        j["records"] = nlohmann::json::object();
        for (const auto& [key, r] : save_data.records) j["records"][key] = {{"et", r.et_sec}, {"kmh", r.speed_kmh}, {"car", r.car}};
        j["daily_done"] = save_data.daily_done;
        j["bracket_round"] = save_data.bracket_round;
        if (save_data.koth_best_streak > 0) j["koth_best_streak"] = save_data.koth_best_streak;
        if (save_data.koth_streak > 0) j["koth_streak"] = save_data.koth_streak;
        if (save_data.koth_pot > 0) j["koth_pot"] = save_data.koth_pot;
        if (!save_data.nemesis_rival_id.empty()) j["nemesis_rival_id"] = save_data.nemesis_rival_id;
        if (!save_data.rival_losses.empty()) j["rival_losses"] = save_data.rival_losses;
        if (save_data.online_respect > 0) j["online_respect"] = save_data.online_respect;
        const HudSettings& h = save_data.settings.hud;
        auto spot = [](const HudSpot& p) { return nlohmann::json{{"moved", p.moved}, {"x", p.x}, {"y", p.y}, {"scale", p.scale}}; };
        j["hud"] = {{"style", static_cast<int>(save_data.hud_style)}, {"light_style", static_cast<int>(h.light_style)}, {"lights_shown", static_cast<int>(h.shown)}, {"light_colors", h.light_colors}, {"cam_color", h.cam_color},
                    {"gauge", spot(h.gauge)}, {"lights", spot(h.lights)}, {"cam", spot(h.cam)}, {"colors", nlohmann::json::array()}};
        for (const HudColors& c : h.colors) j["hud"]["colors"].push_back({c.ink, c.accent, c.face});
        j["liveries"] = save_data.liveries;
        j["own_liveries"] = nlohmann::json::array();
        for (const LiveryDef& l : save_data.own_liveries) {
            j["own_liveries"].push_back({{"name", l.name}, {"color", ColorToJson(l.paint)}, {"pearl", ColorToJson(l.pearl)}, {"finish", static_cast<int>(l.finish)}, {"vinyls", VinylsToJson(l.layers)}});
        }
        j["defeated_rivals"] = nlohmann::json::array();
        for (const auto& r : save_data.defeated_rivals) {
            j["defeated_rivals"].push_back(r);
        }

        j["garage"] = nlohmann::json::array();
        for (const auto& oc : save_data.garage) {
            j["garage"].push_back(CarToJson(oc));
        }

        j["workshop"] = nlohmann::json::array();
        for (const WorkshopCar& w : save_data.workshop) j["workshop"].push_back({{"car", CarToJson(w.car)}, {"faults", w.faults}, {"left", w.races_left}, {"total", w.races_total}});

        j["setups"] = nlohmann::json::array();
        for (const auto& setup : save_data.setups) j["setups"].push_back({{"name", setup.name}, {"car", CarToJson(setup.car)}});
        return WriteText(SlotPath(slot_), j.dump(2));
    } catch (...) {
        return false;
    }
}

}  // namespace drag
