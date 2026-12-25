#pragma once

#include "../physics/drag_physics.h"
#include "car_renderer.h"
#include "particle_system.h"
#include <raylib.h>

namespace drag {

class TrackRenderer {
public:
    void DrawDragStripScene(const GameDatabase& db,
                            const DragRaceSession& session,
                            const OwnedCar& player_car,
                            const OwnedCar* opponent_car,
                            CarRenderer& car_renderer,
                            ParticleSystem& particles,
                            float dt,
                            int screen_w,
                            int screen_h);

    void DrawGarageShowroom(int screen_w, int screen_h, bool is_dyno_room, float dyno_roller_rot);

private:
    void DrawChristmasTreeOnTrack(float screen_x, float ground_y, int tree_step, bool red_light);
};

}  // namespace drag
