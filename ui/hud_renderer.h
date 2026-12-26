#pragma once

#include "../core/types.h"
#include "../physics/drag_physics.h"
#include <raylib.h>
#include <string>

namespace drag {

class HudRenderer {
public:
    static const char* GetHudStyleName(HudStyle style);

    void DrawRaceHud(const DragRaceSession& session,
                     const OwnedCar& player_car,
                     const std::string& opponent_label,
                     HudStyle style,
                     bool using_gamepad,
                     bool using_touch,
                     bool is_pink_slips,
                     int cash_stake,
                     int screen_w,
                     int screen_h) const;

    // Only the gauges, running on their own, for the menu that chooses them
    void DrawStylePreview(HudStyle style, const ComputedCarStats& stats, float time_sec, int screen_w, int screen_h) const;

private:
    void DrawStyle(HudStyle style, const VehicleSimState& st, const ComputedCarStats& stats, bool using_touch, int sw, int sh) const;
    void DrawShiftLights(HudStyle style, const VehicleSimState& st, bool has_vtec, bool using_touch, int sw, int sh) const;
    void DrawAnalogClassic(const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh) const;
    void DrawDigitalJdm(const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh) const;
    void DrawRacingMinimal(const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh) const;
    void DrawNeonCyberpunk(const VehicleSimState& st, const ComputedCarStats& stats, int sw, int sh) const;

    void DrawSharedOverlays(const DragRaceSession& session,
                            const OwnedCar& player_car,
                            const std::string& opponent_label,
                            bool using_gamepad,
                            bool using_touch,
                            bool is_pink_slips,
                            int cash_stake,
                            int sw,
                            int sh) const;
};

}  // namespace drag
