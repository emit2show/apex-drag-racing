#include "ui_screens.h"
#include "ui_text.h"
#include "mech_illustrations.h"
#include "../core/ota_updater.h"
#include "../render/wheel_art.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace drag {

namespace {

// Buttons drawn between Begin() and End() form a window that the gamepad can operate: the D-pad or stick moves the
// focus to the nearest button in that direction and A presses it.
class PadMenu {
public:
    void NewFrame() {
        if (!used_) id_ = 0;
        used_ = false;
    }
    void Begin(const InputState& in, int id, int first_focus) {
        const bool opened = id_ != id;
        if (opened) {
            id_ = id;
            focus_ = first_focus;
            rects_.clear();
        }
        used_ = true;
        active_ = true;
        press_ = !opened && in.confirm;
        if (!rects_.empty()) {
            focus_ = std::clamp(focus_, 0, static_cast<int>(rects_.size()) - 1);
            if (in.nav_up) Move(0.0f, -1.0f);
            if (in.nav_down) Move(0.0f, 1.0f);
            if (in.nav_left) Move(-1.0f, 0.0f);
            if (in.nav_right) Move(1.0f, 0.0f);
        }
        rects_.clear();
    }
    void End() { active_ = false; }
    bool Active() const { return active_; }
    // Registers a button and tells whether it has the focus
    bool Add(Rectangle r) {
        rects_.push_back(r);
        return static_cast<int>(rects_.size()) - 1 == focus_;
    }
    bool Press() const { return press_; }

private:
    void Move(float dx, float dy) {
        const Rectangle& from = rects_[static_cast<size_t>(focus_)];
        const Vector2 c{from.x + from.width * 0.5f, from.y + from.height * 0.5f};
        float best = 1.0e9f;
        for (size_t i = 0; i < rects_.size(); ++i) {
            const Vector2 d{rects_[i].x + rects_[i].width * 0.5f - c.x, rects_[i].y + rects_[i].height * 0.5f - c.y};
            const float ahead = d.x * dx + d.y * dy;
            const float aside = std::abs(d.x * dy) + std::abs(d.y * dx);
            if (ahead < 4.0f) continue;
            const float cost = ahead + aside * 0.35f;
            if (cost < best) {
                best = cost;
                focus_ = static_cast<int>(i);
            }
        }
    }

    std::vector<Rectangle> rects_;
    int id_ = 0;
    int focus_ = 0;
    bool active_ = false;
    bool used_ = false;
    bool press_ = false;
};

PadMenu g_pad_menu;
bool g_pointer_blocked = false;  // the page behind an open window ignores mouse and touch

bool DrawInteractiveButton(Rectangle rect, const char* label, bool selected, Color accent = Color{42, 138, 245, 255}) {
    const bool focused = g_pad_menu.Active() && g_pad_menu.Add(rect);
    Vector2 mp = GetMousePosition();
    bool hovered = !g_pointer_blocked && CheckCollisionPointRec(mp, rect);
    bool active = selected || hovered || focused;

    Color bg = active ? accent : Color{24, 29, 40, 238};
    if (hovered && !selected) {
        bg = Color{static_cast<unsigned char>(accent.r * 0.65f),
                   static_cast<unsigned char>(accent.g * 0.65f),
                   static_cast<unsigned char>(accent.b * 0.65f), 240};
    }
    DrawRectangleRounded(rect, 0.22f, 6, bg);
    DrawRectangleRoundedLinesEx(rect, 0.22f, 6, active ? 2.2f : 1.2f,
                                active ? RAYWHITE : Color{75, 86, 110, 200});

    // Labels always stay inside their button, whatever the language or the car name
    int font_sz = (rect.height >= 40.0f) ? 19 : 16;
    while (font_sz > 10 && MeasureText(label, font_sz) > rect.width - 14.0f) --font_sz;
    int tw = MeasureText(label, font_sz);
    DrawText(label,
             static_cast<int>(rect.x + (rect.width - tw) * 0.5f),
             static_cast<int>(rect.y + (rect.height - font_sz) * 0.5f),
             font_sz, RAYWHITE);

    if (focused) {
        const Rectangle ring{rect.x - 4.0f, rect.y - 4.0f, rect.width + 8.0f, rect.height + 8.0f};
        DrawRectangleRoundedLinesEx(ring, 0.24f, 6, 3.0f, Color{255, 214, 64, 255});
    }
    return (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || (focused && g_pad_menu.Press());
}

// Marks the row that left/right and A act on
void DrawFocusRow(Rectangle r) {
    DrawRectangleRoundedLinesEx(Rectangle{r.x - 5.0f, r.y - 5.0f, r.width + 10.0f, r.height + 10.0f}, 0.24f, 6, 3.0f, Color{255, 214, 64, 255});
}

bool DrawSliderRow(Rectangle rect,
                   const char* label,
                   const char* value_str,
                   float norm_val,
                   bool selected,
                   float& out_new_norm,
                   Color bar_col = Color{55, 195, 255, 255}) {
    Vector2 mp = GetMousePosition();
    bool hovered = !g_pointer_blocked && CheckCollisionPointRec(mp, rect);
    DrawRectangleRounded(rect, 0.18f, 4, (selected || hovered) ? Color{34, 42, 58, 242} : Color{20, 24, 34, 225});
    if (selected) {
        DrawRectangleRoundedLinesEx(rect, 0.18f, 4, 2.0f, bar_col);
    }

    DrawText(label, static_cast<int>(rect.x + 12), static_cast<int>(rect.y + 9), 15, Color{225, 232, 245, 255});

    Rectangle bar{rect.x + rect.width * 0.44f, rect.y + 11.0f, rect.width * 0.34f, 12.0f};
    DrawRectangleRounded(bar, 0.4f, 4, Color{12, 15, 22, 255});
    float clamped = std::clamp(norm_val, 0.0f, 1.0f);
    if (clamped > 0.005f) {
        DrawRectangleRounded(Rectangle{bar.x, bar.y, bar.width * clamped, bar.height}, 0.4f, 4, bar_col);
    }
    DrawCircleV(Vector2{bar.x + bar.width * clamped, bar.y + 6.0f}, 7.0f, RAYWHITE);

    DrawText(value_str, static_cast<int>(bar.x + bar.width + 14.0f), static_cast<int>(rect.y + 9), 15, Color{250, 215, 65, 255});

    if (!g_pointer_blocked && IsMouseButtonDown(MOUSE_BUTTON_LEFT) &&
        CheckCollisionPointRec(mp, Rectangle{bar.x - 10.0f, rect.y, bar.width + 20.0f, rect.height})) {
        out_new_norm = std::clamp((mp.x - bar.x) / bar.width, 0.0f, 1.0f);
        return true;
    }
    return false;
}

}  // namespace

void UiScreens::Initialize(const GameDatabase& /*db*/, PlayerSaveData& save) {
    if (save.choosing_starter) {
        screen_ = AppScreen::STARTER_SELECT;
    } else if (save.garage.empty()) {
        screen_ = AppScreen::DEALERSHIP;
    } else {
        screen_ = AppScreen::GARAGE_HUB;
    }
}

OwnedCar* UiScreens::GetActiveCar(PlayerSaveData& save) const {
    for (auto& c : save.garage) {
        if (c.uid == save.active_car_uid) return &c;
    }
    return save.garage.empty() ? nullptr : &save.garage.front();
}

void UiScreens::ShowToast(const std::string& msg, Color col) {
    toast_text_ = msg;
    toast_color_ = col;
    toast_timer_ = 2.8f;
}

void UiScreens::DrawTopHeader(const GameDatabase& db, const PlayerSaveData& save, const char* title, bool using_gamepad, int sw) {
    DrawRectangle(0, 0, sw, 54, Color{10, 13, 20, 245});
    DrawLine(0, 54, sw, 54, Color{58, 72, 98, 255});

    DrawText(title, 22, 15, 22, Color{245, 205, 45, 255});
    int title_end_x = 22 + MeasureText(title, 22) + 28;
    int info_x = std::max(335, title_end_x);

    // Active car summary in center (only drawn when enough horizontal space remains)
    const OwnedCar* active = nullptr;
    for (const auto& c : save.garage) {
        if (c.uid == save.active_car_uid) { active = &c; break; }
    }
    if (active == nullptr && !save.garage.empty()) active = &save.garage.front();

    if (active != nullptr && info_x < sw - 340) {
        const CarDef* cdef = db.FindCar(active->car_id);
        const EngineDef* edef = db.FindEngine(active->engine_id);
        ComputedCarStats st = db.ComputeCarStats(*active);
        char car_info[160];
        std::snprintf(car_info, sizeof(car_info), "%s | %s (%s) | %.0f CV | %.0f Nm | %.0f kg",
                      cdef ? cdef->name.c_str() : "Carro",
                      cdef ? cdef->drivetrain.c_str() : "RWD",
                      edef ? edef->code.c_str() : "ENG",
                      st.peak_hp, st.peak_torque_nm, st.total_weight_kg);
        const float right_edge = static_cast<float>(sw - MeasureText(FormatMoney(save.money).c_str(), 24) - 172);
        if (right_edge - info_x > 120.0f) DrawTextFit(car_info, static_cast<float>(info_x), 19.0f, 15, right_edge - info_x, Color{205, 218, 238, 255});
    } else if (active == nullptr) {
        DrawText("GARAGEM VAZIA - COMPRA UM CARRO NO CONCESSIONÁRIO!", info_x, 19, 15, Color{255, 95, 95, 255});
    }

    const std::string money_txt = FormatMoney(save.money);
    int mw = MeasureText(money_txt.c_str(), 24);
    DrawText(money_txt.c_str(), sw - mw - 24, 15, 24, Color{75, 240, 120, 255});

    if (screen_ != AppScreen::GARAGE_HUB && screen_ != AppScreen::RACE_ACTIVE && !save.garage.empty()) {
        const char* back_lbl = using_gamepad ? "[B] Voltar" : "< Voltar";
        if (DrawInteractiveButton(Rectangle{static_cast<float>(sw - mw - 148), 11.0f, 114.0f, 32.0f}, back_lbl, false)) {
            if (screen_ == AppScreen::MECH_UPGRADES || screen_ == AppScreen::VISUAL_SHOP) {
                header_back_clicked_ = true;
            } else {
                screen_ = AppScreen::GARAGE_HUB;
            }
        }
    }
}

void UiScreens::DrawRimPicker(const GameDatabase& db, OwnedCar& car, const OwnedCar& saved, const InputState& in, EngineAudioSynth& audio, Rectangle panel) {
    const auto& options = db.VisualParts("rims");
    if (options.empty()) {
        show_rim_picker_ = false;
        return;
    }
    constexpr int kCols = 6;
    constexpr int kRows = 4;
    constexpr int kPerPage = kCols * kRows;
    const int n = static_cast<int>(options.size());
    const int pages = (n + kPerPage - 1) / kPerPage;
    const int before = rim_cursor_;
    if (in.nav_left) rim_cursor_ = std::max(0, rim_cursor_ - 1);
    if (in.nav_right) rim_cursor_ = std::min(n - 1, rim_cursor_ + 1);
    if (in.nav_up && rim_cursor_ >= kCols) rim_cursor_ -= kCols;
    if (in.nav_down && rim_cursor_ + kCols < n) rim_cursor_ += kCols;
    if (in.tab_prev) rim_cursor_ = std::max(0, rim_cursor_ - kPerPage);
    if (in.tab_next) rim_cursor_ = std::min(n - 1, rim_cursor_ + kPerPage);

    const int page = rim_cursor_ / kPerPage;
    DrawText(TextFormat("JANTES  %d/%d", page + 1, pages), static_cast<int>(panel.x + 18), static_cast<int>(panel.y + 14), 20, Color{250, 210, 60, 255});
    DrawText("[L] / [R] mudar de página", static_cast<int>(panel.x + 340), static_cast<int>(panel.y + 18), 15, Color{150, 164, 190, 255});

    const CarDef* cdef = db.FindCar(car.car_id);
    const float cell = (panel.width - 28.0f) / kCols;
    for (int i = 0; i < kPerPage; ++i) {
        const int k = page * kPerPage + i;
        if (k >= n) break;
        const VisualPartDef& vp = options[static_cast<size_t>(k)];
        const Rectangle box{panel.x + 14.0f + (i % kCols) * cell, panel.y + 46.0f + (i / kCols) * (cell + 3.0f), cell - 5.0f, cell - 2.0f};
        const bool sel = k == rim_cursor_;
        const bool owned = vp.style_index == 0 || saved.unlocked_items.count("rims_" + std::to_string(vp.style_index)) > 0;
        DrawRectangleRounded(box, 0.12f, 5, sel ? Color{40, 66, 104, 255} : Color{24, 29, 41, 255});
        if (sel) DrawRectangleRoundedLinesEx(box, 0.12f, 5, 2.0f, Color{65, 185, 255, 255});
        const int style = (vp.style_index == 0 && cdef != nullptr) ? ArtRimForCar(cdef->number) : vp.style_index;
        CarRenderer::DrawWheelShowcase(Vector2{box.x + box.width * 0.5f, box.y + box.height * 0.5f}, box.width * 0.43f, 0.36f, style,
                                       style >= kFirstArtRim ? Color{255, 255, 255, 0} : Color{196, 200, 208, 255}, Color{70, 74, 84, 255}, 0.0f, false);
        if (owned) DrawCircleV(Vector2{box.x + box.width - 10.0f, box.y + 10.0f}, 5.0f, Color{80, 235, 130, 255});
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), box)) rim_cursor_ = k;
    }
    if (rim_cursor_ != before) audio.TriggerUiClick();

    const VisualPartDef& cur = options[static_cast<size_t>(rim_cursor_)];
    car.rims_style = cur.style_index;  // live preview on the car
    const bool cur_owned = cur.style_index == 0 || saved.unlocked_items.count("rims_" + std::to_string(cur.style_index)) > 0;
    const float y = panel.y + panel.height - 118.0f;
    DrawTextFit(cur.name.c_str(), panel.x + 18.0f, y, 20, panel.width - 36.0f, RAYWHITE);
    DrawText(cur_owned ? "Já é tua" : TextFormat("$%d", cur.price), static_cast<int>(panel.x + 18), static_cast<int>(y + 27), 18, Color{80, 235, 130, 255});
    if (DrawInteractiveButton(Rectangle{panel.x + 16.0f, panel.y + panel.height - 58.0f, panel.width - 32.0f, 44.0f}, "ESCOLHER ESTA JANTE [A]", true, Color{38, 155, 85, 255}) || in.confirm) {
        show_rim_picker_ = false;
        audio.TriggerUiClick();
    }
}

void UiScreens::DrawUpdateModal(const InputState& in, EngineAudioSynth& audio, int sw, int sh, bool& quit_req) {
    auto& ota = OtaUpdater::Instance();
    const UpdateStatus st = ota.Status();
    if (in.cancel) {
        show_ota_modal_ = false;
        audio.TriggerUiClick();
        return;
    }

    DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 200});
    const Rectangle md{sw * 0.5f - 340.0f, sh * 0.5f - 200.0f, 680.0f, 400.0f};
    const float x = md.x + 30.0f;
    const float inner = md.width - 60.0f;
    DrawRectangleRounded(md, 0.05f, 6, Color{15, 20, 30, 252});
    DrawRectangleRoundedLinesEx(md, 0.05f, 6, 2.0f, Color{65, 175, 245, 245});
    DrawText("ATUALIZAÇÕES", static_cast<int>(x), static_cast<int>(md.y + 22), 24, Color{250, 210, 60, 255});
    DrawText(TextFormat("Versão instalada: %s", OtaUpdater::kAppVersion), static_cast<int>(x), static_cast<int>(md.y + 62), 18, Color{195, 215, 242, 255});

    std::string title;
    std::string detail;
    Color title_color = RAYWHITE;
    const char* action = nullptr;
    const float mb_done = static_cast<float>(st.bytes_done) / 1048576.0f;
    const float mb_total = static_cast<float>(st.bytes_total) / 1048576.0f;
    switch (st.phase) {
        case UpdatePhase::IDLE:
            title = "Procura versões novas no GitHub.";
            action = "PROCURAR [A]";
            break;
        case UpdatePhase::CHECKING:
            title = "A procurar...";
            break;
        case UpdatePhase::UP_TO_DATE:
            title = "Já tens a versão mais recente.";
            title_color = Color{80, 235, 130, 255};
            action = "PROCURAR OUTRA VEZ [A]";
            break;
        case UpdatePhase::AVAILABLE:
            title = TextFormat("Nova versão %s  (%.0f MB)", st.latest.c_str(), static_cast<double>(mb_total));
            detail = st.notes;
            title_color = Color{80, 235, 130, 255};
            action = "ATUALIZAR AGORA [A]";
            break;
        case UpdatePhase::DOWNLOADING:
            title = TextFormat("A descarregar %s...", st.latest.c_str());
            detail = "Podes fechar esta janela e continuar a jogar.";
            break;
        case UpdatePhase::READY:
            title = TextFormat("A %s está pronta.", st.latest.c_str());
            detail = "É instalada quando o jogo fechar. O teu progresso fica guardado.";
            title_color = Color{80, 235, 130, 255};
            action = "REINICIAR E INSTALAR [A]";
            break;
        case UpdatePhase::FAILED:
            title = "Não foi possível atualizar.";
            detail = st.message;
            title_color = Color{255, 110, 95, 255};
            action = "TENTAR OUTRA VEZ [A]";
            break;
    }
    DrawTextFit(title.c_str(), x, md.y + 108.0f, 24, inner, title_color);
    float y = md.y + 146.0f;
    for (size_t pos = 0; pos < detail.size();) {
        size_t end = detail.find('\n', pos);
        if (end == std::string::npos) end = detail.size();
        DrawTextFit(detail.substr(pos, end - pos).c_str(), x, y, 17, inner, Color{190, 202, 222, 255});
        y += 25.0f;
        pos = end + 1;
    }
    if (st.phase == UpdatePhase::DOWNLOADING) {
        const Rectangle bar{x, md.y + 196.0f, inner, 20.0f};
        const float done = (mb_total > 0.0f) ? std::clamp(mb_done / mb_total, 0.0f, 1.0f) : 0.0f;
        DrawRectangleRounded(bar, 0.5f, 6, Color{38, 46, 64, 255});
        if (done > 0.02f) DrawRectangleRounded(Rectangle{bar.x, bar.y, bar.width * done, bar.height}, 0.5f, 6, Color{70, 185, 255, 255});
        DrawText(TextFormat("%.1f / %.1f MB", static_cast<double>(mb_done), static_cast<double>(mb_total)),
                 static_cast<int>(x), static_cast<int>(bar.y + 32), 17, Color{195, 215, 242, 255});
    }

    if (action != nullptr &&
        (DrawInteractiveButton(Rectangle{x, md.y + md.height - 78.0f, 400.0f, 52.0f}, action, true, Color{38, 155, 85, 255}) || in.confirm)) {
        audio.TriggerUiClick();
        if (st.phase == UpdatePhase::AVAILABLE) {
            ota.StartDownload();
        } else if (st.phase == UpdatePhase::READY) {
            ota.RequestRelaunch();
            quit_req = true;
        } else {
            ota.StartCheck(false);
        }
    }
    if (DrawInteractiveButton(Rectangle{md.x + md.width - 210.0f, md.y + md.height - 78.0f, 180.0f, 52.0f}, "FECHAR [B]", false, Color{62, 76, 102, 255})) {
        show_ota_modal_ = false;
        audio.TriggerUiClick();
    }
}

void UiScreens::HandleGarageHub(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                                EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                DynoSimulator& dyno_sim, float dt, int sw, int sh, bool& quit_req) {
    if (save.garage.empty()) {
        screen_ = AppScreen::DEALERSHIP;
        return;
    }

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, "GARAGEM", in.using_gamepad, sw);

    OwnedCar* active = GetActiveCar(save);
    if (active == nullptr) return;
    const CarDef* cdef = db.FindCar(active->car_id);
    const EngineDef* edef = db.FindEngine(active->engine_id);
    ComputedCarStats stats = db.ComputeCarStats(*active);

    // Rev engine in showroom up to this engine's real redline (with rev-limiter bounce) or settle to its real idle_rpm
    if (in.throttle > 0.1f) {
        showroom_rpm_ += 5600.0f * in.throttle * dt;
        if (showroom_rpm_ >= stats.redline_rpm) {
            showroom_rpm_ = stats.redline_rpm - 180.0f;
        }
    } else {
        showroom_rpm_ = std::clamp(showroom_rpm_ - 3400.0f * dt, stats.idle_rpm, stats.max_rpm);
    }

    SynthControlParams sp;
    sp.active = true;
    sp.rpm = showroom_rpm_;
    sp.redline_rpm = stats.redline_rpm;
    sp.throttle = in.throttle;
    sp.boost_bar = (in.throttle > 0.2f) ? std::min(active->tuning.boost_target_bar, 0.6f) : 0.0f;
    sp.exhaust_bass = stats.exhaust_bass;
    if (edef != nullptr) sp.profile = edef->sound;
    audio.SetParams(sp);

    // Draw player's car in 2.5D showroom
    CarRenderPose pose;
    pose.px_per_meter = 114.0f;
    pose.rear_bumper_screen_x = 120.0f;
    pose.ground_screen_y = sh * 0.65f;
    pose.headlights_on = true;
    car_renderer.DrawCarShowroom(db, *active, pose);

    // Garage car switcher bar under car (unlimited garage slots!)
    int active_idx = 0;
    for (size_t i = 0; i < save.garage.size(); ++i) {
        if (save.garage[i].uid == active->uid) { active_idx = static_cast<int>(i); break; }
    }

    int base_sell = 0, upg_sell = 0;
    int total_sell = ComputeCarResaleValue(db, *active, base_sell, upg_sell);

    if (!show_sell_modal_ && !show_ota_modal_ && !show_new_game_modal_ && (in.tab_prev || DrawInteractiveButton(Rectangle{45.0f, sh * 0.68f, 116.0f, 40.0f}, "< Anterior", false))) {
        active_idx = (active_idx - 1 + static_cast<int>(save.garage.size())) % static_cast<int>(save.garage.size());
        save.active_car_uid = save.garage[active_idx].uid;
        save_mgr.Save(save);
        audio.TriggerUiClick();
        active = GetActiveCar(save);
        cdef = db.FindCar(active->car_id);
        edef = db.FindEngine(active->engine_id);
        stats = db.ComputeCarStats(*active);
        showroom_rpm_ = stats.idle_rpm;
        total_sell = ComputeCarResaleValue(db, *active, base_sell, upg_sell);
    }
    if (!show_sell_modal_ && !show_ota_modal_ && !show_new_game_modal_ &&
        (DrawInteractiveButton(Rectangle{446.0f, sh * 0.68f, 138.0f, 40.0f},
                               TextFormat(in.using_gamepad ? "[+] Vender ($%d)" : "Vender ($%d)", total_sell), false, Color{168, 56, 46, 255}) ||
         in.plus_pressed)) {
        show_sell_modal_ = true;
        audio.TriggerUiClick();
    }
    if (!show_sell_modal_ && !show_ota_modal_ && !show_new_game_modal_ && (in.tab_next || DrawInteractiveButton(Rectangle{592.0f, sh * 0.68f, 128.0f, 40.0f}, "Seguinte >", false))) {
        active_idx = (active_idx + 1) % static_cast<int>(save.garage.size());
        save.active_car_uid = save.garage[active_idx].uid;
        save_mgr.Save(save);
        audio.TriggerUiClick();
        active = GetActiveCar(save);
        cdef = db.FindCar(active->car_id);
        edef = db.FindEngine(active->engine_id);
        stats = db.ComputeCarStats(*active);
        showroom_rpm_ = stats.idle_rpm;
        total_sell = ComputeCarResaleValue(db, *active, base_sell, upg_sell);
    }

    char garage_slot[160];
    std::snprintf(garage_slot, sizeof(garage_slot), "Carro %d/%zu (Sem Limite)\n%s",
                  active_idx + 1, save.garage.size(), cdef ? cdef->name.c_str() : "");
    DrawText(garage_slot, 168, static_cast<int>(sh * 0.675f + 2), 15, RAYWHITE);

    // Spec & Telemetry Records Card bottom-left
    Rectangle spec_card{45.0f, sh * 0.755f, 675.0f, 158.0f};
    DrawRectangleRounded(spec_card, 0.12f, 6, Color{14, 18, 26, 232});
    DrawRectangleRoundedLinesEx(spec_card, 0.12f, 6, 1.5f, Color{65, 78, 102, 220});

    char line1[180], line2[180], line3[180], line4[180];
    std::snprintf(line1, sizeof(line1), "Motor: %s (%s) | Ralentim %.0f -> Redline %.0f RPM | %s",
                  edef ? edef->code.c_str() : "", edef ? edef->layout.c_str() : "",
                  stats.idle_rpm, stats.redline_rpm, cdef ? cdef->drivetrain.c_str() : "RWD");
    std::snprintf(line2, sizeof(line2), "Potência: %.0f CV @ %.0f RPM  |  Binário: %.0f Nm @ %.0f RPM  |  Peso: %.0f kg",
                  stats.peak_hp, stats.peak_hp_rpm, stats.peak_torque_nm, stats.peak_torque_rpm, stats.total_weight_kg);
    std::snprintf(line3, sizeof(line3), "Recorde 1/4 Milha: %s  |  1/2 Milha: %s  |  Vel. Máx: %.1f km/h",
                  active->best_quarter_sec > 0.0f ? TextFormat("%.3fs", active->best_quarter_sec) : "--",
                  active->best_half_sec > 0.0f ? TextFormat("%.3fs", active->best_half_sec) : "--",
                  active->best_trap_kmh);
    std::snprintf(line4, sizeof(line4), "Carreira: Tier %d/6  |  Vitórias: %d (%d Pink Slips)  |  HUD: %s",
                  save.unlocked_tier, save.total_wins, save.pinkslips_won,
                  HudRenderer::GetHudStyleName(save.hud_style));

    DrawText(line1, 62, static_cast<int>(spec_card.y + 14), 15, Color{225, 232, 245, 255});
    DrawText(line2, 62, static_cast<int>(spec_card.y + 48), 15, Color{90, 230, 145, 255});
    DrawText(line3, 62, static_cast<int>(spec_card.y + 82), 15, Color{250, 205, 65, 255});
    DrawText(line4, 62, static_cast<int>(spec_card.y + 116), 14, Color{165, 185, 215, 255});

    if (!show_sell_modal_ && in.hud_cycle_pressed) {
        save.hud_style = static_cast<HudStyle>((static_cast<int>(save.hud_style) + 1) % 4);
        save_mgr.Save(save);
        ShowToast(std::string("Estilo de HUD alterado: ") + HudRenderer::GetHudStyleName(save.hud_style));
    }

    // Right navigation menu
    struct HubItem { const char* title; const char* hint; Color accent; };
    const std::string dealer_line = std::to_string(db.Cars().size()) + " carros à venda";
    const HubItem kHub[9] = {
        {"MODO CARREIRA", "Rivais, bosses e apostas do carro", Color{226, 46, 78, 255}},
        {"PISTA LIVRE", "Treina o arranque em 1/4 ou 1/2 milha", Color{36, 138, 235, 255}},
        {"MECÂNICA", "Peças, turbo, nitro, caixa e troca de motor", Color{232, 128, 32, 255}},
        {"OFICINA VISUAL", "Pintura, vinis, kits, jantes e néon", Color{176, 70, 226, 255}},
        {"AFINAÇÃO", "Relações de caixa, suspensão, pneus e turbo", Color{40, 178, 120, 255}},
        {"BANCO DE POTÊNCIA", "Mede cavalos e binário em tempo real", Color{218, 160, 28, 255}},
        {"CONCESSIONÁRIO", dealer_line.c_str(), Color{48, 122, 198, 255}},
        {"NOVO JOGO", "Recomeça a carreira com um carro básico", Color{120, 130, 150, 255}},
        {"GUARDAR E SAIR", "", Color{120, 130, 150, 255}},
    };

    bool modal_open = show_sell_modal_ || show_ota_modal_ || show_new_game_modal_;

    const UpdatePhase update_phase = OtaUpdater::Instance().Status().phase;
    const bool update_news = update_phase == UpdatePhase::AVAILABLE || update_phase == UpdatePhase::READY;
    if (!modal_open && (in.special_action ||
                        DrawInteractiveButton(Rectangle{45.0f, 68.0f, 300.0f, 36.0f},
                                              update_news ? TextFormat("[Y] Nova versão %s!", OtaUpdater::Instance().Status().latest.c_str())
                                                          : TextFormat("[Y] Atualizações (%s)", OtaUpdater::kAppVersion),
                                              update_news, update_news ? Color{38, 155, 85, 255} : Color{38, 88, 135, 255}))) {
        show_ota_modal_ = true;
        if (!update_news) OtaUpdater::Instance().StartCheck(false);
        audio.TriggerUiClick();
    }

    if (!modal_open) {
        if (in.nav_up) { hub_cursor_ = (hub_cursor_ + 8) % 9; audio.TriggerUiClick(); }
        if (in.nav_down) { hub_cursor_ = (hub_cursor_ + 1) % 9; audio.TriggerUiClick(); }
    }

    int triggered = -1;
    for (int i = 0; i < 9; ++i) {
        const bool small = i >= 7;
        const Rectangle btn = small ? Rectangle{745.0f + (i - 7) * 256.0f, 76.0f + 7 * 80.0f, 249.0f, 56.0f}
                                    : Rectangle{745.0f, 76.0f + i * 80.0f, 505.0f, 70.0f};
        const bool hover = !modal_open && CheckCollisionPointRec(GetMousePosition(), btn);
        const bool sel = hub_cursor_ == i;
        const Color ac = kHub[i].accent;
        DrawRectangleRounded(btn, 0.16f, 6, Color{13, 16, 25, 236});
        if (sel || hover) {
            DrawRectangleGradientH(static_cast<int>(btn.x + 6), static_cast<int>(btn.y), static_cast<int>(btn.width - 12), static_cast<int>(btn.height),
                                   Color{ac.r, ac.g, ac.b, static_cast<unsigned char>(sel ? 215 : 120)}, Color{ac.r, ac.g, ac.b, 18});
        }
        DrawRectangleRounded(Rectangle{btn.x, btn.y, 7.0f, btn.height}, 0.8f, 4, ac);
        DrawRectangleRoundedLinesEx(btn, 0.16f, 6, sel ? 2.0f : 1.0f, sel ? RAYWHITE : Color{62, 72, 96, 210});
        if (small) {
            DrawTextFit(kHub[i].title, btn.x + 22.0f, btn.y + 18.0f, 19, btn.width - 36.0f, RAYWHITE);
        } else {
            DrawTextFit(kHub[i].title, btn.x + 26.0f, btn.y + 11.0f, 25, btn.width - 60.0f, RAYWHITE);
            DrawTextFit(kHub[i].hint, btn.x + 26.0f, btn.y + 42.0f, 16, btn.width - 60.0f, sel ? Color{255, 255, 255, 225} : Color{150, 164, 190, 255});
        }
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            hub_cursor_ = i;
            triggered = i;
        }
    }
    if (!modal_open && in.confirm) triggered = hub_cursor_;

    if (show_ota_modal_ && modal_open) DrawUpdateModal(in, audio, sw, sh, quit_req);

    if (show_sell_modal_) {
        if (in.cancel) {
            show_sell_modal_ = false;
            audio.TriggerUiClick();
        } else {
            DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 185});
            Rectangle md{sw * 0.5f - 290.0f, sh * 0.5f - 145.0f, 580.0f, 290.0f};
            DrawRectangleRounded(md, 0.08f, 6, Color{15, 20, 30, 252});
            DrawRectangleRoundedLinesEx(md, 0.08f, 6, 2.0f, Color{235, 165, 55, 245});

            DrawText("CONFIRMAR VENDA DE CARRO", static_cast<int>(md.x + 26), static_cast<int>(md.y + 18), 21, Color{250, 205, 55, 255});
            DrawText(cdef ? cdef->name.c_str() : "Carro", static_cast<int>(md.x + 26), static_cast<int>(md.y + 56), 19, RAYWHITE);
            DrawText(TextFormat("Valor Base (70%%): $ %d   +   Peças & Swap (50%%): $ %d", base_sell, upg_sell),
                     static_cast<int>(md.x + 26), static_cast<int>(md.y + 94), 15, Color{195, 212, 238, 255});
            DrawText(TextFormat("RECEBES: +$ %d   |   Saldo Final: $ %lld",
                                total_sell, static_cast<long long>(save.money + total_sell)),
                     static_cast<int>(md.x + 26), static_cast<int>(md.y + 132), 18, Color{85, 245, 130, 255});
            DrawText("Atenção: esta venda é permanente e remove o carro da garagem.",
                     static_cast<int>(md.x + 26), static_cast<int>(md.y + 172), 14, Color{240, 150, 145, 255});

            g_pad_menu.Begin(in, 1, 0);
            if (DrawInteractiveButton(Rectangle{md.x + 26.0f, md.y + 216.0f, 245.0f, 48.0f},
                                      "Cancelar", false, Color{58, 76, 108, 255})) {
                show_sell_modal_ = false;
                audio.TriggerUiClick();
            }
            const bool sell = DrawInteractiveButton(Rectangle{md.x + 308.0f, md.y + 216.0f, 246.0f, 48.0f},
                                                    TextFormat("Vender (+$%d)", total_sell), false, Color{38, 172, 86, 255});
            g_pad_menu.End();
            if (sell) {
                if (save.garage.size() <= 1 && (save.money + total_sell) < 6500) {
                    ShowToast("Não podes vender o último carro sem saldo para comprar outro!", Color{255, 80, 80, 255});
                } else {
                    std::string sold_name = cdef ? cdef->name : "Carro";
                    save.money += total_sell;
                    save.garage.erase(save.garage.begin() + active_idx);
                    if (!save.garage.empty()) {
                        int next_i = std::clamp(active_idx, 0, static_cast<int>(save.garage.size()) - 1);
                        save.active_car_uid = save.garage[next_i].uid;
                    } else {
                        screen_ = AppScreen::DEALERSHIP;
                    }
                    save_mgr.Save(save);
                    show_sell_modal_ = false;
                    audio.TriggerBackfire(0.65f);
                    ShowToast(TextFormat("Vendido: %s por $ %d!", sold_name.c_str(), total_sell), Color{80, 245, 130, 255});
                    return;
                }
            }
        }
    }

    if (show_new_game_modal_) {
        DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 200});
        Rectangle md{sw * 0.5f - 310.0f, sh * 0.5f - 130.0f, 620.0f, 260.0f};
        DrawRectangleRounded(md, 0.08f, 6, Color{15, 20, 30, 252});
        DrawRectangleRoundedLinesEx(md, 0.08f, 6, 2.0f, Color{235, 72, 72, 245});
        DrawTextCentered("COMEÇAR UM JOGO NOVO?", md.x + md.width * 0.5f, md.y + 26.0f, 26, md.width - 40.0f, RAYWHITE);
        DrawTextCentered("Perdes os carros, o dinheiro e o progresso da carreira atual.", md.x + md.width * 0.5f, md.y + 76.0f, 18, md.width - 40.0f, Color{255, 150, 140, 255});
        DrawTextCentered("Escolhes depois um de 5 carros básicos para recomeçar.", md.x + md.width * 0.5f, md.y + 106.0f, 17, md.width - 40.0f, Color{190, 204, 228, 255});
        const bool back = DrawInteractiveButton(Rectangle{md.x + 30.0f, md.y + 176.0f, 270.0f, 54.0f}, in.using_gamepad ? "[B] Continuar a jogar" : "Continuar a jogar", true, Color{48, 92, 168, 255});
        const bool wipe = DrawInteractiveButton(Rectangle{md.x + 320.0f, md.y + 176.0f, 270.0f, 54.0f}, in.using_gamepad ? "[Y] Apagar e recomeçar" : "Apagar e recomeçar", false, Color{190, 44, 48, 255});
        if (back || in.cancel) {
            show_new_game_modal_ = false;
            audio.TriggerUiClick();
        } else if (wipe || in.special_action) {
            show_new_game_modal_ = false;
            save_mgr.ResetToNewGame(save);
            save_mgr.Save(save);
            starter_idx_ = 0;
            screen_ = AppScreen::STARTER_SELECT;
            audio.TriggerBackfire(0.7f);
            return;
        }
    }

    if (triggered >= 0) {
        audio.TriggerUiClick();
        switch (triggered) {
            case 0:
                career_tier_idx_ = std::clamp(save.unlocked_tier - 1, 0, static_cast<int>(db.CareerTiers().size()) - 1);
                career_rival_idx_ = 0;
                screen_ = AppScreen::CAREER_SELECT;
                break;
            case 1:
                screen_ = AppScreen::FREE_RUN_SETUP;
                break;
            case 2:
                mech_tab_idx_ = 0;
                mech_item_idx_ = 0;
                draft_car_ = *active;
                draft_car_uid_ = active->uid;
                show_cart_modal_ = false;
                header_back_clicked_ = false;
                screen_ = AppScreen::MECH_UPGRADES;
                break;
            case 3:
                vis_tab_idx_ = 0;
                vis_row_idx_ = 0;
                draft_car_ = *active;
                draft_car_uid_ = active->uid;
                show_cart_modal_ = false;
                header_back_clicked_ = false;
                screen_ = AppScreen::VISUAL_SHOP;
                break;
            case 4:
                tune_row_idx_ = 0;
                screen_ = AppScreen::TUNING_MENU;
                break;
            case 5:
                dyno_sim.Configure(db, *active, false);
                dyno_sim.StartPull();
                screen_ = AppScreen::DYNO_ROOM;
                break;
            case 6:
                screen_ = AppScreen::DEALERSHIP;
                break;
            case 7:
                show_new_game_modal_ = true;
                break;
            case 8:
                save_mgr.Save(save);
                quit_req = true;
                break;
        }
    }
}

void UiScreens::HandleStarterSelect(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                                    EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                    int sw, int sh) {
    const auto& starters = db.Starters();
    if (starters.empty()) {
        screen_ = AppScreen::DEALERSHIP;
        return;
    }
    const int n = static_cast<int>(starters.size());
    if (in.nav_left || in.tab_prev) { starter_idx_ = (starter_idx_ + n - 1) % n; audio.TriggerUiClick(); }
    if (in.nav_right || in.tab_next) { starter_idx_ = (starter_idx_ + 1) % n; audio.TriggerUiClick(); }
    starter_idx_ = std::clamp(starter_idx_, 0, n - 1);

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawRectangle(0, 0, sw, 54, Color{10, 13, 20, 245});
    DrawText("ESCOLHE O TEU PRIMEIRO CARRO", 28, 13, 27, Color{245, 205, 45, 255});
    DrawTextFit("Todos andam perto dos 120 CV. Ganha corridas, melhora-o e sobe na carreira.", 470.0f, 19.0f, 17, sw - 500.0f, Color{190, 204, 228, 255});

    const StarterDef& pick = starters[static_cast<size_t>(starter_idx_)];
    const CarDef* def = db.FindCar(pick.car_id);
    if (def == nullptr) return;
    OwnedCar preview = db.CreateStockOwnedCar(*def, 0);
    const ComputedCarStats st = db.ComputeCarStats(preview);
    const EngineDef* eng = db.FindEngine(def->stock_engine_id);

    CarRenderPose pose;
    pose.px_per_meter = 142.0f;
    pose.rear_bumper_screen_x = 400.0f - def->visual.length_m * pose.px_per_meter * 0.5f;
    pose.ground_screen_y = sh * 0.655f;
    car_renderer.DrawCarShowroom(db, preview, pose);

    // Spec card
    Rectangle card{790.0f, 76.0f, 462.0f, 400.0f};
    DrawRectangleRounded(card, 0.05f, 6, Color{12, 16, 25, 238});
    DrawRectangleRoundedLinesEx(card, 0.05f, 6, 1.6f, Color{82, 104, 146, 230});
    DrawTextFit(def->name, card.x + 22.0f, card.y + 16.0f, 30, card.width - 44.0f, RAYWHITE);
    DrawTextFit(pick.tagline, card.x + 22.0f, card.y + 54.0f, 16, card.width - 44.0f, Color{250, 208, 92, 255});

    auto stat = [&](int row, const char* label, const std::string& value, float norm, Color col) {
        const float y = card.y + 94.0f + row * 47.0f;
        DrawText(label, static_cast<int>(card.x + 22.0f), static_cast<int>(y), 17, Color{172, 186, 212, 255});
        DrawText(value.c_str(), static_cast<int>(card.x + card.width - 22.0f - MeasureText(value.c_str(), 19)), static_cast<int>(y - 1), 19, RAYWHITE);
        Rectangle bg{card.x + 22.0f, y + 24.0f, card.width - 44.0f, 8.0f};
        DrawRectangleRounded(bg, 1.0f, 4, Color{34, 40, 56, 255});
        DrawRectangleRounded(Rectangle{bg.x, bg.y, bg.width * std::clamp(norm, 0.05f, 1.0f), bg.height}, 1.0f, 4, col);
    };
    stat(0, "Potência", TextFormat("%.0f CV", st.peak_hp), st.peak_hp / 160.0f, Color{236, 74, 74, 255});
    stat(1, "Binário", TextFormat("%.0f Nm", st.peak_torque_nm), st.peak_torque_nm / 200.0f, Color{240, 160, 44, 255});
    stat(2, "Peso", TextFormat("%.0f kg", st.total_weight_kg), 1.0f - (st.total_weight_kg - 700.0f) / 520.0f, Color{70, 200, 130, 255});
    stat(3, "Rotação máxima", TextFormat("%.0f rpm", st.redline_rpm), st.redline_rpm / 8200.0f, Color{70, 160, 245, 255});
    const std::string line = TextFormat("%s  |  %s  |  %zu velocidades", eng != nullptr ? eng->code.c_str() : "", def->drivetrain == "FWD" ? "Tração à frente" : (def->drivetrain == "RWD" ? "Tração atrás" : "Tração total"), def->gear_ratios.size());
    DrawTextFit(line, card.x + 22.0f, card.y + 288.0f, 17, card.width - 44.0f, Color{200, 212, 234, 255});
    DrawText("Dinheiro para começar", static_cast<int>(card.x + 22.0f), static_cast<int>(card.y + 326.0f), 17, Color{172, 186, 212, 255});
    const std::string cash = FormatMoney(pick.money);
    DrawText(cash.c_str(), static_cast<int>(card.x + card.width - 22.0f - MeasureText(cash.c_str(), 26)), static_cast<int>(card.y + 320.0f), 26, Color{86, 236, 130, 255});

    // Line-up
    const float tw = 236.0f;
    for (int i = 0; i < n; ++i) {
        Rectangle tile{28.0f + i * (tw + 11.0f), 556.0f, tw, 92.0f};
        const bool sel = i == starter_idx_;
        const bool hover = CheckCollisionPointRec(GetMousePosition(), tile);
        DrawRectangleRounded(tile, 0.12f, 6, sel ? Color{30, 62, 112, 250} : (hover ? Color{26, 34, 52, 248} : Color{14, 18, 28, 240}));
        DrawRectangleRoundedLinesEx(tile, 0.12f, 6, sel ? 2.4f : 1.2f, sel ? RAYWHITE : Color{66, 78, 106, 220});
        const CarDef* cd = db.FindCar(starters[static_cast<size_t>(i)].car_id);
        if (cd == nullptr) continue;
        CarRenderPose mini;
        mini.px_per_meter = 30.0f;
        mini.rear_bumper_screen_x = tile.x + tw * 0.5f - cd->visual.length_m * 15.0f;
        mini.ground_screen_y = tile.y + 62.0f;
        mini.headlights_on = false;
        car_renderer.DrawCar(db, db.CreateStockOwnedCar(*cd, 0), mini);
        DrawTextCentered(cd->name, tile.x + tw * 0.5f, tile.y + 68.0f, 15, tw - 16.0f, sel ? RAYWHITE : Color{176, 190, 216, 255});
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            starter_idx_ = i;
            audio.TriggerUiClick();
        }
    }

    const bool go = DrawInteractiveButton(Rectangle{sw * 0.5f - 210.0f, 660.0f, 420.0f, 48.0f},
                                          in.using_gamepad ? "[A] COMEÇAR COM ESTE CARRO" : "COMEÇAR COM ESTE CARRO", true, Color{34, 168, 84, 255});
    if (go || in.confirm) {
        save_mgr.StartNewGame(db, pick, save);
        save_mgr.Save(save);
        hub_cursor_ = 0;
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerBackfire(0.9f);
        ShowToast("Boa escolha! Começa pela Pista Livre para treinares o arranque.");
    }
}

void UiScreens::HandleDealership(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                                 EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 int sw, int sh) {
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, TextFormat("CONCESSIONÁRIO - %d ÍCONES AUTOMÓVEIS", static_cast<int>(db.Cars().size())), in.using_gamepad, sw);

    SynthControlParams sp;
    sp.active = false;
    audio.SetParams(sp);

    if (in.cancel && !save.garage.empty()) {
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    const char* cats[8] = {"TODOS", "JDM", "Muscle", "Euro", "Supercar", "PocketRocket", "ClassicSleeper", "PureSleeper"};
    const char* cat_names[8] = {"Todos", "JDM", "Muscle", "Euro", "Supercars", "Pocket", "Clássicos", "Sleepers"};
    std::array<int, 8> cat_count{};
    for (const auto& c : db.Cars()) {
        ++cat_count[0];
        for (size_t k = 1; k < cat_count.size(); ++k) cat_count[k] += c.category == cats[k] ? 1 : 0;
    }

    if (in.tab_prev) { dealer_cat_idx_ = (dealer_cat_idx_ + 7) % 8; dealer_car_idx_ = 0; audio.TriggerUiClick(); }
    if (in.tab_next) { dealer_cat_idx_ = (dealer_cat_idx_ + 1) % 8; dealer_car_idx_ = 0; audio.TriggerUiClick(); }

    for (int c = 0; c < 8; ++c) {
        if (DrawInteractiveButton(Rectangle{16.0f + c * 156.0f, 64.0f, 148.0f, 34.0f}, TextFormat("%s (%d)", cat_names[c], cat_count[static_cast<size_t>(c)]), dealer_cat_idx_ == c)) {
            dealer_cat_idx_ = c;
            dealer_car_idx_ = 0;
            audio.TriggerUiClick();
        }
    }

    std::vector<const CarDef*> filtered;
    for (const auto& c : db.Cars()) {
        if (dealer_cat_idx_ == 0 || c.category == cats[dealer_cat_idx_]) {
            filtered.push_back(&c);
        }
    }
    if (filtered.empty()) return;
    dealer_car_idx_ = std::clamp(dealer_car_idx_, 0, static_cast<int>(filtered.size()) - 1);

    float wheel_mv = GetMouseWheelMove();
    if (in.nav_up || wheel_mv > 0.2f) { dealer_car_idx_ = (dealer_car_idx_ - 1 + static_cast<int>(filtered.size())) % static_cast<int>(filtered.size()); audio.TriggerUiClick(); }
    if (in.nav_down || wheel_mv < -0.2f) { dealer_car_idx_ = (dealer_car_idx_ + 1) % static_cast<int>(filtered.size()); audio.TriggerUiClick(); }

    const CarDef* sel_car = filtered[dealer_car_idx_];
    OwnedCar preview = db.CreateStockOwnedCar(*sel_car, 0);
    ComputedCarStats stats = db.ComputeCarStats(preview);
    const EngineDef* eng = db.FindEngine(sel_car->stock_engine_id);

    // Draw selected car in showroom left
    CarRenderPose pose;
    pose.px_per_meter = 110.0f;
    pose.rear_bumper_screen_x = 95.0f;
    pose.ground_screen_y = sh * 0.65f;
    car_renderer.DrawCarShowroom(db, preview, pose);

    // Spec card bottom-left
    Rectangle info{36.0f, sh * 0.69f, 684.0f, 204.0f};
    DrawRectangleRounded(info, 0.12f, 6, Color{14, 18, 26, 236});
    DrawRectangleRoundedLinesEx(info, 0.12f, 6, 1.8f, Color{72, 90, 122, 220});

    DrawText(TextFormat("#%03d  %s", sel_car->number, sel_car->name.c_str()),
             54, static_cast<int>(info.y + 12), 22, RAYWHITE);
    DrawText(TextFormat("Categoria: %s  |  Tração: %s  |  Peso: %.0f kg  |  Garagem: %zu carros (Ilimitada)",
                        sel_car->category.c_str(), sel_car->drivetrain.c_str(), sel_car->weight_kg, save.garage.size()),
             54, static_cast<int>(info.y + 46), 15, Color{195, 210, 235, 255});
    DrawText(TextFormat("Motor: %s (%.0f CV / %.0f Nm)  |  Ralentim %.0f -> Redline %.0f RPM",
                        eng ? eng->code.c_str() : "", stats.peak_hp, stats.peak_torque_nm,
                        stats.idle_rpm, stats.redline_rpm),
             54, static_cast<int>(info.y + 76), 15, Color{95, 235, 145, 255});
    DrawText(TextFormat("Preço: $ %d", sel_car->price),
             54, static_cast<int>(info.y + 116), 22,
             (save.money >= sel_car->price) ? Color{80, 245, 120, 255} : Color{255, 75, 75, 255});

    bool buy_clicked = DrawInteractiveButton(Rectangle{435.0f, info.y + 136.0f, 265.0f, 50.0f},
                                             "COMPRAR CARRO", true,
                                             (save.money >= sel_car->price) ? Color{36, 175, 85, 255} : Color{110, 45, 45, 255});
    if (in.confirm || buy_clicked) {
        if (save.money >= sel_car->price) {
            save.money -= sel_car->price;
            int uid = save.next_uid++;
            OwnedCar bought = db.CreateStockOwnedCar(*sel_car, uid);
            save.garage.push_back(bought);
            save.active_car_uid = uid;
            save_mgr.Save(save);
            audio.TriggerBackfire(0.6f);
            ShowToast("Comprado para a Garagem: " + sel_car->name + "!", Color{75, 245, 125, 255});
            screen_ = AppScreen::GARAGE_HUB;
            return;
        } else {
            ShowToast("Dinheiro insuficiente para comprar este modelo!", Color{255, 80, 80, 255});
        }
    }

    // Scrollable Car List on Right with touch scroll buttons
    Rectangle list_panel{745.0f, 108.0f, 515.0f, 594.0f};
    DrawRectangleRounded(list_panel, 0.06f, 6, Color{12, 16, 24, 232});

    int visible = 11;
    int start = std::clamp(dealer_car_idx_ - visible / 2, 0, std::max(0, static_cast<int>(filtered.size()) - visible));
    for (int i = 0; i < visible && (start + i) < static_cast<int>(filtered.size()); ++i) {
        int idx = start + i;
        const CarDef* item = filtered[idx];
        Rectangle row{list_panel.x + 10.0f, list_panel.y + 10.0f + i * 48.0f, list_panel.width - 20.0f, 43.0f};
        char row_lbl[128];
        std::snprintf(row_lbl, sizeof(row_lbl), "#%03d %s [%s]  $%d",
                      item->number, item->name.c_str(), item->drivetrain.c_str(), item->price);
        if (DrawInteractiveButton(row, row_lbl, idx == dealer_car_idx_, Color{44, 118, 215, 255})) {
            dealer_car_idx_ = idx;
            audio.TriggerUiClick();
        }
    }

    if (DrawInteractiveButton(Rectangle{list_panel.x + 10.0f, list_panel.y + list_panel.height - 48.0f, 242.0f, 40.0f},
                              "▲ Subir Lista", false, Color{50, 68, 98, 255})) {
        dealer_car_idx_ = std::max(0, dealer_car_idx_ - 5);
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{list_panel.x + 263.0f, list_panel.y + list_panel.height - 48.0f, 242.0f, 40.0f},
                              "▼ Descer Lista", false, Color{50, 68, 98, 255})) {
        dealer_car_idx_ = std::min(static_cast<int>(filtered.size()) - 1, dealer_car_idx_ + 5);
        audio.TriggerUiClick();
    }
}

namespace {

// Shared bottom checkout bar + interactive Cart / Budget Manager modal for Mech & Visual shops
void RenderDraftCheckoutUi(const GameDatabase& db,
                           PlayerSaveData& save,
                           SaveManager& save_mgr,
                           OwnedCar& saved_car,
                           OwnedCar& draft_car,
                           bool& show_cart_modal,
                           bool& exit_to_garage,
                           EngineAudioSynth& audio,
                           std::string& out_toast,
                           Color& out_toast_col,
                           const InputState& in,
                           int sw,
                           int sh) {
    auto cart = CollectCartItems(db, saved_car, draft_car);
    int total_cost = 0;
    for (const auto& ci : cart) total_cost += ci.price;
    int64_t remaining = save.money - total_cost;
    bool affordable = (remaining >= 0);

    Rectangle bar{22.0f, static_cast<float>(sh - 58), static_cast<float>(sw - 44), 48.0f};
    DrawRectangleRounded(bar, 0.20f, 6, Color{15, 21, 32, 248});
    DrawRectangleRoundedLinesEx(bar, 0.20f, 6, 1.8f, affordable ? Color{68, 195, 130, 235} : Color{245, 75, 75, 245});

    if (cart.empty()) {
        DrawTextFit("Experimenta à vontade: só pagas quando confirmares.", 38.0f, bar.y + 14.0f, 17, bar.width - 590.0f, Color{185, 210, 238, 255});
    } else {
        Color sum_c = affordable ? Color{95, 245, 145, 255} : Color{255, 88, 88, 255};
        const char* rem_txt = affordable
            ? TextFormat("Carrinho: %zu peças  |  Total: $ %d  |  Ficas com: $ %lld", cart.size(), total_cost, static_cast<long long>(remaining))
            : TextFormat("Carrinho: %zu peças  |  Total: $ %d  |  Faltam: $ %lld (Remove itens!)", cart.size(), total_cost, static_cast<long long>(-remaining));
        DrawTextFit(rem_txt, 38.0f, bar.y + 14.0f, 17, bar.width - 590.0f, sum_c);
    }

    auto pay = [&]() {
        save.money -= total_cost;
        for (const auto& ci : cart) draft_car.unlocked_items.insert(ci.unlock_key);
        saved_car = draft_car;
        save_mgr.Save(save);
        audio.TriggerBackfire(0.8f);
        out_toast = (total_cost > 0) ? TextFormat("Peças instaladas! Pago: $ %d", total_cost) : "Alterações guardadas!";
        out_toast_col = Color{80, 245, 130, 255};
    };

    if (!show_cart_modal) {
        if (DrawInteractiveButton(Rectangle{bar.x + bar.width - 548.0f, bar.y + 6.0f, 172.0f, 36.0f},
                                  TextFormat(in.using_gamepad ? "[-] Lista (%zu)" : "Gerir Lista (%zu)", cart.size()), false, Color{58, 92, 165, 255}) ||
            in.minus_pressed) {
            show_cart_modal = true;
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{bar.x + bar.width - 366.0f, bar.y + 6.0f, 132.0f, 36.0f},
                                  "Repor Tudo", false, Color{135, 52, 56, 255})) {
            draft_car = saved_car;
            audio.TriggerUiClick();
            out_toast = "Pré-visualização reposta para o estado atual do carro.";
            out_toast_col = Color{180, 210, 250, 255};
        }
        const std::string pay_lbl = std::string(in.using_gamepad ? "[+] " : "") +
                                    (total_cost > 0 ? TextFormat("Pagar e instalar ($%d)", total_cost) : "Guardar alterações");
        if (DrawInteractiveButton(Rectangle{bar.x + bar.width - 224.0f, bar.y + 6.0f, 212.0f, 36.0f},
                                  pay_lbl.c_str(), true, affordable ? Color{34, 175, 88, 255} : Color{145, 52, 52, 255}) ||
            in.plus_pressed) {
            if (affordable) {
                pay();
            } else {
                show_cart_modal = true;
                out_toast = "Orçamento excedido! Remove peças na lista para ajustar o valor.";
                out_toast_col = Color{255, 85, 85, 255};
            }
        }
        return;
    }

    {
        constexpr int kMaxRows = 8;
        const int rows = std::min(static_cast<int>(cart.size()), kMaxRows);
        g_pointer_blocked = false;
        g_pad_menu.Begin(in, 2, affordable ? rows + 2 : 0);
        DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 185});
        Rectangle md{sw * 0.5f - 350.0f, 82.0f, 700.0f, 556.0f};
        DrawRectangleRounded(md, 0.05f, 6, Color{15, 20, 30, 252});
        DrawRectangleRoundedLinesEx(md, 0.05f, 6, 2.0f, Color{80, 155, 245, 245});

        DrawText("GERIR ORÇAMENTO & PEÇAS EM PRÉ-VISUALIZAÇÃO", static_cast<int>(md.x + 24), static_cast<int>(md.y + 16), 20, Color{250, 210, 60, 255});
        DrawText(TextFormat("Saldo Atual: $ %lld   |   Custo Total: $ %d   |   Saldo Final: $ %lld",
                            static_cast<long long>(save.money), total_cost, static_cast<long long>(remaining)),
                 static_cast<int>(md.x + 24), static_cast<int>(md.y + 48), 16,
                 affordable ? Color{95, 240, 145, 255} : Color{255, 85, 85, 255});

        if (cart.empty()) {
            DrawText("Não tens nenhuma peça paga pendente no carrinho.\nPodes continuar a experimentar peças ou sair sem custos.",
                     static_cast<int>(md.x + 28), static_cast<int>(md.y + 165), 17, Color{190, 205, 228, 255});
        } else {
            for (int i = 0; i < rows; ++i) {
                const auto& ci = cart[static_cast<size_t>(i)];
                Rectangle r{md.x + 22.0f, md.y + 84.0f + i * 47.0f, md.width - 44.0f, 41.0f};
                DrawRectangleRounded(r, 0.18f, 4, Color{24, 31, 46, 240});
                DrawText(TextFormat("%s: %s", ci.category.c_str(), ci.label.c_str()),
                         static_cast<int>(r.x + 12), static_cast<int>(r.y + 12), 15, RAYWHITE);
                DrawText(TextFormat("$ %d", ci.price),
                         static_cast<int>(r.x + r.width - 215), static_cast<int>(r.y + 12), 16, Color{250, 210, 65, 255});
                if (DrawInteractiveButton(Rectangle{r.x + r.width - 118.0f, r.y + 4.5f, 110.0f, 32.0f},
                                          "X Remover", false, Color{175, 48, 52, 255})) {
                    RevertCartSlot(saved_car, draft_car, ci.slot_kind);
                    audio.TriggerUiClick();
                }
            }
            if (static_cast<int>(cart.size()) > rows) {
                DrawText(TextFormat("... e mais %d", static_cast<int>(cart.size()) - rows), static_cast<int>(md.x + 34), static_cast<int>(md.y + 466), 15,
                         Color{190, 205, 228, 255});
            }
        }

        if (DrawInteractiveButton(Rectangle{md.x + 22.0f, md.y + md.height - 62.0f, 205.0f, 44.0f},
                                  in.using_gamepad ? "[B] Continuar a editar" : "Continuar a editar", false, Color{52, 88, 155, 255})) {
            show_cart_modal = false;
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{md.x + 238.0f, md.y + md.height - 62.0f, 205.0f, 44.0f},
                                  "Descartar e sair", false, Color{155, 48, 52, 255})) {
            draft_car = saved_car;
            show_cart_modal = false;
            exit_to_garage = true;
            audio.TriggerUiClick();
        }
        const bool buy = DrawInteractiveButton(Rectangle{md.x + 454.0f, md.y + md.height - 62.0f, 224.0f, 44.0f},
                                               TextFormat("Pagar e instalar ($%d)", total_cost), false,
                                               affordable ? Color{36, 178, 88, 255} : Color{110, 50, 50, 255});
        g_pad_menu.End();
        if (buy && affordable) {
            pay();
            show_cart_modal = false;
            exit_to_garage = true;
        } else if (buy) {
            out_toast = "Saldo insuficiente: remove uma ou mais peças acima!";
            out_toast_col = Color{255, 80, 80, 255};
        }
    }
}

}  // namespace

void UiScreens::HandleMechUpgrades(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& raw_in,
                                   EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                   int sw, int sh) {
    InputState in = raw_in;
    OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) { screen_ = AppScreen::DEALERSHIP; return; }
    if (draft_car_uid_ != car->uid) {
        draft_car_ = *car;
        draft_car_uid_ = car->uid;
        show_cart_modal_ = false;
    }

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, "OFICINA MECÂNICA & ENGINE SWAP", in.using_gamepad, sw);

    bool want_back = in.cancel || header_back_clicked_;
    header_back_clicked_ = false;
    if (want_back) {
        if (show_cart_modal_) {
            show_cart_modal_ = false;
            audio.TriggerUiClick();
        } else {
            auto pending = CollectCartItems(db, *car, draft_car_);
            if (pending.empty()) {
                *car = draft_car_;
                save_mgr.Save(save);
                screen_ = AppScreen::GARAGE_HUB;
                audio.TriggerUiClick();
                return;
            }
            show_cart_modal_ = true;
            audio.TriggerUiClick();
        }
    }
    if (show_cart_modal_) {
        in = raw_in.WithoutMenu();
        g_pointer_blocked = true;
    }

    // Component tabs in 2 rows
    const char* tab_names[13] = {
        "1. Admissão", "2. Escape", "3. Cames", "4. Pistões", "5. ECU", "6. Alívio Peso",
        "7. Travões", "8. Embraiagem", "9. Pneus", "10. Turbo / SC", "11. Nitro N2O", "12. Troca de Motor", "13. Caixa"
    };
    const char* mech_cats[9] = {
        "intake", "exhaust", "camshaft", "internals", "ecu",
        "weight_reduction", "brakes", "clutch", "tires"
    };

    if (!show_cart_modal_) {
        if (in.tab_prev) { mech_tab_idx_ = (mech_tab_idx_ + 12) % 13; mech_item_idx_ = 0; audio.TriggerUiClick(); }
        if (in.tab_next) { mech_tab_idx_ = (mech_tab_idx_ + 1) % 13; mech_item_idx_ = 0; audio.TriggerUiClick(); }
    }

    for (int t = 0; t < 13; ++t) {
        const int row = (t < 7) ? 0 : 1;
        const int col = (t < 7) ? t : t - 7;
        const float w = (row == 0) ? 177.4f : 207.0f;
        Rectangle tr{20.0f + col * w, 58.0f + row * 36.0f, w - 6.0f, 32.0f};
        if (DrawInteractiveButton(tr, tab_names[t], mech_tab_idx_ == t) && !show_cart_modal_) {
            mech_tab_idx_ = t;
            mech_item_idx_ = 0;
            audio.TriggerUiClick();
        }
    }

    const CarDef* cdef = db.FindCar(draft_car_.car_id);

    struct UpgradeEntry {
        std::string id;
        std::string label;
        int price;
        bool in_draft;
        bool owned_already;
        OwnedCar candidate_car;
    };
    std::vector<UpgradeEntry> entries;

    auto get_slot_ref = [&](OwnedCar& target, int tab) -> std::string* {
        switch (tab) {
            case 0: return &target.intake_id;
            case 1: return &target.exhaust_id;
            case 2: return &target.camshaft_id;
            case 3: return &target.internals_id;
            case 4: return &target.ecu_id;
            case 5: return &target.weight_id;
            case 6: return &target.brakes_id;
            case 7: return &target.clutch_id;
            case 8: return &target.tires_id;
            default: return nullptr;
        }
    };

    if (mech_tab_idx_ < 9) {
        auto list = db.GetMechPartsByCategory(mech_cats[mech_tab_idx_]);
        std::string* cur_slot = get_slot_ref(draft_car_, mech_tab_idx_);
        for (const auto* mp : list) {
            OwnedCar pv = draft_car_;
            *get_slot_ref(pv, mech_tab_idx_) = mp->id;
            bool eq = (cur_slot && *cur_slot == mp->id);
            bool unl = car->unlocked_items.count(mp->id) > 0 || mp->price == 0 || (*get_slot_ref(*car, mech_tab_idx_) == mp->id);
            entries.push_back(UpgradeEntry{mp->id, mp->name, mp->price, eq, unl, pv});
        }
    } else if (mech_tab_idx_ == 9) {
        for (const auto& fi : db.ForcedInductions()) {
            OwnedCar pv = draft_car_;
            pv.fi_id = fi.id;
            ComputedCarStats pst = db.ComputeCarStats(pv);
            pv.tuning.boost_target_bar = (fi.type == "STOCK")
                                             ? (db.FindEngine(pv.engine_id) ? db.FindEngine(pv.engine_id)->stock_boost_bar : 0.0f)
                                             : std::min(pst.max_boost_bar, fi.max_boost_bar * 0.85f);
            if (fi.type == "SINGLE_TURBO" || fi.type == "TWIN_TURBO") {
                // Launch high enough for the turbo to be awake
                const float rev_span = pst.redline_rpm - pst.idle_rpm;
                pv.tuning.launch_control_rpm = std::max(pv.tuning.launch_control_rpm, std::round((pst.idle_rpm + rev_span * std::min(0.82f, fi.min_spool_rpm_ratio + 0.26f)) / 100.0f) * 100.0f);
            }
            bool eq = (draft_car_.fi_id == fi.id);
            bool unl = car->unlocked_items.count(fi.id) > 0 || fi.price == 0 || (car->fi_id == fi.id);
            entries.push_back(UpgradeEntry{fi.id, fi.name, fi.price, eq, unl, pv});
        }
    } else if (mech_tab_idx_ == 10) {
        for (const auto& nos : db.NitrousKits()) {
            OwnedCar pv = draft_car_;
            pv.nos_id = nos.id;
            bool eq = (draft_car_.nos_id == nos.id);
            bool unl = car->unlocked_items.count(nos.id) > 0 || nos.price == 0 || (car->nos_id == nos.id);
            entries.push_back(UpgradeEntry{nos.id, nos.name, nos.price, eq, unl, pv});
        }
    } else if (mech_tab_idx_ == 12) {
        for (const auto& gb : db.Gearboxes()) {
            OwnedCar pv = draft_car_;
            const bool eq = (draft_car_.gearbox_id == gb.id);
            if (!eq) db.InstallGearbox(pv, gb.id);
            const bool unl = car->unlocked_items.count(gb.id) > 0 || gb.price == 0 || (car->gearbox_id == gb.id);
            entries.push_back(UpgradeEntry{gb.id, gb.name, gb.price, eq, unl, pv});
        }
    } else {
        const EngineDef* stock_eng = cdef ? db.FindEngine(cdef->stock_engine_id) : nullptr;
        for (const auto& eng : db.Engines()) {
            bool is_car_stock = (cdef && eng.id == cdef->stock_engine_id);
            if (!eng.swappable && !is_car_stock) continue;
            OwnedCar pv = draft_car_;
            pv.engine_id = eng.id;
            ComputedCarStats pst = db.ComputeCarStats(pv);
            if (pv.fi_id == "fi_stock") {
                pv.tuning.boost_target_bar = eng.stock_boost_bar;
            } else {
                pv.tuning.boost_target_bar = std::min(pv.tuning.boost_target_bar, pst.max_boost_bar);
            }
            if (cdef && stock_eng) {
                float rpm_ratio = pst.redline_rpm / std::max(3500.0f, stock_eng->redline_rpm);
                pv.tuning.final_drive = std::clamp(cdef->final_drive * rpm_ratio, 2.20f, 5.40f);
            }
            if (pv.gearbox_id != "gearbox_stock") db.InstallGearbox(pv, pv.gearbox_id);
            pv.tuning.launch_control_rpm = std::clamp(pv.tuning.launch_control_rpm, pst.idle_rpm + 800.0f, pst.redline_rpm - 200.0f);
            bool eq = (draft_car_.engine_id == eng.id);
            bool unl = car->unlocked_items.count(eng.id) > 0 || is_car_stock || (car->engine_id == eng.id);
            std::string lbl = eng.code + " (" + TextFormat("%.0f RPM", eng.redline_rpm) + ") - " + eng.name + (is_car_stock ? " [ORIGEM]" : "");
            entries.push_back(UpgradeEntry{eng.id, lbl, is_car_stock ? 0 : eng.swap_price, eq, unl, pv});
        }
    }

    if (entries.empty()) return;
    mech_item_idx_ = std::clamp(mech_item_idx_, 0, static_cast<int>(entries.size()) - 1);

    if (!show_cart_modal_) {
        float wmv = GetMouseWheelMove();
        if (in.nav_up || wmv > 0.2f) { mech_item_idx_ = (mech_item_idx_ - 1 + static_cast<int>(entries.size())) % static_cast<int>(entries.size()); audio.TriggerUiClick(); }
        if (in.nav_down || wmv < -0.2f) { mech_item_idx_ = (mech_item_idx_ + 1) % static_cast<int>(entries.size()); audio.TriggerUiClick(); }
    }

    const auto& sel = entries[mech_item_idx_];

    // Upper-left Technical Blueprint Panel: Car Location Diagram + Component Illustration
    Rectangle diag_card{22.0f, 134.0f, 696.0f, 224.0f};
    DrawRectangleRounded(diag_card, 0.08f, 6, Color{13, 18, 28, 232});
    DrawRectangleRoundedLinesEx(diag_card, 0.08f, 6, 1.5f, Color{65, 92, 135, 220});

    Rectangle car_zone{26.0f, 138.0f, 466.0f, 216.0f};
    CarRenderPose pose;
    pose.px_per_meter = 88.0f;
    pose.rear_bumper_screen_x = 56.0f;
    pose.ground_screen_y = 334.0f;
    pose.beam = false;
    CarRenderAnchors anchors = car_renderer.DrawCar(db, draft_car_, pose);
    DrawCarPartLocationOverlay(car_zone, cdef, pose, anchors, mech_tab_idx_, static_cast<float>(GetTime()));

    Rectangle comp_box{500.0f, 142.0f, 210.0f, 208.0f};
    DrawComponentIllustration(comp_box, mech_tab_idx_, db, sel.id);

    // Lower-left Description & Stat Gains Card (comparing saved car -> live preview!)
    ComputedCarStats base_stats = db.ComputeCarStats(*car);
    const OwnedCar& shown_car = sel.in_draft ? draft_car_ : sel.candidate_car;
    ComputedCarStats new_stats = db.ComputeCarStats(shown_car);

    Rectangle cmp{22.0f, 364.0f, 696.0f, 280.0f};
    DrawRectangleRounded(cmp, 0.08f, 6, Color{14, 18, 26, 242});
    DrawRectangleRoundedLinesEx(cmp, 0.08f, 6, 1.6f, Color{72, 92, 128, 220});

    DrawText(sel.label.c_str(), 36, static_cast<int>(cmp.y + 10), 18, Color{250, 210, 55, 255});
    std::string desc = GetComponentBriefDescription(mech_tab_idx_, db, sel.id);
    DrawTextFit(desc, 36.0f, cmp.y + 37.0f, 15, cmp.width - 28.0f, Color{192, 210, 235, 255});

    float d_hp = new_stats.peak_hp - base_stats.peak_hp;
    DrawStatDeltaWithArrow(34.0f, cmp.y + 68.0f, 672.0f, "Potência Máx.",
                           TextFormat("%.0f -> %.0f CV", base_stats.peak_hp, new_stats.peak_hp),
                           d_hp,
                           (std::abs(d_hp) < 0.5f) ? "Sem alteração de CV" : TextFormat("%+.0f CV de Potência", d_hp));

    float d_tq = new_stats.peak_torque_nm - base_stats.peak_torque_nm;
    DrawStatDeltaWithArrow(34.0f, cmp.y + 104.0f, 672.0f, "Binário Máx.",
                           TextFormat("%.0f -> %.0f Nm", base_stats.peak_torque_nm, new_stats.peak_torque_nm),
                           d_tq,
                           (std::abs(d_tq) < 0.5f) ? "Sem alteração de Nm" : TextFormat("%+.0f Nm de Binário", d_tq));

    float d_wt = new_stats.total_weight_kg - base_stats.total_weight_kg;
    DrawStatDeltaWithArrow(34.0f, cmp.y + 140.0f, 672.0f, "Peso Total",
                           TextFormat("%.0f -> %.0f kg", base_stats.total_weight_kg, new_stats.total_weight_kg),
                           d_wt,
                           (std::abs(d_wt) < 0.5f) ? "Mesmo Peso"
                                                   : (d_wt < 0.0f ? TextFormat("%.0f kg (Mais Leve)", d_wt) : TextFormat("+%.0f kg (Mais Pesado)", d_wt)),
                           true);

    // 4th contextual stat row tailored to component type (RPM, Grip, Shift speed, Brakes, Nitro, Thermal/Boost)
    if (mech_tab_idx_ == 8) {
        float g_pct = ((new_stats.base_tire_grip / std::max(0.5f, base_stats.base_tire_grip)) - 1.0f) * 100.0f;
        DrawStatDeltaWithArrow(34.0f, cmp.y + 176.0f, 672.0f, "Tração / Grip",
                               TextFormat("%.2fx -> %.2fx", base_stats.base_tire_grip, new_stats.base_tire_grip),
                               g_pct, (std::abs(g_pct) < 0.5f) ? "Mesma Aderência" : TextFormat("%+.0f%% Tração Arranque", g_pct));
    } else if (mech_tab_idx_ == 7 || mech_tab_idx_ == 12) {
        float d_ms = (new_stats.shift_duration_sec - base_stats.shift_duration_sec) * 1000.0f;
        DrawStatDeltaWithArrow(34.0f, cmp.y + 176.0f, 672.0f, "Troca de Caixa",
                               TextFormat("%.0f -> %.0f ms", base_stats.shift_duration_sec * 1000.0f, new_stats.shift_duration_sec * 1000.0f),
                               d_ms, (std::abs(d_ms) < 1.0f) ? "Mesmo Tempo Caixa" : TextFormat("%+.0f ms Passagem Caixa", d_ms), true);
    } else if (mech_tab_idx_ == 6) {
        float b_pct = ((new_stats.brake_force_n / std::max(1000.0f, base_stats.brake_force_n)) - 1.0f) * 100.0f;
        DrawStatDeltaWithArrow(34.0f, cmp.y + 176.0f, 672.0f, "Travagem",
                               TextFormat("%.1f -> %.1f kN", base_stats.brake_force_n * 0.001f, new_stats.brake_force_n * 0.001f),
                               b_pct, (std::abs(b_pct) < 0.5f) ? "Mesma Travagem" : TextFormat("%+.0f%% Força Travagem", b_pct));
    } else if (mech_tab_idx_ == 10) {
        const NitrousDef* b_nos = db.FindNitrous(car->nos_id);
        const NitrousDef* n_nos = db.FindNitrous(shown_car.nos_id);
        float b_nhp = b_nos ? b_nos->power_kw_bonus * 1.3596f : 0.0f;
        float n_nhp = n_nos ? n_nos->power_kw_bonus * 1.3596f : 0.0f;
        float d_nhp = n_nhp - b_nhp;
        DrawStatDeltaWithArrow(34.0f, cmp.y + 176.0f, 672.0f, "Jato Nitro N2O",
                               TextFormat("+%.0f -> +%.0f CV", b_nhp, n_nhp),
                               d_nhp, (std::abs(d_nhp) < 0.5f) ? "Sem Alteração N2O" : TextFormat("%+.0f CV Extra N2O", d_nhp));
    } else if (mech_tab_idx_ == 3) {
        float d_tmp = new_stats.max_safe_temp_c - base_stats.max_safe_temp_c;
        DrawStatDeltaWithArrow(34.0f, cmp.y + 176.0f, 672.0f, "Limite Térmico",
                               TextFormat("%.0f -> %.0f C", base_stats.max_safe_temp_c, new_stats.max_safe_temp_c),
                               d_tmp, (std::abs(d_tmp) < 0.5f) ? "Mesma Resistência" : TextFormat("%+.0f C Fiabilidade", d_tmp));
    } else {
        float d_rpm = new_stats.redline_rpm - base_stats.redline_rpm;
        DrawStatDeltaWithArrow(34.0f, cmp.y + 176.0f, 672.0f, "Rotação Redline",
                               TextFormat("%.0f -> %.0f RPM", base_stats.redline_rpm, new_stats.redline_rpm),
                               d_rpm, (std::abs(d_rpm) < 5.0f) ? "Mesma Redline RPM" : TextFormat("%+.0f RPM Máximas", d_rpm));
    }

    int item_cost = sel.owned_already ? 0 : sel.price;
    const char* stage_btn_txt = sel.in_draft
        ? (sel.owned_already ? "PEÇA ATIVA NA PRÉ-VISUALIZAÇÃO (JÁ TUA)" : TextFormat("NO CARRINHO DE PRÉ-VISUALIZAÇÃO ($%d)", item_cost))
        : (sel.owned_already ? "TESTAR / EQUIPAR PEÇA (GRÁTIS)" : TextFormat("PRÉ-VISUALIZAR NO CARRO (+$%d no Carrinho)", item_cost));
    bool equip_draft_clicked = DrawInteractiveButton(Rectangle{34.0f, cmp.y + 218.0f, 672.0f, 48.0f},
                                                     stage_btn_txt, true,
                                                     sel.in_draft ? Color{44, 128, 92, 255} : Color{38, 132, 232, 255});

    // Right Component List with touch scroll buttons
    Rectangle list_box{730.0f, 134.0f, 528.0f, 510.0f};
    DrawRectangleRounded(list_box, 0.06f, 6, Color{12, 16, 24, 232});

    int vis_rows = 8;
    int start = std::clamp(mech_item_idx_ - vis_rows / 2, 0, std::max(0, static_cast<int>(entries.size()) - vis_rows));
    for (int i = 0; i < vis_rows && (start + i) < static_cast<int>(entries.size()); ++i) {
        int idx = start + i;
        const auto& e = entries[idx];
        Rectangle r{list_box.x + 10.0f, list_box.y + 10.0f + i * 55.0f, list_box.width - 20.0f, 49.0f};
        std::string tag = e.in_draft ? "[EM TESTE]" : (e.owned_already ? "[JÁ TUA]" : TextFormat("$%d", e.price));
        std::string txt = e.label + "   " + tag;
        if (DrawInteractiveButton(r, txt.c_str(), idx == mech_item_idx_,
                                  e.in_draft ? Color{42, 155, 98, 255} : Color{44, 112, 210, 255}) && !show_cart_modal_) {
            mech_item_idx_ = idx;
            draft_car_ = e.candidate_car;
            audio.TriggerUiClick();
        }
    }

    if (entries.size() > static_cast<size_t>(vis_rows)) {
        if (DrawInteractiveButton(Rectangle{list_box.x + 10.0f, list_box.y + list_box.height - 48.0f, 248.0f, 38.0f},
                                  "▲ Mais Acima", false, Color{48, 66, 96, 255}) && !show_cart_modal_) {
            mech_item_idx_ = std::max(0, mech_item_idx_ - 4);
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{list_box.x + 270.0f, list_box.y + list_box.height - 48.0f, 248.0f, 38.0f},
                                  "▼ Mais Abaixo", false, Color{48, 66, 96, 255}) && !show_cart_modal_) {
            mech_item_idx_ = std::min(static_cast<int>(entries.size()) - 1, mech_item_idx_ + 4);
            audio.TriggerUiClick();
        }
    }

    if (!show_cart_modal_ && (in.confirm || equip_draft_clicked) && !sel.in_draft) {
        draft_car_ = sel.candidate_car;
        audio.TriggerUiClick();
    }

    bool exit_garage = false;
    std::string toast_msg;
    Color toast_col = Color{80, 235, 130, 255};
    RenderDraftCheckoutUi(db, save, save_mgr, *car, draft_car_, show_cart_modal_, exit_garage,
                          audio, toast_msg, toast_col, raw_in, sw, sh);
    if (!toast_msg.empty()) ShowToast(toast_msg, toast_col);
    if (exit_garage) screen_ = AppScreen::GARAGE_HUB;
}

void UiScreens::HandleVisualShop(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& raw_in,
                                 EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 int sw, int sh) {
    InputState in = raw_in;
    OwnedCar* saved_car = GetActiveCar(save);
    if (saved_car == nullptr) return;
    if (draft_car_uid_ != saved_car->uid) {
        draft_car_ = *saved_car;
        draft_car_uid_ = saved_car->uid;
        show_cart_modal_ = false;
    }
    OwnedCar* car = &draft_car_;

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, "OFICINA VISUAL - PINTURA, VINIS, BODYKIT & NÉONS", in.using_gamepad, sw);

    bool want_back = in.cancel || header_back_clicked_;
    header_back_clicked_ = false;
    const bool picking_rims = show_rim_picker_;
    if (want_back && picking_rims) {
        show_rim_picker_ = false;
        audio.TriggerUiClick();
    } else if (want_back) {
        if (show_cart_modal_) {
            show_cart_modal_ = false;
            audio.TriggerUiClick();
        } else {
            auto pending = CollectCartItems(db, *saved_car, draft_car_);
            if (pending.empty()) {
                *saved_car = draft_car_;
                save_mgr.Save(save);
                screen_ = AppScreen::GARAGE_HUB;
                audio.TriggerUiClick();
                return;
            }
            show_cart_modal_ = true;
            audio.TriggerUiClick();
        }
    }
    if (show_cart_modal_) {
        in = raw_in.WithoutMenu();
        g_pointer_blocked = true;
    }

    const char* tabs[4] = {"1. Bodykit & Peças (~10x)", "2. Pintura (RGB/HSV)", "3. Vinis por Camadas", "4. Jantes, Vidros & Néons"};
    if (!show_cart_modal_ && !picking_rims) {
        if (in.tab_prev) { vis_tab_idx_ = (vis_tab_idx_ + 3) % 4; vis_row_idx_ = 0; audio.TriggerUiClick(); }
        if (in.tab_next) { vis_tab_idx_ = (vis_tab_idx_ + 1) % 4; vis_row_idx_ = 0; audio.TriggerUiClick(); }
    }

    for (int t = 0; t < 4; ++t) {
        if (DrawInteractiveButton(Rectangle{20.0f + t * 312.0f, 62.0f, 298.0f, 36.0f}, tabs[t], vis_tab_idx_ == t) && !show_cart_modal_ && !picking_rims) {
            vis_tab_idx_ = t;
            vis_row_idx_ = 0;
            audio.TriggerUiClick();
        }
    }

    // Large live 2.5D preview on left
    CarRenderPose pose;
    pose.px_per_meter = 114.0f;
    pose.rear_bumper_screen_x = 85.0f;
    pose.ground_screen_y = sh * 0.65f;
    pose.headlights_on = true;
    car_renderer.DrawCarShowroom(db, *car, pose);

    Rectangle panel{715.0f, 106.0f, 545.0f, 540.0f};
    DrawRectangleRounded(panel, 0.06f, 6, Color{14, 18, 26, 236});
    DrawRectangleRoundedLinesEx(panel, 0.06f, 6, 1.5f, Color{65, 80, 108, 215});

    if (picking_rims) {
        DrawRimPicker(db, *car, *saved_car, in, audio, panel);
    } else if (vis_tab_idx_ == 0) {
        std::vector<int> kits{0};
        if (const CarDef* kit_car = db.FindCar(car->car_id)) {
            for (const auto& k : kit_car->visual.kits) kits.push_back(k.first);
        }
        const int kit_count = static_cast<int>(kits.size()) - 1;
        int kit_at = 0;
        for (size_t k = 0; k < kits.size(); ++k) {
            if (kits[k] == car->bodykit_preset) kit_at = static_cast<int>(k);
        }
        // Bumpers, skirts, hood and spoiler are part of the kit's bodywork
        auto in_kit = [&](int row) { return row >= 1 && row <= 5 && kit_at > 0; };

        // Row 0 = complete body kit, then the 10 individual part categories
        struct CatMap { const char* label; const char* json_cat; int* field; };
        CatMap cats[10] = {
            {"Para-choques Frente", "front_bumper", &car->front_bumper_style},
            {"Para-choques Trás",   "rear_bumper",  &car->rear_bumper_style},
            {"Saias Laterais",      "side_skirt",   &car->side_skirt_style},
            {"Capô",                "hood",         &car->hood_style},
            {"Aileron / Asa",       "spoiler",      &car->spoiler_style},
            {"Óticas Frontais",     "headlights",   &car->headlights_style},
            {"Farolins Traseiros",  "taillights",   &car->taillights_style},
            {"Jantes  [A] ver todas", "rims",         &car->rims_style},
            {"Ponteiras de Escape", "exhaust_visual", &car->exhaust_visual_style},
            {"Interior & Roll Cage","interior",     &car->interior_style},
        };

        if (!show_cart_modal_) {
            if (in.nav_up) { vis_row_idx_ = (vis_row_idx_ + 10) % 11; audio.TriggerUiClick(); }
            if (in.nav_down) { vis_row_idx_ = (vis_row_idx_ + 1) % 11; audio.TriggerUiClick(); }
        }

        const int* const saved_parts[5] = {&saved_car->front_bumper_style, &saved_car->rear_bumper_style, &saved_car->side_skirt_style,
                                           &saved_car->hood_style, &saved_car->spoiler_style};
        constexpr int kRimsRow = 8;
        bool open_picker = false;
        auto cycle_part = [&](int row, int dir) {
            if (show_cart_modal_) return;
            if (row == 0) {
                kit_at = (kit_at + dir + kit_count + 1) % (kit_count + 1);
                car->bodykit_preset = kits[static_cast<size_t>(kit_at)];
                if (kit_at > 0) {
                    for (int c = 0; c < 5; ++c) *cats[c].field = *saved_parts[c];
                }
                audio.TriggerUiClick();
                return;
            }
            if (in_kit(row)) {
                ShowToast("Faz parte do kit. Volta à carroçaria de origem para mudar só esta peça.", Color{255, 180, 50, 255});
                return;
            }
            int ci = row - 1;
            const auto& options = db.VisualParts(cats[ci].json_cat);
            if (options.empty()) return;
            const int n = static_cast<int>(options.size());
            int at = 0;
            while (at < n - 1 && options[static_cast<size_t>(at)].style_index != *cats[ci].field) ++at;
            *cats[ci].field = options[static_cast<size_t>((at + dir + n) % n)].style_index;
            audio.TriggerUiClick();
        };

        if (!show_cart_modal_) {
            if (in.nav_left) cycle_part(vis_row_idx_, -1);
            if (in.nav_right) cycle_part(vis_row_idx_, +1);
            if (in.confirm && vis_row_idx_ == kRimsRow) open_picker = true;
        }

        for (int i = 0; i < 11; ++i) {
            Rectangle row{panel.x + 14.0f, panel.y + 8.0f + i * 47.6f, panel.width - 28.0f, 42.5f};
            Color bg = (i == 0)
                ? ((vis_row_idx_ == 0) ? Color{54, 42, 86, 248} : Color{32, 26, 52, 238})
                : ((vis_row_idx_ == i) ? Color{36, 52, 78, 245} : Color{22, 26, 36, 230});
            DrawRectangleRounded(row, 0.18f, 4, bg);
            if (vis_row_idx_ == i) DrawRectangleRoundedLinesEx(row, 0.18f, 4, 2.0f, Color{65, 185, 255, 255});

            if (i == 0) {
                const BodyKitDef* kit = kit_at > 0 ? db.FindBodyKit(car->bodykit_preset) : nullptr;
                const bool owned = kit == nullptr || kit->style == saved_car->bodykit_preset ||
                                   saved_car->unlocked_items.count("bodykit_" + std::to_string(kit->style)) > 0;
                DrawText("BODY KIT COMPLETO", static_cast<int>(row.x + 12), static_cast<int>(row.y + 13), 15, Color{255, 215, 75, 255});
                const char* kit_name = kit != nullptr ? kit->name.c_str() : "Carroçaria de origem";
                const std::string k_txt = owned ? TextFormat("[%d/%d] %s", kit_at, kit_count, kit_name)
                                                : TextFormat("[%d/%d] %s (+$%d)", kit_at, kit_count, kit_name, kit->price);
                DrawTextFit(k_txt, row.x + 176.0f, row.y + 12.0f, 16, row.width - 268.0f, Color{100, 240, 165, 255});
            } else {
                int ci = i - 1;
                int st_v = *cats[ci].field;
                const VisualPartDef* vp = db.FindVisualPart(cats[ci].json_cat, st_v);
                std::string key = std::string(cats[ci].json_cat) + "_" + std::to_string(st_v);
                bool owned = (st_v == 0 || saved_car->unlocked_items.count(key) > 0);
                DrawText(cats[ci].label, static_cast<int>(row.x + 12), static_cast<int>(row.y + 13), 15, RAYWHITE);
                std::string p_name = !vp ? "OEM"
                    : (owned ? TextFormat("%s", vp->name.c_str())
                             : TextFormat("%s (+$%d)", vp->name.c_str(), vp->price));
                if (in_kit(i)) p_name = "Incluído no kit";
                DrawTextFit(p_name, row.x + 176.0f, row.y + 12.0f, 16, row.width - 268.0f, in_kit(i) ? Color{128, 140, 164, 255} : Color{250, 210, 60, 255});
                const Rectangle name_area{row.x, row.y, row.width - 90.0f, row.height};
                if (i == kRimsRow && !show_cart_modal_ && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), name_area)) open_picker = true;
            }

            if (DrawInteractiveButton(Rectangle{row.x + row.width - 82.0f, row.y + 4.5f, 34.0f, 33.0f}, "<", false)) {
                vis_row_idx_ = i;
                cycle_part(i, -1);
            }
            if (DrawInteractiveButton(Rectangle{row.x + row.width - 42.0f, row.y + 4.5f, 34.0f, 33.0f}, ">", false)) {
                vis_row_idx_ = i;
                cycle_part(i, +1);
            }
        }
        if (open_picker) {
            show_rim_picker_ = true;
            const auto& options = db.VisualParts("rims");
            rim_cursor_ = 0;
            for (size_t k = 0; k < options.size(); ++k) {
                if (options[k].style_index == car->rims_style) rim_cursor_ = static_cast<int>(k);
            }
            audio.TriggerUiClick();
        }
    } else if (vis_tab_idx_ == 1) {
        // Paint Finish (Solid, Metallic, Pearl, Matte) + RGB & HSV Picker!
        const char* finishes[4] = {"SÓLIDA", "METÁLICA", "PEROLADA", "MATE"};
        for (int f = 0; f < 4; ++f) {
            if (DrawInteractiveButton(Rectangle{panel.x + 16.0f + f * 130.0f, panel.y + 16.0f, 122.0f, 38.0f},
                                      finishes[f], static_cast<int>(car->paint_finish) == f)) {
                car->paint_finish = static_cast<PaintFinish>(f);
                audio.TriggerUiClick();
            }
        }

        const bool sideways = in.nav_left || in.nav_right;
        if (vis_row_idx_ == 0) {
            DrawFocusRow(Rectangle{panel.x + 16.0f, panel.y + 16.0f, 512.0f, 38.0f});
            if (sideways || in.confirm) {
                car->paint_finish = static_cast<PaintFinish>((static_cast<int>(car->paint_finish) + (in.nav_left ? 3 : 1)) % 4);
                audio.TriggerUiClick();
            }
        }

        if (vis_row_idx_ == 1) DrawFocusRow(Rectangle{panel.x + 16.0f, panel.y + 64.0f, 250.0f, 34.0f});
        if (DrawInteractiveButton(Rectangle{panel.x + 16.0f, panel.y + 64.0f, 250.0f, 34.0f},
                                  paint_use_hsv_ ? "Modo de cor: matiz e brilho" : "Modo de cor: RGB", false) ||
            (vis_row_idx_ == 1 && (sideways || in.confirm))) {
            paint_use_hsv_ = !paint_use_hsv_;
        }

        if (in.nav_up) vis_row_idx_ = (vis_row_idx_ + 7) % 8;
        if (in.nav_down) vis_row_idx_ = (vis_row_idx_ + 1) % 8;
        float step = (in.nav_right ? 0.03f : (in.nav_left ? -0.03f : 0.0f));

        Vector3 hsv = ColorToHSV(car->paint_color.ToRaylib());
        float out_n = 0.0f;

        if (!paint_use_hsv_) {
            float nr = car->paint_color.r / 255.0f;
            if (vis_row_idx_ == 2 && step != 0.0f) nr = std::clamp(nr + step, 0.0f, 1.0f);
            if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 115.0f, 512.0f, 38.0f}, "Pintura R (Vermelho)", TextFormat("%d", car->paint_color.r), nr, vis_row_idx_ == 2, out_n, RED)) nr = out_n;
            car->paint_color.r = static_cast<uint8_t>(nr * 255.0f);

            float ng = car->paint_color.g / 255.0f;
            if (vis_row_idx_ == 3 && step != 0.0f) ng = std::clamp(ng + step, 0.0f, 1.0f);
            if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 162.0f, 512.0f, 38.0f}, "Pintura G (Verde)", TextFormat("%d", car->paint_color.g), ng, vis_row_idx_ == 3, out_n, GREEN)) ng = out_n;
            car->paint_color.g = static_cast<uint8_t>(ng * 255.0f);

            float nb = car->paint_color.b / 255.0f;
            if (vis_row_idx_ == 4 && step != 0.0f) nb = std::clamp(nb + step, 0.0f, 1.0f);
            if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 209.0f, 512.0f, 38.0f}, "Pintura B (Azul)", TextFormat("%d", car->paint_color.b), nb, vis_row_idx_ == 4, out_n, BLUE)) nb = out_n;
            car->paint_color.b = static_cast<uint8_t>(nb * 255.0f);
        } else {
            float nh = hsv.x / 360.0f;
            float ns = hsv.y;
            float nv = hsv.z;
            if (vis_row_idx_ == 2 && step != 0.0f) nh = std::fmod(nh + step + 1.0f, 1.0f);
            if (vis_row_idx_ == 3 && step != 0.0f) ns = std::clamp(ns + step, 0.0f, 1.0f);
            if (vis_row_idx_ == 4 && step != 0.0f) nv = std::clamp(nv + step, 0.0f, 1.0f);

            if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 115.0f, 512.0f, 38.0f}, "Matiz (Hue)", TextFormat("%.0f°", nh * 360.0f), nh, vis_row_idx_ == 2, out_n, ORANGE)) nh = out_n;
            if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 162.0f, 512.0f, 38.0f}, "Saturação (Sat)", TextFormat("%.0f%%", ns * 100.0f), ns, vis_row_idx_ == 3, out_n, SKYBLUE)) ns = out_n;
            if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 209.0f, 512.0f, 38.0f}, "Brilho (Value)", TextFormat("%.0f%%", nv * 100.0f), nv, vis_row_idx_ == 4, out_n, RAYWHITE)) nv = out_n;

            Color c = ColorFromHSV(nh * 360.0f, ns, nv);
            car->paint_color = RGBAColor::FromRaylib(c);
        }

        // Secondary Pearl Shift Color Sliders
        DrawText("Reflexo perolado secundário (usado no acabamento PEROLADA):", static_cast<int>(panel.x + 18), static_cast<int>(panel.y + 266), 14, Color{190, 205, 230, 255});
        float pr = car->pearl_color.r / 255.0f;
        float pg = car->pearl_color.g / 255.0f;
        float pb = car->pearl_color.b / 255.0f;
        if (vis_row_idx_ == 5 && step != 0.0f) pr = std::clamp(pr + step, 0.0f, 1.0f);
        if (vis_row_idx_ == 6 && step != 0.0f) pg = std::clamp(pg + step, 0.0f, 1.0f);
        if (vis_row_idx_ == 7 && step != 0.0f) pb = std::clamp(pb + step, 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 292.0f, 512.0f, 36.0f}, "Pérola R", TextFormat("%d", car->pearl_color.r), pr, vis_row_idx_ == 5, out_n, RED)) pr = out_n;
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 336.0f, 512.0f, 36.0f}, "Pérola G", TextFormat("%d", car->pearl_color.g), pg, vis_row_idx_ == 6, out_n, GREEN)) pg = out_n;
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 380.0f, 512.0f, 36.0f}, "Pérola B", TextFormat("%d", car->pearl_color.b), pb, vis_row_idx_ == 7, out_n, BLUE)) pb = out_n;
        car->pearl_color.r = static_cast<uint8_t>(pr * 255.0f);
        car->pearl_color.g = static_cast<uint8_t>(pg * 255.0f);
        car->pearl_color.b = static_cast<uint8_t>(pb * 255.0f);
    } else if (vis_tab_idx_ == 2) {
        // Multi-Layer Vinyl Editor (Add, Delete, Select, Shape, Move X/Y, Scale X/Y, Rotate, Color)
        const int vinyl_rows = car->vinyls.empty() ? 1 : 10;
        if (in.nav_up) vis_row_idx_ = (vis_row_idx_ + vinyl_rows - 1) % vinyl_rows;
        if (in.nav_down) vis_row_idx_ = (vis_row_idx_ + 1) % vinyl_rows;
        const bool on_layers = vis_row_idx_ == 0 || car->vinyls.empty();
        if (on_layers) DrawFocusRow(Rectangle{panel.x + 16.0f, panel.y + 16.0f, 512.0f, 36.0f});
        if (DrawInteractiveButton(Rectangle{panel.x + 16.0f, panel.y + 16.0f, 165.0f, 36.0f}, in.using_gamepad ? "[A] Adicionar" : "+ Adicionar vinil", false, Color{38, 165, 88, 255}) || (on_layers && in.confirm)) {
            if (car->vinyls.size() < 12) {
                car->vinyls.push_back(VinylLayer{});
                selected_vinyl_idx_ = static_cast<int>(car->vinyls.size()) - 1;
            }
        }
        if (DrawInteractiveButton(Rectangle{panel.x + 192.0f, panel.y + 16.0f, 155.0f, 36.0f}, in.using_gamepad ? "[Y] Remover" : "- Remover camada", false, Color{175, 45, 48, 255}) || (on_layers && in.special_action)) {
            if (!car->vinyls.empty()) {
                selected_vinyl_idx_ = std::clamp(selected_vinyl_idx_, 0, static_cast<int>(car->vinyls.size()) - 1);
                car->vinyls.erase(car->vinyls.begin() + selected_vinyl_idx_);
                selected_vinyl_idx_ = std::max(0, selected_vinyl_idx_ - 1);
            }
        }
        if (DrawInteractiveButton(Rectangle{panel.x + 358.0f, panel.y + 16.0f, 170.0f, 36.0f},
                                  TextFormat("Camada %d / %zu >", car->vinyls.empty() ? 0 : selected_vinyl_idx_ + 1, car->vinyls.size()), false) || (on_layers && (in.nav_left || in.nav_right))) {
            if (!car->vinyls.empty()) {
                const int layers = static_cast<int>(car->vinyls.size());
                selected_vinyl_idx_ = (selected_vinyl_idx_ + (in.nav_left ? layers - 1 : 1)) % static_cast<int>(car->vinyls.size());
            }
        }

        if (car->vinyls.empty()) {
            DrawText("Sem camadas de vinil aplicadas.\nAdiciona uma para criares faixas, raios ou números.",
                     static_cast<int>(panel.x + 24), static_cast<int>(panel.y + 95), 16, Color{180, 195, 218, 255});
        } else {
            selected_vinyl_idx_ = std::clamp(selected_vinyl_idx_, 0, static_cast<int>(car->vinyls.size()) - 1);
            VinylLayer& vl = car->vinyls[selected_vinyl_idx_];

            const char* shape_names[8] = {"Faixa Lateral", "Faixa Dupla", "Raio / Slash", "Tribal Wedge", "Círculo Corrida", "Xadrez Rally", "Estrela JDM", "Chevrons Speed"};
            if (DrawInteractiveButton(Rectangle{panel.x + 16.0f, panel.y + 66.0f, 512.0f, 36.0f},
                                      TextFormat("Forma do Vinil: [%d/8] %s", vl.shape + 1, shape_names[vl.shape % 8]),
                                      vis_row_idx_ == 1)) {
                vl.shape = (vl.shape + 1) % 8;
            }

            float step = in.nav_right ? 0.03f : (in.nav_left ? -0.03f : 0.0f);
            if (vis_row_idx_ == 1 && in.nav_right) vl.shape = (vl.shape + 1) % 8;
            if (vis_row_idx_ == 1 && in.nav_left) vl.shape = (vl.shape + 7) % 8;

            float out_n = 0.0f;
            auto edit_prop = [&](int row, float y, const char* lbl, float& val, float lo, float hi, const char* fmt, Color bc) {
                float norm = (val - lo) / (hi - lo);
                if (vis_row_idx_ == row && step != 0.0f) norm = std::clamp(norm + step, 0.0f, 1.0f);
                if (DrawSliderRow(Rectangle{panel.x + 16.0f, y, 512.0f, 36.0f}, lbl, TextFormat(fmt, val), norm, vis_row_idx_ == row, out_n, bc)) {
                    norm = out_n;
                }
                val = lo + norm * (hi - lo);
            };

            edit_prop(2, panel.y + 114.0f, "Posição Horizontal X", vl.pos_x, 0.08f, 0.92f, "%.2f", SKYBLUE);
            edit_prop(3, panel.y + 156.0f, "Posição Vertical Y", vl.pos_y, 0.18f, 0.85f, "%.2f", SKYBLUE);
            edit_prop(4, panel.y + 198.0f, "Escala Largura", vl.scale_x, 0.06f, 0.95f, "%.2f", ORANGE);
            edit_prop(5, panel.y + 240.0f, "Escala Altura", vl.scale_y, 0.04f, 0.70f, "%.2f", ORANGE);
            edit_prop(6, panel.y + 282.0f, "Rotação (Graus)", vl.rotation_deg, -180.0f, 180.0f, "%.0f°", GOLD);

            float cr = vl.color.r, cg = vl.color.g, cb = vl.color.b;
            edit_prop(7, panel.y + 332.0f, "Cor Vinil R", cr, 0.0f, 255.0f, "%.0f", RED);
            edit_prop(8, panel.y + 374.0f, "Cor Vinil G", cg, 0.0f, 255.0f, "%.0f", GREEN);
            edit_prop(9, panel.y + 416.0f, "Cor Vinil B", cb, 0.0f, 255.0f, "%.0f", BLUE);
            vl.color.r = static_cast<uint8_t>(cr);
            vl.color.g = static_cast<uint8_t>(cg);
            vl.color.b = static_cast<uint8_t>(cb);
        }
    } else {
        // Wheels/Tires Size & Profile, Rim Color, Window Tint, and Underglow Neons!
        if (in.nav_up) vis_row_idx_ = (vis_row_idx_ + 10) % 11;
        if (in.nav_down) vis_row_idx_ = (vis_row_idx_ + 1) % 11;
        float step = in.nav_right ? 0.04f : (in.nav_left ? -0.04f : 0.0f);
        float out_n = 0.0f;

        float rim_norm = (car->rim_size_inch - 10.0f) / 11.0f;
        if (vis_row_idx_ == 0 && step != 0.0f) rim_norm = std::clamp(rim_norm + step * 2.3f, 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 20.0f, 512.0f, 38.0f}, "Tamanho da Jante", TextFormat("%d\"", car->rim_size_inch), rim_norm, vis_row_idx_ == 0, out_n)) rim_norm = out_n;
        car->rim_size_inch = static_cast<int>(std::round(10.0f + rim_norm * 11.0f));

        float prof_norm = (car->tire_profile - 0.28f) / 0.37f;
        if (vis_row_idx_ == 1 && step != 0.0f) prof_norm = std::clamp(prof_norm + step, 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 66.0f, 512.0f, 38.0f}, "Perfil do Pneu", TextFormat("%.0f%%", car->tire_profile * 100.0f), prof_norm, vis_row_idx_ == 1, out_n)) prof_norm = out_n;
        car->tire_profile = 0.28f + prof_norm * 0.37f;

        float rr = car->rim_color.r / 255.0f, rg = car->rim_color.g / 255.0f, rb = car->rim_color.b / 255.0f;
        if (vis_row_idx_ == 2 && step != 0.0f) rr = std::clamp(rr + step, 0.0f, 1.0f);
        if (vis_row_idx_ == 3 && step != 0.0f) rg = std::clamp(rg + step, 0.0f, 1.0f);
        if (vis_row_idx_ == 4 && step != 0.0f) rb = std::clamp(rb + step, 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 114.0f, 512.0f, 36.0f}, "Cor Jante R", TextFormat("%d", car->rim_color.r), rr, vis_row_idx_ == 2, out_n, RED)) rr = out_n;
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 156.0f, 512.0f, 36.0f}, "Cor Jante G", TextFormat("%d", car->rim_color.g), rg, vis_row_idx_ == 3, out_n, GREEN)) rg = out_n;
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 198.0f, 512.0f, 36.0f}, "Cor Jante B", TextFormat("%d", car->rim_color.b), rb, vis_row_idx_ == 4, out_n, BLUE)) rb = out_n;
        const RGBAColor picked{static_cast<uint8_t>(rr * 255), static_cast<uint8_t>(rg * 255), static_cast<uint8_t>(rb * 255), 255};
        if (std::abs(picked.r - car->rim_color.r) > 1 || std::abs(picked.g - car->rim_color.g) > 1 || std::abs(picked.b - car->rim_color.b) > 1) {
            car->rim_color = picked;
            car->rim_painted = true;
        }

        float tint_n = (car->window_tint - 0.10f) / 0.82f;
        if (vis_row_idx_ == 5 && step != 0.0f) tint_n = std::clamp(tint_n + step, 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 248.0f, 512.0f, 38.0f}, "Vidros Fumados", TextFormat("%.0f%%", car->window_tint * 100.0f), tint_n, vis_row_idx_ == 5, out_n, GRAY)) tint_n = out_n;
        car->window_tint = 0.10f + tint_n * 0.82f;

        const bool toggle = in.confirm || in.nav_left || in.nav_right;
        if (vis_row_idx_ == 6) DrawFocusRow(Rectangle{panel.x + 16.0f, panel.y + 302.0f, 512.0f, 40.0f});
        if (DrawInteractiveButton(Rectangle{panel.x + 16.0f, panel.y + 302.0f, 512.0f, 40.0f},
                                  car->neon_enabled ? "NÉON POR BAIXO: LIGADO" : "NÉON POR BAIXO: DESLIGADO",
                                  car->neon_enabled, Color{0, 175, 225, 255}) ||
            (vis_row_idx_ == 6 && toggle)) {
            car->neon_enabled = !car->neon_enabled;
            car->neon_color.a = car->neon_enabled ? 225 : 0;
        }

        float nr = car->neon_color.r / 255.0f, ng = car->neon_color.g / 255.0f, nb = car->neon_color.b / 255.0f;
        if (vis_row_idx_ == 7 && step != 0.0f) nr = std::clamp(nr + step, 0.0f, 1.0f);
        if (vis_row_idx_ == 8 && step != 0.0f) ng = std::clamp(ng + step, 0.0f, 1.0f);
        if (vis_row_idx_ == 9 && step != 0.0f) nb = std::clamp(nb + step, 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 354.0f, 512.0f, 36.0f}, "Néon R", TextFormat("%d", car->neon_color.r), nr, vis_row_idx_ == 7, out_n, RED)) nr = out_n;
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 396.0f, 512.0f, 36.0f}, "Néon G", TextFormat("%d", car->neon_color.g), ng, vis_row_idx_ == 8, out_n, GREEN)) ng = out_n;
        if (DrawSliderRow(Rectangle{panel.x + 16.0f, panel.y + 438.0f, 512.0f, 36.0f}, "Néon B", TextFormat("%d", car->neon_color.b), nb, vis_row_idx_ == 9, out_n, BLUE)) nb = out_n;
        car->neon_color = RGBAColor{static_cast<uint8_t>(nr * 255), static_cast<uint8_t>(ng * 255), static_cast<uint8_t>(nb * 255), static_cast<uint8_t>(car->neon_enabled ? 225 : 0)};

        if (vis_row_idx_ == 10) DrawFocusRow(Rectangle{panel.x + 16.0f, panel.y + 486.0f, 512.0f, 40.0f});
        if (DrawInteractiveButton(Rectangle{panel.x + 16.0f, panel.y + 486.0f, 512.0f, 40.0f},
                                  car->rim_painted ? "JANTES: PINTADAS COM A COR ACIMA" : "JANTES: COR ORIGINAL",
                                  car->rim_painted, Color{96, 72, 150, 255}) || (vis_row_idx_ == 10 && toggle)) {
            car->rim_painted = !car->rim_painted;
            audio.TriggerUiClick();
        }
    }

    bool exit_garage = false;
    std::string toast_msg;
    Color toast_col = Color{80, 235, 130, 255};
    RenderDraftCheckoutUi(db, save, save_mgr, *saved_car, draft_car_, show_cart_modal_, exit_garage,
                          audio, toast_msg, toast_col, raw_in, sw, sh);
    if (!toast_msg.empty()) ShowToast(toast_msg, toast_col);
    if (exit_garage) screen_ = AppScreen::GARAGE_HUB;
}

void UiScreens::HandleTuningMenu(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                                 EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 int sw, int sh) {
    OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) return;
    const CarDef* cdef = db.FindCar(car->car_id);
    ComputedCarStats stats = db.ComputeCarStats(*car);

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, "AFINAÇÃO", in.using_gamepad, sw);

    if (in.cancel) {
        save_mgr.Save(save);
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    CarRenderPose pose;
    pose.px_per_meter = 108.0f;
    pose.rear_bumper_screen_x = 75.0f;
    pose.ground_screen_y = sh * 0.635f;
    car_renderer.DrawCarShowroom(db, *car, pose);

    // Gear chart: engine speed against road speed, one tooth per gear
    Rectangle gcard{24.0f, sh * 0.675f, 606.0f, 222.0f};
    DrawRectangleRounded(gcard, 0.07f, 6, Color{12, 16, 25, 240});
    DrawRectangleRoundedLinesEx(gcard, 0.07f, 6, 1.5f, Color{65, 84, 118, 220});
    const GearboxDef* box = db.FindGearbox(car->gearbox_id);
    DrawTextFit(TextFormat("%s  |  %zu velocidades  |  passagem %.0f ms", box != nullptr ? box->name.c_str() : "Caixa", car->tuning.gear_ratios.size(), stats.shift_duration_sec * 1000.0f),
                gcard.x + 16.0f, gcard.y + 9.0f, 17, gcard.width - 32.0f, Color{250, 210, 55, 255});

    const float wheel_circ = 2.0f * 3.1415926f * (cdef ? cdef->chassis.tire_radius_m : 0.32f);
    auto speed_at = [&](size_t g, float rpm) {
        const float ratio = std::max(0.4f, car->tuning.gear_ratios[g] * car->tuning.final_drive);
        return ((rpm / 60.0f) / ratio) * wheel_circ * 3.6f;
    };
    const Rectangle plot{gcard.x + 46.0f, gcard.y + 38.0f, gcard.width - 64.0f, 112.0f};
    float v_top = 100.0f;
    for (size_t g = 0; g < car->tuning.gear_ratios.size(); ++g) v_top = std::max(v_top, speed_at(g, stats.redline_rpm));
    v_top *= 1.04f;
    for (int k = 0; k <= 4; ++k) {
        const float y = plot.y + plot.height * (1.0f - k / 4.0f);
        DrawLine(static_cast<int>(plot.x), static_cast<int>(y), static_cast<int>(plot.x + plot.width), static_cast<int>(y), Color{44, 54, 76, 255});
        DrawText(TextFormat("%.1f", stats.redline_rpm * k / 4000.0f), static_cast<int>(gcard.x + 16), static_cast<int>(y - 7), 13, Color{140, 154, 182, 255});
    }
    for (size_t g = 0; g < car->tuning.gear_ratios.size(); ++g) {
        const float v1 = speed_at(g, stats.redline_rpm);
        const float v0 = (g == 0) ? 0.0f : speed_at(g - 1, stats.redline_rpm);
        const float rpm0 = (g == 0) ? 0.0f : std::min(stats.redline_rpm, stats.redline_rpm * v0 / std::max(1.0f, v1));
        const Vector2 p0{plot.x + plot.width * v0 / v_top, plot.y + plot.height * (1.0f - rpm0 / stats.redline_rpm)};
        const Vector2 p1{plot.x + plot.width * v1 / v_top, plot.y};
        const Color gc = ColorFromHSV(205.0f - 200.0f * static_cast<float>(g) / static_cast<float>(std::max<size_t>(1, car->tuning.gear_ratios.size() - 1)), 0.72f, 1.0f);
        if (v1 > v0) {
            DrawLineEx(p0, p1, 3.0f, gc);
            if (g + 1 < car->tuning.gear_ratios.size()) {
                const float v2 = speed_at(g + 1, stats.redline_rpm);
                DrawLineEx(p1, Vector2{p1.x, plot.y + plot.height * (1.0f - std::min(1.0f, v1 / std::max(1.0f, v2)))}, 1.4f, Color{130, 142, 168, 180});
            }
        }
        const float slot = plot.width / static_cast<float>(car->tuning.gear_ratios.size());
        DrawTextCentered(TextFormat("%zuª %.0f", g + 1, v1), plot.x + slot * (static_cast<float>(g) + 0.5f), plot.y + plot.height + 7.0f, 15, slot - 4.0f, gc);
    }
    DrawText("km/h", static_cast<int>(gcard.x + 14), static_cast<int>(plot.y + plot.height + 8), 13, Color{140, 154, 182, 255});

    if (DrawInteractiveButton(Rectangle{gcard.x + 16.0f, gcard.y + 180.0f, 278.0f, 34.0f}, in.using_gamepad ? "[-] Repor caixa e afinação" : "Repor caixa e afinação", false, Color{135, 58, 48, 255}) || in.minus_pressed) {
        db.InstallGearbox(*car, car->gearbox_id);
        car->tuning.ride_height_offset_mm = 0.0f;
        car->tuning.suspension_stiffness = 0.55f;
        car->tuning.tire_pressure_psi = 28.0f;
        save_mgr.Save(save);
        ShowToast("Afinação reposta para esta caixa.");
    }
    if (DrawInteractiveButton(Rectangle{gcard.x + 306.0f, gcard.y + 180.0f, 284.0f, 34.0f}, in.using_gamepad ? "[+] Trocar de caixa" : "Trocar de caixa", false, Color{48, 92, 168, 255}) || in.plus_pressed) {
        save_mgr.Save(save);
        mech_tab_idx_ = 12;
        mech_item_idx_ = 0;
        draft_car_ = *car;
        draft_car_uid_ = car->uid;
        show_cart_modal_ = false;
        header_back_clicked_ = false;
        screen_ = AppScreen::MECH_UPGRADES;
        audio.TriggerUiClick();
        return;
    }

    // Sliders panel on Right
    Rectangle panel{645.0f, 70.0f, 615.0f, 634.0f};
    DrawRectangleRounded(panel, 0.05f, 6, Color{14, 18, 26, 238});

    int num_gears = static_cast<int>(car->tuning.gear_ratios.size());
    int total_rows = num_gears + 6;
    if (in.nav_up) { tune_row_idx_ = (tune_row_idx_ + total_rows - 1) % total_rows; audio.TriggerUiClick(); }
    if (in.nav_down) { tune_row_idx_ = (tune_row_idx_ + 1) % total_rows; audio.TriggerUiClick(); }
    float key_delta = in.nav_right ? 0.015f : (in.nav_left ? -0.015f : 0.0f);

    float y = panel.y + 14.0f;
    const float row_h = std::min(43.0f, (panel.height - 24.0f) / static_cast<float>(total_rows));
    float out_n = 0.0f;

    auto slider_param = [&](int idx, const char* name, float& val, float lo, float hi, const char* fmt, Color col) {
        float norm = (hi > lo) ? ((val - lo) / (hi - lo)) : 0.0f;
        if (tune_row_idx_ == idx && key_delta != 0.0f) norm = std::clamp(norm + key_delta, 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{panel.x + 14.0f, y, panel.width - 28.0f, row_h - 5.0f},
                          name, TextFormat(fmt, val), norm, tune_row_idx_ == idx, out_n, col)) {
            tune_row_idx_ = idx;
            norm = out_n;
        }
        if (hi > lo) val = lo + norm * (hi - lo);
        y += row_h;
    };

    for (int g = 0; g < num_gears; ++g) {
        slider_param(g, TextFormat("Relação %dª Mudança", g + 1), car->tuning.gear_ratios[g], 0.38f, 5.60f, "%.2f", SKYBLUE);
    }
    slider_param(num_gears + 0, "Final Drive (Diferencial)", car->tuning.final_drive, 2.00f, 6.50f, "%.2f", GOLD);
    slider_param(num_gears + 1, "Altura Suspensão", car->tuning.ride_height_offset_mm, -45.0f, 25.0f, "%+.0f mm", GREEN);
    slider_param(num_gears + 2, "Rigidez Suspensão", car->tuning.suspension_stiffness, 0.10f, 1.00f, "%.2f",
                 Color{140, 220, 95, 255});
    slider_param(num_gears + 3, "Pressão dos Pneus", car->tuning.tire_pressure_psi, 12.0f, 44.0f, "%.1f PSI", ORANGE);

    if (stats.max_boost_bar > 0.01f) {
        float bar = std::clamp(car->tuning.boost_target_bar, 0.0f, stats.max_boost_bar);
        float norm = bar / stats.max_boost_bar;
        if (tune_row_idx_ == num_gears + 4 && key_delta != 0.0f) norm = std::clamp(norm + key_delta, 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{panel.x + 14.0f, y, panel.width - 28.0f, row_h - 5.0f},
                          "Pressão do Turbo / SC",
                          TextFormat("%.2f Bar (%.0f PSI)", bar, bar * 14.5038f),
                          norm, tune_row_idx_ == num_gears + 4, out_n, Color{255, 85, 95, 255})) {
            tune_row_idx_ = num_gears + 4;
            norm = out_n;
        }
        car->tuning.boost_target_bar = norm * stats.max_boost_bar;
    } else {
        DrawRectangleRounded(Rectangle{panel.x + 14.0f, y, panel.width - 28.0f, row_h - 5.0f}, 0.18f, 4, Color{20, 24, 32, 200});
        DrawText("Pressão do Turbo : N/A (Instala um Turbo/Compressor!)", static_cast<int>(panel.x + 26), static_cast<int>(y + 10), 15, GRAY);
    }
    y += row_h;

    slider_param(num_gears + 5, "Launch Control RPM", car->tuning.launch_control_rpm,
                 stats.idle_rpm + 600.0f, stats.redline_rpm - 150.0f, "%.0f RPM", Color{235, 95, 255, 255});
}

void UiScreens::HandleDynoRoom(GameDatabase& db, PlayerSaveData& save, const InputState& in,
                               EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                               DynoSimulator& dyno_sim, int sw, int sh) {
    OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) return;
    const EngineDef* edef = db.FindEngine(car->engine_id);

    if (in.cancel) {
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    track_renderer.DrawGarageShowroom(sw, sh, true, dyno_sim.WheelRotationRad());
    DrawTopHeader(db, save, "BANCO DE POTÊNCIA (DYNO) - TELEMETRIA EM TEMPO REAL", in.using_gamepad, sw);

    // Feed live dyno RPM & boost into procedural engine synthesizer!
    SynthControlParams sp;
    sp.active = true;
    sp.rpm = dyno_sim.CurrentRpm();
    sp.redline_rpm = dyno_sim.Stats().redline_rpm;
    sp.throttle = dyno_sim.IsRunning() ? 1.0f : 0.05f;
    sp.boost_bar = dyno_sim.CurrentBoostBar();
    sp.exhaust_bass = dyno_sim.Stats().exhaust_bass;
    sp.nitro_active = dyno_sim.IsRunning() && dyno_sim.NitroEnabled();
    if (edef != nullptr) sp.profile = edef->sound;
    audio.SetParams(sp);
    if (dyno_sim.JustBackfired()) {
        audio.TriggerBackfire(1.1f);
        audio.TriggerBOV(0.8f);
    }

    // Draw car strapped onto dyno rollers on left
    CarRenderPose pose;
    pose.px_per_meter = 96.0f;
    pose.rear_bumper_screen_x = 135.0f;
    pose.ground_screen_y = sh * 0.66f;
    pose.wheel_rotation_rad = dyno_sim.WheelRotationRad();
    pose.chassis_pitch_deg = dyno_sim.IsRunning() ? 1.2f : 0.0f;
    CarRenderAnchors anc = car_renderer.DrawCarShowroom(db, *car, pose);
    if (dyno_sim.JustBackfired() || (dyno_sim.IsRunning() && dyno_sim.NitroEnabled())) {
        Color fc = dyno_sim.NitroEnabled() ? Color{60, 215, 255, 230} : Color{255, 165, 35, 235};
        DrawCircleV(anc.exhaust_screen_pos, 16.0f, fc);
    }

    // Controls bottom-left
    if (DrawInteractiveButton(Rectangle{55.0f, sh * 0.74f, 255.0f, 50.0f}, "INICIAR TESTE DYNO [A/ENTER]", true, Color{225, 95, 28, 255}) || in.confirm) {
        dyno_sim.Configure(db, *car, dyno_sim.NitroEnabled());
        dyno_sim.StartPull();
    }
    bool has_nos = (car->nos_id != "nos_none");
    if (DrawInteractiveButton(Rectangle{328.0f, sh * 0.74f, 275.0f, 50.0f},
                              dyno_sim.NitroEnabled() ? "NITRO NO DYNO: ON [X/F]" : "NITRO NO DYNO: OFF [X/F]",
                              dyno_sim.NitroEnabled(),
                              has_nos ? Color{32, 165, 235, 255} : Color{65, 70, 80, 255}) || in.special_action) {
        if (has_nos) {
            bool next_nos = !dyno_sim.NitroEnabled();
            dyno_sim.Configure(db, *car, next_nos);
            dyno_sim.StartPull();
        } else {
            ShowToast("Este carro não tem kit de Nitro instalado!", Color{255, 180, 50, 255});
        }
    }

    // Live Digital Readouts bottom-left
    DrawRectangleRounded(Rectangle{55.0f, sh * 0.83f, 548.0f, 96.0f}, 0.14f, 6, Color{14, 18, 26, 236});
    DrawText(TextFormat("RPM ATUAL: %.0f   |   BOOST: %.2f Bar", dyno_sim.CurrentRpm(), dyno_sim.CurrentBoostBar()),
             74, static_cast<int>(sh * 0.83f + 14), 18, RAYWHITE);
    DrawText(TextFormat("PICO POTÊNCIA: %.1f CV @ %.0f RPM", dyno_sim.PeakHp(), dyno_sim.PeakHpRpm()),
             74, static_cast<int>(sh * 0.83f + 42), 18, Color{255, 88, 72, 255});
    DrawText(TextFormat("PICO BINÁRIO : %.1f Nm @ %.0f RPM", dyno_sim.PeakTorqueNm(), dyno_sim.PeakTorqueRpm()),
             74, static_cast<int>(sh * 0.83f + 68), 18, Color{65, 220, 255, 255});

    // Real-Time Dyno Graph Panel on Right!
    Rectangle gbox{640.0f, 76.0f, 615.0f, 618.0f};
    DrawRectangleRounded(gbox, 0.04f, 6, Color{12, 16, 24, 242});
    DrawRectangleRoundedLinesEx(gbox, 0.04f, 6, 1.8f, Color{75, 90, 118, 230});

    DrawText("CURVAS DE POTÊNCIA (CV) & BINÁRIO (Nm)", static_cast<int>(gbox.x + 22), static_cast<int>(gbox.y + 16), 19, RAYWHITE);
    DrawRectangle(static_cast<int>(gbox.x + 410), static_cast<int>(gbox.y + 20), 16, 10, Color{255, 78, 65, 255});
    DrawText("CV (HP)", static_cast<int>(gbox.x + 432), static_cast<int>(gbox.y + 18), 14, Color{255, 95, 82, 255});
    DrawRectangle(static_cast<int>(gbox.x + 505), static_cast<int>(gbox.y + 20), 16, 10, Color{55, 215, 255, 255});
    DrawText("Nm", static_cast<int>(gbox.x + 528), static_cast<int>(gbox.y + 18), 14, Color{65, 220, 255, 255});

    Rectangle plot{gbox.x + 58.0f, gbox.y + 56.0f, gbox.width - 86.0f, gbox.height - 106.0f};
    DrawRectangleRec(plot, Color{8, 11, 17, 255});

    float min_rpm = dyno_sim.Stats().idle_rpm;
    float max_rpm = std::max(min_rpm + 1000.0f, dyno_sim.Stats().redline_rpm);
    float y_max = std::max({300.0f, dyno_sim.Stats().peak_hp * 1.38f, dyno_sim.Stats().peak_torque_nm * 1.35f,
                            dyno_sim.PeakHp() * 1.15f, dyno_sim.PeakTorqueNm() * 1.15f});
    y_max = std::ceil(y_max / 100.0f) * 100.0f;

    // Grid lines
    for (int gy = 0; gy <= 5; ++gy) {
        float py = plot.y + plot.height - (gy / 5.0f) * plot.height;
        DrawLine(static_cast<int>(plot.x), static_cast<int>(py),
                 static_cast<int>(plot.x + plot.width), static_cast<int>(py),
                 Color{32, 38, 52, 255});
        DrawText(TextFormat("%.0f", (gy / 5.0f) * y_max), static_cast<int>(plot.x - 46), static_cast<int>(py - 7), 12, GRAY);
    }
    for (int gx = 0; gx <= 6; ++gx) {
        float px = plot.x + (gx / 6.0f) * plot.width;
        DrawLine(static_cast<int>(px), static_cast<int>(plot.y),
                 static_cast<int>(px), static_cast<int>(plot.y + plot.height),
                 Color{32, 38, 52, 255});
        float r_lbl = min_rpm + (gx / 6.0f) * (max_rpm - min_rpm);
        DrawText(TextFormat("%.0f", r_lbl), static_cast<int>(px - 16), static_cast<int>(plot.y + plot.height + 8), 12, GRAY);
    }
    DrawText("ROTAÇÕES POR MINUTO (RPM)", static_cast<int>(plot.x + plot.width * 0.34f), static_cast<int>(plot.y + plot.height + 28), 13, Color{170, 182, 204, 255});

    const auto& pts = dyno_sim.Samples();
    for (size_t i = 1; i < pts.size(); ++i) {
        float x0 = plot.x + ((pts[i - 1].rpm - min_rpm) / (max_rpm - min_rpm)) * plot.width;
        float x1 = plot.x + ((pts[i].rpm - min_rpm) / (max_rpm - min_rpm)) * plot.width;

        float tq_y0 = plot.y + plot.height - (pts[i - 1].torque_nm / y_max) * plot.height;
        float tq_y1 = plot.y + plot.height - (pts[i].torque_nm / y_max) * plot.height;
        DrawLineEx(Vector2{x0, tq_y0}, Vector2{x1, tq_y1}, 3.0f, Color{55, 215, 255, 255});

        float hp_y0 = plot.y + plot.height - (pts[i - 1].power_hp / y_max) * plot.height;
        float hp_y1 = plot.y + plot.height - (pts[i].power_hp / y_max) * plot.height;
        DrawLineEx(Vector2{x0, hp_y0}, Vector2{x1, hp_y1}, 3.4f, Color{255, 78, 65, 255});
    }
}

void UiScreens::HandleCareerSelect(GameDatabase& db, PlayerSaveData& save, const InputState& in,
                                   EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                   DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    OwnedCar* player_car = GetActiveCar(save);
    if (player_car == nullptr) { screen_ = AppScreen::DEALERSHIP; return; }

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, "MODO CARREIRA", in.using_gamepad, sw);

    if (in.cancel) {
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    const auto& tiers = db.CareerTiers();
    if (tiers.empty()) return;
    career_tier_idx_ = std::clamp(career_tier_idx_, 0, static_cast<int>(tiers.size()) - 1);

    if (in.tab_prev) { career_tier_idx_ = (career_tier_idx_ + static_cast<int>(tiers.size()) - 1) % static_cast<int>(tiers.size()); career_rival_idx_ = 0; audio.TriggerUiClick(); }
    if (in.tab_next) { career_tier_idx_ = (career_tier_idx_ + 1) % static_cast<int>(tiers.size()); career_rival_idx_ = 0; audio.TriggerUiClick(); }

    for (size_t t = 0; t < tiers.size(); ++t) {
        bool unlocked = (tiers[t].tier <= save.unlocked_tier);
        char tlbl[32];
        std::snprintf(tlbl, sizeof(tlbl), "TIER %d %s", tiers[t].tier, unlocked ? "" : "[BLOQ]");
        if (DrawInteractiveButton(Rectangle{20.0f + t * 206.0f, 64.0f, 196.0f, 36.0f}, tlbl,
                                  career_tier_idx_ == static_cast<int>(t),
                                  unlocked ? Color{44, 128, 225, 255} : Color{65, 65, 75, 255})) {
            career_tier_idx_ = static_cast<int>(t);
            career_rival_idx_ = 0;
            audio.TriggerUiClick();
        }
    }

    const CareerTierDef& tier = tiers[career_tier_idx_];
    bool tier_unlocked = (tier.tier <= save.unlocked_tier);
    career_rival_idx_ = std::clamp(career_rival_idx_, 0, static_cast<int>(tier.rivals.size()) - 1);

    if (in.nav_up) { career_rival_idx_ = (career_rival_idx_ + static_cast<int>(tier.rivals.size()) - 1) % static_cast<int>(tier.rivals.size()); audio.TriggerUiClick(); }
    if (in.nav_down) { career_rival_idx_ = (career_rival_idx_ + 1) % static_cast<int>(tier.rivals.size()); audio.TriggerUiClick(); }
    if (in.special_action) { career_pink_slips_ = !career_pink_slips_; audio.TriggerUiClick(); }

    const RivalDef& rival = tier.rivals[career_rival_idx_];
    OwnedCar rival_car = db.BuildRivalOwnedCar(rival);
    ComputedCarStats r_stats = db.ComputeCarStats(rival_car);
    const CarDef* r_cdef = db.FindCar(rival_car.car_id);

    // Draw Rival's customized car in Showroom!
    CarRenderPose pose;
    pose.px_per_meter = 110.0f;
    pose.rear_bumper_screen_x = 90.0f;
    pose.ground_screen_y = sh * 0.66f;
    car_renderer.DrawCarShowroom(db, rival_car, pose);

    // Rival & Stake Card bottom-left
    Rectangle card{36.0f, sh * 0.70f, 675.0f, 195.0f};
    DrawRectangleRounded(card, 0.12f, 6, Color{14, 18, 26, 238});
    DrawRectangleRoundedLinesEx(card, 0.12f, 6, 1.8f,
                                career_pink_slips_ ? Color{255, 48, 175, 240} : Color{75, 95, 130, 220});

    DrawText(TextFormat("%s - %s", rival.name.c_str(), rival.title.c_str()),
             54, static_cast<int>(card.y + 12), 20, rival.is_boss ? Color{255, 195, 35, 255} : RAYWHITE);
    DrawText(TextFormat("Carro Rival: %s (%s)  |  %.0f CV / %.0f kg  |  Pista: %s",
                        r_cdef ? r_cdef->name.c_str() : "", r_cdef ? r_cdef->drivetrain.c_str() : "",
                        r_stats.peak_hp, r_stats.total_weight_kg,
                        tier.distance_m > 600.0f ? "1/2 Milha (804m)" : "1/4 Milha (402m)"),
             54, static_cast<int>(card.y + 42), 15, Color{200, 215, 238, 255});

    // Stake selector buttons: Cash Bet vs PINK SLIPS!
    if (DrawInteractiveButton(Rectangle{54.0f, card.y + 76.0f, 295.0f, 44.0f},
                              TextFormat("APOSTAR DINHEIRO (-$%d / +$%d)", rival.cash_bet, rival.cash_reward),
                              !career_pink_slips_, Color{38, 155, 85, 255})) {
        career_pink_slips_ = false;
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{365.0f, card.y + 76.0f, 325.0f, 44.0f},
                              "PINK SLIPS (APOSTAR O CARRO!) [X/F]",
                              career_pink_slips_, Color{215, 35, 145, 255})) {
        career_pink_slips_ = true;
        audio.TriggerUiClick();
    }

    if (career_pink_slips_) {
        DrawText("AVISO PINK SLIPS: Se ganhares ficas com o carro do rival! Se perderes, PERDES o teu carro!",
                 54, static_cast<int>(card.y + 128), 13, Color{255, 105, 195, 255});
    } else {
        DrawText(tier.description.c_str(), 54, static_cast<int>(card.y + 128), 13, Color{175, 190, 215, 255});
    }

    bool start_clicked = DrawInteractiveButton(Rectangle{215.0f, card.y + 148.0f, 310.0f, 40.0f},
                                               tier_unlocked ? "ARRANCAR PARA A PISTA [A/ENTER]" : "TIER BLOQUEADO (Vence o Boss anterior)",
                                               true, tier_unlocked ? Color{225, 65, 48, 255} : Color{75, 75, 85, 255});

    // Right list of Rivals in Tier
    Rectangle rpanel{735.0f, 114.0f, 520.0f, 580.0f};
    DrawRectangleRounded(rpanel, 0.06f, 6, Color{14, 18, 26, 234});
    DrawText(tier.name.c_str(), static_cast<int>(rpanel.x + 18), static_cast<int>(rpanel.y + 16), 18, Color{250, 205, 55, 255});

    for (size_t i = 0; i < tier.rivals.size(); ++i) {
        const auto& rv = tier.rivals[i];
        bool beaten = save.defeated_rivals.count(rv.id) > 0;
        const CarDef* rc = db.FindCar(rv.car_id);
        Rectangle rbtn{rpanel.x + 16.0f, rpanel.y + 56.0f + i * 92.0f, rpanel.width - 32.0f, 78.0f};
        const bool sel = career_rival_idx_ == static_cast<int>(i);
        const bool hover = CheckCollisionPointRec(GetMousePosition(), rbtn);
        const Color ac = rv.is_boss ? Color{226, 60, 50, 255} : Color{44, 118, 226, 255};
        DrawRectangleRounded(rbtn, 0.14f, 6, Color{13, 16, 25, 240});
        if (sel || hover) {
            DrawRectangleGradientH(static_cast<int>(rbtn.x + 6), static_cast<int>(rbtn.y), static_cast<int>(rbtn.width - 12), static_cast<int>(rbtn.height),
                                   Color{ac.r, ac.g, ac.b, static_cast<unsigned char>(sel ? 205 : 110)}, Color{ac.r, ac.g, ac.b, 20});
        }
        DrawRectangleRounded(Rectangle{rbtn.x, rbtn.y, 7.0f, rbtn.height}, 0.8f, 4, ac);
        DrawRectangleRoundedLinesEx(rbtn, 0.14f, 6, sel ? 2.0f : 1.0f, sel ? RAYWHITE : Color{62, 72, 96, 210});
        DrawTextFit((rv.is_boss ? std::string("BOSS  ") : std::string()) + rv.name, rbtn.x + 22.0f, rbtn.y + 11.0f, 23, 300.0f, RAYWHITE);
        DrawTextFit((rc ? rc->name : std::string()) + "  |  " + rv.title, rbtn.x + 22.0f, rbtn.y + 45.0f, 16, 320.0f, Color{206, 218, 240, 255});
        const std::string prize = FormatMoney(rv.cash_reward);
        DrawText(prize.c_str(), static_cast<int>(rbtn.x + rbtn.width - 18.0f - MeasureText(prize.c_str(), 23)), static_cast<int>(rbtn.y + 11.0f), 23, Color{96, 240, 134, 255});
        if (beaten) DrawText("Derrotado", static_cast<int>(rbtn.x + rbtn.width - 18.0f - MeasureText("Derrotado", 16)), static_cast<int>(rbtn.y + 45.0f), 16, Color{250, 208, 84, 255});
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            career_rival_idx_ = static_cast<int>(i);
            audio.TriggerUiClick();
        }
    }

    if ((in.confirm || start_clicked) && tier_unlocked) {
        if (!career_pink_slips_ && save.money < rival.cash_bet && tier.tier > 1) {
            ShowToast("Dinheiro insuficiente para a aposta! Usa Pink Slips ou escolhe um Tier inferior.", Color{255, 80, 80, 255});
            return;
        }
        active_race_is_career_ = true;
        active_rival_ = rival;
        active_rival_car_ = rival_car;
        reward_summary_ = RaceRewardSummary{};
        race_paused_ = false;
        particles.Clear();
        race_session.Initialize(db, *player_car, &active_rival_car_, rival.ai_skill, tier.distance_m);
        screen_ = AppScreen::RACE_ACTIVE;
    }
}

void UiScreens::HandleFreeRunSetup(GameDatabase& db, PlayerSaveData& save, const InputState& in,
                                   EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                   DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    OwnedCar* player_car = GetActiveCar(save);
    if (player_car == nullptr) return;

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, "MODO LIVRE - TEST & TUNE (TELEMETRIA COMPLETA)", in.using_gamepad, sw);

    if (in.cancel) {
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    if (in.nav_left || in.nav_right || in.nav_up || in.nav_down) {
        free_run_dist_idx_ = 1 - free_run_dist_idx_;
        audio.TriggerUiClick();
    }

    CarRenderPose pose;
    pose.px_per_meter = 114.0f;
    pose.rear_bumper_screen_x = 110.0f;
    pose.ground_screen_y = sh * 0.68f;
    car_renderer.DrawCarShowroom(db, *player_car, pose);

    Rectangle panel{725.0f, 140.0f, 510.0f, 430.0f};
    DrawRectangleRounded(panel, 0.08f, 6, Color{14, 18, 26, 238});
    DrawRectangleRoundedLinesEx(panel, 0.08f, 6, 1.8f, Color{65, 165, 245, 220});

    DrawText("ESCOLHE A DISTÂNCIA DA PISTA:", static_cast<int>(panel.x + 26), static_cast<int>(panel.y + 24), 20, RAYWHITE);

    if (DrawInteractiveButton(Rectangle{panel.x + 26.0f, panel.y + 74.0f, 458.0f, 72.0f},
                              "1/4 DE MILHA - 402 METROS (DRAG CLÁSSICO)",
                              free_run_dist_idx_ == 0, Color{38, 138, 235, 255})) {
        free_run_dist_idx_ = 0;
    }
    if (DrawInteractiveButton(Rectangle{panel.x + 26.0f, panel.y + 162.0f, 458.0f, 72.0f},
                              "1/2 MILHA - 804 METROS (TOP SPEED SHOOTOUT)",
                              free_run_dist_idx_ == 1, Color{175, 58, 225, 255})) {
        free_run_dist_idx_ = 1;
    }

    DrawText("Inclui Burnout, Semáforo Christmas Tree e folha completa\nde telemetria (Reação, 60ft, 1/8, 1/4, 1/2 e Velocidade).",
             static_cast<int>(panel.x + 28), static_cast<int>(panel.y + 258), 15, Color{185, 200, 225, 255});

    bool go = DrawInteractiveButton(Rectangle{panel.x + 65.0f, panel.y + 332.0f, 380.0f, 58.0f},
                                    "ENTRAR NA PISTA [A / ENTER]", true, Color{36, 180, 92, 255});
    if (in.confirm || go) {
        active_race_is_career_ = false;
        reward_summary_ = RaceRewardSummary{};
        race_paused_ = false;
        particles.Clear();
        float dist = (free_run_dist_idx_ == 0) ? 402.336f : 804.672f;
        race_session.Initialize(db, *player_car, nullptr, 0.8f, dist);
        screen_ = AppScreen::RACE_ACTIVE;
    }
}

void UiScreens::SettleRaceOutcome(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, DragRaceSession& race_session) {
    if (reward_summary_.settled) return;
    reward_summary_.settled = true;
    reward_summary_.career_mode = active_race_is_career_;
    reward_summary_.pink_slips = active_race_is_career_ && career_pink_slips_;
    reward_summary_.player_won = race_session.PlayerWon();

    OwnedCar* player_car = GetActiveCar(save);
    const TelemetryData& tel = race_session.Player().telemetry;

    // Update personal best records if clean launch!
    if (player_car != nullptr && !tel.false_start_red_light && race_session.Player().finished) {
        if (tel.time_quarter_sec > 0.0f &&
            (player_car->best_quarter_sec <= 0.0f || tel.time_quarter_sec < player_car->best_quarter_sec)) {
            player_car->best_quarter_sec = tel.time_quarter_sec;
        }
        if (tel.time_half_sec > 0.0f &&
            (player_car->best_half_sec <= 0.0f || tel.time_half_sec < player_car->best_half_sec)) {
            player_car->best_half_sec = tel.time_half_sec;
        }
        player_car->best_trap_kmh = std::max(player_car->best_trap_kmh, tel.finish_speed_kmh);
    }

    if (!active_race_is_career_) {
        reward_summary_.headline = race_session.Player().engine_blown
                                       ? "MOTOR ESTOUROU NO TEST & TUNE!"
                                       : (tel.false_start_red_light ? "FALSA PARTIDA (RED LIGHT)!" : " SESSÃO TEST & TUNE CONCLUÍDA");
        save_mgr.Save(save);
        return;
    }

    if (reward_summary_.player_won) {
        save.total_wins++;
        if (player_car) player_car->wins++;
        save.defeated_rivals.insert(active_rival_.id);

        if (active_rival_.is_boss) {
            int tier_num = db.CareerTiers()[career_tier_idx_].tier;
            save.unlocked_tier = std::min(6, std::max(save.unlocked_tier, tier_num + 1));
        }

        if (career_pink_slips_) {
            save.pinkslips_won++;
            OwnedCar prize = active_rival_car_;
            prize.uid = save.next_uid++;
            const CarDef* pcdef = db.FindCar(prize.car_id);
            reward_summary_.car_transferred_name = pcdef ? pcdef->name : "Carro Rival";
            save.garage.push_back(prize);
            reward_summary_.cash_delta = active_rival_.cash_reward / 2;
            save.money += reward_summary_.cash_delta;
            reward_summary_.headline = "VITÓRIA EM PINK SLIPS! GANHASTE O CARRO DO RIVAL!";
        } else {
            reward_summary_.cash_delta = active_rival_.cash_reward;
            save.money += reward_summary_.cash_delta;
            reward_summary_.headline = "VITÓRIA NA CORRIDA!";
        }
    } else {
        save.total_losses++;
        if (player_car) player_car->losses++;

        if (career_pink_slips_) {
            save.pinkslips_lost++;
            if (player_car != nullptr) {
                const CarDef* lcdef = db.FindCar(player_car->car_id);
                reward_summary_.car_transferred_name = lcdef ? lcdef->name : "O Teu Carro";
                int lost_uid = player_car->uid;
                save.garage.erase(
                    std::remove_if(save.garage.begin(), save.garage.end(),
                                   [lost_uid](const OwnedCar& c) { return c.uid == lost_uid; }),
                    save.garage.end());
            }
            reward_summary_.headline = "DERROTA EM PINK SLIPS - PERDESTE O TEU CARRO!";
            save_mgr.EnsurePlayableState(db, save);
        } else {
            reward_summary_.cash_delta = -active_rival_.cash_bet;
            save.money = std::max<int64_t>(0, save.money - active_rival_.cash_bet);
            reward_summary_.headline = tel.false_start_red_light
                                           ? "DERROTA POR FALSA PARTIDA (RED LIGHT)!"
                                           : (race_session.Player().engine_blown ? "DERROTA - O TEU MOTOR ESTOUROU!" : "DERROTA NA CORRIDA!");
        }
    }

    save_mgr.Save(save);
}

void UiScreens::HandleActiveRace(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                                 EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 ParticleSystem& particles, HudRenderer& hud_renderer,
                                 DragRaceSession& race_session, float dt, int sw, int sh) {
    if (in.hud_cycle_pressed) {
        save.hud_style = static_cast<HudStyle>((static_cast<int>(save.hud_style) + 1) % 4);
        save_mgr.Save(save);
    }

    // Allow instant staging skip during Burnout via Enter / touch ALINHAR
    if (race_session.Phase() == RacePhase::BURNOUT && (IsKeyPressed(KEY_ENTER) || in.stage_pressed)) {
        race_session.ForceStagePlayer();
    }

    if (!active_race_is_career_ && IsKeyPressed(KEY_R) && race_session.Phase() != RacePhase::FINISHED) {
        OwnedCar* pc = GetActiveCar(save);
        if (pc != nullptr) {
            particles.Clear();
            reward_summary_ = RaceRewardSummary{};
            race_session.Initialize(db, *pc, nullptr, 0.8f, race_session.TargetDistanceM());
        }
    }

    if (in.pause_pressed && race_session.Phase() != RacePhase::FINISHED) {
        race_paused_ = !race_paused_;
    }

    // Find car object used in race (note: if Pink Slips just removed it on FINISH, use fallback snapshot)
    static OwnedCar cached_player_car;
    if (OwnedCar* pc = GetActiveCar(save); pc != nullptr && !reward_summary_.settled) {
        cached_player_car = *pc;
    }

    const EngineDef* p_edef = db.FindEngine(cached_player_car.engine_id);

    // Update procedural audio from player's live vehicle physics state
    const VehicleSimState& pst = race_session.Player();
    SynthControlParams sp;
    sp.active = !pst.engine_blown && !race_paused_;
    sp.rpm = pst.rpm;
    sp.redline_rpm = race_session.PlayerStats().redline_rpm;
    sp.throttle = in.throttle;
    sp.boost_bar = pst.current_boost_bar;
    sp.exhaust_bass = race_session.PlayerStats().exhaust_bass;
    sp.tire_slip = pst.wheel_slip_ratio;
    sp.nitro_active = pst.nitro_firing;
    sp.rev_limiter_cut = (pst.rev_limiter_timer > 0.0f);
    if (p_edef != nullptr) sp.profile = p_edef->sound;
    audio.SetParams(sp);

    if (pst.just_backfired) audio.TriggerBackfire(pst.backfire_intensity);
    if (pst.bov_event_strength > 0.7f) audio.TriggerBOV(pst.bov_event_strength);
    if (pst.just_blew_engine) audio.TriggerEngineExplosion();

    if (!race_paused_) {
        particles.Update(dt);
    }

    // Draw 2.5D Track, Opponent, Christmas Tree, Player Car & Particles
    track_renderer.DrawDragStripScene(db, race_session, cached_player_car,
                                      active_race_is_career_ ? &active_rival_car_ : nullptr,
                                      car_renderer, particles, dt, sw, sh);

    std::string opp_lbl = active_race_is_career_ ? (active_rival_.name + " (" + active_rival_.title + ")") : "";
    hud_renderer.DrawRaceHud(race_session, cached_player_car,
                             opp_lbl, save.hud_style, in.using_gamepad,
                             active_race_is_career_ && career_pink_slips_,
                             active_rival_.cash_bet, sw, sh);

    if (in.using_touch && !race_paused_ && race_session.Phase() != RacePhase::FINISHED) {
        auto draw_touch_pad = [](Rectangle r, const char* lbl, bool held, Color accent) {
            Color bg = held ? Color{accent.r, accent.g, accent.b, 195} : Color{14, 18, 28, 150};
            Color brd = held ? RAYWHITE : Color{accent.r, accent.g, accent.b, 215};
            DrawRectangleRounded(r, 0.22f, 6, bg);
            DrawRectangleRoundedLinesEx(r, 0.22f, 6, 2.0f, brd);
            int fs = (r.height < 45.0f) ? 14 : 16;
            int tw = MeasureText(lbl, fs);
            DrawText(lbl, static_cast<int>(r.x + (r.width - tw) * 0.5f),
                     static_cast<int>(r.y + (r.height - fs) * 0.5f), fs, RAYWHITE);
        };
        draw_touch_pad(RaceTouchLayout::kShiftDown, "CAIXA -", in.shift_down_pressed, Color{110, 155, 235, 255});
        if (race_session.Phase() == RacePhase::BURNOUT) {
            draw_touch_pad(RaceTouchLayout::kStage, "ALINHAR", in.stage_pressed, Color{245, 190, 45, 255});
        }
        draw_touch_pad(RaceTouchLayout::kBrake, "TRAVAO", in.brake > 0.2f, Color{235, 65, 65, 255});
        draw_touch_pad(RaceTouchLayout::kClutch, "EMBRAIAGEM", in.clutch > 0.2f, Color{235, 165, 45, 255});

        draw_touch_pad(RaceTouchLayout::kNitro, "NITRO", in.nitro_held, Color{55, 205, 255, 255});
        draw_touch_pad(RaceTouchLayout::kShiftUp, "CAIXA +", in.shift_up_pressed, Color{95, 215, 130, 255});
        draw_touch_pad(RaceTouchLayout::kThrottle, "ACELERADOR", in.throttle > 0.2f, Color{65, 235, 110, 255});

        draw_touch_pad(RaceTouchLayout::kHud, "HUD", false, Color{135, 150, 180, 255});
        draw_touch_pad(RaceTouchLayout::kPause, "PAUSA", false, Color{205, 135, 75, 255});
    }

    // Pause Modal
    if (race_paused_ && race_session.Phase() != RacePhase::FINISHED) {
        DrawRectangle(0, 0, sw, sh, Color{0, 0, 0, 150});
        Rectangle pm{sw * 0.5f - 200.0f, sh * 0.5f - 120.0f, 400.0f, 240.0f};
        DrawRectangleRounded(pm, 0.12f, 6, Color{16, 20, 30, 248});
        DrawText("CORRIDA EM PAUSA", static_cast<int>(pm.x + 92), static_cast<int>(pm.y + 22), 22, RAYWHITE);
        g_pad_menu.Begin(in, 3, 0);
        if (DrawInteractiveButton(Rectangle{pm.x + 45.0f, pm.y + 72.0f, 310.0f, 44.0f}, "Continuar corrida", false) || (in.cancel && !in.pause_pressed)) {
            race_paused_ = false;
        }
        if (!active_race_is_career_) {
            if (DrawInteractiveButton(Rectangle{pm.x + 45.0f, pm.y + 126.0f, 310.0f, 44.0f}, "Reiniciar Pista Livre", false)) {
                particles.Clear();
                race_session.Initialize(db, cached_player_car, nullptr, 0.8f, race_session.TargetDistanceM());
                race_paused_ = false;
            }
        }
        const bool leave = DrawInteractiveButton(Rectangle{pm.x + 45.0f, pm.y + 180.0f, 310.0f, 44.0f},
                                                 active_race_is_career_ ? "Desistir e voltar (perdes a aposta)" : "Voltar à garagem",
                                                 false, Color{165, 45, 48, 255});
        g_pad_menu.End();
        if (leave) {
            if (active_race_is_career_ && !career_pink_slips_) {
                save.money = std::max<int64_t>(0, save.money - active_rival_.cash_bet);
                save_mgr.Save(save);
            } else if (active_race_is_career_ && career_pink_slips_) {
                ShowToast("Em Pink Slips tens de terminar a corrida!", Color{255, 90, 165, 255});
                return;
            }
            race_paused_ = false;
            screen_ = AppScreen::GARAGE_HUB;
        }
    }

    // Post-Race Full Telemetry Time Slip Modal!
    if (race_session.Phase() == RacePhase::FINISHED) {
        SettleRaceOutcome(db, save, save_mgr, race_session);

        DrawRectangle(0, 0, sw, sh, Color{4, 8, 16, 175});
        Rectangle slip{sw * 0.5f - 340.0f, 78.0f, 680.0f, 565.0f};
        DrawRectangleRounded(slip, 0.06f, 6, Color{14, 18, 28, 248});
        Color border_c = reward_summary_.player_won ? Color{65, 240, 120, 255} : Color{245, 65, 65, 255};
        DrawRectangleRoundedLinesEx(slip, 0.06f, 6, 2.5f, border_c);

        DrawText(reward_summary_.headline.c_str(), static_cast<int>(slip.x + 28), static_cast<int>(slip.y + 20), 22, border_c);

        const TelemetryData& pt = race_session.Player().telemetry;
        const TelemetryData& ot = race_session.Opponent().telemetry;

        int ty = static_cast<int>(slip.y + 68);
        DrawText("FOLHA DE TELEMETRIA (TIME SLIP)", static_cast<int>(slip.x + 28), ty, 17, Color{250, 210, 55, 255});
        if (race_session.HasOpponent()) {
            DrawText("TU", static_cast<int>(slip.x + 315), ty, 17, Color{95, 245, 135, 255});
            DrawText("RIVAL", static_cast<int>(slip.x + 495), ty, 17, Color{255, 105, 105, 255});
        }
        ty += 34;

        auto slip_row = [&](const char* metric, const std::string& p_val, const std::string& o_val) {
            DrawLine(static_cast<int>(slip.x + 26), ty - 6, static_cast<int>(slip.x + slip.width - 26), ty - 6, Color{36, 44, 60, 255});
            DrawText(metric, static_cast<int>(slip.x + 28), ty, 16, Color{205, 216, 235, 255});
            DrawText(p_val.c_str(), static_cast<int>(slip.x + 310), ty, 16, RAYWHITE);
            if (race_session.HasOpponent()) {
                DrawText(o_val.c_str(), static_cast<int>(slip.x + 490), ty, 16, Color{215, 195, 195, 255});
            }
            ty += 34;
        };

        auto fmt_t = [](float v) -> std::string { return v != 0.0f ? std::string(TextFormat("%.3f s", v)) : "--"; };
        auto fmt_ts = [](float t, float s) -> std::string {
            return t > 0.0f ? std::string(TextFormat("%.3f s @ %.1f km/h", t, s)) : "--";
        };

        slip_row("Tempo de Reação (RT)",
                 pt.false_start_red_light ? TextFormat("%.3f s (RED!)", pt.reaction_time_sec) : fmt_t(pt.reaction_time_sec),
                 fmt_t(ot.reaction_time_sec));
        slip_row("60 Pés (18.3m)", fmt_t(pt.time_60ft_sec), fmt_t(ot.time_60ft_sec));
        slip_row("1/8 Milha (201m)", fmt_ts(pt.time_eighth_sec, pt.speed_eighth_kmh), fmt_ts(ot.time_eighth_sec, ot.speed_eighth_kmh));
        slip_row("1/4 Milha (402m)", fmt_ts(pt.time_quarter_sec, pt.speed_quarter_kmh), fmt_ts(ot.time_quarter_sec, ot.speed_quarter_kmh));
        if (race_session.TargetDistanceM() > 600.0f) {
            slip_row("1/2 Milha (804m)", fmt_ts(pt.time_half_sec, pt.speed_half_kmh), fmt_ts(ot.time_half_sec, ot.speed_half_kmh));
        }
        slip_row("Tempo Total (RT + ET)", fmt_ts(pt.finish_time_sec, pt.finish_speed_kmh), fmt_ts(ot.finish_time_sec, ot.finish_speed_kmh));
        slip_row("Vel. Ponta / Força G", TextFormat("%.1f km/h  (%.2f G)", pt.peak_speed_kmh, pt.peak_accel_g),
                 TextFormat("%.1f km/h", ot.peak_speed_kmh));

        if (reward_summary_.career_mode) {
            if (reward_summary_.pink_slips) {
                DrawText(TextFormat("PINK SLIPS: %s (%s)",
                                    reward_summary_.player_won ? "RECEBESTE NA GARAGEM" : "PERDESTE DA GARAGEM",
                                    reward_summary_.car_transferred_name.c_str()),
                         static_cast<int>(slip.x + 28), ty + 8, 17, Color{255, 90, 200, 255});
            } else {
                DrawText(TextFormat("BALANÇO FINANCEIRO: %+d $   (Saldo: $%lld)",
                                    reward_summary_.cash_delta, static_cast<long long>(save.money)),
                         static_cast<int>(slip.x + 28), ty + 8, 18,
                         reward_summary_.cash_delta >= 0 ? Color{80, 245, 125, 255} : Color{255, 85, 85, 255});
            }
        }

        if (!active_race_is_career_) {
            if (DrawInteractiveButton(Rectangle{slip.x + 40.0f, slip.y + slip.height - 66.0f, 275.0f, 48.0f},
                                      "REPETIR PISTA [X/R]", false, Color{38, 138, 225, 255}) || in.special_action || IsKeyPressed(KEY_R)) {
                particles.Clear();
                reward_summary_ = RaceRewardSummary{};
                race_session.Initialize(db, cached_player_car, nullptr, 0.8f, race_session.TargetDistanceM());
                return;
            }
        }

        if (DrawInteractiveButton(Rectangle{slip.x + 355.0f, slip.y + slip.height - 66.0f, 285.0f, 48.0f},
                                  "VOLTAR À GARAGEM [A/ENTER]", true, Color{42, 175, 92, 255}) || in.confirm || in.cancel) {
            audio.TriggerUiClick();
            screen_ = save.garage.empty() ? AppScreen::DEALERSHIP : AppScreen::GARAGE_HUB;
        }
    }
}

void UiScreens::UpdateAndDraw(GameDatabase& db,
                              PlayerSaveData& save,
                              SaveManager& save_mgr,
                              const InputState& input,
                              EngineAudioSynth& audio,
                              CarRenderer& car_renderer,
                              TrackRenderer& track_renderer,
                              ParticleSystem& particles,
                              HudRenderer& hud_renderer,
                              DragRaceSession& race_session,
                              DynoSimulator& dyno_sim,
                              float dt,
                              int screen_w,
                              int screen_h,
                              bool& out_quit_requested) {
    g_pad_menu.NewFrame();
    g_pointer_blocked = false;
    if (toast_timer_ > 0.0f) {
        toast_timer_ = std::max(0.0f, toast_timer_ - dt);
    }

    switch (screen_) {
        case AppScreen::STARTER_SELECT:
            HandleStarterSelect(db, save, save_mgr, input, audio, car_renderer, track_renderer, screen_w, screen_h);
            break;
        case AppScreen::GARAGE_HUB:
            HandleGarageHub(db, save, save_mgr, input, audio, car_renderer, track_renderer, dyno_sim, dt, screen_w, screen_h, out_quit_requested);
            break;
        case AppScreen::DEALERSHIP:
            HandleDealership(db, save, save_mgr, input, audio, car_renderer, track_renderer, screen_w, screen_h);
            break;
        case AppScreen::MECH_UPGRADES:
            HandleMechUpgrades(db, save, save_mgr, input, audio, car_renderer, track_renderer, screen_w, screen_h);
            break;
        case AppScreen::VISUAL_SHOP:
            HandleVisualShop(db, save, save_mgr, input, audio, car_renderer, track_renderer, screen_w, screen_h);
            break;
        case AppScreen::TUNING_MENU:
            HandleTuningMenu(db, save, save_mgr, input, audio, car_renderer, track_renderer, screen_w, screen_h);
            break;
        case AppScreen::DYNO_ROOM:
            HandleDynoRoom(db, save, input, audio, car_renderer, track_renderer, dyno_sim, screen_w, screen_h);
            break;
        case AppScreen::CAREER_SELECT:
            HandleCareerSelect(db, save, input, audio, car_renderer, track_renderer, race_session, particles, screen_w, screen_h);
            break;
        case AppScreen::FREE_RUN_SETUP:
            HandleFreeRunSetup(db, save, input, audio, car_renderer, track_renderer, race_session, particles, screen_w, screen_h);
            break;
        case AppScreen::RACE_ACTIVE:
            HandleActiveRace(db, save, save_mgr, input, audio, car_renderer, track_renderer, particles, hud_renderer, race_session, dt, screen_w, screen_h);
            break;
    }

    if (toast_timer_ > 0.0f && !toast_text_.empty()) {
        int tw = MeasureText(toast_text_.c_str(), 17);
        Rectangle tr{screen_w * 0.5f - (tw + 36) * 0.5f, 64.0f, static_cast<float>(tw + 36), 36.0f};
        DrawRectangleRounded(tr, 0.35f, 6, Color{10, 14, 22, 240});
        DrawRectangleRoundedLinesEx(tr, 0.35f, 6, 2.0f, toast_color_);
        DrawText(toast_text_.c_str(), static_cast<int>(tr.x + 18), static_cast<int>(tr.y + 10), 17, toast_color_);
    }
}

}  // namespace drag
