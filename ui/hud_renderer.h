#pragma once

#include "../core/types.h"
#include "../physics/drag_physics.h"
#include "hud_gauges.h"
#include <raylib.h>
#include <string>

namespace drag {

// Where everything goes for this player, already kept inside the screen
struct HudLayout {
    Rectangle gauge{};
    Vector2 canvas{};               // middle of the canvas of the gauge
    float gauge_scale = 1.0f;
    Rectangle lights{};
    float lights_scale = 1.0f;
    bool lights_on = false;
    Rectangle cam{};
    float cam_scale = 1.0f;
};

class HudRenderer {
public:
    static HudLayout Place(HudStyle style, const HudSettings& settings, bool using_touch, int screen_w, int screen_h);
    // A car going through the gears on its own, for the menus
    static VehicleSimState Sample(const ComputedCarStats& stats, float time_sec);

    void DrawRaceHud(const DragRaceSession& session,
                     const OwnedCar& player_car,
                     const std::string& opponent_label,
                     HudStyle style,
                     const HudSettings& look,
                     bool using_gamepad,
                     bool using_touch,
                     bool is_pink_slips,
                     int cash_stake,
                     int screen_w,
                     int screen_h) const;

    // The gauge, the lights and the VTEC light
    void DrawInstruments(HudStyle style, const GaugeInput& in, const HudSettings& look, const HudLayout& layout, bool has_vtec) const;

    // Only the gauge, running on its own, centred on a point
    void DrawStylePreview(HudStyle style, const ComputedCarStats& stats, const HudSettings& look, float time_sec, Vector2 centre, float scale) const;

private:
    void DrawSharedOverlays(const DragRaceSession& session,
                            const OwnedCar& player_car,
                            const std::string& opponent_label,
                            int already_shown,
                            bool using_gamepad,
                            bool using_touch,
                            bool is_pink_slips,
                            int cash_stake,
                            int sw,
                            int sh) const;
};

}  // namespace drag
