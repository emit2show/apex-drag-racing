#include "particle_system.h"
#include "fx_textures.h"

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

void ParticleSystem::EmitMist(float world_x_m, float screen_y_px, float car_speed_mps, Color col) {
    const float k = std::clamp(car_speed_mps / 50.0f, 0.30f, 1.0f);
    for (int i = 0; i < 2; ++i) {
        if (particles_.size() > 700) return;
        Particle p;
        p.kind = ParticleKind::TIRE_SMOKE;
        p.pos = Vector2{world_x_m + RandRange(-0.5f, 0.1f), screen_y_px + RandRange(-5.0f, 5.0f)};
        p.vel = Vector2{car_speed_mps * 0.68f - RandRange(1.0f, 4.0f), RandRange(-58.0f, -20.0f) * (0.5f + k)};
        p.radius = RandRange(6.0f, 12.0f);
        p.growth = RandRange(50.0f, 96.0f) * (0.4f + k);
        p.max_life = RandRange(0.35f, 0.75f);
        p.life = p.max_life;
        p.color = col;
        p.color.a = static_cast<unsigned char>(static_cast<float>(col.a) * k);
        p.origin_y = screen_y_px;
        p.angle = RandRange(0.0f, 360.0f);
        p.spin = RandRange(-60.0f, 60.0f);
        particles_.push_back(p);
    }
}

void ParticleSystem::EmitSpray(float world_x_m, float screen_y_px, float car_speed_mps) {
    EmitMist(world_x_m, screen_y_px, car_speed_mps, Color{212, 226, 244, 228});
    if (car_speed_mps > 24.0f && particles_.size() < 860) {
        // High-speed conical rooster-tail water mist behind the tyre
        Particle p;
        p.kind = ParticleKind::TIRE_SMOKE;
        const float k = std::clamp((car_speed_mps - 20.0f) / 55.0f, 0.25f, 1.0f);
        p.pos = Vector2{world_x_m - RandRange(0.15f, 0.55f), screen_y_px + RandRange(-8.0f, 2.0f)};
        p.vel = Vector2{car_speed_mps * 0.52f - RandRange(3.0f, 7.5f), RandRange(-105.0f, -38.0f) * (0.5f + 0.6f * k)};
        p.radius = RandRange(8.0f, 15.0f);
        p.growth = RandRange(64.0f, 118.0f) * (0.5f + 0.5f * k);
        p.max_life = RandRange(0.32f, 0.65f);
        p.life = p.max_life;
        p.color = Color{216, 230, 248, static_cast<unsigned char>(135.0f * k)};
        p.origin_y = screen_y_px;
        p.angle = RandRange(0.0f, 360.0f);
        p.spin = RandRange(-75.0f, 75.0f);
        particles_.push_back(p);
    }
}
void ParticleSystem::EmitDust(float world_x_m, float screen_y_px, float car_speed_mps) { EmitMist(world_x_m, screen_y_px, car_speed_mps, Color{214, 178, 128, 190}); }

// A wheel that spins on a wet strip does not burn rubber: it throws a fan of drops behind it, with a low mist around them
void ParticleSystem::EmitWheelWater(float world_x_m, float screen_y_px, float intensity, float car_speed_mps) {
    const float k = std::clamp(0.35f + intensity * 0.55f, 0.35f, 1.0f);
    const int drops = 3 + static_cast<int>(k * 6.0f);
    for (int i = 0; i < drops; ++i) {
        if (particles_.size() > 850) break;
        Particle p;
        p.kind = ParticleKind::WATER;
        p.pos = Vector2{world_x_m + RandRange(-0.18f, 0.02f), screen_y_px + RandRange(-4.0f, 2.0f)};
        const float out = RandRange(0.25f, 1.0f);   // the ones that go further back leave lower
        p.vel = Vector2{car_speed_mps * 0.55f - (0.6f + 4.6f * out) * k, -(70.0f + 330.0f * RandRange(0.15f, 1.0f) * (1.2f - 0.6f * out)) * k};
        p.radius = RandRange(1.2f, 2.6f);
        p.growth = 0.0f;
        p.max_life = RandRange(0.40f, 0.85f);
        p.life = p.max_life;
        p.color = i % 3 == 0 ? Color{240, 247, 255, 210} : Color{178, 200, 228, 150};
        p.origin_y = screen_y_px;
        particles_.push_back(p);
    }
    for (int i = 0; i < 2; ++i) {
        if (particles_.size() > 700) break;
        Particle p;
        p.kind = ParticleKind::TIRE_SMOKE;
        p.pos = Vector2{world_x_m + RandRange(-0.45f, 0.0f), screen_y_px + RandRange(-6.0f, 3.0f)};
        p.vel = Vector2{car_speed_mps * 0.45f - RandRange(2.0f, 7.0f) * k, RandRange(-64.0f, -18.0f) * k};
        p.radius = RandRange(7.0f, 13.0f);
        p.growth = RandRange(56.0f, 100.0f) * k;
        p.max_life = RandRange(0.35f, 0.70f);
        p.life = p.max_life;
        p.color = Color{188, 204, 226, static_cast<unsigned char>(110.0f + 90.0f * k)};
        p.origin_y = screen_y_px;
        p.angle = RandRange(0.0f, 360.0f);
        p.spin = RandRange(-60.0f, 60.0f);
        particles_.push_back(p);
    }
}

// Black smoke of a Diesel: it rolls along in the wake of the car for a moment, opens up, rises and stays behind
void ParticleSystem::EmitSoot(float world_x_m, float screen_y_px, Vector2 dir, float amount, float car_speed_mps, float thick) {
    const float cloud = thick * std::clamp(amount * 1.6f - 0.25f, 0.0f, 1.0f);
    const int count = amount > 0.55f ? 3 : (amount > 0.20f ? 2 : 1);
    for (int i = 0; i < count; ++i) {
        if (particles_.size() > 850 || RandRange(0.0f, 1.0f) > 0.30f + amount * 1.5f) continue;
        Particle p;
        p.kind = ParticleKind::SOOT;
        const float ago = RandRange(0.0f, 1.0f / 60.0f);
        p.pos = Vector2{world_x_m - car_speed_mps * ago * 0.2f + RandRange(-0.08f, 0.02f), screen_y_px + RandRange(-5.0f, 3.0f)};
        const float jet = RandRange(1.2f, 5.0f) * (0.45f + amount);
        p.vel = Vector2{car_speed_mps * RandRange(0.86f, 0.98f) + dir.x * jet, dir.y * jet * 20.0f - RandRange(12.0f, 150.0f) * (0.40f + amount)};
        p.radius = RandRange(7.0f, 13.0f) * (0.65f + 0.75f * amount);
        p.growth = RandRange(60.0f, 140.0f) * (0.50f + 0.90f * amount);
        p.max_life = RandRange(0.45f, 0.90f) + 0.80f * amount;
        p.life = p.max_life;
        // Thin smoke is grey, thick smoke is black
        const float shade = 64.0f - 46.0f * std::min(1.0f, amount * 1.4f) + RandRange(-5.0f, 6.0f);
        const unsigned char tone = static_cast<unsigned char>(std::clamp(shade, 9.0f, 80.0f));
        p.color = Color{tone, tone, static_cast<unsigned char>(tone + 2), static_cast<unsigned char>(std::clamp(24.0f + amount * 380.0f, 0.0f, 250.0f))};
        p.origin_y = screen_y_px;
        p.angle = RandRange(0.0f, 360.0f);
        p.spin = RandRange(-70.0f, 70.0f);
        if (cloud > 0.0f && i < 2) {
            // The wall of black that is left hanging over the road, and hides whatever is behind
            p.vel.x = car_speed_mps * (RandRange(0.86f, 0.98f) - 0.34f * cloud) + dir.x * jet;
            p.vel.y *= 1.0f + 0.35f * cloud;
            p.radius *= 1.0f + 0.9f * cloud;
            p.growth *= 1.0f + 0.75f * cloud;
            p.max_life += 1.5f * cloud;
            p.life = p.max_life;
            const unsigned char black = static_cast<unsigned char>(static_cast<float>(tone) * (1.0f - 0.55f * cloud));
            p.color = Color{black, black, black, 255};
        }
        particles_.push_back(p);
    }
}

void ParticleSystem::EmitTireSmoke(float world_x_m, float screen_y_px, float intensity, float car_speed_mps) {
    // Two-layer burnout plume: dense bright inner core right at the tyre + softer billowing outer smoke
    const int count = std::clamp(static_cast<int>(intensity * 5.0f) + 2, 2, 9);
    for (int i = 0; i < count; ++i) {
        if (particles_.size() > 960) break;
        const bool inner_core = (i < 2);
        Particle p;
        p.kind = ParticleKind::TIRE_SMOKE;
        p.pos = Vector2{world_x_m + RandRange(inner_core ? -0.14f : -0.32f, inner_core ? 0.08f : 0.18f),
                        screen_y_px + RandRange(inner_core ? -5.0f : -12.0f, 4.0f)};
        p.vel = Vector2{car_speed_mps * (inner_core ? 0.30f : 0.18f) - RandRange(1.4f, inner_core ? 4.2f : 7.0f),
                        RandRange(inner_core ? -38.0f : -62.0f, -12.0f)};
        p.radius = inner_core ? RandRange(9.0f, 16.0f) : RandRange(14.0f, 26.0f);
        p.growth = inner_core ? RandRange(34.0f, 62.0f) : RandRange(52.0f, 96.0f);
        p.max_life = inner_core ? RandRange(0.45f, 0.85f) : RandRange(0.85f, 1.75f);
        p.life = p.max_life;
        const unsigned char shade = static_cast<unsigned char>(inner_core ? RandRange(234.0f, 252.0f) : RandRange(196.0f, 236.0f));
        const unsigned char alpha = static_cast<unsigned char>(std::clamp(intensity * (inner_core ? 185.0f : 148.0f), inner_core ? 88.0f : 62.0f, inner_core ? 225.0f : 185.0f));
        p.color = Color{shade, shade, static_cast<unsigned char>(std::min(255, shade + 8)), alpha};
        p.origin_y = screen_y_px;
        p.angle = RandRange(0.0f, 360.0f);
        p.spin = RandRange(-58.0f, 58.0f);
        particles_.push_back(p);
    }
}

void ParticleSystem::EmitExhaustFlame(float world_x_m, float screen_y_px, Vector2 dir, bool is_nitro, float car_speed_mps, int flame_style) {
    if (!is_nitro && flame_style == 4) {
        // Diesel Extra-Dense Soot mode: heavy black smoke blast + glowing carbon embers
        EmitSoot(world_x_m, screen_y_px, dir, 0.92f, car_speed_mps);
        for (int i = 0; i < 3; ++i) {
            if (particles_.size() > 980) break;
            Particle sp;
            sp.kind = ParticleKind::SPARK;
            sp.pos = Vector2{world_x_m, screen_y_px + RandRange(-3.0f, 3.0f)};
            float jet = RandRange(3.2f, 8.8f);
            sp.vel = Vector2{car_speed_mps + dir.x * jet, dir.y * jet * 50.0f + RandRange(-38.0f, 22.0f)};
            sp.radius = RandRange(2.2f, 4.0f);
            sp.growth = -4.0f;
            sp.max_life = RandRange(0.14f, 0.30f);
            sp.life = sp.max_life;
            sp.color = (i == 0) ? Color{255, 196, 62, 245} : Color{255, 92, 22, 235};
            sp.origin_y = screen_y_px;
            particles_.push_back(sp);
        }
        return;
    }
    int count = is_nitro ? 5 : 8;
    for (int i = 0; i < count; ++i) {
        if (particles_.size() > 960) break;
        Particle p;
        p.kind = is_nitro ? ParticleKind::NITRO_FLAME : ParticleKind::EXHAUST_FLAME;
        p.pos = Vector2{world_x_m + RandRange(-0.05f, 0.05f), screen_y_px + RandRange(-3.0f, 3.0f)};
        float jet = RandRange(0.8f, 8.2f);
        p.vel = Vector2{car_speed_mps + dir.x * jet, dir.y * jet * 55.0f + RandRange(-16.0f, 16.0f)};
        p.radius = (i == 0) ? RandRange(4.0f, 7.0f) : RandRange(6.0f, 13.0f);
        p.growth = RandRange(14.0f, 32.0f);
        p.max_life = is_nitro ? RandRange(0.07f, 0.15f) : RandRange(0.08f, 0.18f);
        p.life = p.max_life;
        if (is_nitro) {
            p.color = (i == 0) ? Color{220, 248, 255, 250} : ((i % 2 == 0) ? Color{40, 224, 255, 240} : Color{165, 92, 255, 225});
        } else if (flame_style == 1) {
            // Pure Methanol Blue
            p.color = (i == 0) ? Color{230, 250, 255, 250}
                    : (i % 3 == 1) ? Color{48, 222, 255, 245}
                                   : Color{32, 108, 255, 232};
        } else if (flame_style == 2) {
            // Titanium Violet / Magenta
            p.color = (i == 0) ? Color{248, 228, 255, 250}
                    : (i % 3 == 1) ? Color{218, 72, 255, 245}
                                   : Color{122, 42, 255, 232};
        } else if (flame_style == 3) {
            // Toxic Acid Volt Green
            p.color = (i == 0) ? Color{240, 255, 210, 250}
                    : (i % 3 == 1) ? Color{212, 255, 0, 245}
                                   : Color{36, 235, 110, 232};
        } else {
            // Cinematic anti-lag / shift backfire: hot blue-white core + bright amber + deep orange tail
            p.color = (i == 0) ? Color{195, 232, 255, 245}
                    : (i % 3 == 1) ? Color{255, 206, 62, 245}
                                   : Color{255, 82, 18, 230};
        }
        p.origin_y = screen_y_px;
        p.angle = RandRange(0.0f, 360.0f);
        p.spin = RandRange(-50.0f, 50.0f);
        particles_.push_back(p);
    }
    // Occasional hot carbon ember spark shooting out of the exhaust on violent backfire
    if (!is_nitro && particles_.size() < 980 && RandRange(0.0f, 1.0f) < 0.45f) {
        Particle sp;
        sp.kind = ParticleKind::SPARK;
        sp.pos = Vector2{world_x_m, screen_y_px};
        float jet = RandRange(4.0f, 10.0f);
        sp.vel = Vector2{car_speed_mps + dir.x * jet, dir.y * jet * 55.0f + RandRange(-45.0f, 25.0f)};
        sp.radius = RandRange(2.0f, 3.6f);
        sp.growth = -4.0f;
        sp.max_life = RandRange(0.14f, 0.30f);
        sp.life = sp.max_life;
        sp.color = (flame_style == 1) ? Color{120, 230, 255, 255}
                 : (flame_style == 2) ? Color{230, 140, 255, 255}
                 : (flame_style == 3) ? Color{212, 255, 90, 255}
                                      : Color{255, 220, 110, 255};
        sp.origin_y = screen_y_px;
        particles_.push_back(sp);
    }
}

void ParticleSystem::EmitSparks(float world_x_m, float screen_y_px, float car_speed_mps) {
    for (int i = 0; i < 3; ++i) {
        if (particles_.size() > 1000) return;
        Particle p;
        p.kind = ParticleKind::SPARK;
        p.pos = Vector2{world_x_m + RandRange(-0.05f, 0.05f), screen_y_px + RandRange(-2.0f, 1.0f)};
        p.vel = Vector2{car_speed_mps * RandRange(0.30f, 0.75f) - RandRange(0.5f, 4.0f), RandRange(-120.0f, -14.0f)};
        p.radius = RandRange(2.4f, 5.0f);
        p.growth = -5.0f;
        p.max_life = RandRange(0.16f, 0.42f);
        p.life = p.max_life;
        p.color = (i % 2 == 0) ? Color{255, 226, 130, 255} : Color{255, 150, 40, 255};
        p.origin_y = screen_y_px;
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
        p.origin_y = screen_y_px;
        p.angle = RandRange(0.0f, 360.0f);
        p.spin = RandRange(-40.0f, 40.0f);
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
        p.origin_y = screen_y_px;
        p.angle = RandRange(0.0f, 360.0f);
        p.spin = RandRange(-40.0f, 40.0f);
        particles_.push_back(p);
    }
}

void ParticleSystem::Update(float dt) {
    for (auto& p : particles_) {
        p.life -= dt;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.angle += p.spin * dt;
        p.radius = std::max(1.2f, p.radius + p.growth * dt);

        if (p.kind == ParticleKind::TIRE_SMOKE || p.kind == ParticleKind::ENGINE_BLOW_SMOKE) {
            p.vel.x *= (1.0f - std::min(0.9f, dt * 1.6f));
            p.vel.y -= 14.0f * dt;  // Buoyant rise
        } else if (p.kind == ParticleKind::SOOT) {
            // The air takes hold of it little by little, and at speed much sooner
            p.vel.x *= 1.0f - std::min(0.9f, dt * 0.75f);
            p.vel.y *= 1.0f - std::min(0.9f, dt * 0.8f);
        } else if (p.kind == ParticleKind::SPARK) {
            p.vel.y += 280.0f * dt; // Gravity on sparks
        } else if (p.kind == ParticleKind::WATER) {
            p.vel.y += 640.0f * dt;
            if (p.vel.y > 0.0f && p.pos.y > p.origin_y + 3.0f) p.life = 0.0f;   // back on the asphalt
        }
    }

    particles_.erase(
        std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.life <= 0.0f; }),
        particles_.end());
}

void ParticleSystem::Draw(float camera_world_x, float px_per_meter, float screen_origin_x, float camera_mps, float min_y, float max_y) const {
    const Texture2D& smoke = SmokeTexture();
    const Rectangle src{0.0f, 0.0f, static_cast<float>(smoke.width), static_cast<float>(smoke.height)};
    const auto is_smoke = [](const Particle& p) { return p.kind == ParticleKind::TIRE_SMOKE || p.kind == ParticleKind::ENGINE_BLOW_SMOKE || p.kind == ParticleKind::SOOT; };
    auto visible = [&](const Particle& p, float& sx) {
        sx = screen_origin_x + (p.pos.x - camera_world_x) * px_per_meter;
        return p.origin_y >= min_y && p.origin_y < max_y && sx > -320.0f && sx < 1620.0f;
    };

    for (const auto& p : particles_) {
        if (!is_smoke(p)) continue;
        float sx = 0.0f;
        if (!visible(p, sx)) continue;
        const float t = std::clamp(p.life / std::max(0.01f, p.max_life), 0.0f, 1.0f);
        const float fade_in = std::clamp((1.0f - t) * 9.0f, 0.0f, 1.0f);
        Color c = p.color;
        c.a = static_cast<unsigned char>(static_cast<float>(p.color.a) * t * fade_in * 0.80f);
        const float d = p.radius * 3.4f;
        DrawTexturePro(smoke, src, Rectangle{sx, p.pos.y - p.radius * 0.5f, d, d * 0.86f}, Vector2{d * 0.5f, d * 0.43f}, p.angle, c);
    }

    for (const auto& p : particles_) {
        float sx = 0.0f;
        if (p.kind != ParticleKind::WATER || !visible(p, sx)) continue;
        const float t = std::clamp(p.life / std::max(0.01f, p.max_life) * 2.5f, 0.0f, 1.0f);
        const Color c{p.color.r, p.color.g, p.color.b, static_cast<unsigned char>(static_cast<float>(p.color.a) * t)};
        // Stretched along the way it flies, as seen from the car
        constexpr float kStreakSec = 0.011f;
        DrawLineEx(Vector2{sx, p.pos.y}, Vector2{sx - (p.vel.x - camera_mps) * px_per_meter * kStreakSec, p.pos.y - p.vel.y * kStreakSec}, p.radius, c);
    }

    BeginBlendMode(BLEND_ADDITIVE);
    for (const auto& p : particles_) {
        if (is_smoke(p) || p.kind == ParticleKind::WATER) continue;
        float sx = 0.0f;
        if (!visible(p, sx)) continue;
        const float t = std::clamp(p.life / std::max(0.01f, p.max_life), 0.0f, 1.0f);
        Color c = p.color;
        c.a = static_cast<unsigned char>(static_cast<float>(p.color.a) * t);
        if (p.kind == ParticleKind::SPARK) {
            DrawLineEx(Vector2{sx, p.pos.y}, Vector2{sx - p.vel.x * 0.55f, p.pos.y - p.vel.y * 0.03f}, std::max(1.2f, p.radius * 0.35f), c);
            DrawGlow(Vector2{sx, p.pos.y}, p.radius * 2.2f, p.radius * 2.2f, c);
        } else {
            DrawGlow(Vector2{sx, p.pos.y}, p.radius * 3.4f, p.radius * 2.0f, c);
            DrawGlow(Vector2{sx, p.pos.y}, p.radius * 1.3f, p.radius * 0.8f, Color{255, 250, 236, c.a});
        }
    }
    EndBlendMode();
}

}  // namespace drag
