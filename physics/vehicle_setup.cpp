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
    s.front_share = std::clamp((ch.front_weight_pct + stats.front_weight_shift) / 100.0f, 0.30f, 0.70f);
    const float cg = ch.height_m * 0.385f + car.tuning.ride_height_offset_mm * 0.001f;
    s.cg_over_wb = cg / std::max(1.8f, ch.wheelbase_m);
    s.cda = def->drag_cd * 0.82f * ch.width_m * ch.height_m;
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
