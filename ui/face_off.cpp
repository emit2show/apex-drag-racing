#include "face_off.h"
#include "../render/fx_textures.h"
#include "../core/video.h"

#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace drag {

namespace {

// Places on the pictures of the workshop
constexpr float kRoomW = 1600.0f, kRoomH = 900.0f;
constexpr Rectangle kDoor{383.0f, 158.0f, 834.0f, 402.0f};
constexpr float kGround = 668.0f;
// The picture each car is painted on first, to be shown as a shape or turned around
constexpr int kPicW = 660, kPicH = 300;
constexpr float kPicGround = 262.0f, kPicMargin = 30.0f;
constexpr float kCarOnRoom = 0.95f;                 // of the size it has there

// Only the shape of a picture, in one colour
constexpr const char* kShapeFs =
#if defined(__SWITCH__) || defined(__ANDROID__)
    "#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord;varying vec4 fragColor;uniform sampler2D texture0;\n"
    "void main(){float a=smoothstep(0.05,0.55,texture2D(texture0,fragTexCoord).a);gl_FragColor=vec4(fragColor.rgb,fragColor.a*a);}";
#else
    "#version 330\nin vec2 fragTexCoord;in vec4 fragColor;uniform sampler2D texture0;out vec4 finalColor;\n"
    "void main(){float a=smoothstep(0.05,0.55,texture(texture0,fragTexCoord).a);finalColor=vec4(fragColor.rgb,fragColor.a*a);}";
#endif

// Bright where it starts and nothing at its end
void DrawRay(Vector2 from, Vector2 a, Vector2 b, Color c) {
    rlBegin(RL_TRIANGLES);
    for (const bool other : {false, true}) {
        rlColor4ub(c.r, c.g, c.b, c.a);
        rlVertex2f(from.x, from.y);
        rlColor4ub(c.r, c.g, c.b, 0);
        rlVertex2f(other ? b.x : a.x, other ? b.y : a.y);
        rlVertex2f(other ? a.x : b.x, other ? a.y : b.y);
    }
    rlEnd();
}

float Ease(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

void FaceOff::Unload() {
    if (!IsWindowReady()) return;
    if (open_.id != 0) UnloadTexture(open_);
    if (closed_.id != 0) UnloadTexture(closed_);
    open_ = closed_ = Texture2D{};
    if (tried_) UnloadShader(shape_);
    shape_ = Shader{};
    for (RenderTexture2D& p : pictures_) {
        if (p.id != 0) UnloadRenderTexture(p);
        p = RenderTexture2D{};
    }
    tried_ = false;
}

void FaceOff::Paint(const GameDatabase& db, CarRenderer& cars, const OwnedCar& car, float ppm, RenderTexture2D& on) const {
    if (on.id == 0) {
        on = LoadRenderTexture(static_cast<int>(kPicW * scale_), static_cast<int>(kPicH * scale_));
        SetTextureFilter(on.texture, TEXTURE_FILTER_BILINEAR);
    }
    const CarDef* const def = db.FindCar(car.car_id);
    const float len = def != nullptr ? def->visual.length_m : 4.4f;
    CarRenderPose pose;
    pose.px_per_meter = ppm;
    pose.rear_bumper_screen_x = static_cast<float>(kPicW) - kPicMargin - len * ppm;     // the nose is always at the same place
    pose.ground_screen_y = kPicGround;
    pose.beam = false;
    BeginTextureMode(on);
    ClearBackground(BLANK);
    Camera2D larger{};
    larger.zoom = scale_;
    BeginMode2D(larger);
    cars.DrawCar(db, car, pose);
    EndMode2D();
    EndTextureMode();
}

void FaceOff::Draw(const GameDatabase& db, CarRenderer& cars, const OwnedCar& mine, const OwnedCar* theirs, const Rectangle& view, float reveal, float time) {
    if (!tried_) {
        tried_ = true;
        const auto load = [](const char* path) {
            Image img = FindSpriteImage(path);
            if (img.data == nullptr) return Texture2D{};
            const Texture2D t = LoadTextureFromImage(img);
            UnloadImage(img);
            SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
            return t;
        };
        open_ = load("assets/scenery/lobby_aberto.png");
        closed_ = load("assets/scenery/lobby_fechado.png");
        shape_ = LoadShaderFromMemory(nullptr, kShapeFs);
    }
    const auto length = [&db](const OwnedCar& c) {
        const CarDef* const def = db.FindCar(c.car_id);
        return def != nullptr ? def->visual.length_m : 4.4f;
    };
    const float ppm = (static_cast<float>(kPicW) - 2.0f * kPicMargin) / std::max(4.5f, std::max(length(mine), theirs != nullptr ? length(*theirs) : 0.0f));
    if (const float scale = std::clamp(Video::Scale(), 1.0f, 3.0f); scale != scale_) {
        scale_ = scale;
        for (RenderTexture2D& p : pictures_) {
            if (p.id != 0) UnloadRenderTexture(p);
            p = RenderTexture2D{};
        }
    }
    Paint(db, cars, mine, ppm, pictures_[0]);
    if (theirs != nullptr) Paint(db, cars, *theirs, ppm, pictures_[1]);

    const float door = Ease(reveal / 0.62f);
    const float light = Ease((reveal - 0.40f) / 0.60f);

    // The piece of the room that fits, always with the ground where the cars stand
    const float s = view.width / kRoomW;
    const float band = std::min(kRoomH, view.height / s);
    const float top = std::clamp(kGround - 0.88f * band, 0.0f, kRoomH - band);
    const auto at = [&](float x, float y) { return Vector2{view.x + x * s, view.y + (y - top) * s}; };
    const float foot = view.y + view.height;
    DrawRectangleRec(view, Color{8, 10, 15, 255});
    const auto room = [&](const Texture2D& t, Color c) {
        if (t.id != 0) DrawTexturePro(t, Rectangle{0.0f, top * static_cast<float>(t.height) / kRoomH, static_cast<float>(t.width), band * static_cast<float>(t.height) / kRoomH}, view, Vector2{0.0f, 0.0f}, 0.0f, c);
    };
    if (light < 1.0f) room(open_, WHITE);
    if (door > 0.0f && light < 1.0f && closed_.id != 0) {
        // What has come down of the door is its lower part
        const float down = kDoor.height * door;
        const float cut = std::max(0.0f, top - kDoor.y);
        if (down > cut) {
            const Vector2 a = at(kDoor.x, kDoor.y + cut);
            const float k = static_cast<float>(closed_.width) / kRoomW;
            const unsigned char dim = static_cast<unsigned char>(70.0f + 185.0f * light);
            DrawTexturePro(closed_, Rectangle{kDoor.x * k, (kDoor.y + kDoor.height - down + cut) * k, kDoor.width * k, (down - cut) * k}, Rectangle{a.x, a.y, kDoor.width * s, (down - cut) * s}, Vector2{0.0f, 0.0f}, 0.0f, Color{dim, dim, dim, 255});
        }
    }
    if (light > 0.0f) room(closed_, Color{255, 255, 255, static_cast<unsigned char>(255.0f * light)});

    // The light from outside: it spreads around the cars and turns slowly
    const float glare = 1.0f - door;
    const Vector2 sun = at(kDoor.x + kDoor.width * 0.5f, kDoor.y + kDoor.height * 0.62f);
    if (glare > 0.01f) {
        BeginBlendMode(BLEND_ADDITIVE);
        for (int i = 0; i < 18; ++i) {
            const float a = -PI + PI * (static_cast<float>(i) + 0.5f) / 18.0f + 0.05f * std::sin(time * 0.35f + static_cast<float>(i) * 1.7f);
            const float wide = 0.022f + 0.030f * (0.5f + 0.5f * std::sin(static_cast<float>(i) * 2.39f + time * 0.6f));
            const float far = view.width * (0.34f + 0.12f * std::sin(static_cast<float>(i) * 4.1f));
            const auto tip = [&](float b) { return Vector2{std::clamp(sun.x + std::cos(b) * far, view.x, view.x + view.width), std::clamp(sun.y + std::sin(b) * far, view.y, foot)}; };
            DrawRay(sun, tip(a - wide), tip(a + wide), Color{190, 214, 255, static_cast<unsigned char>(glare * 96.0f)});
        }
        DrawGlow(sun, kDoor.width * 0.62f * s, std::min(kDoor.height * 0.70f * s, std::max(40.0f, sun.y - view.y)), Color{206, 224, 255, static_cast<unsigned char>(150.0f * glare)});
        EndBlendMode();
    }

    for (int i = 0; i < 2; ++i) {
        if (i == 1 && theirs == nullptr) break;
        const Texture2D& t = pictures_[static_cast<size_t>(i)].texture;
        const bool turned = i == 1;
        const float w = static_cast<float>(kPicW) * kCarOnRoom * s, h = static_cast<float>(kPicH) * kCarOnRoom * s;
        // Noses a hand apart, in the middle of the door
        const float nose = view.x + view.width * 0.5f + (turned ? 1.0f : -1.0f) * 20.0f * s;
        const float x = turned ? nose - kPicMargin * kCarOnRoom * s : nose + kPicMargin * kCarOnRoom * s - w;
        const float ground = at(0.0f, kGround).y;
        const float y = ground - kPicGround * kCarOnRoom * s;
        const Rectangle all{0.0f, 0.0f, static_cast<float>(turned ? -t.width : t.width), static_cast<float>(-t.height)};
        // On the polished floor
        const float room_below = std::min(kPicGround * kCarOnRoom * s, foot - ground);
        if (room_below > 2.0f) {
            const float part = room_below / (kCarOnRoom * s);
            const float shade = 0.30f + 0.70f * light;
            const unsigned char c = static_cast<unsigned char>(255.0f * light);
            DrawTexturePro(t, Rectangle{0.0f, static_cast<float>(t.height) - kPicGround * scale_, all.width, part * scale_}, Rectangle{x, ground, w, room_below}, Vector2{0.0f, 0.0f}, 0.0f, Color{c, c, c, static_cast<unsigned char>(120.0f * (1.25f - shade))});
        }
        if (light < 1.0f) {
            // The light catches the edges of the bodywork
            BeginShaderMode(shape_);
            const unsigned char rim = static_cast<unsigned char>(120.0f * (1.0f - light) * (0.20f + 0.80f * glare));
            for (const Vector2 off : {Vector2{0.0f, -1.8f}, Vector2{turned ? -1.6f : 1.6f, -1.2f}, Vector2{turned ? 1.4f : -1.4f, -1.0f}}) DrawTexturePro(t, all, Rectangle{x + off.x, y + off.y, w, h}, Vector2{0.0f, 0.0f}, 0.0f, Color{206, 224, 255, rim});
            DrawTexturePro(t, all, Rectangle{x, y, w, h}, Vector2{0.0f, 0.0f}, 0.0f, Color{4, 5, 9, 255});
            EndShaderMode();
        }
        if (light > 0.0f) DrawTexturePro(t, all, Rectangle{x, y, w, h}, Vector2{0.0f, 0.0f}, 0.0f, Color{255, 255, 255, static_cast<unsigned char>(255.0f * light)});
    }
    if (glare > 0.01f) {
        // And some of it comes over them, towards whoever is looking
        BeginBlendMode(BLEND_ADDITIVE);
        DrawGlow(Vector2{sun.x, view.y + view.height * 0.5f}, view.width * 0.42f, view.height * 0.5f, Color{170, 196, 255, static_cast<unsigned char>(46.0f * glare)});
        for (int i = 0; i < 40; ++i) {
            const float a = std::fmod(std::sin(static_cast<float>(i) * 12.9898f) * 43758.547f, 1.0f), b = std::fmod(std::sin(static_cast<float>(i) * 78.233f) * 12543.853f, 1.0f);
            const float px = view.x + view.width * (0.5f + 0.42f * a) + std::sin(time * 0.4f + static_cast<float>(i)) * 14.0f;
            const float py = view.y + view.height * (0.5f + 0.44f * b) - std::fmod(time * 3.0f, 8.0f);
            DrawGlow(Vector2{px, py}, 3.0f, 3.0f, Color{214, 228, 255, static_cast<unsigned char>(glare * (70.0f + 60.0f * std::sin(time * 1.3f + static_cast<float>(i) * 2.0f)))});
        }
        EndBlendMode();
    }
}

}  // namespace drag
