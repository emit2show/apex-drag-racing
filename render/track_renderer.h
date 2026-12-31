#pragma once

#include "../physics/drag_physics.h"
#include "car_renderer.h"
#include "particle_system.h"
#include <raylib.h>
#include <array>
#include <vector>

namespace drag {

// The best run of the player, racing in the other lane
struct GhostView {
    const OwnedCar* car = nullptr;   // nullptr = nobody
    float position_m = 0.0f;
    float pitch_deg = 0.0f;
    float speed_mps = 0.0f;
};

// Where a race is seen from
enum class CamView : int { SIDE = 0, WHEEL = 1, PHOTO = 2, SPLIT = 3 };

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
    // A clean strip and a rested camera, before a run or its replay
    void NewRun();
    // Time that has passed since the last step of the simulation. The cars are drawn where they are by now, so that they
    // glide whatever the number of pictures per second
    void SetSinceStep(float sec) { since_step_ = sec; }
    float SinceStep() const { return since_step_; }
    // How much of the smoke, the sparks and the mirrors on the asphalt is drawn, 0..1
    static void SetEffects(float amount) { effects_ = amount; }
    static void SetGarageTheme(int theme) { garage_theme_ = theme < 0 ? 0 : (theme > 3 ? 3 : theme); }
    static int GarageTheme() { return garage_theme_; }
    void SetView(CamView view) { view_ = view; }
    // Framing of the photo mode, and how many pixels of the picture there are for each one of the screen
    void SetPhoto(float zoom, Vector2 shift, float scale) {
        view_ = CamView::PHOTO;
        photo_zoom_ = zoom;
        photo_shift_ = shift;
        photo_scale_ = scale;
    }
    // One of two pictures on the same screen: the scene gets smaller, and its height `scene_top` goes to `screen_top`.
    // Whoever calls cuts what falls outside
    void SetSplit(float scale, float scene_top, float screen_top) {
        view_ = CamView::SPLIT;
        split_scale_ = scale;
        split_shift_ = screen_top - scene_top * scale;
    }
    // Camera on a tripod by the track, for the finish of the replay
    void HoldCamera(float world_m) {
        held_ = true;
        held_m_ = world_m;
    }
    void FollowCar() { held_ = false; }

    // The scenery of a race as a picture, for the menus
    static void SetPlaces(const std::vector<TrackPlace>& places) { places_ = &places; }   // they have to outlive every track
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
        const SceneDepth* depth = nullptr;   // when there is one, `scene` is its sheet
        float X(float world_m) const { return anchor_x + (world_m - cam_m) * ppm; }
    };

    // Colours and light of the race, from the hour and the weather
    struct Look {
        const char* sky = "ceu_noite";
        Color tint{56, 62, 92, 255};         // sunlight on the scenery
        float lights = 1.0f;                 // windows and street lamps
        float ambient = 0.90f;               // light on the cars
        Color asphalt_far{42, 44, 54, 255};
        Color asphalt_near{19, 20, 27, 255};
        float mirror = 0.27f;                // how much the asphalt reflects
        bool lamps = true;
        Color haze{0, 0, 0, 0};
        Color sheen{150, 172, 206, 40};      // what the wet road gives back of the sky
    };
    static Look LookOf(const RaceConditions& c);
    // The place in layers, nullptr when it only has the plain picture
    static const SceneDepth* DepthOf(const std::string& scene);
    void DrawLayers(const SceneView& v, size_t from, size_t to);
    static const std::vector<TrackPlace>* places_;

    void EnsureTextures();
    void UpdateCamera(const DragRaceSession& session, float dt);
    static void DrawSky(const SceneView& v);
    void DrawBackdrop(const SceneView& v);
    void DrawWeather(const SceneView& v, Weather weather, bool in_front);
    void DrawBarrier(const SceneView& v);
    void DrawAsphalt(const SceneView& v);
    void DrawAsphaltDetail(const SceneView& v);
    void DrawMarkers(const SceneView& v, float target_m, float player_m);
    // Rubber left on the asphalt by both cars since the run started
    void LayRubber(int lane, float world_m, float amount, float& last_m);
    void DrawRubber(const SceneView& v, int lane, float y, float height);
    static void DrawNitroJet(Vector2 at, Vector2 dir, float size, float time);
    static void DrawChute(Vector2 hitch, float ppm, float open, float speed, float time);
    void DrawForeground(const SceneView& v);
    void DrawChristmasTreeOnTrack(float screen_x, float ground_y, int tree_step, bool red_light, bool deep);

    std::array<Texture2D, 5> rooms_{};     // 0=concrete, 1=dyno, 2=jdm, 3=hangar, 4=studio
    std::array<bool, 5> rooms_tried_{};
    Texture2D asphalt_{};
    bool asphalt_tried_ = false;
    static int garage_theme_;

    Look look_;
    GhostView ghost_;
    RenderTexture2D ghost_picture_{};
    float ghost_scale_ = 1.0f;      // pixels of that picture for each point of the screen
    float since_step_ = 0.0f;
    float puffs_due_ = 0.0f;        // smoke comes out sixty times a second, however many pictures there are
    static float effects_;
    bool held_ = false;
    float held_m_ = 0.0f;
    float zoom_ = 1.0f;
    float lead_ = 0.0f;
    float shake_ = 0.0f;
    float shake_t_ = 0.0f;
    float punch_ = 0.0f;            // the camera leaps at every change of gear
    CamView view_ = CamView::SIDE;
    float photo_zoom_ = 1.0f;
    float photo_scale_ = 1.0f;
    Vector2 photo_shift_{0.0f, 0.0f};
    float split_scale_ = 1.0f;
    float split_shift_ = 0.0f;
    Vector2 rear_wheel_{300.0f, 540.0f};
    std::array<std::vector<float>, 2> rubber_;   // how dark each piece of both lanes is
    std::array<float, 2> rubber_last_{};
    int last_gear_ = 1;
    bool prev_nitro_ = false;
    bool solo_finish_flashed_ = false;
    float photo_flash_ = 0.0f;
    float photo_banner_ = 0.0f;
    float photo_gap_m_ = 0.0f;
    bool photo_player_won_ = true;
    bool photo_triggered_ = false;
};

}  // namespace drag
