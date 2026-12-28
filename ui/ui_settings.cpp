// Options of the game, and the editor of the buttons of the touch screen
#include "ui_screens.h"
#include "../audio/engine_state.h"
#include "../core/haptics.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace drag {

namespace {

constexpr const char* kButtonNames[kTouchButtons] = {"CAIXA -", "ALINHAR", "TRAVÃO", "EMBRAIAGEM", "NITRO", "CAIXA +", "ACELERADOR"};

using Spots = std::array<TouchSpot, kTouchButtons>;

// Everything within reach of the thumbs
Spots TwoThumbs() {
    Spots s{};
    s[RaceTouchLayout::BRAKE] = {-4.0f, 146.0f, 1.22f};
    s[RaceTouchLayout::CLUTCH] = {30.0f, 146.0f, 1.22f};
    s[RaceTouchLayout::SHIFT_DOWN] = {-4.0f, 128.0f, 1.0f};
    s[RaceTouchLayout::STAGE] = {30.0f, 128.0f, 1.0f};
    s[RaceTouchLayout::THROTTLE] = {-14.0f, 62.0f, 1.30f};
    s[RaceTouchLayout::SHIFT_UP] = {-46.0f, 62.0f, 1.20f};
    s[RaceTouchLayout::NITRO] = {-14.0f, 34.0f, 1.0f};
    return s;
}

// Gears under the index fingers, at the top corners
Spots TopPaddles() {
    Spots s{};
    s[RaceTouchLayout::SHIFT_DOWN] = {8.0f, -222.0f, 1.18f};
    s[RaceTouchLayout::SHIFT_UP] = {146.0f, -236.0f, 1.08f};
    s[RaceTouchLayout::STAGE] = {0.0f, 30.0f, 1.0f};
    s[RaceTouchLayout::BRAKE] = {0.0f, 60.0f, 1.15f};
    s[RaceTouchLayout::CLUTCH] = {22.0f, 60.0f, 1.15f};
    s[RaceTouchLayout::THROTTLE] = {-20.0f, 40.0f, 1.35f};
    s[RaceTouchLayout::NITRO] = {-200.0f, 126.0f, 1.0f};
    return s;
}

}  // namespace

void UiScreens::HandleSettings(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, float dt, int sw, int sh) {
    if (edit_touch_) {
        DrawTouchEditor(save, save_mgr, in, audio, dt, sw, sh);
        return;
    }
    if (show_audio_) {
        DrawAudioLevels(db, save, save_mgr, in, audio, track_renderer, dt, sw, sh);
        return;
    }
    if (!PageHeader(db, save, "DEFINIÇÕES", in, audio, track_renderer, sw, sh)) return;

    GameSettings& s = save.settings;
    struct Row {
        const char* name;
        const char* text;
        bool* value;
    };
    const Row rows[] = {
        {"Áudio", "Música, motor, rateres, assobio da caixa, turbo, pneus e o resto: cada som com o seu volume.", nullptr},
        {"Vibração", "Mudanças, arranque, patinagem e corte. Nos comandos da Switch e no telemóvel.", &s.vibration},
        {"Ajuda de tração", "Alivia o acelerador quando as rodas patinam. Desligada, é tudo contigo.", &save.traction_help},
        {"Alinhar à mão", "Levas tu o carro até às luzes da partida. Mais fundo reages melhor, mas arrancas com menos balanço.", &s.manual_staging},
        {"Paraquedas", "Nas classes S2 e X, abre depois da meta quando passas a mais de 260 km/h.", &s.chutes},
    };
    g_pad_menu.Begin(in, 13, 0);
    float y = 84.0f;
    for (const Row& r : rows) {
        const Rectangle box{140.0f, y, 1000.0f, 82.0f};
        DrawPanel(box);
        DrawTextFit(r.name, box.x + 24.0f, box.y + 14.0f, 23, 640.0f, RAYWHITE);
        DrawTextFit(r.text, box.x + 24.0f, box.y + 48.0f, 16, 760.0f, Color{186, 200, 226, 255});
        const Rectangle at{box.x + box.width - 186.0f, box.y + 17.0f, 164.0f, 48.0f};
        if (r.value == nullptr) {
            if (DrawInteractiveButton(at, "AJUSTAR", false, Color{38, 138, 235, 255})) {
                show_audio_ = true;
                audio_row_ = 0;
                audio_demo_ = -1.0f;
                audio.TriggerUiClick();
            }
        } else if (DrawInteractiveButton(at, *r.value ? "LIGADO" : "DESLIGADO", *r.value, Color{36, 150, 88, 255})) {
            *r.value = !*r.value;
            audio.TriggerUiClick();
            Haptics::Instance().SetEnabled(s.vibration);
            if (r.value == &s.vibration) Haptics::Instance().Pulse(0.8f, 0.25f);
            save_mgr.Save(save);
        }
        y += 92.0f;
    }
    if (DrawInteractiveButton(Rectangle{140.0f, y + 4.0f, 326.0f, 56.0f}, "Botões do ecrã tátil", false, tile::kSteel)) {
        edit_touch_ = true;
        touch_sel_ = RaceTouchLayout::THROTTLE;
        audio.TriggerUiClick();
    }
    const bool gauge = DrawInteractiveButton(Rectangle{477.0f, y + 4.0f, 326.0f, 56.0f}, "Velocímetro e cores", false, tile::kSteel);
    const bool lights = DrawInteractiveButton(Rectangle{814.0f, y + 4.0f, 326.0f, 56.0f}, "Luzes, VTEC e posições", false, tile::kSteel);
    if (gauge || lights) {
        show_hud_picker_ = true;
        edit_hud_ = lights;
        hud_piece_ = 1;
        home_tab_ = 3;
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
    }
    g_pad_menu.End();
}

void UiScreens::DrawAudioLevels(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, float dt, int sw, int sh) {
    struct Row {
        const char* name;
        const char* text;
        float SoundLevels::*level;
    };
    static constexpr Row kRows[] = {
        {"Volume geral", "Tudo ao mesmo tempo.", &SoundLevels::master},
        {"Música", "Só toca nos menus, e baixa quando aceleras o carro.", &SoundLevels::music},
        {"Motor e escape", "O teu carro e o do rival, com o motor de arranque e o nitro.", &SoundLevels::engine},
        {"Rateres", "Os tiros do escape, ao tirar o pé, nas mudanças e no corte.", &SoundLevels::pops},
        {"Caixa de velocidades", "O assobio dos carretos direitos e a pancada de cada mudança.", &SoundLevels::gears},
        {"Turbo e compressor", "Assobio e válvula de descarga.", &SoundLevels::turbo},
        {"Pneus", "A chiar e a raspar no asfalto.", &SoundLevels::tires},
        {"Vento, chuva e público", "O que está à volta da pista.", &SoundLevels::world},
        {"Efeitos", "Luzes da partida, buzinas e botões.", &SoundLevels::effects},
    };
    constexpr int kLevels = static_cast<int>(std::size(kRows));
    constexpr int kWhine = kLevels, kCount = kLevels + 1;
    SoundLevels& levels = save.settings.sound;

    if (!PageHeader(db, save, "ÁUDIO", in, audio, track_renderer, sw, sh)) {
        screen_ = AppScreen::SETTINGS;  // back to the page it came from
        show_audio_ = false;
        audio_demo_ = -1.0f;
        save_mgr.Save(save);
        return;
    }
    if (in.nav_up) audio_row_ = (audio_row_ + kCount - 1) % kCount;
    if (in.nav_down) audio_row_ = (audio_row_ + 1) % kCount;
    if (in.nav_up || in.nav_down) audio.TriggerUiClick();
    const float move = in.nav_right ? 0.05f : (in.nav_left ? -0.05f : 0.0f);

    const float x = 140.0f, w = 1000.0f, h = 46.0f;
    float y = 70.0f;
    for (int i = 0; i < kLevels; ++i, y += h + 5.0f) {
        const Rectangle r{x, y, w, h};
        const bool selected = audio_row_ == i;
        float& level = levels.*kRows[i].level;
        const float before = level;
        DrawRectangleRec(r, selected ? Color{34, 42, 58, 246} : Color{16, 21, 32, 236});
        if (selected) DrawRectangleLinesEx(r, 2.0f, tile::kAmber);
        DrawTextFit(kRows[i].name, r.x + 16.0f, r.y + 6.0f, 19, 330.0f, RAYWHITE);
        DrawTextFit(kRows[i].text, r.x + 16.0f, r.y + 28.0f, 13, 420.0f, Color{170, 186, 214, 255});
        const Rectangle bar{r.x + 510.0f, r.y + 17.0f, 330.0f, 12.0f};
        const float norm = level / SoundLevels::kMost;
        DrawMeter(bar, norm, tile::kAmber);
        DrawRectangleRec(Rectangle{bar.x + bar.width / SoundLevels::kMost - 1.0f, bar.y + bar.height + 3.0f, 2.0f, 6.0f}, Color{150, 166, 196, 255});  // as it was made
        DrawMeterKnob(bar, norm, selected);
        DrawText(level > 0.0f ? TextFormat("%.0f%%", level * 100.0f) : "sem som", static_cast<int>(bar.x + bar.width + 26.0f), static_cast<int>(r.y + 14.0f), 19, level > 0.0f ? tile::kAmber : Color{255, 120, 104, 255});
        const Vector2 finger = GetMousePosition();
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(finger, r)) audio_row_ = i;
        if (audio_row_ == i && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(finger, Rectangle{bar.x - 24.0f, r.y, bar.width + 48.0f, r.height}))
            level = std::round(std::clamp((finger.x - bar.x) / bar.width, 0.0f, 1.0f) * SoundLevels::kMost * 20.0f) / 20.0f;
        else if (selected && move != 0.0f) level = std::clamp(std::round((level + move) * 20.0f) / 20.0f, 0.0f, SoundLevels::kMost);
        if (level != before && kRows[i].level == &SoundLevels::effects) audio.TriggerUiClick();
    }

    const Rectangle whine{x, y, w, h};
    const bool turn = DrawInteractiveButton(whine, levels.gear_whine ? "Assobio dos carretos direitos: LIGADO" : "Assobio dos carretos direitos: DESLIGADO", levels.gear_whine, Color{36, 150, 88, 255});
    if (audio_row_ == kWhine) DrawFocusRow(whine);
    if (turn || (audio_row_ == kWhine && (in.confirm || move != 0.0f))) {
        levels.gear_whine = !levels.gear_whine;
        audio_row_ = kWhine;
        audio.TriggerUiClick();
    }
    y += h + 16.0f;
    const bool pad = in.using_gamepad;
    const bool playing = audio_demo_ >= 0.0f;
    if (DrawInteractiveButton(Rectangle{x, y, 490.0f, 56.0f}, pad ? (playing ? "[X] Parar" : "[X] Ouvir uma corrida") : (playing ? "Parar" : "Ouvir uma corrida"), true, playing ? Color{176, 46, 50, 255} : Color{38, 138, 235, 255}) || in.x_pressed) {
        audio_demo_ = playing ? -1.0f : 0.0f;
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{x + 510.0f, y, 490.0f, 56.0f}, pad ? "[Y] Repor tudo" : "Repor tudo", false, tile::kSteel) || in.y_pressed) {
        levels = SoundLevels{};
        audio.TriggerUiClick();
    }
    PlayAudioDemo(db, save, audio, dt);
}

// A short run with a bit of everything, so that a level can be set by ear: a launch, five gears, a lift and the limiter
void UiScreens::PlayAudioDemo(const GameDatabase& db, const PlayerSaveData& save, EngineAudioSynth& audio, float dt) {
    SynthControlParams sp;
    if (audio_demo_ >= 0.0f && !save.garage.empty()) {
        const OwnedCar* car = &save.garage.front();
        for (const OwnedCar& c : save.garage) {
            if (c.uid == save.active_car_uid) car = &c;
        }
        ComputedCarStats stats = db.ComputeCarStats(*car);
        const std::vector<float>& ratio = car->tuning.gear_ratios;
        constexpr float kGearSec = 1.7f, kGapSec = 0.14f, kLiftSec = 2.4f, kLimitSec = 1.6f;
        const int gears = std::min(4, static_cast<int>(ratio.size()));
        const float pulling = kGearSec * static_cast<float>(gears);
        const float before = audio_demo_;
        audio_demo_ += dt;
        const float t = audio_demo_;
        const int g = std::clamp(static_cast<int>(t / kGearSec), 0, std::max(0, gears - 1));
        const float in_gear = t - kGearSec * static_cast<float>(g);
        float rpm = stats.idle_rpm, throttle = 1.0f;
        const bool lifted = t >= pulling && t < pulling + kLiftSec, limit = t >= pulling + kLiftSec;
        if (!lifted && !limit && gears > 0) {
            const float from = g == 0 ? stats.idle_rpm * 2.0f : stats.redline_rpm * ratio[static_cast<size_t>(g)] / ratio[static_cast<size_t>(g - 1)];
            rpm = from + (stats.redline_rpm - from) * std::min(1.0f, in_gear / kGearSec);
            if (g > 0 && in_gear < kGapSec) throttle = 0.0f;
            if (g > 0 && before - kGearSec * static_cast<float>(g) < 0.0f) audio.TriggerShift(0.8f);
        } else if (lifted) {
            throttle = 0.0f;
            rpm = std::max(stats.redline_rpm * 0.45f, stats.redline_rpm * (1.0f - 0.24f * (t - pulling)));
            if (before < pulling && stats.has_turbo) audio.TriggerBOV(0.9f);
        } else {
            rpm = stats.redline_rpm;
        }
        stats.crackle = std::max(stats.crackle, 0.7f);  // the level has to be heard in any car
        sp.engine = MakeEngineSound(db, *car, stats, rpm, throttle, throttle > 0.5f && stats.max_boost_bar > 0.0f ? car->tuning.boost_target_bar : 0.0f);
        if (limit) sp.engine.cut = 1.0f;
        sp.engine.gear_whine = std::max(sp.engine.gear_whine, 0.8f);
        if (gears > 0 && throttle > 0.0f && !limit) {
            sp.engine.gear_ratio = ratio[static_cast<size_t>(g)];
            sp.engine.final_drive = car->tuning.final_drive;
            sp.engine.wheel_hz = rpm / 60.0f / std::max(0.1f, ratio[static_cast<size_t>(g)] * car->tuning.final_drive);
        }
        sp.tire_slip = t < 1.1f ? 0.8f : 0.0f;
        sp.tire_slide_mps = t < 1.1f ? 9.0f : 0.0f;
        sp.speed_mps = std::min(70.0f, t * 10.0f);
        sp.crowd = t < 2.5f ? 0.9f : 0.2f;
        if (t >= pulling + kLiftSec + kLimitSec) audio_demo_ = -1.0f;
    }
    audio.SetParams(sp);
}

void UiScreens::DrawTouchEditor(PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, float dt, int sw, int sh) {
    Spots& spots = save.settings.touch;
    DrawRectangleGradientV(0, 0, sw, sh / 2, Color{26, 32, 48, 255}, Color{40, 46, 62, 255});
    DrawRectangleGradientV(0, sh / 2, sw, sh / 2, Color{44, 46, 54, 255}, Color{22, 23, 29, 255});
    DrawRectangle(0, 480, sw, 5, Color{238, 196, 62, 160});
    DrawPageTitle("BOTÕES DO ECRÃ", sw);
    const bool pad = in.using_gamepad;
    DrawTextFit(pad ? "[L] [R] escolhem o botão, as setas mudam-no de sítio, [X] e [Y] o tamanho, [-] outra disposição" : "Arrasta os botões para onde te dá jeito. Toca num para lhe mudares o tamanho", 330.0f, 18.0f, 18, 930.0f, Color{206, 218, 240, 255});

    // ---- Moving them -------------------------------------------------------------------------------------------------
    const Vector2 mouse = GetMousePosition();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        for (int b = 0; b < kTouchButtons; ++b) {
            if (!CheckCollisionPointRec(mouse, RaceTouchLayout::Of(b, spots))) continue;
            touch_sel_ = b;
            touch_drag_ = true;
        }
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) touch_drag_ = false;
    if (in.tab_prev) touch_sel_ = (touch_sel_ + kTouchButtons - 1) % kTouchButtons;
    if (in.tab_next) touch_sel_ = (touch_sel_ + 1) % kTouchButtons;
    TouchSpot& s = spots[static_cast<size_t>(touch_sel_)];
    if (touch_drag_) {
        const Vector2 d = GetMouseDelta();
        s.dx += d.x;
        s.dy += d.y;
    }
    s.dx += in.left_stick.x * 420.0f * dt + (in.nav_right ? 8.0f : 0.0f) - (in.nav_left ? 8.0f : 0.0f);
    s.dy += in.left_stick.y * 420.0f * dt + (in.nav_down ? 8.0f : 0.0f) - (in.nav_up ? 8.0f : 0.0f);
    float grow = in.x_pressed ? 0.1f : (in.y_pressed ? -0.1f : 0.0f);

    const float by = 128.0f;
    if (DrawInteractiveButton(Rectangle{340.0f, by, 60.0f, 50.0f}, "-", false, tile::kSteel)) grow = -0.1f;
    if (DrawInteractiveButton(Rectangle{588.0f, by, 60.0f, 50.0f}, "+", false, tile::kSteel)) grow = 0.1f;
    DrawPanel(Rectangle{406.0f, by, 176.0f, 50.0f});
    if (grow != 0.0f) {
        s.scale = std::clamp(s.scale + grow, 0.7f, 1.6f);
        audio.TriggerUiClick();
    }
    DrawTextCentered(TextFormat("%s  %.0f%%", kButtonNames[touch_sel_], s.scale * 100.0f), 494.0f, by + 16.0f, 18, 166.0f, RAYWHITE);
    int preset = -1;
    const char* const names[3] = {"Normal", "Dois polegares", "Mudanças em cima"};
    for (int i = 0; i < 3; ++i) {
        if (DrawInteractiveButton(Rectangle{340.0f + 200.0f * static_cast<float>(i), 72.0f, 190.0f, 44.0f}, names[i], false, tile::kCoal)) preset = i;
    }
    if (in.minus_pressed) preset = (touch_preset_ + 1) % 3;
    if (preset >= 0) {
        touch_preset_ = preset;
        spots = preset == 0 ? Spots{} : (preset == 1 ? TwoThumbs() : TopPaddles());
        audio.TriggerUiClick();
    }

    // The place that is kept is the one on the screen, not beyond its edge
    for (int b = 0; b < kTouchButtons; ++b) {
        const Rectangle at = RaceTouchLayout::Of(b, spots);
        TouchSpot& t = spots[static_cast<size_t>(b)];
        const Rectangle home = RaceTouchLayout::Of(b, Spots{});
        t.dx = at.x + at.width * 0.5f - (home.x + home.width * 0.5f);
        t.dy = at.y + at.height * 0.5f - (home.y + home.height * 0.5f);
        const bool sel = b == touch_sel_;
        DrawRectangleRec(at, sel ? Color{255, 190, 40, 90} : Color{14, 18, 28, 170});
        DrawRectangleLinesEx(at, sel ? 3.0f : 2.0f, sel ? tile::kAmber : Color{150, 170, 210, 220});
        DrawTextCentered(kButtonNames[b], at.x + at.width * 0.5f, at.y + at.height * 0.5f - 8.0f, 16, at.width - 8.0f, RAYWHITE);
    }

    const bool done = DrawInteractiveButton(Rectangle{664.0f, by, 266.0f, 50.0f}, pad ? "[A] Guardar" : "Guardar", true, Color{36, 150, 88, 255}) || in.confirm || in.cancel;
    if (done) {
        edit_touch_ = false;
        save_mgr.Save(save);
        audio.TriggerUiClick();
    }
}

// ---- The change of page ----------------------------------------------------------------------------------------------

void UiScreens::DrawCurtain(float dt, int sw, int sh) {
    const int page = static_cast<int>(screen_) * 10 + (screen_ == AppScreen::GARAGE_HUB ? home_tab_ : 0);
    if (curtain_page_ >= 0 && page != curtain_page_) {
        curtain_ = 1.0f;
        // Going back to the menus it opens to the other side
        curtain_back_ = page / 10 == static_cast<int>(AppScreen::GARAGE_HUB) && (curtain_page_ / 10 != page / 10 || page < curtain_page_);
    }
    curtain_page_ = page;
    if (curtain_ <= 0.0f) return;
    const bool race = screen_ == AppScreen::RACE_ACTIVE;
    const float t = 1.0f - curtain_;
    const float ease = t * t * (3.0f - 2.0f * t);
    curtain_ = std::max(0.0f, curtain_ - std::min(dt, 0.034f) / (race ? 0.55f : 0.30f));

    // A sheet with a slanted edge, and two bands of colour running ahead of it
    const float w = static_cast<float>(sw) + 420.0f;
    const float h = static_cast<float>(sh);
    const float travel = ease * (w + 260.0f);
    auto sheet = [&](float offset, float width, Color c) {
        const float x = curtain_back_ ? static_cast<float>(sw) + 210.0f - w - travel + offset * -1.0f + (w - width) : -210.0f + travel + offset;
        DrawSlanted(Rectangle{x, 0.0f, width, h}, 190.0f, c);
    };
    sheet(0.0f, w, Color{13, 16, 24, 255});
    sheet(-46.0f, 34.0f, tile::kAmber);
    sheet(-74.0f, 16.0f, tile::kRed);
}

}  // namespace drag
