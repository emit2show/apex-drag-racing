#pragma once

#include "drag_physics.h"
#include <string>
#include <vector>

namespace drag {

struct SimResult {
    float et_sec = 0.0f;           // 0 = it did not finish
    float speed_kmh = 0.0f;
    float engine_temp_c = 0.0f;    // at the finish line
};

// Limits of what can be changed with the parts that are fitted
struct TuningLimits {
    float ignition_deg = 0.0f;     // either way
    bool mixture = false;
    bool vtec = false;             // the point where the hot cam comes in
    bool antilag = false;
    bool dampers = false;
    bool differential = false;
    bool wheelie_bar = false;
    float stall_max = 0.0f;

    static TuningLimits Of(const GameDatabase& db, const OwnedCar& car);
};

struct Advice {
    enum class Level : int { GOOD = 0, IMPROVE = 1, DANGER = 2 };
    Level level = Level::GOOD;
    std::string text;
};

// One run with the throttle always open and every change at its point. With the traction control of the player on or off
SimResult SimulateRun(const GameDatabase& db, const OwnedCar& car, const RaceConditions& conditions, float distance_m, bool traction_help);

// Time of a rival on a day without mistakes, driven with his own skill
float RivalTime(const GameDatabase& db, const OwnedCar& car, const RaceConditions& conditions, float distance_m, float skill);
// The same from a rolling start
float RollTime(const GameDatabase& db, const OwnedCar& car, const RaceConditions& conditions, float distance_m, float skill, float roll_mps);

// Fuel the current boost and map can burn without detonating, the cheapest first. Empty if there is none
std::string SafeFuel(const GameDatabase& db, const OwnedCar& car, float air_c);

// Sets the engine map, the chassis, the launch and the final drive for a distance, always with some margin for the engine
void AutoTune(const GameDatabase& db, OwnedCar& car, const RaceConditions& conditions, float distance_m, bool traction_help);

// What is holding this car back, the most serious first
std::vector<Advice> AdviseCar(const GameDatabase& db, const OwnedCar& car);

// One sentence about the run that has just ended: what cost the most time or broke something
std::string AdviseRun(const DragRaceSession& session);

}  // namespace drag
