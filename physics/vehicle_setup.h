#pragma once

#include "../core/game_db.h"
#include <vector>

namespace drag {

// Constant data of one car for one race, derived once from the database so the fixed step stays cheap.
struct VehicleSetup {
    enum class Drive { FWD, RWD, AWD };
    Drive drive = Drive::RWD;
    float mass = 1400.0f;            // kerb weight + driver
    float tire_psi_ref = 28.0f;      // pressure the carcass is made for; below it the sidewall flexes and heats up
    float wheel_r = 0.31f;
    float wheel_inertia = 2.4f;      // driven wheels, discs and shafts
    float front_share = 0.55f;
    float cg_over_wb = 0.20f;        // centre of gravity height / wheelbase
    float cda = 0.65f;
    float tire_ref_load = 7400.0f;   // load the driven tyres carry at their rated grip
    std::vector<float> ratio;        // gear x final drive
    std::vector<float> best_shift;   // engine speed at which the next gear pulls harder

    // Slicks and drag radials are built to run soft, road tyres are not
    static float TirePressureRef(const std::string& tires_id);
    static VehicleSetup Build(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats);
};

}  // namespace drag
