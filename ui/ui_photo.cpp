// Photo mode: the car of the player on any strip, at any hour and under any weather it can have there
#include "ui_screens.h"
#include "../core/photo_store.h"
#include "../core/video.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr const char* kPoses[] = {"Parado", "Burnout", "Arranque", "A fundo", "Nitro"};
constexpr int kPoseCount = static_cast<int>(std::size(kPoses));
constexpr int kPhotoScale = 2;     // pixels of the photograph for each one of the screen

// The weather this place can have, starting by the clear sky
std::vector<int> WeatherOf(const TrackPlace& p) {
    std::vector<int> out{0};
    for (int w = 1; w < 5; ++w) {
        if (p.weather[static_cast<size_t>(w)] > 0) out.push_back(w);
    }
    return out;
}

}  // namespace

void UiScreens::SavePhotoOf(const std::function<void(int, int)>& draw, PlayerSaveData& save, SaveManager& save_mgr) {
    // With the shape of the screen, to keep what was seen
    const int width = static_cast<int>(Video::Width());
    RenderTexture2D target = LoadRenderTexture(width * kPhotoScale, Video::kPointsH * kPhotoScale);
    if (target.id == 0) {
        ShowToast("Não há memória para a fotografia.", Color{255, 80, 80, 255});
        return;
    }
    BeginTextureMode(target);
    ClearBackground(BLACK);
    draw(width, Video::kPointsH);
    EndTextureMode();
    Image image = LoadImageFromTexture(target.texture);
    ImageFlipVertical(&image);
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
    bool ok = false;
    const std::string said = StorePhoto(image, ok);
    UnloadImage(image);
    UnloadRenderTexture(target);
    ShowToast(said, ok ? Color{80, 235, 130, 255} : Color{255, 80, 80, 255});
    if (!ok) return;
    ++save.counters["photos"];
    save_mgr.Save(save);
}

void UiScreens::HandlePhoto(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                            ParticleSystem& particles, float dt, int sw, int sh) {
    const OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) {
        screen_ = AppScreen::GARAGE_HUB;
        return;
    }
    const std::vector<TrackPlace>& places = db.Places();
    const int place_count = static_cast<int>(places.size());
    PhotoSetup& ph = photo_;
    ph.place = std::clamp(ph.place, 0, place_count - 1);
    const TrackPlace& place = places[static_cast<size_t>(ph.place)];
    const std::vector<int> skies = WeatherOf(place);
    ph.weather = std::clamp(ph.weather, 0, static_cast<int>(skies.size()) - 1);

    // ---- The scene: a race that stands still, or that goes on for ever ------------------------------------------------------
    RaceRules rules;
    rules.conditions.place = place.name;
    rules.conditions.where = place.where;
    rules.conditions.scene = place.id;
    rules.conditions.hour = static_cast<Hour>(ph.hour);
    rules.conditions.weather = static_cast<Weather>(skies[static_cast<size_t>(ph.weather)]);
    if (ph.car_uid != car->uid || photo_session_.Rules().conditions.scene != rules.conditions.scene || photo_session_.Rules().conditions.hour != rules.conditions.hour ||
        photo_session_.Rules().conditions.weather != rules.conditions.weather) {
        ph.car_uid = car->uid;
        photo_session_.Initialize(db, *car, nullptr, 0.8f, kMileM, rules);
        track_renderer.NewRun();
        particles.Clear();
    }
    static constexpr float kSpeeds[kPoseCount] = {0.0f, 0.0f, 7.0f, 58.0f, 74.0f};
    const float speed = kSpeeds[ph.pose];
    ph.run_m += speed * dt;
    if (ph.pose <= 1) ph.run_m = 9.0f;
    else if (ph.run_m > 1500.0f || (ph.pose == 2 && ph.run_m > 30.0f)) ph.run_m = ph.pose == 2 ? 10.0f : 120.0f;
    const CarDef* def = db.FindCar(car->car_id);
    const float wheel_r = def != nullptr ? std::max(0.2f, def->chassis.tire_radius_m) : 0.31f;
    RaceFrame frame;
    frame.phase = ph.pose == 1 ? RacePhase::BURNOUT : RacePhase::RACING;
    frame.tree_step = 5;
    VehicleSimState& st = frame.player;
    st.position_m = ph.run_m;
    st.speed_mps = speed;
    st.wheel_slip_ratio = ph.pose == 1 ? 1.3f : (ph.pose == 2 ? 0.55f : 0.0f);
    st.driven_wheel_omega = (speed + (ph.pose == 1 ? 26.0f : (ph.pose == 2 ? 9.0f : 0.0f))) / wheel_r;
    st.wheel_rotation_rad = static_cast<float>(std::fmod(GetTime() * static_cast<double>(st.driven_wheel_omega), 6283.0));
    st.chassis_pitch_deg = ph.pose == 2 ? 3.6f : (ph.pose >= 3 ? 0.7f : 0.0f);
    st.gear = 3;
    st.nitro_firing = ph.pose == 4;
    photo_session_.ShowFrame(frame);
    particles.Update(dt);
    // On the strip the car stands to the left; here it is in the middle
    const int wide = static_cast<int>(Video::Width());
    const float aside = 110.0f + static_cast<float>(wide - sw) * 0.15f;
    const Vector2 shift{ph.shift.x - aside, ph.shift.y + 60.0f};
    track_renderer.SetPhoto(ph.zoom, shift, 1.0f);
    {
        const PageFrame whole(true);
        track_renderer.DrawDragStripScene(db, photo_session_, *car, nullptr, car_renderer, particles, dt, wide, sh);
    }
    track_renderer.SetView(CamView::SIDE);

    // ---- Framing -----------------------------------------------------------------------------------------------------------
    const float pan = 460.0f * dt / ph.zoom;
    ph.shift.x += in.right_stick.x * pan;
    ph.shift.y += in.right_stick.y * pan;
    if (in.zr_held) ph.zoom *= 1.0f + 0.9f * dt;
    if (in.zl_held) ph.zoom /= 1.0f + 0.9f * dt;
    ph.zoom = std::clamp(ph.zoom * (1.0f + GetMouseWheelMove() * 0.08f), 1.15f, 3.2f);
    const Rectangle panel{928.0f, 16.0f, 336.0f, 472.0f};
    const Rectangle bar{16.0f, 640.0f, 1248.0f, 64.0f};
    const Vector2 mouse = GetMousePosition();
    const bool on_ui = !ph.hide && (CheckCollisionPointRec(mouse, panel) || CheckCollisionPointRec(mouse, bar));
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !on_ui) {
        const Vector2 d = GetMouseDelta();
        ph.shift.x -= d.x / ph.zoom;
        ph.shift.y -= d.y / ph.zoom;
    }
    const float edge_x = static_cast<float>(wide) * 0.5f * (1.0f - 1.0f / ph.zoom);
    const float edge_y = sh * 0.5f * (1.0f - 1.0f / ph.zoom);
    ph.shift.x = std::clamp(ph.shift.x, aside - edge_x, aside + edge_x);
    ph.shift.y = std::clamp(ph.shift.y, -60.0f - edge_y, -60.0f + edge_y);

    const bool pad = in.using_gamepad;
    bool shoot = in.confirm;
    if (ph.hide) {
        const bool show = in.y_pressed || in.cancel || DrawInteractiveButton(Rectangle{1138.0f, 660.0f, 126.0f, 44.0f}, "Menu", false, Color{62, 76, 102, 255});
        if (show) ph.hide = false;
        if (!shoot) return;
    } else {
        // ---- What can be chosen --------------------------------------------------------------------------------------------
        DrawRectangleRec(panel, Color{12, 15, 23, 226});
        DrawRibbon("MODO FOTOGRAFIA", panel.x + 12.0f, panel.y + 12.0f, 32.0f);
        constexpr int kRows = 5;
        if (in.nav_up) ph.row = (ph.row + kRows - 1) % kRows;
        if (in.nav_down) ph.row = (ph.row + 1) % kRows;
        const std::string values[kRows] = {place.name, HourName(static_cast<Hour>(ph.hour)), WeatherName(rules.conditions.weather), kPoses[ph.pose], TextFormat("%.1fx", ph.zoom)};
        const char* const names[kRows] = {"Pista", "Hora", "Tempo", "O carro", "Distância"};
        for (int i = 0; i < kRows; ++i) {
            const Rectangle b{panel.x + 12.0f, panel.y + 60.0f + 80.0f * static_cast<float>(i), panel.width - 24.0f, 72.0f};
            DrawRectangleRec(b, i == ph.row && pad ? Color{52, 66, 98, 250} : Color{24, 30, 44, 240});
            DrawTextFit(names[i], b.x + 14.0f, b.y + 8.0f, 15, 200.0f, Color{180, 196, 224, 255});
            DrawTextCentered(values[i], b.x + b.width * 0.5f, b.y + 34.0f, 20, b.width - 124.0f, RAYWHITE);
            int turn = 0;
            if (DrawInteractiveButton(Rectangle{b.x + 6.0f, b.y + 28.0f, 48.0f, 38.0f}, "<", false, tile::kSteel)) turn = -1;
            if (DrawInteractiveButton(Rectangle{b.x + b.width - 54.0f, b.y + 28.0f, 48.0f, 38.0f}, ">", false, tile::kSteel)) turn = 1;
            if (i == ph.row && in.nav_left) turn = -1;
            if (i == ph.row && in.nav_right) turn = 1;
            if (turn == 0) continue;
            audio.TriggerUiClick();
            if (i == 0) ph.place = (ph.place + turn + place_count) % place_count;
            if (i == 1) ph.hour = (ph.hour + turn + 3) % 3;
            if (i == 2) ph.weather = (ph.weather + turn + static_cast<int>(skies.size())) % static_cast<int>(skies.size());
            if (i == 3) {
                ph.pose = (ph.pose + turn + kPoseCount) % kPoseCount;
                ph.run_m = 120.0f;
                track_renderer.NewRun();
                particles.Clear();
            }
            if (i == 4) ph.zoom = std::clamp(ph.zoom * (turn > 0 ? 1.12f : 1.0f / 1.12f), 1.15f, 3.2f);
        }
        DrawRectangleRec(bar, Color{12, 15, 23, 226});
        shoot = DrawInteractiveButton(Rectangle{bar.x + 8.0f, bar.y + 8.0f, 420.0f, 48.0f}, pad ? "[A] Tirar a fotografia" : "Tirar a fotografia", true, Color{36, 150, 88, 255}) || shoot;
        if (DrawInteractiveButton(Rectangle{bar.x + 436.0f, bar.y + 8.0f, 230.0f, 48.0f}, pad ? "[Y] Esconder menus" : "Esconder menus", false, tile::kSteel) || in.y_pressed) ph.hide = true;
        if (DrawInteractiveButton(Rectangle{bar.x + bar.width - 178.0f, bar.y + 8.0f, 170.0f, 48.0f}, pad ? "[B] Voltar" : "Voltar", false, Color{62, 76, 102, 255}) || in.cancel) {
            particles.Clear();
            screen_ = AppScreen::GARAGE_HUB;
            audio.TriggerUiClick();
            return;
        }
        DrawTextFit(pad ? "Analógico direito: enquadrar   |   ZL e ZR: distância" : "Arrasta a imagem para enquadrar", bar.x + 684.0f, bar.y + 23.0f, 16, 370.0f, Color{180, 196, 224, 255});
    }
    if (!shoot) return;
    SavePhotoOf([&](int w, int h) {
        track_renderer.SetPhoto(ph.zoom, shift, static_cast<float>(kPhotoScale));
        track_renderer.DrawDragStripScene(db, photo_session_, *car, nullptr, car_renderer, particles, 0.0f, w, h);
        track_renderer.SetView(CamView::SIDE);
    }, save, save_mgr);
    audio.TriggerShift(0.4f);
}

}  // namespace drag
