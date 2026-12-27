#pragma once

#include "../core/types.h"
#include "../physics/drag_physics.h"
#include <raylib.h>
#include <string>
#include <vector>

namespace drag {

// Colours of the lights that tell when to change gear
struct LightColors {
    const char* name;
    Color prepare[3];
    Color now;
    Color late;
};
inline constexpr int kLightColors = 6;
const LightColors& LightScheme(int index);

// What the player can paint a gauge with. Index 0 is "as it comes"
struct GaugeColor {
    const char* name;
    Color color;
};
inline constexpr int kInkColors = 12;
inline constexpr int kFaceColors = 10;
const GaugeColor& InkColor(int index);
const GaugeColor& FaceColor(int index);

enum HudInfo : int { INFO_NITRO = 1, INFO_BOOST = 2, INFO_ENGINE = 4, INFO_TYRES = 8, INFO_CLUTCH = 16, INFO_GRIP = 32 };

struct GaugeInput {
    const VehicleSimState& st;
    const ComputedCarStats& stats;
    float launch_rpm = 0.0f;
    float clock = 0.0f;             // of the race
    HudColors colors;
    int light_colors = 0;
    int tree = 0;                   // lights of the start: see DragRaceSession::TreeLightStep
};

const char* GaugeName(HudStyle style);
bool GaugeHasLights(HudStyle style);
// The part of the canvas that the gauge really fills
Rectangle GaugeBounds(HudStyle style);
// Where its VTEC light goes, just to the right of the lights
Vector2 GaugeCamSpot(HudStyle style);
// Which HudInfo it shows for this car, so that nothing appears twice on the screen
int GaugeInfo(HudStyle style, const VehicleSimState& st, const ComputedCarStats& stats);

// Draws on the canvas of hud_art.h
void DrawGauge(HudStyle style, const GaugeInput& in);

// The lights on their own, centred on the origin: 148 x 42. And the VTEC light: 74 x 36
void DrawLights(LightStyle style, const GaugeInput& in);
void DrawCamLight(const VehicleSimState& st, Color color);

}  // namespace drag
