#include "vinyl_art.h"
#include "hand_paint.h"

#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace drag {

namespace {

Texture2D g_atlas{};
VinylCatalog g_catalog;
Shader g_icon_sh{};

}  // namespace

// How much of the pixel the shape covers. Small letters are many texels to a pixel, so each pixel looks at several places.
const char* const kVinylEdgeGlsl =
    "#ifndef TAPS\n"
    "#define TAPS 2\n"
    "#endif\n"
    "float vinylCover(sampler2D shapes, vec2 uv){\n"
    "#if defined(GL_ES) && !defined(GL_OES_standard_derivatives)\n"
    "  return clamp((TEX(shapes,uv).r-0.5)*9.0+0.5,0.0,1.0);\n"
    "#else\n"
    "  float n=float(TAPS); float bias=-log2(n);\n"
    "  vec2 dx=dFdx(uv)/n; vec2 dy=dFdy(uv)/n;\n"
    "  float soft=max(fwidth(TEX(shapes,uv,bias).r)/n,0.002);\n"
    "  float sum=0.0;\n"
    "  for(int i=0;i<TAPS;i++) for(int k=0;k<TAPS;k++){\n"
    "    vec2 at=vec2(float(i),float(k))-0.5*(n-1.0);\n"
    "    sum+=clamp((TEX(shapes,uv+dx*at.x+dy*at.y,bias).r-0.5)/soft+0.5,0.0,1.0);\n"
    "  }\n"
    "  return sum/(n*n);\n"
    "#endif\n"
    "}\n";

void SetVinylAtlas(Texture2D atlas, const VinylCatalog& catalog) {
    g_atlas = atlas;
    g_catalog = catalog;
    GenTextureMipmaps(&g_atlas);
    SetTextureFilter(g_atlas, TEXTURE_FILTER_TRILINEAR);
    SetTextureFilter(g_atlas, TEXTURE_FILTER_ANISOTROPIC_8X);  // wide shapes come squeezed in square cells: keeps small letters sharp
    SetTextureWrap(g_atlas, TEXTURE_WRAP_CLAMP);
    const int ver = rlGetVersion();
    const bool es2 = (ver == RL_OPENGL_ES_20 || ver == RL_OPENGL_ES_30);
    const std::string head =
        es2 ? "#version 100\n#extension GL_OES_standard_derivatives : enable\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\nvarying vec2 fragTexCoord; varying vec4 fragColor;\n#define TEX texture2D\n#define OUT gl_FragColor\n"
            : "#version 330\nin vec2 fragTexCoord; in vec4 fragColor; out vec4 finalColor;\n#define TEX texture\n#define OUT finalColor\n";
    const std::string body = std::string("#define TAPS 4\n") + kVinylEdgeGlsl +
                             "uniform sampler2D texture0;\n"
                             "void main(){ OUT=vec4(fragColor.rgb,fragColor.a*vinylCover(texture0,fragTexCoord)); }\n";
    g_icon_sh = LoadShaderFromMemory(nullptr, (head + body).c_str());
}

void UnloadVinylArt() {
    UnloadHandPaintings();
    if (g_atlas.id == 0) return;
    UnloadTexture(g_atlas);
    UnloadShader(g_icon_sh);
    g_atlas = Texture2D{};
}

bool HasVinylAtlas() { return g_atlas.id != 0; }
Texture2D GetVinylAtlasTexture() { return g_atlas; }

VinylCell FindVinylCell(const std::string& shape) {
    VinylCell out;
    const VinylShapeDef* def = g_catalog.Find(shape);
    if (def == nullptr || g_atlas.id == 0) return out;
    const float cell = static_cast<float>(g_catalog.cell);
    const float w = static_cast<float>(g_atlas.width);
    const float h = static_cast<float>(g_atlas.height);
    out.uv = Rectangle{static_cast<float>(def->cell % g_catalog.columns) * cell / w, static_cast<float>(def->cell / g_catalog.columns) * cell / h, cell / w, cell / h};
    out.grow = cell / (cell - 2.0f * static_cast<float>(g_catalog.margin));
    return out;
}

namespace {

// `src` of a sheet over the box, with its corners where they were taken. `grow`: how much larger than the box the piece is
void DrawBent(const Texture2D& sheet, Rectangle src, float grow, float width, float height, bool mirrored, Color color, const VinylCorners& corners) {
    const float w = width * grow;
    const float h = height * grow;
    if (corners.Square()) {
        DrawTexturePro(sheet, Rectangle{src.x, src.y, mirrored ? -src.width : src.width, src.height}, Rectangle{0.0f, 0.0f, w, h}, Vector2{w * 0.5f, h * 0.5f}, 0.0f, color);
        return;
    }
    // Corners out of place: a small net follows them, so the drawing bends without a crease
    // One that crosses itself needs a finer net, where the crossing falls inside a mesh
    const bool plain = corners.Convex();
    const int net = plain ? 10 : 20;
    auto at = [&](int i, int k) {
        const float u = 0.5f + (static_cast<float>(i) / static_cast<float>(net) - 0.5f) * grow;
        const float v = 0.5f + (static_cast<float>(k) / static_cast<float>(net) - 0.5f) * grow;
        const float share[VinylCorners::COUNT] = {(1.0f - u) * (1.0f - v), u * (1.0f - v), u * v, (1.0f - u) * v};
        Vector2 p{0.0f, 0.0f};
        for (int c = 0; c < VinylCorners::COUNT; ++c) {
            p.x += share[c] * corners.X(c) * width;
            p.y += share[c] * corners.Y(c) * height;
        }
        return p;
    };
    const auto put = [&](int i, int k, Vector2 p) {
        const float u = static_cast<float>(i) / static_cast<float>(net), v = static_cast<float>(k) / static_cast<float>(net);
        rlTexCoord2f((src.x + (mirrored ? 1.0f - u : u) * src.width) / static_cast<float>(sheet.width), (src.y + v * src.height) / static_cast<float>(sheet.height));
        rlVertex2f(p.x, p.y);
    };
    rlSetTexture(sheet.id);
    rlBegin(RL_QUADS);
    rlColor4ub(color.r, color.g, color.b, color.a);
    rlNormal3f(0.0f, 0.0f, 1.0f);
    for (int i = 0; i < net; ++i) {
        for (int k = 0; k < net; ++k) {
            static constexpr int kTurn[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};
            Vector2 p[4];
            for (int t = 0; t < 4; ++t) p[t] = at(i + kTurn[t][0], k + kTurn[t][1]);
            if (plain) {
                for (int t = 0; t < 4; ++t) put(i + kTurn[t][0], k + kTurn[t][1], p[t]);
                continue;
            }
            // Past the crossing the net is seen from behind: each half goes round the way that shows
            static constexpr int kHalf[2][3] = {{0, 1, 2}, {0, 2, 3}};
            for (const auto& h : kHalf) {
                const float round = (p[h[1]].x - p[h[0]].x) * (p[h[2]].y - p[h[0]].y) - (p[h[1]].y - p[h[0]].y) * (p[h[2]].x - p[h[0]].x);
                const int order[4] = {h[0], round > 0.0f ? h[2] : h[1], round > 0.0f ? h[1] : h[2], round > 0.0f ? h[1] : h[2]};
                for (int t : order) put(i + kTurn[t][0], k + kTurn[t][1], p[t]);
            }
        }
    }
    rlEnd();
    rlSetTexture(0);
}

}  // namespace

void DrawVinylQuad(const std::string& shape, float width, float height, bool mirrored, Color color, const VinylCorners& corners) {
    const VinylShapeDef* def = g_catalog.Find(shape);
    if (def == nullptr || g_atlas.id == 0) return;
    const float cell = static_cast<float>(g_catalog.cell);
    const Rectangle src{static_cast<float>(def->cell % g_catalog.columns) * cell, static_cast<float>(def->cell / g_catalog.columns) * cell, cell, cell};
    DrawBent(g_atlas, src, cell / (cell - 2.0f * static_cast<float>(g_catalog.margin)), width, height, mirrored, color, corners);
}

void DrawVinylLayer(const VinylLayer& layer, float width, float height, Color color) {
    if (layer.painting == nullptr) {
        DrawVinylQuad(layer.shape, width, height, layer.mirrored, color, layer.corners);
        return;
    }
    const Texture2D sheet = HandPaintingTexture(layer.painting);
    if (sheet.id == 0) return;
    // What is drawn away from the screen is kept upside down
    const float tall = static_cast<float>(sheet.height);
    DrawBent(sheet, Rectangle{0.0f, layer.corners.Square() ? 0.0f : tall, static_cast<float>(sheet.width), -tall}, 1.0f, width, height, layer.mirrored, color, layer.corners);
}

void BeginVinylShader() { BeginShaderMode(g_icon_sh); }

void DrawVinylLayerFlat(const VinylLayer& layer, float width, float height, Color color) {
    if (g_atlas.id == 0) return;
    BeginVinylShader();
    DrawVinylLayer(layer, width, height, color);
    EndShaderMode();
}

void DrawVinylLayerIcon(const VinylLayer& layer, Rectangle box, Color color) {
    if (layer.painting == nullptr) {
        DrawVinylIcon(layer.shape, box, color, layer.corners);
        return;
    }
    const float w = std::min(box.width, box.height * 2.0f);
    rlPushMatrix();
    rlTranslatef(box.x + box.width * 0.5f, box.y + box.height * 0.5f, 0.0f);
    VinylLayer plain;
    plain.painting = layer.painting;
    DrawVinylLayerFlat(plain, w, w * 0.5f, color);
    rlPopMatrix();
}

void DrawVinylFlat(const std::string& shape, float width, float height, bool mirrored, Color color, const VinylCorners& corners) {
    if (g_atlas.id == 0) return;
    BeginShaderMode(g_icon_sh);
    DrawVinylQuad(shape, width, height, mirrored, color, corners);
    EndShaderMode();
}

void DrawVinylIcon(const std::string& shape, Rectangle box, Color color, const VinylCorners& corners) {
    const VinylShapeDef* def = g_catalog.Find(shape);
    if (def == nullptr || g_atlas.id == 0) return;
    // Long stripes would be hairlines in a square box: keep them readable
    const float aspect = std::clamp(def->width_m / std::max(0.01f, def->height_m), 0.4f, 4.5f);
    float x0 = corners.X(0), x1 = x0, y0 = corners.Y(0), y1 = y0;
    for (int c = 1; c < VinylCorners::COUNT; ++c) {
        x0 = std::min(x0, corners.X(c));
        x1 = std::max(x1, corners.X(c));
        y0 = std::min(y0, corners.Y(c));
        y1 = std::max(y1, corners.Y(c));
    }
    const float across = std::max(0.2f, x1 - x0), tall = std::max(0.2f, y1 - y0);
    const float w = std::min(box.width / across, box.height / tall * aspect);
    const float h = w / aspect;
    rlPushMatrix();
    rlTranslatef(box.x + box.width * 0.5f - (x0 + x1) * 0.5f * w, box.y + box.height * 0.5f - (y0 + y1) * 0.5f * h, 0.0f);
    DrawVinylFlat(shape, w, h, false, color, corners);
    rlPopMatrix();
}

}  // namespace drag
