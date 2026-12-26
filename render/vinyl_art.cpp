#include "vinyl_art.h"

#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace drag {

namespace {

Texture2D g_atlas{};
VinylCatalog g_catalog;
Shader g_icon_sh{};

}  // namespace

const char* const kVinylEdgeGlsl =
    "float vinylEdge(float v){\n"
    "#if defined(GL_ES) && !defined(GL_OES_standard_derivatives)\n"
    "  return clamp((v-0.5)*9.0+0.5,0.0,1.0);\n"
    "#else\n"
    "  return clamp((v-0.5)/max(fwidth(v),0.002)+0.5,0.0,1.0);\n"
    "#endif\n"
    "}\n";

void SetVinylAtlas(Texture2D atlas, const VinylCatalog& catalog) {
    g_atlas = atlas;
    g_catalog = catalog;
    GenTextureMipmaps(&g_atlas);
    SetTextureFilter(g_atlas, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(g_atlas, TEXTURE_WRAP_CLAMP);
    const int ver = rlGetVersion();
    const bool es2 = (ver == RL_OPENGL_ES_20 || ver == RL_OPENGL_ES_30);
    const std::string head =
        es2 ? "#version 100\n#extension GL_OES_standard_derivatives : enable\nprecision mediump float;\nvarying vec2 fragTexCoord; varying vec4 fragColor;\n#define TEX texture2D\n#define OUT gl_FragColor\n"
            : "#version 330\nin vec2 fragTexCoord; in vec4 fragColor; out vec4 finalColor;\n#define TEX texture\n#define OUT finalColor\n";
    const std::string body = std::string(kVinylEdgeGlsl) +
                             "uniform sampler2D texture0;\n"
                             "void main(){ OUT=vec4(fragColor.rgb,fragColor.a*vinylEdge(TEX(texture0,fragTexCoord).r)); }\n";
    g_icon_sh = LoadShaderFromMemory(nullptr, (head + body).c_str());
}

void UnloadVinylArt() {
    if (g_atlas.id == 0) return;
    UnloadTexture(g_atlas);
    UnloadShader(g_icon_sh);
    g_atlas = Texture2D{};
}

bool HasVinylAtlas() { return g_atlas.id != 0; }

void DrawVinylQuad(const std::string& shape, float width, float height, bool mirrored, Color color) {
    const VinylShapeDef* def = g_catalog.Find(shape);
    if (def == nullptr || g_atlas.id == 0) return;
    const float cell = static_cast<float>(g_catalog.cell);
    const float grow = cell / (cell - 2.0f * static_cast<float>(g_catalog.margin));
    const Rectangle src{static_cast<float>(def->cell % g_catalog.columns) * cell, static_cast<float>(def->cell / g_catalog.columns) * cell,
                        mirrored ? -cell : cell, cell};
    const float w = width * grow;
    const float h = height * grow;
    DrawTexturePro(g_atlas, src, Rectangle{0.0f, 0.0f, w, h}, Vector2{w * 0.5f, h * 0.5f}, 0.0f, color);
}

void DrawVinylFlat(const std::string& shape, float width, float height, bool mirrored, Color color) {
    if (g_atlas.id == 0) return;
    BeginShaderMode(g_icon_sh);
    DrawVinylQuad(shape, width, height, mirrored, color);
    EndShaderMode();
}

void DrawVinylIcon(const std::string& shape, Rectangle box, Color color) {
    const VinylShapeDef* def = g_catalog.Find(shape);
    if (def == nullptr || g_atlas.id == 0) return;
    // Long stripes would be hairlines in a square box: keep them readable
    const float aspect = std::clamp(def->width_m / std::max(0.01f, def->height_m), 0.4f, 4.5f);
    const float w = std::min(box.width, box.height * aspect);
    const float h = w / aspect;
    rlPushMatrix();
    rlTranslatef(box.x + box.width * 0.5f, box.y + box.height * 0.5f, 0.0f);
    DrawVinylFlat(shape, w, h, false, color);
    rlPopMatrix();
}

}  // namespace drag
