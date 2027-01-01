#include "vehicle_setup.h"

#include <algorithm>
#include <cmath>

namespace drag {

ShiftLights ShiftLights::Automatic(float best_shift_rpm, const ComputedCarStats& stats) {
    ShiftLights l;
    l.green = best_shift_rpm - stats.redline_rpm * 0.022f;  // a little early: that is the time a hand takes
    l.yellow = l.green - stats.redline_rpm * 0.085f;
    l.red = std::min(best_shift_rpm + stats.redline_rpm * 0.026f, stats.max_rpm - 40.0f);
    return l;
}

float VehicleSetup::TirePressureRef(const std::string& tires_id) {
    if (tires_id == "tires_s7") return 15.0f;
    if (tires_id == "tires_s6") return 16.0f;
    if (tires_id == "tires_s5") return 17.0f;
    if (tires_id == "tires_s4") return 18.0f;
    if (tires_id == "tires_s3") return 22.0f;
    if (tires_id == "tires_s2") return 26.0f;
    return 28.0f;
}

VehicleSetup VehicleSetup::Build(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats) {
    VehicleSetup s;
    const CarDef* def = db.FindCar(car.car_id);
    if (def == nullptr) return s;
    const ChassisDef& ch = def->chassis;

    s.drive = (car.Drive(*def) == "FWD") ? Drive::FWD : ((car.Drive(*def) == "AWD") ? Drive::AWD : Drive::RWD);
    s.mass = stats.total_weight_kg + 75.0f;
    s.tire_psi_ref = TirePressureRef(car.tires_id);
    s.wheel_r = std::max(0.22f, ch.TireRadius(car.rim_size_inch, car.tire_profile));
    const float per_wheel = 1.15f * std::pow(s.wheel_r / 0.32f, 3.0f) * (stats.tire_width_mm / 225.0f);
    s.wheel_inertia = per_wheel * (s.drive == Drive::AWD ? 4.0f : 2.0f) + 0.25f;
    s.front_share = EffectiveFrontPct(ch.front_weight_pct, stats.front_weight_shift, car.tuning.weight_balance) * 0.01f;
    // Engine layout & ballast height: mid/rear-engine silhouettes sit lower; ballast plates sit on the floorpan
    const bool mid_or_rear_engine = (ch.front_weight_pct <= 47.0f);
    const float cg_layout_mult = mid_or_rear_engine ? 0.94f : 1.0f;
    const float ballast_cg_drop = (car.tuning.weight_balance > 0) ? 0.012f : 0.0f;
    const float cg = std::max(0.28f, ch.height_m * 0.385f * cg_layout_mult + car.tuning.ride_height_offset_mm * 0.001f - ballast_cg_drop);
    s.cg_over_wb = cg / std::max(1.8f, ch.wheelbase_m);
    s.cda = def->drag_cd * stats.drag_mult * 0.82f * ch.width_m * ch.height_m;

    // Total aerodynamics: car body silhouette + engine layout + installed visual aero setup
    const float low_k = std::clamp(-car.tuning.ride_height_offset_mm / 45.0f, 0.0f, 1.0f);
    const float skirt_seal = (car.side_skirt_style > 0) ? (1.16f + 0.06f * std::clamp(car.skirt_scale, 0.7f, 1.4f)) : 1.0f;
    const float ground_eff = (1.0f + 0.28f * low_k) * skirt_seal;

    // Natural body-shape aero: low sleek mid/rear-engine bodies stay planted; tall boxy silhouettes get mild high-speed lift until aero parts are fitted
    const float sleek_k = std::clamp((1.44f - ch.height_m) / 0.30f, -0.8f, 1.0f) + std::clamp((0.34f - def->drag_cd) / 0.10f, -0.6f, 0.6f);
    float df_f = 0.05f * sleek_k + (mid_or_rear_engine ? 0.06f : -0.02f) + 0.04f * low_k;
    float df_r = 0.05f * sleek_k + (mid_or_rear_engine ? 0.07f : 0.0f) + 0.05f * low_k;
    if (car.bodykit_preset > 0) {
        // Widebody / aero kits channel air around the arches and underbody
        df_f += 0.14f;
        df_r += 0.18f;
    }
    if (car.front_bumper_style > 0) {
        const float sc = std::clamp(car.front_scale, 0.70f, 1.45f);
        df_f += 0.24f * sc;
    }
    if (car.rear_bumper_style > 0) {
        const float sc = std::clamp(car.rear_scale, 0.70f, 1.45f);
        df_r += 0.22f * sc;
    }
    if (car.spoiler_style > 0) {
        const float sc = std::clamp(car.spoiler_scale, 0.65f, 1.45f);
        const float tilt = 1.0f + std::clamp(car.spoiler_rot / 25.0f, -0.25f, 0.35f);
        df_r += 0.32f * sc * tilt;
        // Wings trade a tiny bit of drag for high-speed rear stability
        s.cda += 0.022f * sc * tilt;
    }
    // Lowered stance & side skirts slightly clean up underbody drag
    s.cda *= (1.0f - 0.035f * low_k - (car.side_skirt_style > 0 ? 0.015f : 0.0f));
    s.downforce_front_a = df_f * ground_eff;
    s.downforce_rear_a = df_r * ground_eff;

    const CarTuning& t = car.tuning;
    const int shocks = db.PartStage(car.suspension_id);
    const float front = shocks > 0 ? t.damper_front : 0.45f;
    const float rear = shocks > 0 ? t.damper_rear : 0.55f;
    const float stiff = std::clamp(t.suspension_stiffness, 0.10f, 1.0f);
    s.body_rate = (9.0f + 9.0f * stiff) * (1.18f - 0.40f * front) * (shocks >= 2 ? 1.12f : 1.0f);
    s.body_damping = 0.22f + 0.95f * rear * (1.12f - 0.28f * stiff);
    // Stiff anti-squat suspension on FWD keeps noticeably more load pinned over the front driven tyres
    s.transfer_gain = (s.drive == Drive::FWD) ? (1.02f - 0.34f * stiff) : (1.05f - 0.09f * stiff);
    if (db.PartStage(car.wheelie_id) > 0) s.wheelie_limit_deg = 1.5f + 5.0f * std::clamp(t.wheelie_bar, 0.0f, 1.0f);
    s.tire_ref_load = stats.tire_width_mm * 18.5f * (s.drive == Drive::AWD ? 4.0f : 2.0f);

    for (float g : car.tuning.gear_ratios) s.ratio.push_back(g * car.tuning.final_drive);
    if (s.ratio.empty()) s.ratio.push_back(12.0f);

    const float boost = std::clamp(car.tuning.boost_target_bar, 0.0f, stats.max_boost_bar);
    for (size_t g = 0; g < s.ratio.size(); ++g) {
        float best = stats.redline_rpm * 0.99f;
        if (g + 1 < s.ratio.size()) {
            const float drop = s.ratio[g + 1] / s.ratio[g];
            for (float rpm = stats.redline_rpm * 0.60f; rpm < stats.redline_rpm * 0.99f; rpm += 25.0f) {
                const float now = db.SampleEngineTorqueNm(car, rpm, boost, false) * s.ratio[g];
                const float next = db.SampleEngineTorqueNm(car, rpm * drop, boost, false) * s.ratio[g + 1];
                if (next >= now) {
                    best = rpm;
                    break;
                }
            }
        }
        s.best_shift.push_back(best);
    }
    return s;
}

}  // namespace drag
