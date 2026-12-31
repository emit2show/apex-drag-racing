#pragma once

#include "../core/game_db.h"
#include "../core/types.h"
#include <raylib.h>
#include <string>
#include <unordered_map>

namespace drag {

struct CarRenderPose {
    float rear_bumper_screen_x = 200.0f;
    float ground_screen_y = 540.0f;
    float px_per_meter = 95.0f;
    float wheel_rotation_rad = 0.0f;
    float chassis_pitch_deg = 0.0f;   // Positive lifts front nose up around rear axle (wheelie!)
    bool braking = false;
    bool headlights_on = true;
    float wheel_slip = 0.0f;
    float wheel_speed_rad = 0.0f;     // Blurs the spokes at speed
    float rpm_norm = 0.0f;            // 0..1 normalized engine RPM (drives reactive neon underglow)
    float ambient = 1.0f;             // Scene brightness applied to the bodywork
    float brake_glow = 0.0f;          // 0..1, discs red with heat
    float soot_film = 0.0f;           // 0..1, soot of a Diesel on the tail of the car
    float light_sweep = -1.0f;        // 0..1 position of a passing overhead light along the car, <0 = none
    bool beam = true;                 // Long light cone in front of the headlights
    bool reflection = false;          // Draw only the mirrored image below ground_screen_y (wet asphalt / polished floor)
};

struct CarRenderAnchors {
    Vector2 exhaust_screen_pos{0.0f, 0.0f};
    Vector2 exhaust_dir{-1.0f, 0.0f};
    Vector2 driven_tire_contact{0.0f, 0.0f};
    Vector2 engine_bay_pos{0.0f, 0.0f};
    Vector2 rear_wheel{0.0f, 0.0f};
    Vector2 front_wheel{0.0f, 0.0f};
    Vector2 body_origin{0.0f, 0.0f};  // rear bottom corner of the bodywork on screen
    Vector2 body_size{0.0f, 0.0f};    // length and height in pixels
};

// A picture of the game, wherever this system keeps them. No data = there is none
Image FindSpriteImage(const std::string& relative_path);

class CarRenderer {
public:
    ~CarRenderer();
    void UnloadCachedTextures();
    void EnsureAtlases(const GameDatabase& db);
    // Once per frame, before drawing: drops the car images not used for longest to keep memory bounded
    void BeginFrame();

    CarRenderAnchors DrawCar(const GameDatabase& db,
                             const OwnedCar& owned,
                             const CarRenderPose& pose);

    // Car parked on the polished showroom floor, with its mirror image
    // The picture of the room, that fills the screen: its floor shows the cars standing on it. nullptr = a plain dark floor
    static void SetShowroom(const Texture2D* room) { showroom_ = room; }
    CarRenderAnchors DrawCarShowroom(const GameDatabase& db, const OwnedCar& owned, CarRenderPose pose);

    // Radius of the rim as a share of the whole wheel
    static float RimRatio(const ChassisDef& chassis, const OwnedCar& owned);
    // How far the body can come down before it touches the ground, in millimetres, with the wheels and the kit the car has
    static float DropRoomMm(const CarDef& def, const OwnedCar& owned);
    static void DrawHotDisc(Vector2 center, float rotor_r, float heat);
    static void DrawWheelShowcase(Vector2 center,
                                  float tire_r,
                                  float rim_ratio,
                                  int rim_style,
                                  Color rim_col,
                                  Color caliper_col,
                                  float wheel_rot_rad,
                                  bool is_slick,
                                  int tire_style = 0);

    // Picture from data/, loaded the first time and kept while it is in use. nullptr if there is none,
    // or if it is not in memory yet and may_load is off (menus keep scrolling smoothly that way)
    const Texture2D* TryGetOptionalSprite(const std::string& relative_path, bool may_load = true);

private:
    CarRenderAnchors DrawCarHd(const CarDef& cdef, const OwnedCar& owned, const CarRenderPose& pose, Color caliper_col);
    void EnsureShaders();


    std::unordered_map<std::string, Texture2D> sprite_cache_;
    std::unordered_map<std::string, bool> sprite_checked_;
    std::unordered_map<std::string, unsigned int> sprite_last_use_;
    std::unordered_map<std::string, unsigned int> sprite_retry_;     // the picture from which one that failed is asked for again
    unsigned int frame_index_ = 0;
    bool atlases_checked_ = false;

    bool shaders_ready_ = false;
    Shader paint_sh_{};
    Shader vinyl_sh_{};
    Shader rub_sh_{};
    Shader trim_sh_{};
    Shader glass_sh_{};
    Shader aero_mask_sh_{};
    Shader soot_sh_{};

    static const Texture2D* showroom_;
};

}  // namespace drag
