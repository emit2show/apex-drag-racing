#pragma once

#include "../core/types.h"
#include "../physics/drag_physics.h"
#include <raylib.h>

namespace drag {

// Corner of the screen each of these gauges takes, to put the shift lights over it
Rectangle HudStyleBox(HudStyle style, int sw, int sh);

// The gauges from MUSCLE_70S onwards
void DrawHudStyle(HudStyle style, const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh);

}  // namespace drag
