#include "particle_system.h"

#include <algorithm>
#include <cmath>

namespace drag {

void ParticleSystem::Clear() {
    particles_.clear();
}

float ParticleSystem::RandRange(float lo, float hi) {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    float t = static_cast<float>(seed_ & 0xFFFFu) / 65535.0f;
    return lo + (hi - lo) * t;
}

void ParticleSystem::EmitTireSmoke(float world_x_m, float screen_y_px, float intensity, float car_speed_mps) {
    int count = std::clamp(static_cast<int>(intensity * 3.5f) + 1, 1, 6);
    for (int i = 0; i < count; ++i) {
        if (particles_.size() > 900) break;
        Particle p;
        p.kind = ParticleKind::TIRE_SMOKE;
        p.pos = Vector2{world_x_m + RandRange(-0.22f, 0.14f), screen_y_px + RandRange(-8.0f, 5.0f)};
        p.vel = Vector2{car_speed_mps * 0.25f - RandRange(1.5f, 5.5f), RandRange(-42.0f, -12.0f)};
        p.radius = RandRange(9.0f, 18.0f);
        p.growth = RandRange(34.0f, 68.0f);
        p.max_life = RandRange(0.65f, 1.35f);
        p.life = p.max_life;
        unsigned char shade = static_cast<unsigned char>(RandRange(205.0f, 245.0f));
        unsigned char alpha = static_cast<unsigned char>(std::clamp(intensity * 135.0f, 55.0f, 175.0f));
        p.color = Color{shade, shade, static_cast<unsigned char>(std::min(255, shade + 6)), alpha};
        particles_.push_back(p);
    }
}

void ParticleSystem::EmitExhaustFlame(float world_x_m, float screen_y_px, Vector2 dir, bool is_nitro, float car_speed_mps) {
    int count = is_nitro ? 4 : 6;
    for (int i = 0; i < count; ++i) {
        if (particles_.size() > 950) break;
        Particle p;
        p.kind = is_nitro ? ParticleKind::NITRO_FLAME : ParticleKind::EXHAUST_FLAME;
        p.pos = Vector2{world_x_m + RandRange(-0.05f, 0.05f), screen_y_px + RandRange(-3.0f, 3.0f)};
        float jet = RandRange(4.0f, 11.0f);
        p.vel = Vector2{car_speed_mps + dir.x * jet, dir.y * jet * 55.0f + RandRange(-18.0f, 18.0f)};
        p.radius = RandRange(5.0f, 11.0f);
        p.growth = RandRange(12.0f, 28.0f);
        p.max_life = is_nitro ? RandRange(0.06f, 0.13f) : RandRange(0.07f, 0.16f);
        p.life = p.max_life;
        if (is_nitro) {
            p.color = (i % 2 == 0) ? Color{60, 210, 255, 235} : Color{150, 95, 255, 220};
        } else {
            p.color = (i % 2 == 0) ? Color{255, 185, 45, 240} : Color{255, 85, 20, 225};
        }
        particles_.push_back(p);
    }
}

void ParticleSystem::EmitEngineBlow(float world_x_m, float screen_y_px, float car_speed_mps, bool initial_burst) {
    int smoke_count = initial_burst ? 18 : 3;
    for (int i = 0; i < smoke_count; ++i) {
        if (particles_.size() > 1000) break;
        Particle p;
        p.kind = ParticleKind::ENGINE_BLOW_SMOKE;
        p.pos = Vector2{world_x_m + RandRange(-0.35f, 0.35f), screen_y_px + RandRange(-12.0f, 6.0f)};
        p.vel = Vector2{car_speed_mps * 0.45f + RandRange(-3.0f, 2.0f), RandRange(-95.0f, -28.0f)};
        p.radius = RandRange(12.0f, 24.0f);
        p.growth = RandRange(36.0f, 74.0f);
        p.max_life = RandRange(0.9f, 1.8f);
        p.life = p.max_life;
        unsigned char dark = static_cast<unsigned char>(RandRange(28.0f, 68.0f));
        p.color = Color{dark, dark, dark, 215};
        particles_.push_back(p);
    }

    int spark_count = initial_burst ? 24 : 2;
    for (int i = 0; i < spark_count; ++i) {
        if (particles_.size() > 1050) break;
        Particle p;
        p.kind = ParticleKind::SPARK;
        p.pos = Vector2{world_x_m + RandRange(-0.25f, 0.25f), screen_y_px + RandRange(-8.0f, 4.0f)};
        p.vel = Vector2{car_speed_mps * 0.7f + RandRange(-7.0f, 5.0f), RandRange(-160.0f, -30.0f)};
        p.radius = RandRange(3.0f, 7.0f);
        p.growth = -4.0f;
        p.max_life = RandRange(0.25f, 0.65f);
        p.life = p.max_life;
        p.color = (i % 2 == 0) ? Color{255, 200, 50, 255} : Color{255, 80, 20, 255};
        particles_.push_back(p);
    }
}

void ParticleSystem::Update(float dt) {
    for (auto& p : particles_) {
        p.life -= dt;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.radius = std::max(1.5f, p.radius + p.growth * dt);

        if (p.kind == ParticleKind::TIRE_SMOKE || p.kind == ParticleKind::ENGINE_BLOW_SMOKE) {
            p.vel.x *= (1.0f - std::min(0.9f, dt * 1.6f));
            p.vel.y -= 14.0f * dt;  // Buoyant rise
        } else if (p.kind == ParticleKind::SPARK) {
            p.vel.y += 280.0f * dt; // Gravity on sparks
        }
    }

    particles_.erase(
        std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.life <= 0.0f; }),
        particles_.end());
}

void ParticleSystem::Draw(float camera_world_x, float px_per_meter, float screen_origin_x) const {
    for (const auto& p : particles_) {
        float t = std::clamp(p.life / std::max(0.01f, p.max_life), 0.0f, 1.0f);
        float sx = screen_origin_x + (p.pos.x - camera_world_x) * px_per_meter;
        float sy = p.pos.y;
        if (sx < -200.0f || sx > 1550.0f) continue;

        Color c = p.color;
        c.a = static_cast<unsigned char>(static_cast<float>(p.color.a) * t);

        if (p.kind == ParticleKind::TIRE_SMOKE || p.kind == ParticleKind::ENGINE_BLOW_SMOKE) {
            // Soft volumetric 2-layer puff
            Color outer = c;
            outer.a = static_cast<unsigned char>(c.a * 0.48f);
            DrawCircleV(Vector2{sx, sy}, p.radius * 1.28f, outer);
            DrawCircleV(Vector2{sx - p.radius * 0.18f, sy - p.radius * 0.14f}, p.radius * 0.85f, c);
        } else if (p.kind == ParticleKind::EXHAUST_FLAME || p.kind == ParticleKind::NITRO_FLAME) {
            DrawCircleV(Vector2{sx, sy}, p.radius * 1.25f, c);
            Color core = (p.kind == ParticleKind::NITRO_FLAME)
                             ? Color{220, 250, 255, c.a}
                             : Color{255, 250, 210, c.a};
            DrawCircleV(Vector2{sx, sy}, p.radius * 0.55f, core);
        } else {
            DrawCircleV(Vector2{sx, sy}, p.radius, c);
        }
    }
}

}  // namespace drag
