#include "ui_screens.h"
#include "../core/haptics.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "../physics/auto_tune.h"
#include "ui_widgets.h"
#include "mech_illustrations.h"
#include "../audio/engine_state.h"
#include "../core/ota_updater.h"
#include "../render/wheel_art.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace drag {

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
    DrawRectangleGradientV(0, 0, sw, 54, Color{17, 20, 30, 252}, Color{9, 11, 17, 252});
    DrawRectangle(0, 54, sw, 2, tile::kRed);
    DrawRibbon(title, 14.0f, 10.0f, 34.0f);
    int title_end_x = 14 + MeasureText(title, 22) + 78;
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
                      cdef ? active->Drive(*cdef).c_str() : "RWD",
                      edef ? edef->code.c_str() : "ENG",
                      st.peak_hp, st.peak_torque_nm, st.total_weight_kg);
        info_x += static_cast<int>(DrawClassBadge(IndexOf(db, *active), static_cast<float>(info_x), 15.0f, 25.0f)) + 14;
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
            if (screen_ == AppScreen::MECH_UPGRADES || screen_ == AppScreen::VISUAL_SHOP || screen_ == AppScreen::TUNING_MENU || screen_ == AppScreen::MY_CARS) header_back_clicked_ = true;
            else screen_ = screen_ == AppScreen::DYNO_ROOM ? parent_ : AppScreen::GARAGE_HUB;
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
        DrawRectangleRec(box, sel ? Color{40, 66, 104, 255} : Color{24, 29, 41, 255});
        if (sel) DrawRectangleLinesEx(box, 2.0f, Color{65, 185, 255, 255});
        const int style = (vp.style_index == 0 && cdef != nullptr) ? ArtRimForCar(cdef->number) : vp.style_index;
        CarRenderer::DrawWheelShowcase(Vector2{box.x + box.width * 0.5f, box.y + box.height * 0.5f}, box.width * 0.43f, 0.72f, style,
                                       style >= kFirstArtRim ? Color{255, 255, 255, 0} : Color{196, 200, 208, 255}, Color{70, 74, 84, 255}, 0.0f, false);
        if (owned) DrawOwnedTick(Vector2{box.x + 13.0f, box.y + 13.0f});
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
    DrawRectangleRec(md, Color{15, 20, 30, 252});
    DrawRectangleLinesEx(md, 2.0f, Color{65, 175, 245, 245});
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
            action = "PROCURAR";
            break;
        case UpdatePhase::CHECKING:
            title = "A procurar...";
            break;
        case UpdatePhase::UP_TO_DATE:
            title = "Já tens a versão mais recente.";
            title_color = Color{80, 235, 130, 255};
            action = "PROCURAR OUTRA VEZ";
            break;
        case UpdatePhase::AVAILABLE:
            title = TextFormat("Nova versão %s  (%.0f MB)", st.latest.c_str(), static_cast<double>(mb_total));
            detail = st.notes;
            title_color = Color{80, 235, 130, 255};
            action = "ATUALIZAR AGORA";
            break;
        case UpdatePhase::DOWNLOADING:
            title = TextFormat("A descarregar %s...", st.latest.c_str());
            detail = st.message.empty() ? "Podes fechar esta janela e continuar a jogar." : st.message;
            break;
        case UpdatePhase::READY:
            title = TextFormat("A %s está pronta.", st.latest.c_str());
            title_color = Color{80, 235, 130, 255};
#ifdef __ANDROID__
            detail = "O telemóvel pede-te para confirmar. O teu progresso fica guardado.\nDa primeira vez, tens de autorizar este jogo a instalar aplicações: liga a opção que aparece e volta atrás.";
            action = "INSTALAR";
#else
            detail = "É instalada quando o jogo fechar. O teu progresso fica guardado.";
            action = "REINICIAR E INSTALAR";
#endif
            break;
        case UpdatePhase::FAILED:
            title = "Não foi possível atualizar.";
            detail = st.message;
            title_color = Color{255, 110, 95, 255};
            action = "TENTAR OUTRA VEZ";
            break;
    }
    DrawTextFit(title.c_str(), x, md.y + 108.0f, 24, inner, title_color);
    DrawTextWrapped(detail, Rectangle{x, md.y + 146.0f, inner, 170.0f}, 17, Color{190, 202, 222, 255});
    if (st.phase == UpdatePhase::DOWNLOADING) {
        const Rectangle bar{x, md.y + 196.0f, inner, 20.0f};
        const float done = (mb_total > 0.0f) ? std::clamp(mb_done / mb_total, 0.0f, 1.0f) : 0.0f;
        DrawRectangleRec(bar, Color{38, 46, 64, 255});
        if (done > 0.02f) DrawRectangleRec(Rectangle{bar.x, bar.y, bar.width * done, bar.height}, Color{70, 185, 255, 255});
        DrawText(TextFormat("%.1f / %.1f MB", static_cast<double>(mb_done), static_cast<double>(mb_total)),
                 static_cast<int>(x), static_cast<int>(bar.y + 32), 17, Color{195, 215, 242, 255});
    }

    if (action != nullptr &&
        (DrawInteractiveButton(Rectangle{x, md.y + md.height - 78.0f, 400.0f, 52.0f}, TextFormat(in.using_gamepad ? "%s [A]" : "%s", action), true, Color{38, 155, 85, 255}) || in.confirm)) {
        audio.TriggerUiClick();
        if (st.phase == UpdatePhase::AVAILABLE) {
            ota.StartDownload();
        } else if (st.phase == UpdatePhase::READY) {
            if (ota.Install()) quit_req = true;
        } else {
            ota.StartCheck(false);
        }
    }
    if (DrawInteractiveButton(Rectangle{md.x + md.width - 210.0f, md.y + md.height - 78.0f, 180.0f, 52.0f}, in.using_gamepad ? "FECHAR [B]" : "FECHAR", false, Color{62, 76, 102, 255})) {
        show_ota_modal_ = false;
        audio.TriggerUiClick();
    }
}

void UiScreens::RevEngine(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, const InputState& in, EngineAudioSynth& audio, float dt) {
    const std::string who = car.car_id + car.engine_id;
    if (heard_car_ != who) {
        heard_car_ = who;
        showroom_rpm_ = 0.0f;
        showroom_engine_ = ShowEngine::OFF;
    }
    const bool asked = in.throttle > 0.1f;
    showroom_timer_ -= dt;
    float sounded_throttle = in.throttle;
    switch (showroom_engine_) {
        case ShowEngine::OFF:
            showroom_rpm_ = 0.0f;
            if (asked) {
                // A Diesel has a lot more to compress before it fires
                showroom_engine_ = ShowEngine::CRANKING;
                showroom_timer_ = (stats.diesel ? 0.85f : 0.55f) + 0.001f * static_cast<float>(GetRandomValue(0, 380));
            }
            break;
        case ShowEngine::CRANKING:
            showroom_rpm_ += ((stats.diesel ? 215.0f : 250.0f) - showroom_rpm_) * std::min(1.0f, dt * 14.0f);
            sounded_throttle = 0.0f;
            if (showroom_timer_ <= 0.0f) {
                showroom_engine_ = ShowEngine::RUNNING;
                showroom_flare_ = stats.idle_rpm * (stats.diesel ? 1.35f : 1.75f);
                showroom_timer_ = kShowEngineSec;
            }
            break;
        case ShowEngine::RUNNING:
            if (asked) showroom_timer_ = kShowEngineSec;
            if (showroom_flare_ > 0.0f) {
                // It catches, jumps and settles by itself
                showroom_rpm_ += 7000.0f * dt;
                sounded_throttle = std::max(in.throttle, 0.45f);
                if (showroom_rpm_ >= showroom_flare_) showroom_flare_ = 0.0f;
            } else if (asked) {
                showroom_rpm_ = std::max(showroom_rpm_, stats.idle_rpm) + 5600.0f * in.throttle * dt;
                if (showroom_rpm_ >= stats.redline_rpm) {
                    showroom_rpm_ = stats.redline_rpm - 180.0f;
                    showroom_cut_ = 0.15f;
                }
            } else {
                showroom_rpm_ = std::max(stats.idle_rpm, showroom_rpm_ - (showroom_rpm_ < stats.idle_rpm * 2.0f ? 1300.0f : 3400.0f) * dt);
                if (showroom_timer_ <= 0.0f) showroom_engine_ = ShowEngine::STOPPING;
            }
            break;
        case ShowEngine::STOPPING:
            showroom_rpm_ -= (stats.diesel ? 2300.0f : 1700.0f) * dt;
            if (showroom_rpm_ < 90.0f) showroom_engine_ = ShowEngine::OFF;
            break;
    }
    SynthControlParams sp;
    sp.engine = MakeEngineSound(db, car, stats, showroom_rpm_, sounded_throttle, in.throttle > 0.2f && showroom_engine_ == ShowEngine::RUNNING ? std::min(car.tuning.boost_target_bar, 0.6f) : 0.0f);
    sp.engine.active = showroom_engine_ != ShowEngine::OFF;
    sp.engine.starter = showroom_engine_ == ShowEngine::CRANKING;
    showroom_cut_ = std::max(0.0f, showroom_cut_ - dt);
    if (showroom_cut_ > 0.0f && in.throttle > 0.1f && (stats.hard_cut || !stats.diesel)) sp.engine.cut = stats.hard_cut ? 1.0f : 0.75f;
    audio.SetParams(sp);
}

void UiScreens::HandleStarterSelect(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                                    EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                    int sw, int sh) {
    const auto& starters = db.Starters();
    if (starters.empty()) {
        screen_ = AppScreen::DEALERSHIP;
        return;
    }
    if (show_sync_ || show_saves_) {
        track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
        if (show_sync_) {
            DrawSync(db, save, save_mgr, in, audio, car_renderer, sw, sh);
            return;
        }
        DrawSaves(db, save, save_mgr, in, audio, car_renderer, sw, sh);
        return;
    }
    const int n = static_cast<int>(starters.size());
    if (in.nav_left || in.tab_prev) { starter_idx_ = (starter_idx_ + n - 1) % n; audio.TriggerUiClick(); }
    if (in.nav_right || in.tab_next) { starter_idx_ = (starter_idx_ + 1) % n; audio.TriggerUiClick(); }
    starter_idx_ = std::clamp(starter_idx_, 0, n - 1);

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawRectangle(0, 0, sw, 54, Color{10, 13, 20, 245});
    DrawRectangle(0, 54, sw, 2, tile::kRed);
    DrawRibbon("ESCOLHE O TEU PRIMEIRO CARRO", 14.0f, 10.0f, 34.0f);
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
    DrawRectangleRec(card, Color{12, 16, 25, 238});
    DrawRectangleLinesEx(card, 1.6f, Color{82, 104, 146, 230});
    DrawTextFit(def->name, card.x + 22.0f, card.y + 16.0f, 30, card.width - 44.0f, RAYWHITE);
    DrawTextFit(pick.tagline, card.x + 22.0f, card.y + 54.0f, 16, card.width - 44.0f, Color{250, 208, 92, 255});

    auto stat = [&](int row, const char* label, const std::string& value, float norm, Color col) {
        const float y = card.y + 94.0f + row * 47.0f;
        DrawText(label, static_cast<int>(card.x + 22.0f), static_cast<int>(y), 17, Color{172, 186, 212, 255});
        DrawText(value.c_str(), static_cast<int>(card.x + card.width - 22.0f - MeasureText(value.c_str(), 19)), static_cast<int>(y - 1), 19, RAYWHITE);
        Rectangle bg{card.x + 22.0f, y + 24.0f, card.width - 44.0f, 8.0f};
        DrawRectangleRec(bg, Color{34, 40, 56, 255});
        DrawRectangleRec(Rectangle{bg.x, bg.y, bg.width * std::clamp(norm, 0.05f, 1.0f), bg.height}, col);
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
        DrawRectangleRec(tile, sel ? Color{30, 62, 112, 250} : (hover ? Color{26, 34, 52, 248} : Color{14, 18, 28, 240}));
        DrawRectangleLinesEx(tile, sel ? 2.4f : 1.2f, sel ? RAYWHITE : Color{66, 78, 106, 220});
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
    const bool other = DrawInteractiveButton(Rectangle{28.0f, 660.0f, 300.0f, 48.0f}, in.using_gamepad ? "[Y] Jogos guardados" : "Jogos guardados", false, Color{58, 76, 108, 255});
    if (other || in.special_action) {
        OpenSaves(db, save, save_mgr);
        audio.TriggerUiClick();
        return;
    }
    if (go || in.confirm) {
        save_mgr.StartNewGame(db, pick, save);
        save_mgr.Save(save);
        home_tab_ = 1;
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerBackfire(0.9f);
        offer_guided_ = true;
        ghosts_slot_ = -1;
    }
}

void UiScreens::HandleDealership(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& raw_in,
                                 EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 DragRaceSession& race_session, ParticleSystem& particles, float dt, int sw, int sh) {
    const bool choosing_test = show_test_modal_;
    const InputState in = choosing_test ? raw_in.WithoutMenu() : raw_in;
    g_pointer_blocked = choosing_test;
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, TextFormat("CONCESSIONÁRIO: %d CARROS", static_cast<int>(db.BaseCars())), in.using_gamepad, sw);

    if (in.cancel && !save.garage.empty()) {
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    const char* cats[8] = {"TODOS", "JDM", "Muscle", "Euro", "Supercar", "PocketRocket", "ClassicSleeper", "PureSleeper"};
    const char* cat_names[8] = {"Todos", "JDM", "Muscle", "Euro", "Supercars", "Pocket", "Clássicos", "Sleepers"};
    std::array<int, 8> cat_count{};
    for (const auto& c : db.Cars()) {
        if (!c.version_of.empty()) continue;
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
    // One line for each model, with the engine that was chosen for it, or the first one of the class on show
    const auto in_class = [&](const CarDef& c) { return dealer_class_ < 0 || static_cast<int>(ClassOf(IndexOf(db, db.CreateStockOwnedCar(c, 0)))) == dealer_class_; };
    const auto versions_of = [&](const std::string& base) {
        std::vector<const CarDef*> out;
        for (const auto& c : db.Cars()) {
            if (c.ArtId() == base && in_class(c)) out.push_back(&c);
        }
        return out;
    };
    for (size_t i = 0; i < db.BaseCars(); ++i) {
        const CarDef& c = db.Cars()[i];
        if (dealer_cat_idx_ != 0 && c.category != cats[dealer_cat_idx_]) continue;
        const std::vector<const CarDef*> all = versions_of(c.id);
        if (all.empty()) continue;
        const auto wanted = dealer_version_.find(c.id);
        const auto found = wanted == dealer_version_.end() ? all.end() : std::find_if(all.begin(), all.end(), [&](const CarDef* v) { return v->id == wanted->second; });
        filtered.push_back(found != all.end() ? *found : all.front());
    }
    if (dealer_class_ >= 0) std::stable_sort(filtered.begin(), filtered.end(), [](const CarDef* a, const CarDef* b) { return a->price < b->price; });
    if (in.x_pressed || DrawInteractiveButton(Rectangle{925.0f, 654.0f, 155.0f, 40.0f}, "", dealer_class_ >= 0, tile::kRed)) {
        // The next class with cars to show, and back to all of them after the last
        dealer_class_ = dealer_class_ >= static_cast<int>(CarClass::S2) ? -1 : dealer_class_ + 1;
        dealer_car_idx_ = 0;
        audio.TriggerUiClick();
        g_pointer_blocked = false;
        return;
    }
    if (filtered.empty()) {
        DrawTextCentered("Nenhum carro desta categoria é da classe " + std::string(ClassName(static_cast<CarClass>(dealer_class_))) + ".", sw * 0.5f, 330.0f, 24, 1000.0f, RAYWHITE);
        DrawTextCentered(in.using_gamepad ? "[X] Outra classe" : "Toca no botão da classe para ver outra", sw * 0.5f, 370.0f, 18, 1000.0f, Color{190, 204, 230, 255});
        DrawTextCentered(TextFormat("Classe %s", ClassName(static_cast<CarClass>(dealer_class_))), 1002.0f, 666.0f, 17, 145.0f, RAYWHITE);
        g_pointer_blocked = false;
        return;
    }
    dealer_car_idx_ = std::clamp(dealer_car_idx_, 0, static_cast<int>(filtered.size()) - 1);

    const float wheel_mv = choosing_test ? 0.0f : GetMouseWheelMove();
    if (in.nav_up || wheel_mv > 0.2f) { dealer_car_idx_ = (dealer_car_idx_ - 1 + static_cast<int>(filtered.size())) % static_cast<int>(filtered.size()); audio.TriggerUiClick(); }
    if (in.nav_down || wheel_mv < -0.2f) { dealer_car_idx_ = (dealer_car_idx_ + 1) % static_cast<int>(filtered.size()); audio.TriggerUiClick(); }

    const CarDef* sel_car = filtered[dealer_car_idx_];
    const std::vector<const CarDef*> versions = versions_of(sel_car->ArtId());
    const int version_at = static_cast<int>(std::find(versions.begin(), versions.end(), sel_car) - versions.begin());
    const int version_count = static_cast<int>(versions.size());
    const Rectangle version_box{330.0f, sh * 0.69f + 102.0f, 376.0f, 38.0f};
    int version_step = version_count > 1 ? (in.nav_right ? 1 : 0) - (in.nav_left ? 1 : 0) : 0;
    if (version_count > 1 && !choosing_test && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), version_box)) version_step = GetMousePosition().x < version_box.x + version_box.width * 0.35f ? -1 : 1;
    if (version_step != 0) {
        sel_car = versions[static_cast<size_t>((version_at + version_step + version_count) % version_count)];
        dealer_version_[sel_car->ArtId()] = sel_car->id;
        filtered[dealer_car_idx_] = sel_car;
        audio.TriggerUiClick();
    }
    OwnedCar preview = db.CreateStockOwnedCar(*sel_car, 0);
    ComputedCarStats stats = db.ComputeCarStats(preview);
    const EngineDef* eng = db.FindEngine(sel_car->stock_engine_id);

    RevEngine(db, preview, stats, in, audio, dt);

    // Draw selected car in showroom left
    CarRenderPose pose;
    pose.px_per_meter = 110.0f;
    pose.rear_bumper_screen_x = 95.0f;
    pose.ground_screen_y = sh * 0.65f;
    car_renderer.DrawCarShowroom(db, preview, pose);

    // Spec card bottom-left
    Rectangle info{36.0f, sh * 0.69f, 684.0f, 204.0f};
    DrawRectangleRec(info, Color{14, 18, 26, 236});
    DrawRectangleLinesEx(info, 1.8f, Color{72, 90, 122, 220});

    DrawText(TextFormat("#%03d  %s", sel_car->number, sel_car->name.c_str()),
             54, static_cast<int>(info.y + 12), 22, RAYWHITE);
    DrawText(TextFormat("Categoria: %s  |  Tração: %s  |  Peso: %.0f kg  |  Garagem: %zu carros (Ilimitada)",
                        sel_car->category.c_str(), sel_car->drivetrain.c_str(), sel_car->weight_kg, save.garage.size()),
             54, static_cast<int>(info.y + 46), 15, Color{195, 210, 235, 255});
    DrawText(TextFormat("Motor: %s (%.0f CV / %.0f Nm)  |  Ralentim %.0f -> Redline %.0f RPM",
                        eng ? eng->code.c_str() : "", stats.peak_hp, stats.peak_torque_nm,
                        stats.idle_rpm, stats.redline_rpm),
             54, static_cast<int>(info.y + 76), 15, Color{95, 235, 145, 255});
    DrawClassBadge(IndexOf(db, preview), info.x + info.width - 98.0f, info.y + 11.0f, 32.0f);
    DrawText(("Preço: " + FormatMoney(sel_car->price)).c_str(),
             54, static_cast<int>(info.y + 108), 24,
             (save.money >= sel_car->price) ? Color{80, 245, 120, 255} : Color{255, 75, 75, 255});

    if (version_count > 1 && eng != nullptr) {
        // The same car with another engine
        const int now = static_cast<int>(std::find(versions.begin(), versions.end(), sel_car) - versions.begin());
        DrawInteractiveButton(version_box, "", true, eng->diesel ? Color{150, 104, 24, 255} : Color{44, 118, 215, 255});
        DrawTextCentered("<", version_box.x + 18.0f, version_box.y + 9.0f, 20, 30.0f, RAYWHITE);
        DrawTextCentered(">", version_box.x + version_box.width - 18.0f, version_box.y + 9.0f, 20, 30.0f, RAYWHITE);
        DrawTextCentered(TextFormat("%s %.1f, %.0f CV   (%d de %d)", eng->diesel ? "Diesel" : "Gasolina", eng->displacement_l, stats.peak_hp, now + 1, version_count), version_box.x + version_box.width * 0.5f, version_box.y + 10.0f, 18,
                         version_box.width - 80.0f, RAYWHITE);
    }

    const bool test_clicked = DrawInteractiveButton(Rectangle{54.0f, info.y + 148.0f, 300.0f, 46.0f},
                                                    in.using_gamepad ? "[Y] Testar na pista" : "Testar na pista", false, Color{58, 92, 190, 255});
    if (test_clicked || in.y_pressed) {
        show_test_modal_ = true;
        audio.TriggerUiClick();
    }
    bool buy_clicked = DrawInteractiveButton(Rectangle{400.0f, info.y + 148.0f, 300.0f, 46.0f},
                                             in.using_gamepad ? "[A] Comprar carro" : "Comprar carro", true,
                                             (save.money >= sel_car->price) ? Color{36, 175, 85, 255} : Color{110, 45, 45, 255});
    if (in.confirm || buy_clicked) {
        if (save.money >= sel_car->price) {
            save.money -= sel_car->price;
            int uid = save.next_uid++;
            OwnedCar bought = db.CreateStockOwnedCar(*sel_car, uid);
            save.garage.push_back(bought);
            const bool only_one = save.garage.size() == 1;
            if (only_one) save.active_car_uid = uid;
            save_mgr.Save(save);
            audio.TriggerBackfire(0.6f);
            ShowToast(only_one ? "Comprado: " + sel_car->name + "!" : "Comprado: " + sel_car->name + "! Para o usares, escolhe-o aqui.", Color{75, 245, 125, 255});
            garage_cursor_ = static_cast<int>(save.garage.size()) - 1;
            garage_class_.clear();
            screen_ = only_one ? AppScreen::GARAGE_HUB : AppScreen::MY_CARS;
            return;
        } else {
            ShowToast("Dinheiro insuficiente para comprar este modelo!", Color{255, 80, 80, 255});
        }
    }

    // Scrollable Car List on Right with touch scroll buttons
    Rectangle list_panel{745.0f, 108.0f, 515.0f, 594.0f};
    DrawRectangleRec(list_panel, Color{12, 16, 24, 232});

    int visible = 11;
    int start = std::clamp(dealer_car_idx_ - visible / 2, 0, std::max(0, static_cast<int>(filtered.size()) - visible));
    for (int i = 0; i < visible && (start + i) < static_cast<int>(filtered.size()); ++i) {
        int idx = start + i;
        const CarDef* item = filtered[idx];
        Rectangle row{list_panel.x + 10.0f, list_panel.y + 10.0f + i * 48.0f, list_panel.width - 20.0f, 43.0f};
        const bool pressed = DrawInteractiveButton(row, "", idx == dealer_car_idx_, Color{44, 118, 215, 255});
        DrawClassBadge(IndexOf(db, db.CreateStockOwnedCar(*item, 0)), row.x + 10.0f, row.y + 9.0f, 25.0f);
        DrawTextFit(item->name, row.x + 86.0f, row.y + 13.0f, 18, row.width - 240.0f, RAYWHITE);
        DrawText(item->drivetrain.c_str(), static_cast<int>(row.x + row.width - 142.0f), static_cast<int>(row.y + 15.0f), 14, Color{176, 192, 220, 255});
        const std::string cost = FormatMoney(item->price);
        DrawText(cost.c_str(), static_cast<int>(row.x + row.width - 12.0f - MeasureText(cost.c_str(), 16)), static_cast<int>(row.y + 14.0f), 16, save.money >= item->price ? Color{104, 240, 140, 255} : Color{255, 140, 130, 255});
        if (pressed) {
            dealer_car_idx_ = idx;
            audio.TriggerUiClick();
        }
    }

    if (DrawInteractiveButton(Rectangle{list_panel.x + 10.0f, list_panel.y + list_panel.height - 48.0f, 162.0f, 40.0f},
                              "▲ Subir", false, Color{50, 68, 98, 255})) {
        dealer_car_idx_ = std::max(0, dealer_car_idx_ - 5);
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{list_panel.x + 343.0f, list_panel.y + list_panel.height - 48.0f, 162.0f, 40.0f},
                              "▼ Descer", false, Color{50, 68, 98, 255})) {
        dealer_car_idx_ = std::min(static_cast<int>(filtered.size()) - 1, dealer_car_idx_ + 5);
        audio.TriggerUiClick();
    }

    DrawInteractiveButton(Rectangle{925.0f, 654.0f, 155.0f, 40.0f}, (std::string(in.using_gamepad ? "[X] " : "") + (dealer_class_ < 0 ? std::string("Classe: todas") : "Classe " + std::string(ClassName(static_cast<CarClass>(dealer_class_))))).c_str(),
                          dealer_class_ >= 0, tile::kRed);

    if (choosing_test) {
        g_pointer_blocked = false;
        g_pad_menu.Begin(raw_in, 5, 0);
        DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 190});
        const Rectangle md{sw * 0.5f - 300.0f, 150.0f, 600.0f, 420.0f};
        DrawRectangleRec(md, Color{15, 20, 30, 252});
        DrawRectangleLinesEx(md, 2.0f, Color{80, 155, 245, 245});
        DrawTextCentered("TESTAR ANTES DE COMPRAR", md.x + 300.0f, md.y + 22.0f, 24, 560.0f, Color{250, 210, 60, 255});
        DrawTextCentered(sel_car->name, md.x + 300.0f, md.y + 58.0f, 19, 560.0f, RAYWHITE);
        int picked = -1;
        for (int i = 0; i < 3; ++i) {
            const Rectangle b{md.x + 40.0f, md.y + 98.0f + i * 70.0f, 520.0f, 60.0f};
            if (DrawInteractiveButton(b, kDistances[i].label, false, Color{38, 128, 220, 255})) picked = i;
        }
        DrawTextCentered("O carro vai à pista de origem, sem custos nem riscos.", md.x + 300.0f, md.y + 316.0f, 16, 560.0f, Color{180, 196, 222, 255});
        const bool back = DrawInteractiveButton(Rectangle{md.x + 40.0f, md.y + 350.0f, 520.0f, 50.0f}, raw_in.using_gamepad ? "[B] Voltar" : "Voltar", false, Color{62, 76, 102, 255});
        g_pad_menu.End();
        if (picked >= 0) {
            show_test_modal_ = false;
            audio.TriggerUiClick();
            {
                RaceRules rules;
                rules.traction_help = save.traction_help;
                StartRun(db, save, race_session, particles, preview, nullptr, kDistances[picked].meters, true, rules);
            }
        } else if (back || raw_in.cancel) {
            show_test_modal_ = false;
            audio.TriggerUiClick();
        }
    }
    g_pointer_blocked = false;
}

void UiScreens::HandleVisualShop(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& raw_in,
                                 EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 float dt, int sw, int sh) {
    InputState in = raw_in;
    OwnedCar* saved_car = GetActiveCar(save);
    if (saved_car == nullptr) return;
    if (draft_car_uid_ != saved_car->uid) {
        draft_car_ = *saved_car;
        draft_car_uid_ = saved_car->uid;
        show_cart_modal_ = false;
        vinyl_editor_.Reset();
        color_picker_.Close();
    }
    OwnedCar* car = &draft_car_;

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    if (vis_tab_idx_ == 2 && vinyl_editor_.Placing()) {
        vinyl_editor_.DrawPlacement(db, *car, in, audio, car_renderer, dt, sw, sh);
        return;
    }
    DrawTopHeader(db, save, "PINTURA E DESIGN", in.using_gamepad, sw);

    // These windows deal with their own "back"
    const bool picking_color = color_picker_.IsOpen();
    const bool in_window = picking_color || (vis_tab_idx_ == 2 && vinyl_editor_.HandlesBack());
    bool want_back = (in.cancel && !in_window) || header_back_clicked_;
    header_back_clicked_ = false;
    if (want_back) {
        color_picker_.Close();
        vinyl_editor_.DropTrial(*car);
    }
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
                screen_ = parent_;
                audio.TriggerUiClick();
                return;
            }
            show_cart_modal_ = true;
            audio.TriggerUiClick();
        }
    }
    if (show_cart_modal_ || picking_color) {
        in = raw_in.WithoutMenu();
        g_pointer_blocked = true;
    }
    auto open_color = [&](ColorTarget target) {
        const RGBAColor* now[4] = {&car->paint_color, &car->pearl_color, &car->rim_color, &car->neon_color};
        static constexpr const char* kTitles[4] = {"COR DA PINTURA", "REFLEXO PEROLADO", "COR DAS JANTES", "COR DO NÉON"};
        color_target_ = target;
        color_picker_.Open(kTitles[static_cast<int>(target)], *now[static_cast<int>(target)], false);
        audio.TriggerUiClick();
    };

    const char* tabs[4] = {"1. Bodykit & Peças", "2. Pintura", "3. Vinis", "4. Jantes, Vidros & Néons"};
    if (!show_cart_modal_ && !picking_rims && !in_window) {
        if (in.tab_prev) { vis_tab_idx_ = (vis_tab_idx_ + 3) % 4; vis_row_idx_ = 0; audio.TriggerUiClick(); }
        if (in.tab_next) { vis_tab_idx_ = (vis_tab_idx_ + 1) % 4; vis_row_idx_ = 0; audio.TriggerUiClick(); }
    }

    for (int t = 0; t < 4; ++t) {
        if (DrawInteractiveButton(Rectangle{20.0f + t * 312.0f, 62.0f, 298.0f, 36.0f}, tabs[t], vis_tab_idx_ == t) && !show_cart_modal_ && !picking_rims) {
            color_picker_.Close();
            vinyl_editor_.DropTrial(*car);
            vinyl_editor_.Reset();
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
    const CarRenderAnchors on_screen = car_renderer.DrawCarShowroom(db, *car, pose);
    if (vis_tab_idx_ == 2) vinyl_editor_.DrawSelection(*car, on_screen);

    Rectangle panel{715.0f, 106.0f, 545.0f, 540.0f};
    DrawRectangleRec(panel, Color{14, 18, 26, 236});
    DrawRectangleLinesEx(panel, 1.5f, Color{65, 80, 108, 215});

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
            DrawRectangleRec(row, bg);
            if (vis_row_idx_ == i) DrawRectangleLinesEx(row, 2.0f, Color{65, 185, 255, 255});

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
        if (in.nav_up) { vis_row_idx_ = (vis_row_idx_ + 2) % 3; audio.TriggerUiClick(); }
        if (in.nav_down) { vis_row_idx_ = (vis_row_idx_ + 1) % 3; audio.TriggerUiClick(); }
        const float x = panel.x + 16.0f;
        const float w = panel.width - 32.0f;

        DrawText("ACABAMENTO", static_cast<int>(x), static_cast<int>(panel.y + 14), 17, Color{250, 210, 60, 255});
        const char* finishes[4] = {"SÓLIDA", "METÁLICA", "PEROLADA", "MATE"};
        for (int f = 0; f < 4; ++f) {
            if (DrawInteractiveButton(Rectangle{x + f * (w / 4.0f), panel.y + 46.0f, w / 4.0f - 8.0f, 46.0f}, finishes[f], static_cast<int>(car->paint_finish) == f)) {
                car->paint_finish = static_cast<PaintFinish>(f);
                vis_row_idx_ = 0;
                audio.TriggerUiClick();
            }
        }
        if (vis_row_idx_ == 0) {
            DrawFocusRow(Rectangle{x - 4.0f, panel.y + 42.0f, w, 54.0f});
            if (in.nav_left || in.nav_right || in.confirm) {
                car->paint_finish = static_cast<PaintFinish>((static_cast<int>(car->paint_finish) + (in.nav_left ? 3 : 1)) % 4);
                audio.TriggerUiClick();
            }
        }

        DrawText("COR", static_cast<int>(x), static_cast<int>(panel.y + 122), 17, Color{250, 210, 60, 255});
        if (DrawColorRow(Rectangle{x, panel.y + 150.0f, w, 54.0f}, "Cor da pintura", ColorName(db, car->paint_color), car->paint_color, vis_row_idx_ == 1) ||
            (vis_row_idx_ == 1 && in.confirm)) {
            vis_row_idx_ = 1;
            open_color(ColorTarget::PAINT);
        }
        if (DrawColorRow(Rectangle{x, panel.y + 214.0f, w, 54.0f}, "Reflexo perolado", ColorName(db, car->pearl_color), car->pearl_color, vis_row_idx_ == 2) ||
            (vis_row_idx_ == 2 && in.confirm)) {
            vis_row_idx_ = 2;
            open_color(ColorTarget::PEARL);
        }
        DrawTextFit("O reflexo só aparece no acabamento PEROLADA.", x + 4.0f, panel.y + 280.0f, 15, w, Color{165, 180, 205, 255});
    } else if (vis_tab_idx_ == 2) {
        vinyl_editor_.DrawPanel(db, *car, save.liveries, save.own_liveries, in, audio, car_renderer, panel);
        if (vinyl_editor_.TakeChanged()) save_mgr.Save(save);
    } else {
        constexpr int kRows = 7;
        if (in.nav_up) { vis_row_idx_ = (vis_row_idx_ + kRows - 1) % kRows; audio.TriggerUiClick(); }
        if (in.nav_down) { vis_row_idx_ = (vis_row_idx_ + 1) % kRows; audio.TriggerUiClick(); }
        const float x = panel.x + 16.0f;
        const float w = panel.width - 32.0f;
        float step = in.nav_right ? 0.04f : (in.nav_left ? -0.04f : 0.0f);
        float out_n = 0.0f;
        const bool toggle = in.confirm || in.nav_left || in.nav_right;

        const CarDef* wheel_car = db.FindCar(car->car_id);
        const ChassisDef& ch = wheel_car->chassis;
        const float max_rim = static_cast<float>(ch.MaxRim());
        const int rim_before = car->rim_size_inch;
        float rim_norm = (car->rim_size_inch - 10.0f) / (max_rim - 10.0f);
        if (vis_row_idx_ == 0 && step != 0.0f) rim_norm = std::clamp(rim_norm + (step > 0.0f ? 1.0f : -1.0f) / (max_rim - 10.0f), 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{x, panel.y + 20.0f, w, 44.0f}, "Tamanho da jante", TextFormat("%d\"", car->rim_size_inch), rim_norm, vis_row_idx_ == 0, out_n)) rim_norm = out_n;
        car->rim_size_inch = static_cast<int>(std::round(10.0f + rim_norm * (max_rim - 10.0f)));

        // The profile adds or takes rubber around the rim, as far as the wheel arches allow
        const float prof_lo = ch.MinProfile(car->rim_size_inch);
        const float prof_hi = std::max(prof_lo + 0.01f, ch.MaxProfile(car->rim_size_inch));
        if (car->rim_size_inch != rim_before) {
            // Bigger rim, lower tyre: the wheel keeps its outer size
            car->tire_profile += (ch.RimRadius(rim_before) - ch.RimRadius(car->rim_size_inch)) / (ch.tire_width_mm * 0.001f);
        }
        car->tire_profile = std::clamp(car->tire_profile, prof_lo, prof_hi);
        float prof_norm = (car->tire_profile - prof_lo) / (prof_hi - prof_lo);
        if (vis_row_idx_ == 1 && step != 0.0f) prof_norm = std::clamp(prof_norm + step, 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{x, panel.y + 72.0f, w, 44.0f}, "Perfil do pneu",
                          TextFormat("%.0f / %.0f R%d", ch.tire_width_mm, car->tire_profile * 100.0f, car->rim_size_inch), prof_norm, vis_row_idx_ == 1, out_n)) prof_norm = out_n;
        car->tire_profile = prof_lo + prof_norm * (prof_hi - prof_lo);

        if (DrawColorRow(Rectangle{x, panel.y + 130.0f, w, 50.0f}, "Cor das jantes", car->rim_painted ? ColorName(db, car->rim_color) : std::string("Cor original"),
                         car->rim_color, vis_row_idx_ == 2) || (vis_row_idx_ == 2 && in.confirm)) {
            vis_row_idx_ = 2;
            car->rim_painted = true;
            open_color(ColorTarget::RIMS);
        }
        if (vis_row_idx_ == 3) DrawFocusRow(Rectangle{x, panel.y + 188.0f, w, 44.0f});
        if (DrawInteractiveButton(Rectangle{x, panel.y + 188.0f, w, 44.0f}, car->rim_painted ? "Voltar à cor original das jantes" : "Jantes com a cor original",
                                  !car->rim_painted, Color{96, 72, 150, 255}) || (vis_row_idx_ == 3 && toggle)) {
            car->rim_painted = !car->rim_painted;
            audio.TriggerUiClick();
        }

        float tint_n = (car->window_tint - 0.10f) / 0.82f;
        if (vis_row_idx_ == 4 && step != 0.0f) tint_n = std::clamp(tint_n + step, 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{x, panel.y + 250.0f, w, 44.0f}, "Vidros fumados", TextFormat("%.0f%%", car->window_tint * 100.0f), tint_n, vis_row_idx_ == 4, out_n, GRAY)) tint_n = out_n;
        car->window_tint = 0.10f + tint_n * 0.82f;

        if (vis_row_idx_ == 5) DrawFocusRow(Rectangle{x, panel.y + 312.0f, w, 44.0f});
        if (DrawInteractiveButton(Rectangle{x, panel.y + 312.0f, w, 44.0f}, car->neon_enabled ? "Néon por baixo: LIGADO" : "Néon por baixo: DESLIGADO",
                                  car->neon_enabled, Color{0, 175, 225, 255}) || (vis_row_idx_ == 5 && toggle)) {
            car->neon_enabled = !car->neon_enabled;
            audio.TriggerUiClick();
        }
        if (DrawColorRow(Rectangle{x, panel.y + 364.0f, w, 50.0f}, "Cor do néon", ColorName(db, car->neon_color), car->neon_color, vis_row_idx_ == 6) ||
            (vis_row_idx_ == 6 && in.confirm)) {
            vis_row_idx_ = 6;
            car->neon_enabled = true;
            open_color(ColorTarget::NEON);
        }
        car->neon_color.a = car->neon_enabled ? 225 : 0;
    }

    if (picking_color && !show_cart_modal_) {
        RGBAColor* targets[4] = {&car->paint_color, &car->pearl_color, &car->rim_color, &car->neon_color};
        g_pointer_blocked = false;
        color_picker_.Draw(db, raw_in, audio, panel, *targets[static_cast<int>(color_target_)]);
        g_pointer_blocked = false;
    }

    bool exit_garage = false;
    std::string toast_msg;
    Color toast_col = Color{80, 235, 130, 255};
    RenderDraftCheckoutUi(db, save, save_mgr, *saved_car, draft_car_, show_cart_modal_, exit_garage,
                          audio, toast_msg, toast_col, raw_in, sw, sh);
    if (!toast_msg.empty()) ShowToast(toast_msg, toast_col);
    if (exit_garage) screen_ = parent_;
}

void UiScreens::HandleDynoRoom(GameDatabase& db, PlayerSaveData& save, const InputState& in,
                               EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                               DynoSimulator& dyno_sim, int sw, int sh) {
    OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) return;

    if (in.cancel) {
        screen_ = parent_;
        audio.TriggerUiClick();
        return;
    }

    track_renderer.DrawGarageShowroom(sw, sh, true, dyno_sim.WheelRotationRad());
    DrawTopHeader(db, save, "BANCO DE POTÊNCIA", in.using_gamepad, sw);

    // Feed live dyno RPM & boost into procedural engine synthesizer!
    SynthControlParams sp;
    sp.engine = MakeEngineSound(db, *car, dyno_sim.Stats(), dyno_sim.CurrentRpm(), dyno_sim.IsRunning() ? 1.0f : 0.05f, dyno_sim.CurrentBoostBar());
    sp.nitro_active = dyno_sim.IsRunning() && dyno_sim.NitroEnabled();
    audio.SetParams(sp);
    if (dyno_sim.JustBackfired()) audio.TriggerBOV(0.8f);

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
    DrawRectangleRec(Rectangle{55.0f, sh * 0.83f, 548.0f, 96.0f}, Color{14, 18, 26, 236});
    DrawText(TextFormat("RPM ATUAL: %.0f   |   BOOST: %.2f Bar", dyno_sim.CurrentRpm(), dyno_sim.CurrentBoostBar()),
             74, static_cast<int>(sh * 0.83f + 14), 18, RAYWHITE);
    DrawText(TextFormat("PICO POTÊNCIA: %.1f CV @ %.0f RPM", dyno_sim.PeakHp(), dyno_sim.PeakHpRpm()),
             74, static_cast<int>(sh * 0.83f + 42), 18, Color{255, 88, 72, 255});
    DrawText(TextFormat("PICO BINÁRIO : %.1f Nm @ %.0f RPM", dyno_sim.PeakTorqueNm(), dyno_sim.PeakTorqueRpm()),
             74, static_cast<int>(sh * 0.83f + 68), 18, Color{65, 220, 255, 255});

    // Real-Time Dyno Graph Panel on Right!
    Rectangle gbox{640.0f, 76.0f, 615.0f, 618.0f};
    DrawRectangleRec(gbox, Color{12, 16, 24, 242});
    DrawRectangleLinesEx(gbox, 1.8f, Color{75, 90, 118, 230});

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

    if (const float vtec = dyno_sim.Stats().vtec_rpm; vtec > min_rpm && vtec < max_rpm) {
        const float px = plot.x + (vtec - min_rpm) / (max_rpm - min_rpm) * plot.width;
        const bool in_now = dyno_sim.IsRunning() && dyno_sim.CurrentRpm() >= vtec;
        const Color c = in_now ? Color{255, 74, 62, 255} : Color{196, 92, 84, 255};
        for (float py = plot.y + 26.0f; py < plot.y + plot.height; py += 12.0f) DrawLineEx(Vector2{px, py}, Vector2{px, std::min(py + 6.0f, plot.y + plot.height)}, 1.6f, c);
        DrawTextCentered(TextFormat("VTEC %.0f", vtec), px, plot.y + 6.0f, 15, 130.0f, c);
    }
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

void UiScreens::SettleRaceOutcome(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, DragRaceSession& race_session) {
    if (reward_summary_.settled) return;
    reward_summary_.settled = true;
    reward_summary_.career_mode = active_race_is_career_;
    reward_summary_.pink_slips = active_race_is_career_ && career_pink_slips_;
    reward_summary_.player_won = race_session.PlayerWon();

    if (SettleChallenge(save, save_mgr, race_session)) return;
    SettleGhost(save, save_mgr, race_session);

    OwnedCar* player_car = GetActiveCar(save);
    const TelemetryData& tel = race_session.Player().telemetry;

    if (test_drive_) {
        reward_summary_.player_won = !tel.false_start_red_light && !race_session.Player().engine_blown;
        const CarDef* tested = db.FindCar(race_car_.car_id);
        reward_summary_.headline = "TESTE: " + (tested ? tested->name : std::string());
        return;
    }

    // Update personal best records if clean launch!
    if (player_car != nullptr && !tel.false_start_red_light && race_session.Player().finished && race_event_ != RaceEvent::ROLL) {
        if (tel.time_quarter_sec > 0.0f &&
            (player_car->best_quarter_sec <= 0.0f || tel.time_quarter_sec < player_car->best_quarter_sec)) {
            player_car->best_quarter_sec = tel.time_quarter_sec;
        }
        if (tel.time_half_sec > 0.0f &&
            (player_car->best_half_sec <= 0.0f || tel.time_half_sec < player_car->best_half_sec)) {
            player_car->best_half_sec = tel.time_half_sec;
        }
        if (tel.time_mile_sec > 0.0f &&
            (player_car->best_mile_sec <= 0.0f || tel.time_mile_sec < player_car->best_mile_sec)) {
            player_car->best_mile_sec = tel.time_mile_sec;
        }
        player_car->best_trap_kmh = std::max(player_car->best_trap_kmh, tel.finish_speed_kmh);
    }

    if (SettleEvent(db, save, save_mgr, race_session)) return;

    if (active_race_is_bracket_) {
        const int prize = BracketPrize(save);
        if (reward_summary_.player_won) {
            ++save.total_wins;
            ++save.bracket_round;
            save.money += prize;
            reward_summary_.cash_delta = prize;
            reward_summary_.headline = race_session.OpponentBrokeOut() ? "VITÓRIA: O RIVAL ANDOU DEPRESSA DEMAIS!" : "VITÓRIA NO HANDICAP!";
        } else {
            ++save.total_losses;
            save.bracket_round = 0;
            reward_summary_.headline = tel.false_start_red_light ? "DERROTA POR FALSA PARTIDA!" : race_session.PlayerBrokeOut() ? "DERROTA: ANDASTE MAIS DEPRESSA DO QUE DISSESTE!" : "DERROTA NO HANDICAP";
        }
        save_mgr.Save(save);
        return;
    }

    if (!active_race_is_career_) {
        reward_summary_.headline = race_session.Player().engine_blown
                                       ? "O MOTOR ESTOUROU!"
                                       : (tel.false_start_red_light ? "FALSA PARTIDA (RED LIGHT)!" : race_session.Player().tire_blown ? "PNEU REBENTADO!" : "PISTA LIVRE CONCLUÍDA");
        save_mgr.Save(save);
        return;
    }

    if (reward_summary_.player_won) {
        save.total_wins++;
        if (player_car) player_car->wins++;
        const bool first_win = save.defeated_rivals.insert(active_rival_.id).second;
        const int prize_money = first_win ? active_rival_.cash_reward : active_rival_.cash_reward / 2;

        int opened_tier = 0;
        career_rival_idx_ = -1;  // back at the list, the next one is waiting
        if (active_rival_.is_boss) {
            const CareerDef& career = db.Careers()[static_cast<size_t>(career_idx_)];
            const int next = career.tiers[static_cast<size_t>(career_tier_idx_)].tier + 1;
            const int before = save.UnlockedTier(career.id);
            save.career_tier[career.id] = std::min(static_cast<int>(career.tiers.size()), std::max(before, next));
            opened_tier = save.UnlockedTier(career.id) > before ? save.UnlockedTier(career.id) : 0;
        }

        if (career_pink_slips_) {
            save.pinkslips_won++;
            OwnedCar prize = active_rival_car_;
            prize.uid = save.next_uid++;
            const CarDef* pcdef = db.FindCar(prize.car_id);
            reward_summary_.car_transferred_name = pcdef ? pcdef->name : "Carro Rival";
            save.garage.push_back(prize);
            reward_summary_.cash_delta = prize_money / 2;
            save.money += reward_summary_.cash_delta;
            reward_summary_.headline = "VITÓRIA EM PINK SLIPS! GANHASTE O CARRO DO RIVAL!";
        } else {
            reward_summary_.cash_delta = prize_money;
            save.money += reward_summary_.cash_delta;
            reward_summary_.headline = "VITÓRIA NA CORRIDA!";
        }
        if (opened_tier > 0) {
            career_tier_idx_ = opened_tier - 1;
            reward_summary_.headline = TextFormat("BOSS VENCIDO! ABRISTE O TIER %d", opened_tier);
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
                                           : (race_session.Player().engine_blown ? "DERROTA - O TEU MOTOR ESTOUROU!" : race_session.Player().tire_blown ? "DERROTA - REBENTOU UM PNEU!" : "DERROTA NA CORRIDA!");
        }
    }

    save_mgr.Save(save);
}

void UiScreens::PlayRaceAudio(const GameDatabase& db, const DragRaceSession& session, EngineAudioSynth& audio, float throttle, bool silent, float rival_throttle) {
    // Engines, tyres and wind follow the live physics of both cars
    const VehicleSimState& pst = session.Player();
    SynthControlParams sp;
    sp.engine = MakeEngineSound(db, race_car_, session.PlayerStats(), pst.rpm, throttle, pst.current_boost_bar);
    sp.engine.active = !pst.engine_blown && !silent;
    FollowRace(sp.engine, race_car_, pst);
    if (session.HasOpponent()) {
        const VehicleSimState& ost = session.Opponent();
        const bool pulling = session.Phase() == RacePhase::RACING && !ost.finished;
        sp.rival = MakeEngineSound(db, active_rival_car_, session.OpponentStats(), ost.rpm, rival_throttle >= 0.0f ? rival_throttle : (pulling ? 1.0f : 0.15f), ost.current_boost_bar);
        sp.rival.active = !ost.engine_blown && !silent;
        FollowRace(sp.rival, active_rival_car_, ost);
        // On a split screen each half has its own ears
        sp.rival_distance_m = session.Rules().versus ? 0.0f : ost.position_m - pst.position_m;
    }
    if (!silent) {
        sp.tire_slip = pst.wheel_slip_ratio;
        sp.tire_slide_mps = pst.tread_slide_mps;
        sp.speed_mps = pst.speed_mps;
        sp.nitro_active = pst.nitro_firing;
        sp.rain = session.Rules().conditions.weather == Weather::RAIN ? 1.0f : 0.0f;
        // The stands are by the start and by the finish line
        const bool night_road = race_event_ == RaceEvent::STREET || race_event_ == RaceEvent::ROLL;
        const float from_line = std::min(std::abs(pst.position_m), std::abs(pst.position_m - session.TargetDistanceM()));
        sp.crowd = night_road ? 0.0f : std::clamp(1.0f - from_line / 110.0f, 0.12f, 1.0f);
    }
    audio.SetParams(sp);

    // Lights, gears, the launch and the line, each heard once
    const int tree = session.Rules().versus ? session.SharedLights() : session.TreeLightStep();
    if (!silent && tree != heard_tree_) {
        if (session.Rules().roll_mps > 0.0f) {
            if (tree == 2 || tree == 3 || tree == 5) audio.TriggerTone(Tone::HORN);
        } else if (tree >= 2 && tree <= 4) {
            audio.TriggerTone(Tone::READY);
        } else if (tree == 5) {
            audio.TriggerTone(Tone::GO);
        }
        heard_tree_ = tree;
    }
    Haptics& hands = Haptics::Instance();
    if (!silent && pst.gear != heard_gear_) {
        // Straight-cut dogs bang in; a road gearbox only thumps
        const float bang = session.PlayerStats().shift_power_cut < 0.6f ? 1.0f : (session.PlayerStats().shift_duration_sec < 0.16f ? 0.8f : 0.45f);
        audio.TriggerShift(bang);
        hands.Pulse(0.35f + 0.5f * bang, 0.10f);
        heard_gear_ = pst.gear;
    }
    if (!silent && !heard_launch_ && pst.telemetry.reaction_recorded && session.Phase() == RacePhase::RACING) {
        heard_launch_ = true;
        if (sp.crowd > 0.0f) audio.TriggerCheer(0.55f);
        hands.Pulse(0.95f, 0.22f);
    }
    if (!silent && !heard_finish_ && pst.finished) {
        heard_finish_ = true;
        if (sp.crowd > 0.0f) audio.TriggerCheer(!session.HasOpponent() || !session.Opponent().finished ? 1.0f : 0.6f);
        hands.Pulse(0.6f, 0.30f);
    }
    if (!silent) {
        if (pst.wheel_slip_ratio > 0.12f) hands.Rumble(std::min(0.7f, 0.18f + pst.wheel_slip_ratio * 0.35f));
        if (pst.rev_limiter_timer > 0.0f) hands.Rumble(0.55f);
        if (pst.nitro_firing) hands.Rumble(0.42f);
        if (pst.chute > 0.05f && pst.speed_mps > 25.0f) hands.Rumble(0.5f);
    }

    if (pst.bov_event_strength > 0.7f) audio.TriggerBOV(pst.bov_event_strength);
    if (pst.just_blew_engine) {
        audio.TriggerEngineExplosion();
        hands.Pulse(1.0f, 0.6f);
    }
    if (pst.just_blew_tire) {
        audio.TriggerBackfire(1.6f);
        audio.TriggerEngineExplosion();
    }
}

void UiScreens::HandleActiveRace(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                                 EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 ParticleSystem& particles, HudRenderer& hud_renderer,
                                 DragRaceSession& race_session, float dt, int sw, int sh) {
    if (versus_racing_) {
        HandleVersusRace(db, save, in, audio, car_renderer, track_renderer, particles, hud_renderer, race_session, dt, sw, sh);
        return;
    }
    if (show_replay_) {
        HandleReplay(db, save, save_mgr, in, audio, car_renderer, track_renderer, particles, dt, sw, sh);
        return;
    }
    if (show_hud_picker_) {
        DrawHudPicker(db, race_car_, save, save_mgr, in, audio, hud_renderer, dt, sw, sh);
        return;
    }
    if (in.hud_cycle_pressed) {
        save.hud_style = static_cast<HudStyle>((static_cast<int>(save.hud_style) + 1) % kHudStyles);
        save_mgr.Save(save);
        ShowToast(std::string("Velocímetro: ") + GaugeName(save.hud_style));
    }

    // Allow instant staging skip during Burnout via Enter / touch ALINHAR
    if (race_session.Phase() == RacePhase::BURNOUT && (IsKeyPressed(KEY_ENTER) || in.stage_pressed)) {
        race_session.ForceStagePlayer();
    }

    if (!race_session.HasOpponent() && IsKeyPressed(KEY_R) && race_session.Phase() != RacePhase::FINISHED) {
        RestartRun(db, save, race_session, particles);
    }

    if (in.pause_pressed && race_session.Phase() != RacePhase::FINISHED) {
        race_paused_ = !race_paused_;
    }

    if (new_run_) {
        track_renderer.NewRun();
        new_run_ = false;
    }
    if (race_session.CoolingDown() && (in.confirm || in.cancel)) race_session.EndCoolDown();
    if (race_session.Phase() == RacePhase::RACING && race_session.Player().gear > heard_gear_ && race_session.Player().shift_grade != 0) {
        ++run_changes_;
        if (race_session.Player().shift_grade >= 2) ++run_good_changes_;
    }
    PlayRaceAudio(db, race_session, audio, in.throttle, race_paused_);
    if (!race_paused_) {
        recorder_.Add(race_session, dt);
        TraceRun(race_session);
    }

    if (!race_paused_) {
        particles.Update(dt * coach_speed_);
    }

    // Draw 2.5D Track, Opponent, Christmas Tree, Player Car & Particles
    track_renderer.SetGhost(GhostNow(race_session));
    track_renderer.DrawDragStripScene(db, race_session, race_car_,
                                      race_session.HasOpponent() ? &active_rival_car_ : nullptr,
                                      car_renderer, particles, dt, sw, sh);
    race_session.ClearEvents();
    track_renderer.SetGhost(GhostView{});

    std::string opp_lbl = race_session.HasOpponent() ? (active_rival_.name + " (" + active_rival_.title + ")") : (test_drive_ ? "TESTE DO CONCESSIONÁRIO" : "");
    hud_renderer.DrawRaceHud(race_session, race_car_,
                             opp_lbl, save.hud_style, save.settings.hud, in.using_gamepad, in.using_touch && !in.using_gamepad,
                             active_race_is_career_ && career_pink_slips_,
                             active_race_is_bracket_ ? BracketPrize(save) : active_race_is_challenge_ ? ChallengePrize(save) : race_event_ == RaceEvent::CUP ? cup_.prize : race_event_ == RaceEvent::ROLL ? roll_.prize : race_event_ == RaceEvent::STREET ? (street_bet_ > 0 ? street_bet_ : -1) : active_rival_.cash_bet, sw, sh);

    DrawGhostGap(race_session, sw);
    if (!race_paused_) {
        DrawCoach(race_session, in, dt, sw);
        DrawStagingHelp(race_session, in, sw);
    }

    if (in.using_touch && !race_paused_ && race_session.Phase() != RacePhase::FINISHED) {
        auto draw_touch_pad = [](Rectangle r, const char* lbl, bool held, Color accent) {
            Color bg = held ? Color{accent.r, accent.g, accent.b, 195} : Color{14, 18, 28, 150};
            Color brd = held ? RAYWHITE : Color{accent.r, accent.g, accent.b, 215};
            DrawRectangleRec(r, bg);
            DrawRectangleLinesEx(r, 2.0f, brd);
            int fs = (r.height < 45.0f) ? 14 : 16;
            int tw = MeasureText(lbl, fs);
            DrawText(lbl, static_cast<int>(r.x + (r.width - tw) * 0.5f),
                     static_cast<int>(r.y + (r.height - fs) * 0.5f), fs, RAYWHITE);
        };
        draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::SHIFT_DOWN, save.settings.touch), "CAIXA -", in.shift_down_pressed, Color{110, 155, 235, 255});
        if (race_session.Phase() == RacePhase::BURNOUT) {
            draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::STAGE, save.settings.touch), "ALINHAR", in.stage_pressed, Color{245, 190, 45, 255});
        }
        draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::BRAKE, save.settings.touch), "TRAVÃO", in.brake > 0.2f, Color{235, 65, 65, 255});
        draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::CLUTCH, save.settings.touch), "EMBRAIAGEM", in.clutch > 0.2f, Color{235, 165, 45, 255});

        draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::NITRO, save.settings.touch), "NITRO", in.nitro_held, Color{55, 205, 255, 255});
        draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::SHIFT_UP, save.settings.touch), "CAIXA +", in.shift_up_pressed, Color{95, 215, 130, 255});
        draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::THROTTLE, save.settings.touch), "ACELERADOR", in.throttle > 0.2f, Color{65, 235, 110, 255});

        draw_touch_pad(RaceTouchLayout::kHud, "HUD", false, Color{135, 150, 180, 255});
        draw_touch_pad(RaceTouchLayout::kPause, "PAUSA", false, Color{205, 135, 75, 255});
    }

    // Pause Modal
    if (race_paused_ && race_session.Phase() != RacePhase::FINISHED) {
        DrawRectangle(0, 0, sw, sh, Color{0, 0, 0, 150});
        Rectangle pm{sw * 0.5f - 210.0f, sh * 0.5f - 178.0f, 420.0f, 356.0f};
        DrawRectangleRec(pm, Color{16, 20, 30, 248});
        DrawTextCentered("CORRIDA EM PAUSA", pm.x + pm.width * 0.5f, pm.y + 20.0f, 23, pm.width - 40.0f, RAYWHITE);
        g_pad_menu.Begin(in, 3, 0);
        const float bx = pm.x + 40.0f;
        const float bw = pm.width - 80.0f;
        float by = pm.y + 62.0f;
        if (DrawInteractiveButton(Rectangle{bx, by, bw, 46.0f}, "Continuar corrida", false) || (in.cancel && !in.pause_pressed)) {
            race_paused_ = false;
        }
        by += 55.0f;
        if (!race_session.HasOpponent()) {
            if (DrawInteractiveButton(Rectangle{bx, by, bw, 46.0f}, "Recomeçar", false)) {
                RestartRun(db, save, race_session, particles);
                race_paused_ = false;
            }
            by += 55.0f;
        }
        const bool pick_hud = DrawInteractiveButton(Rectangle{bx, by, bw, 46.0f}, "Mudar o velocímetro", false, Color{58, 92, 165, 255});
        by += 55.0f;
        if (DrawInteractiveButton(Rectangle{bx, by, bw, 46.0f}, save.traction_help ? "Ajuda de tração: ligada" : "Ajuda de tração: desligada", save.traction_help, Color{58, 92, 165, 255})) {
            save.traction_help = !save.traction_help;
            race_session.SetTractionHelp(save.traction_help);
            save_mgr.Save(save);
            audio.TriggerUiClick();
        }
        by += 55.0f;
        const bool leave = DrawInteractiveButton(Rectangle{bx, by, bw, 46.0f},
                                                 active_race_is_career_ ? "Desistir e voltar (perdes a aposta)" : active_race_is_bracket_ ? "Desistir (perdes a inscrição)" : active_race_is_challenge_ ? "Desistir do desafio" : race_event_ == RaceEvent::CUP ? "Desistir do torneio" : race_event_ == RaceEvent::STREET ? "Desistir (pagas a aposta)" : race_event_ == RaceEvent::ROLL ? "Desistir da corrida" : (test_drive_ ? "Voltar ao concessionário" : "Voltar à garagem"),
                                                 false, Color{165, 45, 48, 255});
        g_pad_menu.End();
        if (pick_hud) {
            show_hud_picker_ = true;
            audio.TriggerUiClick();
        }
        if (leave) {
            if (active_race_is_bracket_) {
                save.bracket_round = 0;
                ++save.total_losses;
            }
            save_mgr.Save(save);
            if (active_race_is_career_ && !career_pink_slips_) {
                save.money = std::max<int64_t>(0, save.money - active_rival_.cash_bet);
                save_mgr.Save(save);
            } else if (active_race_is_career_ && career_pink_slips_) {
                ShowToast("Em Pink Slips tens de terminar a corrida!", Color{255, 90, 165, 255});
                return;
            } else if (race_event_ == RaceEvent::STREET && street_bet_ == 0) {
                ShowToast("Com o carro em jogo tens de ir até ao fim!", Color{255, 90, 165, 255});
                return;
            } else if (race_event_ != RaceEvent::NONE) {
                AbandonEvent(save, save_mgr);
            }
            race_paused_ = false;
            screen_ = active_race_is_career_ || active_race_is_bracket_ ? AppScreen::GARAGE_HUB : ScreenAfterRace(save);
        }
    }

    // Post-Race Full Telemetry Time Slip Modal!
    if (race_session.Phase() == RacePhase::FINISHED) {
        if (!reward_summary_.settled) {
            SettleRaceOutcome(db, save, save_mgr, race_session);
            BuildRunGraph(race_session);
            photo_margin_ = PhotoFinishMargin(race_session);
            CountRun(db, save, race_session);
        }

        DrawRectangle(0, 0, sw, sh, Color{4, 8, 16, 175});
        Rectangle slip{sw * 0.5f - 340.0f, 50.0f, 680.0f, 628.0f};
        DrawRectangleRec(slip, Color{14, 18, 28, 248});
        Color border_c = reward_summary_.player_won ? Color{65, 240, 120, 255} : Color{245, 65, 65, 255};
        DrawRectangleLinesEx(slip, 2.5f, border_c);

        DrawTextFit(reward_summary_.headline, slip.x + 28.0f, slip.y + 22.0f, 22, slip.width - 236.0f, border_c);

        if (!recorder_.Empty() && (DrawInteractiveButton(Rectangle{slip.x + slip.width - 194.0f, slip.y + 14.0f, 172.0f, 40.0f}, in.using_gamepad ? "[Y] Repetição" : "Repetição", false, Color{58, 92, 165, 255}) || in.y_pressed)) {
            audio.TriggerUiClick();
            OpenReplay(race_session, particles);
            return;
        }

        const TelemetryData& pt = race_session.Player().telemetry;
        const TelemetryData& ot = race_session.Opponent().telemetry;

        int ty = static_cast<int>(slip.y + 68);
        const bool pad = in.using_gamepad;
        if (DrawInteractiveButton(Rectangle{slip.x + 26.0f, slip.y + 62.0f, 130.0f, 30.0f}, pad ? "[L] Folha" : "Folha", slip_page_ == 0, tile::kSteel) || in.tab_prev) slip_page_ = 0;
        if (DrawInteractiveButton(Rectangle{slip.x + 162.0f, slip.y + 62.0f, 130.0f, 30.0f}, pad ? "[R] Gráfico" : "Gráfico", slip_page_ == 1, tile::kSteel) || in.tab_next) slip_page_ = 1;
        const bool times = slip_page_ == 0;
        if (!times) DrawRunGraph(Rectangle{slip.x + 26.0f, slip.y + 104.0f, slip.width - 52.0f, 420.0f}, race_session);
        if (times && race_session.HasOpponent()) {
            DrawText("TU", static_cast<int>(slip.x + 315), ty, 17, Color{95, 245, 135, 255});
            DrawText("RIVAL", static_cast<int>(slip.x + 495), ty, 17, Color{255, 105, 105, 255});
        }
        ty += 34;

        auto slip_row = [&](const char* metric, const std::string& p_val, const std::string& o_val) {
            if (!times) return;
            DrawLine(static_cast<int>(slip.x + 26), ty - 6, static_cast<int>(slip.x + slip.width - 26), ty - 6, Color{36, 44, 60, 255});
            DrawText(metric, static_cast<int>(slip.x + 28), ty, 16, Color{205, 216, 235, 255});
            DrawText(p_val.c_str(), static_cast<int>(slip.x + 310), ty, 16, RAYWHITE);
            if (race_session.HasOpponent()) {
                DrawText(o_val.c_str(), static_cast<int>(slip.x + 490), ty, 16, Color{215, 195, 195, 255});
            }
            ty += 30;
        };

        auto fmt_t = [](float v) -> std::string { return v != 0.0f ? std::string(TextFormat("%.3f s", v)) : "--"; };
        auto fmt_ts = [](float t, float s) -> std::string {
            return t > 0.0f ? std::string(TextFormat("%.3f s @ %.1f km/h", t, s)) : "--";
        };

        slip_row("Tempo de Reação (RT)",
                 pt.false_start_red_light ? TextFormat("%.3f s (RED!)", pt.reaction_time_sec) : fmt_t(pt.reaction_time_sec),
                 fmt_t(ot.reaction_time_sec));
        slip_row("60 Pés (18.3m)", fmt_t(pt.time_60ft_sec), fmt_t(ot.time_60ft_sec));
        slip_row("330 Pés (100m)", fmt_t(pt.time_330ft_sec), fmt_t(ot.time_330ft_sec));
        slip_row("1/8 Milha (201m)", fmt_ts(pt.time_eighth_sec, pt.speed_eighth_kmh), fmt_ts(ot.time_eighth_sec, ot.speed_eighth_kmh));
        slip_row("1/4 Milha (402m)", fmt_ts(pt.time_quarter_sec, pt.speed_quarter_kmh), fmt_ts(ot.time_quarter_sec, ot.speed_quarter_kmh));
        if (race_session.TargetDistanceM() > kQuarterMileM + 50.0f) {
            slip_row("1/2 Milha (804m)", fmt_ts(pt.time_half_sec, pt.speed_half_kmh), fmt_ts(ot.time_half_sec, ot.speed_half_kmh));
        }
        if (race_session.TargetDistanceM() > kHalfMileM + 50.0f) {
            slip_row("1 Milha (1609m)", fmt_ts(pt.time_mile_sec, pt.speed_mile_kmh), fmt_ts(ot.time_mile_sec, ot.speed_mile_kmh));
        }
        slip_row("Tempo Total (RT + ET)", fmt_ts(pt.finish_time_sec, pt.finish_speed_kmh), fmt_ts(ot.finish_time_sec, ot.finish_speed_kmh));
        if (race_session.Rules().Handicap()) {
            slip_row("Tempo dito", TextFormat("%.2f s%s", race_session.Rules().player_dial_sec, race_session.PlayerBrokeOut() ? "  (passaste)" : ""),
                     TextFormat("%.2f s%s", race_session.Rules().opponent_dial_sec, race_session.OpponentBrokeOut() ? "  (passou)" : ""));
        }
        if (race_session.HasOpponent() && race_session.Player().finished && race_session.Opponent().finished && !race_session.Rules().Handicap()) {
            const float apart = ot.finish_time_sec - pt.finish_time_sec;
            slip_row("Diferença na meta", TextFormat("%+.3f s  (%.1f m)", apart, std::abs(apart) * std::max(pt.finish_speed_kmh, ot.finish_speed_kmh) / 3.6f), photo_margin_ >= 0.0f ? "PHOTO-FINISH" : "");
        }
        slip_row("Vel. Ponta / Força G", TextFormat("%.1f km/h  (%.2f G)", pt.peak_speed_kmh, pt.peak_accel_g),
                 TextFormat("%.1f km/h", ot.peak_speed_kmh));

        if (!times) ty = static_cast<int>(slip.y + slip.height - 102.0f);
        if (!reward_summary_.note.empty()) DrawTextFit(reward_summary_.note, slip.x + 28.0f, static_cast<float>(ty) + 6.0f, 18, slip.width - 56.0f, border_c);
        if (ghost_beaten_ && ghost_gap_ < 0.0f) DrawText(TextFormat("Bateste o teu fantasma por %.3f s. O novo é este.", -ghost_gap_), static_cast<int>(slip.x + 28), ty + 6, 18, Color{96, 236, 136, 255});
        else if (ghost_beaten_) DrawText("Fica guardado como o teu fantasma, para correres contra ele.", static_cast<int>(slip.x + 28), ty + 6, 18, Color{160, 206, 255, 255});
        else if (ghost_gap_ > 0.0f) DrawText(TextFormat("O teu fantasma foi %.3f s mais rápido.", ghost_gap_), static_cast<int>(slip.x + 28), ty + 6, 18, Color{255, 170, 110, 255});
        if (active_race_is_challenge_ && reward_summary_.cash_delta > 0) DrawText(TextFormat("PRÉMIO: %s", FormatMoney(reward_summary_.cash_delta).c_str()), static_cast<int>(slip.x + 28), ty + 6, 18, border_c);
        if (active_race_is_challenge_) {
            const bool again = challenge_.daily || !reward_summary_.player_won;
            const char* const label = again ? (in.using_gamepad ? "[X] Repetir" : "Repetir") : (in.using_gamepad ? "[X] Outro desafio" : "Outro desafio");
            if (DrawInteractiveButton(Rectangle{slip.x + 30.0f, slip.y + slip.height - 64.0f, 300.0f, 48.0f}, label, false, Color{38, 138, 225, 255}) || in.x_pressed) {
                audio.TriggerUiClick();
                if (!again) {
                    OpenChallenge(db, false);
                    return;
                }
                const OwnedCar mine = race_car_;
                const RivalDef same = active_rival_;
                RaceRules rules;
                rules.conditions = challenge_.conditions;
                rules.challenge = true;
                rules.traction_help = save.traction_help;
                StartRun(db, save, race_session, particles, mine, &same, race_session.TargetDistanceM(), true, rules);
                test_drive_ = active_race_is_career_ = false;
                active_race_is_challenge_ = true;
                return;
            }
        }
        if (active_race_is_bracket_) {
            DrawText(reward_summary_.player_won ? TextFormat("PRÉMIO: %s   (vitórias seguidas: %d)", FormatMoney(reward_summary_.cash_delta).c_str(), save.bracket_round) : "Ficas sem a inscrição e voltas à primeira ronda.",
                     static_cast<int>(slip.x + 28), ty + 6, 17, border_c);
        }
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

        const Rectangle tip{slip.x + 22.0f, slip.y + slip.height - 134.0f, slip.width - 44.0f, 58.0f};
        if (times && race_session.HasOpponent() && !test_drive_ && !save.workshop.empty()) {
            const WorkshopCar& w = *std::min_element(save.workshop.begin(), save.workshop.end(), [](const WorkshopCar& a, const WorkshopCar& b) { return a.races_left < b.races_left; });
            const CarDef* wreck = db.FindCar(w.car.car_id);
            const std::string name = wreck != nullptr ? wreck->name : std::string("carro");
            DrawTextFit(w.races_left == 0 ? "Oficina: o " + name + " está pronto!" : "Oficina: o " + name + (w.races_left == 1 ? " fica pronto na próxima corrida" : TextFormat(" fica pronto daqui a %d corridas", w.races_left)),
                        tip.x + 6.0f, tip.y - 30.0f, 17, tip.width - 12.0f, w.races_left == 0 ? Color{104, 240, 140, 255} : Color{250, 208, 84, 255});
        }
        if (times) DrawRectangleRec(tip, Color{24, 34, 52, 250});
        if (times) DrawTextWrapped("Dica: " + AdviseRun(race_session), Rectangle{tip.x + 14.0f, tip.y + 8.0f, tip.width - 28.0f, tip.height - 12.0f}, 16, Color{255, 220, 120, 255});

        const float by = slip.y + slip.height - 64.0f;
        if (!race_session.HasOpponent()) {
            if (DrawInteractiveButton(Rectangle{slip.x + 30.0f, by, 300.0f, 48.0f}, in.using_gamepad ? "[X] Repetir" : "Repetir", false, Color{38, 138, 225, 255}) ||
                in.x_pressed || IsKeyPressed(KEY_R)) {
                RestartRun(db, save, race_session, particles);
                return;
            }
        }
        // After losing, straight back to the line against the same rival
        const bool rematch = active_race_is_career_ && !reward_summary_.player_won && !reward_summary_.pink_slips && (save.money >= active_rival_.cash_bet || career_tier_idx_ == 0);
        if (rematch && (DrawInteractiveButton(Rectangle{slip.x + 30.0f, by, 300.0f, 48.0f}, in.using_gamepad ? "[X] Tentar outra vez" : "Tentar outra vez", false, Color{38, 138, 225, 255}) || in.x_pressed)) {
            const RivalDef same = active_rival_;
            const OwnedCar mine = race_car_;
            RaceRules rules;
            rules.conditions = db.RollConditions(DayOf(save, same.id));
            rules.traction_help = save.traction_help;
            audio.TriggerUiClick();
            StartRun(db, save, race_session, particles, mine, &same, race_session.TargetDistanceM(), false, rules);
            return;
        }
        const std::string back = std::string(in.using_gamepad ? "[A] " : "") +
                                 (test_drive_ ? "Voltar ao concessionário" : (active_race_is_career_ ? (reward_summary_.player_won ? "Próximo rival" : "Voltar aos rivais") : active_race_is_bracket_ ? "Voltar às inscrições" : active_race_is_challenge_ ? "Voltar aos desafios" : race_event_ == RaceEvent::CUP ? "Voltar ao quadro" : race_event_ != RaceEvent::NONE ? "Continuar" : "Voltar à garagem"));
        if (DrawInteractiveButton(Rectangle{slip.x + 350.0f, by, 300.0f, 48.0f}, back.c_str(), true, Color{42, 175, 92, 255}) || in.confirm || in.cancel) {
            audio.TriggerUiClick();
            screen_ = ScreenAfterRace(save);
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

    audio.SetParams(SynthControlParams{});  // silence, unless the screen below has an engine running

    LoadGhosts(db, save_mgr);
    switch (screen_) {
        case AppScreen::STARTER_SELECT:
            HandleStarterSelect(db, save, save_mgr, input, audio, car_renderer, track_renderer, screen_w, screen_h);
            break;
        case AppScreen::GARAGE_HUB:
            g_pointer_blocked = offer_guided_;
            HandleGarageHub(db, save, save_mgr, offer_guided_ ? input.WithoutMenu() : input, audio, car_renderer, track_renderer, dyno_sim, hud_renderer, dt, screen_w, screen_h, out_quit_requested);
            g_pointer_blocked = false;
            if (offer_guided_) DrawGuidedOffer(db, save, race_session, particles, input, audio, screen_w, screen_h);
            break;
        case AppScreen::MY_CARS:
            HandleMyCars(db, save, save_mgr, input, audio, car_renderer, track_renderer, screen_w, screen_h);
            break;
        case AppScreen::UPGRADES_HUB:
            HandleUpgradesHub(db, save, save_mgr, input, audio, car_renderer, track_renderer, dyno_sim, dt, screen_w, screen_h, out_quit_requested);
            break;
        case AppScreen::CHALLENGE_SETUP:
            HandleChallenge(db, save, input, audio, car_renderer, track_renderer, race_session, particles, screen_w, screen_h);
            break;
        case AppScreen::DEALERSHIP:
            HandleDealership(db, save, save_mgr, input, audio, car_renderer, track_renderer, race_session, particles, dt, screen_w, screen_h);
            break;
        case AppScreen::MECH_UPGRADES:
            HandleMechUpgrades(db, save, save_mgr, input, audio, car_renderer, track_renderer, dt, screen_w, screen_h);
            break;
        case AppScreen::VISUAL_SHOP:
            HandleVisualShop(db, save, save_mgr, input, audio, car_renderer, track_renderer, dt, screen_w, screen_h);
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
        case AppScreen::HELP:
            HandleHelp(db, save, input, audio, track_renderer, screen_w, screen_h);
            break;
        case AppScreen::CUP:
            HandleCup(db, save, save_mgr, input, audio, car_renderer, track_renderer, race_session, particles, screen_w, screen_h);
            break;
        case AppScreen::STREET:
            HandleStreet(db, save, input, audio, car_renderer, track_renderer, race_session, particles, screen_w, screen_h);
            break;
        case AppScreen::ROLL:
            HandleRoll(db, save, input, audio, car_renderer, track_renderer, race_session, particles, screen_w, screen_h);
            break;
        case AppScreen::USED_CARS:
            HandleUsedCars(db, save, save_mgr, input, audio, car_renderer, track_renderer, dt, screen_w, screen_h);
            break;
        case AppScreen::RECORDS:
            HandleRecords(db, save, save_mgr, input, audio, track_renderer, screen_w, screen_h);
            break;
        case AppScreen::PHOTO:
            HandlePhoto(db, save, save_mgr, input, audio, car_renderer, track_renderer, particles, dt, screen_w, screen_h);
            break;
        case AppScreen::SETTINGS:
            HandleSettings(db, save, save_mgr, input, audio, track_renderer, dt, screen_w, screen_h);
            break;
        case AppScreen::VERSUS:
            HandleVersus(db, save, save_mgr, input, audio, car_renderer, track_renderer, race_session, particles, screen_w, screen_h);
            break;
        case AppScreen::RACE_ACTIVE:
            HandleActiveRace(db, save, save_mgr, input, audio, car_renderer, track_renderer, particles, hud_renderer, race_session, dt, screen_w, screen_h);
            break;
    }

    // Music between races, quieter while somebody revs an engine
    const bool racing = screen_ == AppScreen::RACE_ACTIVE;
    const bool quiet = screen_ == AppScreen::DYNO_ROOM || input.throttle > 0.1f;
    audio.SetMusic(save.settings.music && !racing ? (quiet ? 0.12f : 0.50f) : 0.0f);
    for (int i = 0; i < 2; ++i) {
        Haptics::Of(i).SetEnabled(save.settings.vibration);
        Haptics::Of(i).Update(dt);
    }

    DrawCurtain(dt, screen_w, screen_h);
    if (!racing || reward_summary_.settled) {
        if (screen_ != AppScreen::RACE_ACTIVE) DeliverRepairs(db, save, save_mgr);
        CheckTrophies(db, save, save_mgr);
        DrawTrophyBanner(dt, screen_w);
    }

    if (toast_timer_ > 0.0f && !toast_text_.empty()) {
        int tw = MeasureText(toast_text_.c_str(), 17);
        Rectangle tr{screen_w * 0.5f - (tw + 36) * 0.5f, screen_ == AppScreen::RACE_ACTIVE ? 70.0f : (banner_sec_ > 0.0f ? 64.0f : 9.0f), static_cast<float>(tw + 36), 36.0f};
        DrawRectangleRec(tr, Color{10, 14, 22, 240});
        DrawRectangleLinesEx(tr, 2.0f, toast_color_);
        DrawText(toast_text_.c_str(), static_cast<int>(tr.x + 18), static_cast<int>(tr.y + 10), 17, toast_color_);
    }
}

}  // namespace drag
