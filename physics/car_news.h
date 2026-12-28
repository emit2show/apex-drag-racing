#pragma once

#include "drag_physics.h"
#include <string>

namespace drag {

// A car as it is told to the other device of an online race, and the moment it was like that: seconds since the green
std::string PackCar(const VehicleSimState& st, float clock);
bool ReadCar(const std::string& news, VehicleSimState& out, float& clock);

}  // namespace drag
