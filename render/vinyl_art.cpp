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
    if (g_atlas.id == 0) return;
    UnloadTexture(g_atlas);
    UnloadShader(g_icon_sh);
    g_atlas = Texture2D{};
}

bool HasVinylAtlas() { return g_atlas.id != 0; }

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
