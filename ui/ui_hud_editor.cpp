// The gauge of the races: which one, in what colours, and where it goes on the screen with its lights
#include "ui_screens.h"
#include "../core/video.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr const char* kPieces[3] = {"Velocímetro", "Luzes de rotação", "Luz do VTEC"};
constexpr const char* kLightNames[kLightStyles] = {"Três luzes", "Fila", "Das pontas ao meio", "Lâmpada"};
constexpr const char* kShownNames[3] = {"Automático", "Sempre", "Nunca"};

// A road at dusk, to judge the gauge against something like the race
void Backdrop(int sw, int sh) {
    DrawRectangleGradientV(static_cast<int>(Video::Left()), 0, static_cast<int>(Video::Width()), static_cast<int>(sh * 0.62f), Color{30, 38, 62, 255}, Color{120, 88, 96, 255});
    DrawRectangleGradientV(static_cast<int>(Video::Left()), static_cast<int>(sh * 0.62f), static_cast<int>(Video::Width()), static_cast<int>(sh * 0.38f) + 1, Color{62, 63, 70, 255}, Color{38, 39, 45, 255});
    DrawRectangleRec(Video::Across(std::floor(sh * 0.62f), 4.0f), Color{150, 154, 166, 255});
    for (int x = 40 - 200 * 4; x < sw + 200 * 4; x += 200) DrawRectangle(x, static_cast<int>(sh * 0.80f), 110, 5, Color{214, 188, 90, 150});
}

// A row of colours to pick from. Returns the one that was touched, or -1
template <class F>
int Swatches(float x, float y, float size, int count, int chosen, F&& color) {
    int hit = -1;
    for (int i = 0; i < count; ++i) {
        const Rectangle r{x + (size + 6.0f) * static_cast<float>(i), y, size, size};
        DrawRectangleRec(r, i == 0 ? Color{36, 42, 56, 255} : color(i));
        // The first one gives back the colours it came with
        if (i == 0) DrawTextCentered("orig.", r.x + size * 0.5f, r.y + size * 0.5f - 7.0f, 13, size - 2.0f, Color{206, 216, 236, 255});
        DrawRectangleLinesEx(r, 1.0f, Color{120, 132, 158, 255});
        if (i == chosen) DrawRectangleLinesEx(Rectangle{r.x - 3.0f, r.y - 3.0f, size + 6.0f, size + 6.0f}, 3.0f, tile::kAmber);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), r)) hit = i;
    }
    return hit;
}

}  // namespace

void UiScreens::DrawHudPicker(const GameDatabase& db, const OwnedCar& car, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                              EngineAudioSynth& audio, const HudRenderer& hud_renderer, float dt, int sw, int sh) {
    if (edit_hud_) {
        DrawHudEditor(db, car, save, save_mgr, in, audio, hud_renderer, dt, sw, sh);
        return;
    }
    const ComputedCarStats stats = db.ComputeCarStats(car);
    const bool pad = in.using_gamepad;
    Backdrop(sw, sh);
    const float after_title = DrawPageTitle("ESCOLHE O VELOCÍMETRO") + 18.0f;
    DrawTextFit(pad ? "[L] [R] mudam de velocímetro, as setas escolhem as cores" : "Escolhe um à esquerda e pinta-o em baixo", after_title, 19.0f, 18, static_cast<float>(sw) - after_title - 24.0f, RAYWHITE);

    const int before = static_cast<int>(save.hud_style);
    int style = before;
    if (in.tab_prev) style = (style + kHudStyles - 1) % kHudStyles;
    if (in.tab_next || in.hud_cycle_pressed) style = (style + 1) % kHudStyles;
    for (int i = 0; i < kHudStyles; ++i) {
        const Rectangle r{16.0f + 178.0f * static_cast<float>(i / 11), 62.0f + static_cast<float>(i % 11) * 58.6f, 170.0f, 50.0f};
        if (DrawInteractiveButton(r, GaugeName(static_cast<HudStyle>(i)), style == i, tile::kRed)) style = i;
    }
    if (style != before) {
        save.hud_style = static_cast<HudStyle>(style);
        audio.TriggerUiClick();
    }
    hud_renderer.DrawStylePreview(save.hud_style, stats, save.settings.hud, static_cast<float>(GetTime()), Vector2{822.0f, 272.0f}, 1.52f);

    // ---- Its colours -------------------------------------------------------------------------------------------------------
    HudColors& c = save.settings.hud.colors[static_cast<size_t>(style)];
    struct Row {
        const char* name;
        int* value;
        int count;
    };
    const Row rows[3] = {{"Números", &c.ink, kInkColors}, {"Ponteiro e destaque", &c.accent, kInkColors}, {"Fundo", &c.face, kFaceColors}};
    if (in.nav_up) hud_row_ = (hud_row_ + 2) % 3;
    if (in.nav_down) hud_row_ = (hud_row_ + 1) % 3;
    const Rectangle panel{380.0f, 492.0f, 884.0f, 152.0f};
    DrawPanel(panel);
    for (int i = 0; i < 3; ++i) {
        const Row& row = rows[i];
        const float y = panel.y + 10.0f + 47.0f * static_cast<float>(i);
        const int old = *row.value;
        if (i == hud_row_) {
            if (pad) DrawFocusRow(Rectangle{panel.x + 6.0f, y - 4.0f, panel.width - 12.0f, 45.0f});
            if (in.nav_left) *row.value = (old + row.count - 1) % row.count;
            if (in.nav_right) *row.value = (old + 1) % row.count;
        }
        DrawTextFit(row.name, panel.x + 16.0f, y + 9.0f, 18, 168.0f, RAYWHITE);
        const int hit = Swatches(panel.x + 190.0f, y + 1.0f, 36.0f, row.count, *row.value, [&](int k) { return i == 2 ? FaceColor(k).color : InkColor(k).color; });
        if (hit >= 0) {
            *row.value = hit;
            hud_row_ = i;
        }
        DrawTextFit(i == 2 ? FaceColor(*row.value).name : InkColor(*row.value).name, panel.x + 704.0f, y + 10.0f, 17, 168.0f, Color{186, 200, 226, 255});
        if (*row.value != old || hit >= 0) audio.TriggerUiClick();
    }

    const bool place = DrawInteractiveButton(Rectangle{380.0f, 654.0f, 470.0f, 54.0f}, pad ? "[X] Posição, tamanho e luzes" : "Posição, tamanho e luzes", false, tile::kSteel) || in.x_pressed;
    const bool done = DrawInteractiveButton(Rectangle{860.0f, 654.0f, 404.0f, 54.0f}, pad ? "[A] Usar este" : "Usar este", true, Color{38, 155, 85, 255});
    if (place) {
        edit_hud_ = true;
        hud_piece_ = 0;
        audio.TriggerUiClick();
    } else if (done || in.confirm || in.cancel || in.pause_pressed) {
        show_hud_picker_ = false;
        save_mgr.Save(save);
        audio.TriggerUiClick();
    }
}

void UiScreens::DrawHudEditor(const GameDatabase& db, const OwnedCar& car, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                              EngineAudioSynth& audio, const HudRenderer& hud_renderer, float dt, int sw, int sh) {
    const PageFrame whole(true);    // as it will be in the race
    sw = static_cast<int>(Video::Width());
    const float across = static_cast<float>(sw);
    HudSettings& h = save.settings.hud;
    const bool pad = in.using_gamepad;
    const bool touch = in.using_touch && !pad;
    const ComputedCarStats stats = db.ComputeCarStats(car);
    Backdrop(sw, sh);
    if (touch) {
        // The buttons of the race are drawn too, to keep clear of them
        for (int b = 0; b < kTouchButtons; ++b) DrawRectangleLinesEx(RaceTouchLayout::Of(b, save.settings.touch), 2.0f, Color{170, 186, 220, 120});
    }
    HudSpot* const spots[3] = {&h.gauge, &h.lights, &h.cam};
    HudLayout l = HudRenderer::Place(save.hud_style, h, touch, sw, sh);
    // The one that is being placed always shows, even if this gauge would hide it
    if (hud_piece_ == 1) l.lights_on = true;
    const Rectangle boxes[3] = {l.gauge, l.lights, l.cam};

    // ---- The panel goes where it covers the least ----------------------------------------------------------------------------
    if (!hud_drag_) {
        float least = 1.0e9f;
        for (const float y : {12.0f, (static_cast<float>(sh) - 220.0f) * 0.5f, static_cast<float>(sh) - 232.0f}) {
            float hidden = 0.0f;
            for (int i = 0; i < 3; ++i) {
                const Rectangle over = GetCollisionRec(Rectangle{across * 0.5f - 490.0f, y, 980.0f, 220.0f}, boxes[i]);
                // The one in hand counts more, and the small ones as much as the big one
                hidden += over.width * over.height / std::max(1.0f, boxes[i].width * boxes[i].height) * (i == hud_piece_ ? 4.0f : (i == 0 || l.lights_on ? 1.5f : 0.5f));
            }
            if (hidden < least - 0.02f) {
                least = hidden;
                hud_panel_y_ = y;
            }
        }
    }
    const Rectangle panel{across * 0.5f - 490.0f, hud_panel_y_, 980.0f, 220.0f};

    // ---- Moving ------------------------------------------------------------------------------------------------------------
    const Vector2 mouse = GetMousePosition();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !CheckCollisionPointRec(mouse, panel)) {
        // The small ones first: they may be on top of the gauge
        for (int i = 2; i >= 0; --i) {
            if ((i == 1 && !l.lights_on) || !CheckCollisionPointRec(mouse, boxes[i])) continue;
            hud_piece_ = i;
            hud_drag_ = true;
            break;
        }
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) hud_drag_ = false;
    if (in.tab_prev) hud_piece_ = (hud_piece_ + 2) % 3;
    if (in.tab_next) hud_piece_ = (hud_piece_ + 1) % 3;
    Vector2 d{in.left_stick.x * 420.0f * dt + (in.nav_right ? 8.0f : 0.0f) - (in.nav_left ? 8.0f : 0.0f), in.left_stick.y * 420.0f * dt + (in.nav_down ? 8.0f : 0.0f) - (in.nav_up ? 8.0f : 0.0f)};
    if (hud_drag_) {
        const Vector2 m = GetMouseDelta();
        d.x += m.x;
        d.y += m.y;
    }
    HudSpot& spot = *spots[hud_piece_];
    if (d.x != 0.0f || d.y != 0.0f) {
        const Rectangle& b = boxes[hud_piece_];
        if (!spot.moved) spot = HudSpot{true, Gather(b.x + b.width * 0.5f, across), b.y + b.height * 0.5f, spot.scale};
        spot.x = Gather(std::clamp(Spread(spot.x, across) + d.x, 0.0f, across), across);
        spot.y = std::clamp(spot.y + d.y, 0.0f, static_cast<float>(sh));
    }

    const float time = static_cast<float>(GetTime());
    const VehicleSimState st = HudRenderer::Sample(stats, time);
    VehicleSimState shown = st;
    if (stats.vtec_rpm <= 0.0f) shown.vtec_on = st.rpm > stats.redline_rpm * 0.7f;  // to have something to look at in a car that has none
    hud_renderer.DrawInstruments(save.hud_style, GaugeInput{shown, stats, car.tuning.launch_control_rpm, std::fmod(time, 7.6f), h.colors[static_cast<size_t>(save.hud_style)], h.light_colors, 5}, h, l, true);
    const Rectangle& sel = boxes[hud_piece_];
    DrawRectangleLinesEx(Rectangle{sel.x - 4.0f, sel.y - 4.0f, sel.width + 8.0f, sel.height + 8.0f}, 2.0f, tile::kAmber);

    // ---- The panel ----------------------------------------------------------------------------------------------------------
    look::Box(panel, Color{13, 17, 26, 236}, Color{86, 100, 132, 255}, 2.0f);
    const float x = panel.x + 14.0f;
    float y = panel.y + 12.0f;
    for (int i = 0; i < 3; ++i) {
        if (DrawInteractiveButton(Rectangle{x + 228.0f * static_cast<float>(i), y, 220.0f, 42.0f}, kPieces[i], hud_piece_ == i, tile::kRed) && hud_piece_ != i) {
            hud_piece_ = i;
            audio.TriggerUiClick();
        }
    }
    float grow = in.x_pressed ? 0.05f : (in.y_pressed ? -0.05f : 0.0f);
    if (DrawInteractiveButton(Rectangle{x + 700.0f, y, 56.0f, 42.0f}, "-", false, tile::kSteel)) grow = -0.05f;
    if (DrawInteractiveButton(Rectangle{x + 896.0f, y, 56.0f, 42.0f}, "+", false, tile::kSteel)) grow = 0.05f;
    if (grow != 0.0f) {
        spot.scale = std::clamp(spot.scale + grow, kHudMinScale, kHudMaxScale);
        audio.TriggerUiClick();
    }
    DrawTextCentered(TextFormat("Tamanho %.0f%%", spot.scale * 100.0f), x + 826.0f, y + 12.0f, 17, 134.0f, RAYWHITE);

    y += 52.0f;
    bool changed = false;
    if (hud_piece_ == 1) {
        int style = static_cast<int>(h.light_style);
        int show = static_cast<int>(h.shown);
        const float w = 952.0f / static_cast<float>(kLightStyles);
        for (int i = 0; i < kLightStyles; ++i) {
            const std::string name = std::string(pad && i == (style + 1) % kLightStyles ? "[ZL] " : "") + kLightNames[i];
            if (DrawInteractiveButton(Rectangle{x + w * static_cast<float>(i), y, w - 6.0f, 34.0f}, name.c_str(), style == i, tile::kSteel)) style = i;
        }
        const float cw = 952.0f / static_cast<float>(kLightColors);
        int colors = std::clamp(h.light_colors, 0, kLightColors - 1);
        for (int i = 0; i < kLightColors; ++i) {
            const Rectangle b{x + cw * static_cast<float>(i), y + 40.0f, cw - 6.0f, 38.0f};
            if (DrawInteractiveButton(b, "", colors == i, tile::kCoal)) colors = i;
            const LightColors& s = LightScheme(i);
            DrawTextCentered(std::string(pad && i == (colors + 1) % kLightColors ? "[ZR] " : "") + s.name, b.x + b.width * 0.5f, b.y + 3.0f, 14, b.width - 8.0f, RAYWHITE);
            const Color all[5] = {s.prepare[0], s.prepare[1], s.prepare[2], s.now, s.late};
            for (int k = 0; k < 5; ++k) DrawCircleV(Vector2{b.x + b.width * 0.5f + static_cast<float>(k - 2) * 19.0f, b.y + 27.0f}, 6.0f, all[k]);
        }
        for (int i = 0; i < 3; ++i) {
            const std::string name = std::string(pad && i == (show + 1) % 3 ? "[+] " : "") + kShownNames[i];
            if (DrawInteractiveButton(Rectangle{x + 152.0f * static_cast<float>(i), y + 84.0f, 146.0f, 34.0f}, name.c_str(), show == i, tile::kSteel)) show = i;
        }
        DrawTextFit("Automático: só nos que não têm luzes próprias", x, y + 124.0f, 14, 460.0f, Color{170, 184, 210, 255});
        if (in.subtab_prev) style = (style + 1) % kLightStyles;
        if (in.subtab_next) colors = (colors + 1) % kLightColors;
        if (in.plus_pressed) show = (show + 1) % 3;
        changed = style != static_cast<int>(h.light_style) || colors != h.light_colors || show != static_cast<int>(h.shown);
        h.light_style = static_cast<LightStyle>(style);
        h.light_colors = colors;
        h.shown = static_cast<LightsShown>(show);
    } else if (hud_piece_ == 2) {
        const int old = h.cam_color;
        DrawTextFit(pad ? "[ZL] [ZR] Cor" : "Cor", x, y + 12.0f, 18, 130.0f, RAYWHITE);
        const int hit = Swatches(x + 140.0f, y + 2.0f, 40.0f, kInkColors, h.cam_color, [](int k) { return InkColor(k).color; });
        if (hit >= 0) h.cam_color = hit;
        if (in.subtab_prev) h.cam_color = (h.cam_color + kInkColors - 1) % kInkColors;
        if (in.subtab_next) h.cam_color = (h.cam_color + 1) % kInkColors;
        changed = h.cam_color != old;
        DrawTextFit("Só aparece nos carros com VTEC. Acende quando a segunda árvore de cames entra.", x, y + 60.0f, 17, 940.0f, Color{186, 200, 226, 255});
    } else {
        DrawTextFit(pad ? "O analógico esquerdo e as setas mudam-no de sítio, [X] e [Y] o tamanho." : "Arrasta-o para onde o queres na corrida.", x, y + 8.0f, 19, 940.0f, RAYWHITE);
        DrawTextFit("As luzes e o VTEC seguem-no até os mudares de sítio.", x, y + 40.0f, 17, 940.0f, Color{186, 200, 226, 255});
    }
    if (changed) audio.TriggerUiClick();

    const float by = panel.y + panel.height - 52.0f;
    if (DrawInteractiveButton(Rectangle{x + 474.0f, by, 230.0f, 42.0f}, pad ? "[-] Repor o sítio" : "Repor o sítio", false, Color{135, 58, 48, 255}) || in.minus_pressed) {
        spot = HudSpot{};
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{x + 714.0f, by, 238.0f, 42.0f}, pad ? "[A] Guardar" : "Guardar", true, Color{36, 150, 88, 255}) || in.confirm || in.cancel) {
        edit_hud_ = false;
        hud_drag_ = false;
        save_mgr.Save(save);
        audio.TriggerUiClick();
    }
}

}  // namespace drag
