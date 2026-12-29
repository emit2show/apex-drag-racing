#include "wheel_art.h"

#include <rlgl.h>
#include <algorithm>
#include <string>

namespace drag {

namespace {

Texture2D g_atlas{};
WheelArtSheet g_sheet;
Shader g_paint_sh{};
int g_loc_color = -1;
int g_loc_gain = -1;

const char* kPaintRimFs =
    "uniform sampler2D texture0; uniform vec3 uColor; uniform float uGain;\n"
    "void main(){\n"
    "  vec4 t=TEX(texture0,fragTexCoord);\n"
    "  if(t.a<0.01) discard;\n"
    "  float l=dot(t.rgb,vec3(0.30,0.55,0.15))*uGain;\n"
    "  float contrast=smoothstep(0.08,1.08,l)*1.18;\n"
    "  float spec=smoothstep(1.02,1.52,l);\n"
    "  vec3 c=uColor*mix(0.24,1.26,clamp(contrast,0.0,1.0))+vec3(0.58,0.60,0.64)*spec;\n"
    "  OUT=vec4(c*fragColor.rgb,t.a*fragColor.a);\n"
    "}\n";

const char* kFactoryRimFs =
    "uniform sampler2D texture0;\n"
    "void main(){\n"
    "  vec4 t=TEX(texture0,fragTexCoord);\n"
    "  if(t.a<0.01) discard;\n"
    "  float l=dot(t.rgb,vec3(0.30,0.55,0.15));\n"
    "  // Subtle machined-alloy micro-contrast & specular pop on factory wheels\n"
    "  vec3 c=mix(t.rgb*0.92, t.rgb*1.12+vec3(0.06,0.065,0.075), smoothstep(0.45,0.92,l));\n"
    "  OUT=vec4(c*fragColor.rgb,t.a*fragColor.a);\n"
    "}\n";

Shader g_factory_sh{};

const WheelArtDef* FindWheel(int art_rim) {
    const size_t i = static_cast<size_t>(art_rim - kFirstArtRim);
    if (art_rim < kFirstArtRim || i >= g_sheet.wheels.size() || !g_sheet.wheels[i].valid) return nullptr;
    return &g_sheet.wheels[i];
}

}  // namespace

void SetWheelAtlas(Texture2D atlas, const WheelArtSheet& sheet) {
    g_sheet = sheet;
    g_atlas = atlas;
    GenTextureMipmaps(&g_atlas);
    SetTextureFilter(g_atlas, TEXTURE_FILTER_TRILINEAR);
    const int ver = rlGetVersion();
    const bool es2 = (ver == RL_OPENGL_ES_20 || ver == RL_OPENGL_ES_30);
    const std::string head = es2 ? "#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord; varying vec4 fragColor;\n#define TEX texture2D\n#define OUT gl_FragColor\n"
                                 : "#version 330\nin vec2 fragTexCoord; in vec4 fragColor; out vec4 finalColor;\n#define TEX texture\n#define OUT finalColor\n";
    g_paint_sh = LoadShaderFromMemory(nullptr, (head + kPaintRimFs).c_str());
    g_factory_sh = LoadShaderFromMemory(nullptr, (head + kFactoryRimFs).c_str());
    g_loc_color = GetShaderLocation(g_paint_sh, "uColor");
    g_loc_gain = GetShaderLocation(g_paint_sh, "uGain");
}

void UnloadWheelArt() {
    if (g_atlas.id == 0) return;
    UnloadTexture(g_atlas);
    UnloadShader(g_paint_sh);
    UnloadShader(g_factory_sh);
    g_atlas = Texture2D{};
}

bool HasWheelAtlas() { return g_atlas.id != 0; }

bool DrawRimArt(int art_rim, Vector2 center, float rim_r, float rotation_rad, Color paint, float ambient) {
    const WheelArtDef* w = FindWheel(art_rim);
    if (w == nullptr || g_atlas.id == 0) return false;
    const int i = art_rim - kFirstArtRim;
    const float cell = static_cast<float>(g_sheet.cell);
    const Rectangle src{static_cast<float>(i % g_sheet.columns) * cell, static_cast<float>(i / g_sheet.columns) * cell, cell, cell};
    const float size = rim_r * cell / static_cast<float>(g_sheet.rim_px);
    const unsigned char a = static_cast<unsigned char>(std::clamp(ambient, 0.0f, 1.0f) * 255.0f);
    if (paint.a != 0) {
        const float rgb[3] = {paint.r / 255.0f, paint.g / 255.0f, paint.b / 255.0f};
        const float gain = 0.95f / std::max(0.12f, w->metal);
        SetShaderValue(g_paint_sh, g_loc_color, rgb, SHADER_UNIFORM_VEC3);
        SetShaderValue(g_paint_sh, g_loc_gain, &gain, SHADER_UNIFORM_FLOAT);
        BeginShaderMode(g_paint_sh);
    } else if (g_factory_sh.id != 0) {
        BeginShaderMode(g_factory_sh);
    }
    DrawTexturePro(g_atlas, src, Rectangle{center.x, center.y, size, size}, Vector2{size * 0.5f, size * 0.5f}, rotation_rad * RAD2DEG, Color{a, a, a, 255});
    if (paint.a != 0 || g_factory_sh.id != 0) EndShaderMode();
    return true;
}

Color RimArtAverage(int art_rim) {
    const WheelArtDef* w = FindWheel(art_rim);
    return w != nullptr ? w->average.ToRaylib() : Color{170, 174, 180, 255};
}

}  // namespace drag
