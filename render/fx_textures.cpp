#include "fx_textures.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace drag {

namespace {

Texture2D g_glow{};
Texture2D g_smoke{};
Texture2D g_beam{};

template <typename F>
Texture2D MakeAlphaTexture(int w, int h, F alpha_at) {
    std::vector<Color> px(static_cast<size_t>(w * h));
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float a = std::clamp(alpha_at((x + 0.5f) / w, (y + 0.5f) / h), 0.0f, 1.0f);
            px[static_cast<size_t>(y * w + x)] = Color{255, 255, 255, static_cast<unsigned char>(a * 255.0f)};
        }
    }
    Image img{px.data(), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    return tex;
}

float LatticeNoise(int x, int y) {
    unsigned int n = static_cast<unsigned int>(x) * 374761393u + static_cast<unsigned int>(y) * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return static_cast<float>((n ^ (n >> 16)) & 0xFFFFu) / 65535.0f;
}

float SmoothNoise(float x, float y) {
    int xi = static_cast<int>(std::floor(x));
    int yi = static_cast<int>(std::floor(y));
    float fx = x - xi;
    float fy = y - yi;
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    float a = LatticeNoise(xi, yi) * (1.0f - fx) + LatticeNoise(xi + 1, yi) * fx;
    float b = LatticeNoise(xi, yi + 1) * (1.0f - fx) + LatticeNoise(xi + 1, yi + 1) * fx;
    return a * (1.0f - fy) + b * fy;
}

}  // namespace

const Texture2D& GlowTexture() {
    if (g_glow.id == 0) {
        g_glow = MakeAlphaTexture(128, 128, [](float u, float v) {
            float d = std::sqrt((u - 0.5f) * (u - 0.5f) + (v - 0.5f) * (v - 0.5f)) * 2.0f;
            float f = std::max(0.0f, 1.0f - d);
            return f * f * (3.0f - 2.0f * f);
        });
    }
    return g_glow;
}

const Texture2D& SmokeTexture() {
    if (g_smoke.id == 0) {
        g_smoke = MakeAlphaTexture(128, 128, [](float u, float v) {
            float d = std::sqrt((u - 0.5f) * (u - 0.5f) + (v - 0.5f) * (v - 0.5f)) * 2.0f;
            float n = SmoothNoise(u * 5.0f, v * 5.0f) * 0.55f + SmoothNoise(u * 11.0f + 7.0f, v * 11.0f) * 0.30f +
                      SmoothNoise(u * 23.0f, v * 23.0f + 3.0f) * 0.15f;
            float f = std::clamp(1.0f - d - (n - 0.5f) * 0.55f, 0.0f, 1.0f);
            f = f * f * (3.0f - 2.0f * f);
            return f * (0.55f + 0.45f * n) * std::clamp((1.0f - d) * 5.0f, 0.0f, 1.0f);
        });
    }
    return g_smoke;
}

const Texture2D& BeamTexture() {
    if (g_beam.id == 0) {
        g_beam = MakeAlphaTexture(256, 128, [](float u, float v) {
            float spread = 0.04f + 0.46f * u;
            float off = std::abs(v - 0.5f) / spread;
            float edge = std::max(0.0f, 1.0f - off * off);
            float fall = (1.0f - u) * (1.0f - u);
            return edge * edge * fall;
        });
    }
    return g_beam;
}

void UnloadFxTextures() {
    for (Texture2D* t : {&g_glow, &g_smoke, &g_beam}) {
        if (t->id != 0) UnloadTexture(*t);
        *t = Texture2D{};
    }
}

void DrawGlow(Vector2 c, float half_w, float half_h, Color col) {
    const Texture2D& t = GlowTexture();
    DrawTexturePro(t, Rectangle{0.0f, 0.0f, static_cast<float>(t.width), static_cast<float>(t.height)},
                   Rectangle{c.x - half_w, c.y - half_h, half_w * 2.0f, half_h * 2.0f}, Vector2{0.0f, 0.0f}, 0.0f, col);
}

}  // namespace drag
