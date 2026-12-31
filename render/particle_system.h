#pragma once

#include <raylib.h>
#include <vector>

namespace drag {

enum class ParticleKind : int {
    TIRE_SMOKE = 0,
    EXHAUST_FLAME = 1,
    NITRO_FLAME = 2,
    ENGINE_BLOW_SMOKE = 3,
    SPARK = 4,
    SOOT = 5,
    WATER = 6
};

struct Particle {
    ParticleKind kind = ParticleKind::TIRE_SMOKE;
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    float radius = 8.0f;
    float growth = 24.0f;
    float life = 0.0f;
    float max_life = 1.0f;
    float origin_y = 0.0f;     // Lane the particle was born in, used for draw ordering
    float angle = 0.0f;
    float spin = 0.0f;
    Color color{255, 255, 255, 255};
};

class ParticleSystem {
public:
    void Clear();
    void Update(float dt);
    void Draw(float camera_world_x, float px_per_meter, float screen_origin_x, float camera_mps, float min_y = -1.0e6f, float max_y = 1.0e6f) const;

    // Coordinates in world meters (X along track, Y in screen pixels)
    void EmitTireSmoke(float world_x_m, float screen_y_px, float intensity, float car_speed_mps);
    void EmitSpray(float world_x_m, float screen_y_px, float car_speed_mps);  // water thrown up by the tyres
    void EmitWheelWater(float world_x_m, float screen_y_px, float intensity, float car_speed_mps);  // thrown back by a wheel that spins in the rain
    void EmitSoot(float world_x_m, float screen_y_px, Vector2 dir, float amount, float car_speed_mps, float thick = 0.0f);  // thick: 0 = as it left the factory, 1 = rolling coal
    void EmitDust(float world_x_m, float screen_y_px, float car_speed_mps);
    void EmitExhaustFlame(float world_x_m, float screen_y_px, Vector2 dir, bool is_nitro, float car_speed_mps, int flame_style = 0);
    void EmitSparks(float world_x_m, float screen_y_px, float car_speed_mps);  // metal dragged over the asphalt
    void EmitEngineBlow(float world_x_m, float screen_y_px, float car_speed_mps, bool initial_burst);

private:
    void EmitMist(float world_x_m, float screen_y_px, float car_speed_mps, Color col);
    float RandRange(float lo, float hi);

    std::vector<Particle> particles_;
    unsigned int seed_ = 0x9E3779B9u;
};

}  // namespace drag
