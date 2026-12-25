#pragma once

#include <raylib.h>
#include <vector>

namespace drag {

enum class ParticleKind : int {
    TIRE_SMOKE = 0,
    EXHAUST_FLAME = 1,
    NITRO_FLAME = 2,
    ENGINE_BLOW_SMOKE = 3,
    SPARK = 4
};

struct Particle {
    ParticleKind kind = ParticleKind::TIRE_SMOKE;
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    float radius = 8.0f;
    float growth = 24.0f;
    float life = 0.0f;
    float max_life = 1.0f;
    Color color{255, 255, 255, 255};
};

class ParticleSystem {
public:
    void Clear();
    void Update(float dt);
    void Draw(float camera_world_x, float px_per_meter, float screen_origin_x) const;

    // Coordinates in world meters (X along track, Y in screen pixels)
    void EmitTireSmoke(float world_x_m, float screen_y_px, float intensity, float car_speed_mps);
    void EmitExhaustFlame(float world_x_m, float screen_y_px, Vector2 dir, bool is_nitro, float car_speed_mps);
    void EmitEngineBlow(float world_x_m, float screen_y_px, float car_speed_mps, bool initial_burst);

private:
    float RandRange(float lo, float hi);

    std::vector<Particle> particles_;
    unsigned int seed_ = 0x9E3779B9u;
};

}  // namespace drag
