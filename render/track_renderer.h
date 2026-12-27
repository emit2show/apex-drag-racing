#pragma once

#include "../physics/drag_physics.h"
#include "car_renderer.h"
#include "particle_system.h"
#include <raylib.h>

namespace drag {

// The best run of the player, racing in the other lane
struct GhostView {
    const OwnedCar* car = nullptr;   // nullptr = nobody
    float position_m = 0.0f;
    float pitch_deg = 0.0f;
};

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

    void SetGhost(const GhostView& ghost) { ghost_ = ghost; }
    // Camera on a tripod by the track, for the finish of the replay
    void HoldCamera(float world_m) {
        held_ = true;
        held_m_ = world_m;
    }
    void FollowCar() { held_ = false; }

    // The scenery of a race as a picture, for the menus
    static void DrawPostcard(CarRenderer& car_renderer, const RaceConditions& day, Rectangle box, bool may_load);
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
        const Texture2D* sky = nullptr;
        const Texture2D* scene = nullptr;
        const Texture2D* lights = nullptr;
        float X(float world_m) const { return anchor_x + (world_m - cam_m) * ppm; }
    };

    // Colours and light of the race, from the hour and the weather
    struct Look {
        const char* sky = "ceu_noite";
        Color tint{56, 62, 92, 255};         // sunlight on the scenery
        float lights = 1.0f;                 // windows and street lamps
        float ambient = 0.90f;               // light on the cars
        float walls = 1.0f;
        Color asphalt_far{42, 44, 54, 255};
        Color asphalt_near{19, 20, 27, 255};
        float mirror = 0.27f;                // how much the asphalt reflects
        bool lamps = true;
        Color haze{0, 0, 0, 0};
    };
    static Look LookOf(const RaceConditions& c);

    void EnsureTextures();
    void UpdateCamera(const DragRaceSession& session, float dt);
    void DrawBackdrop(const SceneView& v);
    void DrawLamps(const SceneView& v);
    void DrawWeather(const SceneView& v, Weather weather, bool in_front);
    void DrawBarrier(const SceneView& v);
    void DrawAsphalt(const SceneView& v);
    void DrawAsphaltDetail(const SceneView& v);
    void DrawMarkers(const SceneView& v, float target_m);
    void DrawForeground(const SceneView& v);
    void DrawChristmasTreeOnTrack(float screen_x, float ground_y, int tree_step, bool red_light);

    Texture2D asphalt_{};
    Texture2D asphalt_streak_{};

    Look look_;
    GhostView ghost_;
    RenderTexture2D ghost_picture_{};
    bool held_ = false;
    float held_m_ = 0.0f;
    float zoom_ = 1.0f;
    float lead_ = 0.0f;
    float shake_ = 0.0f;
    float shake_t_ = 0.0f;
    int last_gear_ = 1;
};

}  // namespace drag
