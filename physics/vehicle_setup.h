#pragma once

#include "../core/game_db.h"
#include <vector>

namespace drag {

// Engine speeds at which the three lights over the gauges come on
struct ShiftLights {
    float yellow = 5500.0f;
    float green = 6200.0f;
    float red = 6700.0f;

    // The best point is where the next gear starts to pull harder, so it already follows the engine, its parts and the gearing
    static ShiftLights Automatic(float best_shift_rpm, const ComputedCarStats& stats);
};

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
    float downforce_front_a = 0.0f;  // Cl*A on front axle from total visual aero setup
    float downforce_rear_a = 0.0f;   // Cl*A on rear axle from total visual aero setup
    float DownforceKgAt250() const { return 0.5f * 1.20f * 69.4444f * 69.4444f * (downforce_front_a + downforce_rear_a) / 9.81f; }
    float FrontDownforceKgAt250() const { return 0.5f * 1.20f * 69.4444f * 69.4444f * downforce_front_a / 9.81f; }
    float RearDownforceKgAt250() const { return 0.5f * 1.20f * 69.4444f * 69.4444f * downforce_rear_a / 9.81f; }
    float body_rate = 13.0f;         // rad/s: how quickly the body answers when it squats
    float body_damping = 0.70f;      // 1 = settles without bouncing
    float transfer_gain = 1.0f;      // soft springs let the body rise and carry a little more weight back
    float wheelie_limit_deg = 0.0f;  // where the wheelie bar touches the ground, 0 = there is none
    float tire_ref_load = 7400.0f;   // load the driven tyres carry at their rated grip
    std::vector<float> ratio;        // gear x final drive
    std::vector<float> best_shift;   // engine speed at which the next gear pulls harder

    // Slicks and drag radials are built to run soft, road tyres are not
    static float TirePressureRef(const std::string& tires_id);
    static VehicleSetup Build(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats);
};

}  // namespace drag
