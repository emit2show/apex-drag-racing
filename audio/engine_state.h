#pragma once

#include "../core/game_db.h"
#include "../physics/drag_physics.h"
#include "engine_voice.h"

namespace drag {

// What a car sounds like: its engine plus the exhaust, intake, camshaft and turbo fitted to it
// What only a car on the track has: limiter, pops, gears turning
void FollowRace(EngineSoundState& s, const OwnedCar& car, const VehicleSimState& st);

EngineSoundState MakeEngineSound(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, float rpm, float throttle, float boost_bar);

}  // namespace drag
