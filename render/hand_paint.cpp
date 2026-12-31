#include "hand_paint.h"
#include "vinyl_art.h"

#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <map>

namespace drag {

namespace {

// How far a picture has got, to go on from there while somebody is painting
struct Canvas {
    RenderTexture2D target{};
    std::weak_ptr<const HandPainting> painting;
    int redo = -1;
    size_t stroke = 0;
    size_t point = 0;
    float left = 0.0f;      // distance to the next stamp
    unsigned stamps = 0;    // of this stroke
    bool wanted = false;    // asked for since the last time
    bool fine = false;      // its smaller copies are up to date
    int last_use = 0;
};

std::map<int, Canvas> g_canvases;
int g_round = 0;

float Chance(unsigned a, unsigned b) {
    unsigned h = a * 374761393u + b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}

void Stamp(const BrushStroke& s, size_t number, unsigned count, Vector2 at, float heading) {
    const Brush& b = BrushAt(s.brush);
    const float w = static_cast<float>(s.size);
    const unsigned seed = static_cast<unsigned>(number) * 8191u + count;
    float turn = b.angle;
    if (b.turn == Brush::Turn::ALONG) turn += heading;
    else if (b.turn == Brush::Turn::ANY) turn += Chance(seed, 1u) * 360.0f;
    at.x += (Chance(seed, 2u) - 0.5f) * 2.0f * b.scatter * w;
    at.y += (Chance(seed, 3u) - 0.5f) * 2.0f * b.scatter * w;
    rlPushMatrix();
    rlTranslatef(at.x, at.y, 0.0f);
    rlRotatef(turn, 0.0f, 0.0f, 1.0f);
    DrawVinylQuad(b.shape, w, w * b.tall, false, s.rub ? BLACK : WHITE);
    rlPopMatrix();
}

bool UpToDate(const Canvas& c, const HandPainting& p) {
    if (c.target.id == 0 || c.redo != p.redo) return false;
    if (c.stroke >= p.strokes.size()) return true;
    return p.live && c.stroke + 1 == p.strokes.size() && c.point >= p.strokes.back().path.size();
}

void Paint(Canvas& c, const HandPainting& p) {
    if (c.target.id == 0) {
        c.target = LoadRenderTexture(HandPainting::kWide, HandPainting::kTall);
        if (c.target.id == 0) return;
        SetTextureWrap(c.target.texture, TEXTURE_WRAP_CLAMP);
        c.redo = -1;
    }
    BeginTextureMode(c.target);
    if (c.redo != p.redo) {
        ClearBackground(BLACK);
        c.redo = p.redo;
        c.stroke = c.point = 0;
        c.stamps = 0;
        c.left = 0.0f;
    }
    BeginVinylShader();
    for (; c.stroke < p.strokes.size(); ++c.stroke, c.point = 0, c.stamps = 0, c.left = 0.0f) {
        const BrushStroke& s = p.strokes[c.stroke];
        const float step = std::max(1.0f, BrushAt(s.brush).step * static_cast<float>(s.size));
        for (; c.point < s.path.size(); ++c.point) {
            const Vector2 to{static_cast<float>(s.path[c.point][0]), static_cast<float>(s.path[c.point][1])};
            if (c.point == 0) {
                // The first stamp already looks towards where the brush goes: it waits for the second point
                if (s.path.size() == 1 && p.live && BrushAt(s.brush).turn == Brush::Turn::ALONG) break;
                float heading = 0.0f;
                if (s.path.size() > 1) heading = std::atan2(static_cast<float>(s.path[1][1]) - to.y, static_cast<float>(s.path[1][0]) - to.x) * RAD2DEG;
                Stamp(s, c.stroke, c.stamps++, to, heading);
                c.left = step;
                continue;
            }
            const Vector2 from{static_cast<float>(s.path[c.point - 1][0]), static_cast<float>(s.path[c.point - 1][1])};
            const float far = std::hypot(to.x - from.x, to.y - from.y);
            const float heading = std::atan2(to.y - from.y, to.x - from.x) * RAD2DEG;
            while (c.left <= far && far > 0.0f) {
                const float k = c.left / far;
                Stamp(s, c.stroke, c.stamps++, Vector2{from.x + (to.x - from.x) * k, from.y + (to.y - from.y) * k}, heading);
                c.left += step;
            }
            c.left -= far;
        }
        // The one under the brush goes on growing
        if (p.live && c.stroke + 1 == p.strokes.size()) break;
    }
    EndShaderMode();
    EndTextureMode();
    c.fine = false;
}

}  // namespace

const Brush& BrushAt(int i) {
    using Turn = Brush::Turn;
    static const Brush kBrushes[kBrushCount] = {
        {"Redondo", "circle", 1.0f, 0.06f, Turn::NONE, 0.0f, 0.0f},
        {"Quadrado", "square", 1.0f, 0.06f, Turn::ALONG, 0.0f, 0.0f},
        {"Marcador", "square", 0.20f, 0.03f, Turn::NONE, -45.0f, 0.0f},
        {"Três riscas", "triple", 1.0f, 0.10f, Turn::ALONG, 0.0f, 0.0f},
        {"Spray", "spray", 0.8f, 0.30f, Turn::ANY, 0.0f, 0.12f},
        {"Salpicos", "splat", 1.0f, 0.95f, Turn::ANY, 0.0f, 0.20f},
        {"Fumo", "smoke", 0.55f, 0.55f, Turn::ANY, 0.0f, 0.10f},
        {"Estrelas", "star5", 1.0f, 1.25f, Turn::ANY, 0.0f, 0.10f},
        {"Losangos", "diamond", 0.7f, 1.10f, Turn::ALONG, 0.0f, 0.0f},
        {"Estilhaços", "triangle", 1.0f, 0.70f, Turn::ANY, 0.0f, 0.45f},
        {"Gotas", "drop", 1.0f, 1.15f, Turn::ALONG, -90.0f, 0.0f},
        {"Folhas", "leaf", 1.0f, 0.80f, Turn::ANY, 0.0f, 0.25f},
    };
    return kBrushes[std::clamp(i, 0, kBrushCount - 1)];
}

Texture2D HandPaintingTexture(const std::shared_ptr<const HandPainting>& painting) {
    if (painting == nullptr) return Texture2D{};
    Canvas& c = g_canvases[painting->id];
    c.painting = painting;
    c.wanted = true;
    c.last_use = g_round;
    return c.target.texture;
}

void PaintByHand() {
    ++g_round;
#if defined(__ANDROID__) || defined(__SWITCH__)
    constexpr size_t kMost = 8;
#else
    constexpr size_t kMost = 24;
#endif
    for (auto it = g_canvases.begin(); it != g_canvases.end();) {
        const std::shared_ptr<const HandPainting> p = it->second.painting.lock();
        // The ones that no car has any more, and the ones nobody has looked at for the longest time
        bool drop = p == nullptr;
        if (!drop && g_canvases.size() > kMost && it->second.last_use + 2 < g_round) {
            drop = std::none_of(g_canvases.begin(), g_canvases.end(), [&](const auto& other) { return other.second.last_use < it->second.last_use; });
        }
        if (drop) {
            if (it->second.target.id != 0) UnloadRenderTexture(it->second.target);
            it = g_canvases.erase(it);
            continue;
        }
        Canvas& c = it->second;
        if (c.wanted) {
            c.wanted = false;
            if (!UpToDate(c, *p)) Paint(c, *p);
            if (!c.fine && c.target.id != 0) {
                if (p->live) {
                    SetTextureFilter(c.target.texture, TEXTURE_FILTER_BILINEAR);
                } else {
                    GenTextureMipmaps(&c.target.texture);
                    SetTextureFilter(c.target.texture, TEXTURE_FILTER_TRILINEAR);
                    c.fine = true;
                }
            }
        }
        ++it;
    }
}

void UnloadHandPaintings() {
    for (auto& [id, c] : g_canvases) {
        if (c.target.id != 0) UnloadRenderTexture(c.target);
    }
    g_canvases.clear();
}

}  // namespace drag
