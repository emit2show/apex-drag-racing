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
};

struct CarRenderAnchors {
    Vector2 exhaust_screen_pos{0.0f, 0.0f};
    Vector2 exhaust_dir{-1.0f, 0.0f};
    Vector2 driven_tire_contact{0.0f, 0.0f};
    Vector2 engine_bay_pos{0.0f, 0.0f};
};

class CarRenderer {
public:
    ~CarRenderer();
    void UnloadCachedTextures();

    CarRenderAnchors DrawCar(const GameDatabase& db,
                             const OwnedCar& owned,
                             const CarRenderPose& pose);

    static void DrawWheelShowcase(Vector2 center,
                                  float tire_r,
                                  float tire_profile,
                                  int rim_style,
                                  Color rim_col,
                                  Color caliper_col,
                                  float wheel_rot_rad,
                                  bool is_slick);

private:
    const Texture2D* TryGetOptionalSprite(const std::string& relative_path);

    std::unordered_map<std::string, Texture2D> sprite_cache_;
    std::unordered_map<std::string, bool> sprite_checked_;
};

}  // namespace drag
