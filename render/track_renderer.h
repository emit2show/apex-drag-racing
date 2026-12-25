#pragma once

#include "../physics/drag_physics.h"
#include "car_renderer.h"
#include "particle_system.h"
#include <raylib.h>

namespace drag {

class TrackRenderer {
public:
    ~TrackRenderer();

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
    void UnloadTextures();

private:
    struct SceneView {
        float cam_m = 0.0f;
        float ppm = 100.0f;
        float anchor_x = 180.0f;
        float speed = 0.0f;
        int w = 1280;
        int h = 720;
        float X(float world_m) const { return anchor_x + (world_m - cam_m) * ppm; }
    };

    void EnsureTextures();
    void UpdateCamera(const DragRaceSession& session, float dt);
    void DrawBackdrop(const SceneView& v);
    void DrawBarrier(const SceneView& v);
    void DrawAsphalt(const SceneView& v);
    void DrawAsphaltDetail(const SceneView& v);
    void DrawMarkers(const SceneView& v, float target_m);
    void DrawForeground(const SceneView& v);
    void DrawChristmasTreeOnTrack(float screen_x, float ground_y, int tree_step, bool red_light);

    Texture2D asphalt_{};
    Texture2D asphalt_streak_{};

    float zoom_ = 1.0f;
    float lead_ = 0.0f;
    float shake_ = 0.0f;
    float shake_t_ = 0.0f;
    int last_gear_ = 1;
};

}  // namespace drag
