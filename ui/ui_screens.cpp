#include "ui_screens.h"
#include "../core/haptics.h"
#include "../core/localization.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "../physics/auto_tune.h"
#include "ui_widgets.h"
#include "mech_illustrations.h"
#include "../audio/engine_state.h"
#include "../core/ota_updater.h"
#include "../core/video.h"
#include "../render/fx_textures.h"
#include "../render/icon_art.h"
#include "../render/vinyl_art.h"
#include "../render/wheel_art.h"
#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace drag {

namespace {
constexpr float kSkipAfterSec = 0.7f;   // from the finish line until the rest of the other car's run can be skipped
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
    const float title_end = DrawPageTitle(title);
    int info_x = std::max(276, static_cast<int>(title_end) + 8);

    const std::string money_txt = sim_on_ ? std::string("SIMULAÇÃO") : FormatMoney(save.money);
    const float money_w = std::max(138.0f, look::DisplayTextWidth(money_txt, 24) + 42.0f);
    const Rectangle money_blade{static_cast<float>(sw) - money_w - 22.0f, 9.0f, money_w, 38.0f};
    const bool show_back = screen_ != AppScreen::GARAGE_HUB && screen_ != AppScreen::RACE_ACTIVE && !save.garage.empty();
    const float back_w = 112.0f;
    const float right_limit = show_back ? (money_blade.x - back_w - 22.0f) : (money_blade.x - 18.0f);

    // Clean Concept B inline car strip
    const OwnedCar* active = nullptr;
    for (const auto& c : save.garage) {
        if (c.uid == save.active_car_uid) { active = &c; break; }
    }
    if (active == nullptr && !save.garage.empty()) active = &save.garage.front();

    if (active != nullptr && right_limit - static_cast<float>(info_x) > 190.0f) {
        const CarDef* cdef = db.FindCar(active->car_id);
        const EngineDef* edef = db.FindEngine(active->engine_id);
        ComputedCarStats st = db.ComputeCarStats(*active);
        char car_info[160];
        std::snprintf(car_info, sizeof(car_info), "%s  //  %s (%s)  //  %.0f CV  //  %.0f Nm",
                      cdef ? cdef->name.c_str() : "Carro",
                      cdef ? active->Drive(*cdef).c_str() : "RWD",
                      edef ? edef->code.c_str() : "ENG",
                      st.peak_hp, st.peak_torque_nm);
        const float bw = DrawClassBadge(IndexOf(db, *active), static_cast<float>(info_x), 15.0f, 25.0f);
        DrawTextFit(car_info, static_cast<float>(info_x) + bw + 14.0f, 20.0f, 14, right_limit - static_cast<float>(info_x) - bw - 18.0f, Color{216, 220, 230, 255});
    } else if (active == nullptr) {
        DrawText("GARAGEM VAZIA - COMPRA UM CARRO NO CONCESSIONÁRIO!", info_x, 19, 15, look::kCrimson);
    }

    // Concept B skewed stark-white money blade with pitch-black inverted text
    look::SkewBlade(money_blade, 12.0f, sim_on_ ? look::kIce : RAYWHITE, BLANK, 0.0f, Color{0, 0, 0, 140});
    look::DisplayCentered(money_txt, money_blade.x + money_blade.width * 0.5f, money_blade.y + 6.0f, 24, money_blade.width - 20.0f, look::kInk, false);

    if (show_back) {
        const char* back_lbl = using_gamepad ? "[B] VOLTAR" : "< VOLTAR";
        if (DrawInteractiveButton(Rectangle{money_blade.x - back_w - 14.0f, 11.0f, back_w, 34.0f}, back_lbl, false, look::kCrimson)) {
            if (screen_ == AppScreen::DEALERSHIP || screen_ == AppScreen::MECH_UPGRADES || screen_ == AppScreen::VISUAL_SHOP || screen_ == AppScreen::TUNING_MENU || screen_ == AppScreen::MY_CARS) header_back_clicked_ = true;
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
    look::Text("[L] [R] mudar de página", panel.x + 340.0f, panel.y + 18.0f, 15, Color{150, 164, 190, 255});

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

void UiScreens::DrawSpoilerPicker(const GameDatabase& db, OwnedCar& car, const OwnedCar& saved, const InputState& in, EngineAudioSynth& audio, Rectangle panel) {
    if (aero_mask_mode_) {
        DrawAeroMaskEditor(db, car, 3, "AILERON", in, audio, panel);
        return;
    }
    const CarDef* cdef = db.FindCar(car.car_id);
    if (cdef == nullptr) {
        show_spoiler_picker_ = false;
        return;
    }
    const std::string group = SpoilerGroupFor(cdef->visual.archetype);
    const auto git = db.Spoilers().groups.find(group);
    if (git == db.Spoilers().groups.end() || git->second.empty()) {
        show_spoiler_picker_ = false;
        return;
    }
    const auto& items = git->second;
    const int n = static_cast<int>(items.size());
    constexpr int kCols = 5;
    const float px = panel.x + 12.0f;
    const float pw = panel.width - 24.0f;

    // Header + quick OEM / Wing Delete / Reset Fitment buttons
    const char* group_lbl = group == "hatch" ? "HATCH / WAGON" : (group == "muscle" ? "MUSCLE / PICK-UP" : (group == "supercar" ? "SUPERCAR / 911" : "COUPÉ / SEDAN"));
    look::DisplayText(TextFormat("AILERONS // %s", group_lbl), px, panel.y + 8.0f, 20, look::kVolt, false);
    if (DrawInteractiveButton(Rectangle{panel.x + panel.width - 284.0f, panel.y + 6.0f, 82.0f, 28.0f}, in.using_gamepad ? "[L] OEM" : "OEM", car.spoiler_style == 0) || in.tab_prev) {
        car.spoiler_style = 0;
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{panel.x + panel.width - 196.0f, panel.y + 6.0f, 92.0f, 28.0f}, in.using_gamepad ? "[ZL] S/ ASA" : "SEM ASA", car.spoiler_style == 1) || in.subtab_prev) {
        car.spoiler_style = 1;
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{panel.x + panel.width - 98.0f, panel.y + 6.0f, 86.0f, 28.0f}, in.using_gamepad ? "[ZR] REPOR" : "REPOR", false, look::kCrimson) || in.subtab_next) {
        car.spoiler_dx = 0.0f;
        car.spoiler_dy = 0.0f;
        car.spoiler_scale = 1.0f;
        car.spoiler_rot = 0.0f;
        audio.TriggerUiClick();
    }

    // Navigation: grid (spoiler_fit_row_ == -1) or fitment sliders (0..3)
    const float dt_fit = std::min(0.05f, GetFrameTime());
    const int before_c = spoiler_cursor_;
    if (spoiler_fit_row_ < 0) {
        if (in.nav_left) spoiler_cursor_ = std::max(0, spoiler_cursor_ - 1);
        if (in.nav_right) spoiler_cursor_ = std::min(n - 1, spoiler_cursor_ + 1);
        if (in.nav_up && spoiler_cursor_ >= kCols) spoiler_cursor_ -= kCols;
        if (in.nav_down) {
            if (spoiler_cursor_ + kCols < n) spoiler_cursor_ += kCols;
            else if (car.spoiler_style >= 2) spoiler_fit_row_ = 0;
        }
        if (spoiler_cursor_ != before_c) {
            car.spoiler_style = items[static_cast<size_t>(spoiler_cursor_)].style;
            audio.TriggerUiClick();
        }
    } else {
        if (in.nav_up) {
            --spoiler_fit_row_;
            audio.TriggerUiClick();
        } else if (in.nav_down && spoiler_fit_row_ < 3) {
            ++spoiler_fit_row_;
            audio.TriggerUiClick();
        }
        // Smooth continuous adjustment via left stick OR precise steps via D-pad
        const float lsx = in.left_stick.x;
        float delta = 0.0f;
        if (std::abs(lsx) > 0.02f) {
            delta = (lsx * std::abs(lsx) * 0.55f + lsx * 0.20f) * dt_fit;
        } else if (in.nav_right || in.nav_left) {
            delta = in.nav_right ? 0.01f : -0.01f;
        }
        if (delta != 0.0f) {
            if (spoiler_fit_row_ == 0) car.spoiler_dx = std::clamp(car.spoiler_dx + delta * 4.60f, -1.80f, 2.80f);
            else if (spoiler_fit_row_ == 1) car.spoiler_dy = std::clamp(car.spoiler_dy + delta * 1.60f, -0.80f, 0.80f);
            else if (spoiler_fit_row_ == 2) car.spoiler_scale = std::clamp(car.spoiler_scale + delta * 2.05f, 0.35f, 2.40f);
            else if (spoiler_fit_row_ == 3) car.spoiler_rot = std::clamp(car.spoiler_rot + delta * 120.0f, -60.0f, 60.0f);
        }
    }
    // Right stick moves spoiler X/Y smoothly in real time on the car at any time
    if (car.spoiler_style >= 2 && (std::abs(in.right_stick.x) > 0.02f || std::abs(in.right_stick.y) > 0.02f)) {
        const float rx = in.right_stick.x;
        const float ry = -in.right_stick.y;
        car.spoiler_dx = std::clamp(car.spoiler_dx + (rx * std::abs(rx) * 1.30f + rx * 0.35f) * dt_fit, -1.80f, 2.80f);
        car.spoiler_dy = std::clamp(car.spoiler_dy + (ry * std::abs(ry) * 0.85f + ry * 0.25f) * dt_fit, -0.80f, 0.80f);
    }

    // 5 x 4 Visual Spoiler Gallery (20 thumbnails!)
    const float gy = panel.y + 40.0f;
    const float gap = 5.0f;
    const float cw = (pw - gap * (kCols - 1)) / static_cast<float>(kCols);
    const float ch = 56.0f;
    const Vector2 mp = GetMousePosition();
    const bool tap = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    for (int i = 0; i < n; ++i) {
        const SpoilerItem& si = items[static_cast<size_t>(i)];
        const Rectangle box{px + static_cast<float>(i % kCols) * (cw + gap), gy + static_cast<float>(i / kCols) * (ch + gap), cw, ch};
        const bool active = (car.spoiler_style == si.style);
        const bool foc = (spoiler_fit_row_ < 0 && spoiler_cursor_ == i);
        const bool owned = saved.unlocked_items.count("spoiler_" + std::to_string(si.style)) > 0;
        DrawRectangleRec(box, active ? Color{88, 102, 124, 248} : Color{58, 65, 78, 244});
        DrawRectangleLinesEx(box, (active || foc) ? 1.8f : 1.0f, foc ? look::kVolt : (active ? look::kIce : Color{255, 255, 255, 42}));
        DrawSpoilerThumb(group, si.style, Rectangle{box.x + 4.0f, box.y + 3.0f, box.width - 8.0f, box.height - 6.0f});
        if (owned) DrawOwnedTick(Vector2{box.x + 11.0f, box.y + 11.0f});
        if (tap && CheckCollisionPointRec(mp, box)) {
            spoiler_cursor_ = i;
            spoiler_fit_row_ = -1;
            car.spoiler_style = si.style;
            audio.TriggerUiClick();
        }
    }

    // Selected spoiler name & price readout
    const float info_y = gy + 4.0f * (ch + gap) + 4.0f;
    std::string sp_name = car.spoiler_style == 0 ? "Stock / Original" : (car.spoiler_style == 1 ? "Wing Delete (Sem Asa)" : "");
    std::string sp_price = "Grátis";
    if (car.spoiler_style >= 2) {
        if (const SpoilerItem* cur = db.FindSpoilerFor(*cdef, car.spoiler_style)) {
            sp_name = cur->name;
            const bool owned = saved.unlocked_items.count("spoiler_" + std::to_string(cur->style)) > 0;
            sp_price = owned ? "Já é teu" : FormatMoney(cur->price);
        }
    }
    DrawTextFit(sp_name, px, info_y, 17, pw - 115.0f, RAYWHITE);
    DrawText(sp_price.c_str(), static_cast<int>(px + pw - MeasureText(sp_price.c_str(), 16)), static_cast<int>(info_y + 1.0f), 16, look::kVolt);

    // 4 Live Fitment Sliders (Frente/Trás, Baixo/Alto, Tamanho, Inclinação)
    const float sy = info_y + 26.0f;
    if (car.spoiler_style >= 2) {
        float out_n = 0.0f;
        float n_dx = (car.spoiler_dx + 1.80f) / 4.60f;
        if (DrawSliderRow(Rectangle{px, sy, pw, 36.0f}, "Frente / Trás", TextFormat("%+.0f cm", car.spoiler_dx * 100.0f), n_dx, spoiler_fit_row_ == 0, out_n)) {
            car.spoiler_dx = -1.80f + out_n * 4.60f;
            spoiler_fit_row_ = 0;
        }
        float n_dy = (car.spoiler_dy + 0.80f) / 1.60f;
        if (DrawSliderRow(Rectangle{px, sy + 40.0f, pw, 36.0f}, "Baixo / Alto", TextFormat("%+.0f cm", car.spoiler_dy * 100.0f), n_dy, spoiler_fit_row_ == 1, out_n)) {
            car.spoiler_dy = -0.80f + out_n * 1.60f;
            spoiler_fit_row_ = 1;
        }
        float n_sc = (car.spoiler_scale - 0.35f) / 2.05f;
        if (DrawSliderRow(Rectangle{px, sy + 80.0f, pw, 36.0f}, "Tamanho", TextFormat("%.0f%%", car.spoiler_scale * 100.0f), n_sc, spoiler_fit_row_ == 2, out_n)) {
            car.spoiler_scale = 0.35f + out_n * 2.05f;
            spoiler_fit_row_ = 2;
        }
        float n_rot = (car.spoiler_rot + 60.0f) / 120.0f;
        if (DrawSliderRow(Rectangle{px, sy + 120.0f, pw, 36.0f}, "Inclinação", TextFormat("%+.0f°", car.spoiler_rot), n_rot, spoiler_fit_row_ == 3, out_n)) {
            car.spoiler_rot = -60.0f + out_n * 120.0f;
            spoiler_fit_row_ = 3;
        }
    } else {
        DrawTextFit("Escolhe um dos 20 ailerons acima para ajustar posição, altura, tamanho e inclinação!", px, sy + 52.0f, 15, pw, look::kSoft);
    }

    if (car.spoiler_style >= 2 && HasVinylAtlas()) {
        static constexpr const char* kAeroPaintShort[8] = {
            "ORIG", "CARRO", "PRETO", "BRANCO", "OURO", "VERM.", "LIMA", "AZUL"
        };
        car.spoiler_paint = std::clamp(car.spoiler_paint, 0, 7);
        int mcnt = 0;
        for (const AeroMaskLayer& m : car.aero_masks) if (m.target == 3) ++mcnt;
        const bool behind = (car.aero_behind_mask & (1 << 3)) != 0;
        const float cw_btn = in.using_gamepad ? 150.0f : 114.0f;
        const float dw_btn = in.using_gamepad ? 118.0f : 98.0f;
        const float mw = 132.0f;
        if (DrawInteractiveButton(Rectangle{px, panel.y + panel.height - 46.0f, cw_btn, 38.0f},
                                  TextFormat(in.using_gamepad ? "[X] COR:%s" : "COR:%s", kAeroPaintShort[car.spoiler_paint]), car.spoiler_paint > 0, Color{102, 74, 168, 255}) || in.x_pressed) {
            car.spoiler_paint = (car.spoiler_paint + 1) % 8;
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{px + cw_btn + 6.0f, panel.y + panel.height - 46.0f, dw_btn, 38.0f},
                                  TextFormat(in.using_gamepad ? "[Y] %s" : "%s", behind ? "ATRÁS" : "FRENTE"), behind, Color{206, 118, 28, 255}) || in.y_pressed) {
            car.aero_behind_mask ^= (1 << 3);
            audio.TriggerUiClick();
        }
        const std::string mlbl = std::string(in.using_gamepad ? "[R] " : "") + (mcnt > 0 ? TextFormat("MÁSC.(%d)", mcnt) : "MÁSCARA");
        if (DrawInteractiveButton(Rectangle{px + cw_btn + dw_btn + 12.0f, panel.y + panel.height - 46.0f, mw, 38.0f}, mlbl.c_str(), false, look::kIce) || in.tab_next) {
            aero_mask_mode_ = true;
            aero_mask_idx_ = 0;
            aero_mask_row_ = 0;
            audio.TriggerUiClick();
        }
        const float ok_x = px + cw_btn + dw_btn + mw + 18.0f;
        const bool in_grid = (spoiler_fit_row_ < 0);
        const char* ok_lbl = in.using_gamepad ? (in_grid ? "[A] AJUST." : "OK [A]") : "CONCLUIR";
        const bool ok_clicked = DrawInteractiveButton(Rectangle{ok_x, panel.y + panel.height - 46.0f, px + pw - ok_x, 38.0f}, ok_lbl, true, look::kVolt);
        if (ok_clicked || in.confirm) {
            if (in.confirm && in_grid && !ok_clicked) {
                spoiler_fit_row_ = 0;
            } else {
                show_spoiler_picker_ = false;
                spoiler_fit_row_ = -1;
                aero_mask_mode_ = false;
            }
            audio.TriggerUiClick();
        }
    } else {
        const bool ok_clicked = DrawInteractiveButton(Rectangle{px, panel.y + panel.height - 46.0f, pw, 38.0f}, in.using_gamepad ? "CONCLUIR AILERON [A]" : "CONCLUIR AILERON", true, look::kVolt);
        if (ok_clicked || in.confirm) {
            if (in.confirm && !ok_clicked && spoiler_fit_row_ < 0 && n > 0) {
                car.spoiler_style = items[static_cast<size_t>(std::clamp(spoiler_cursor_, 0, n - 1))].style;
                spoiler_fit_row_ = 0;
            } else {
                show_spoiler_picker_ = false;
                spoiler_fit_row_ = -1;
                aero_mask_mode_ = false;
            }
            audio.TriggerUiClick();
        }
    }
}

void UiScreens::DrawAeroMaskEditor(const GameDatabase& db, OwnedCar& car, int target, const char* title, const InputState& in, EngineAudioSynth& audio, Rectangle panel) {
    const float px = panel.x + 12.0f;
    const float pw = panel.width - 24.0f;
    std::vector<size_t> indices;
    for (size_t i = 0; i < car.aero_masks.size(); ++i) {
        if (car.aero_masks[i].target == target) indices.push_back(i);
    }

    look::DisplayText(TextFormat("MÁSCARA // %s", title), px, panel.y + 8.0f, 19, look::kIce, false);
    if (DrawInteractiveButton(Rectangle{panel.x + panel.width - 134.0f, panel.y + 6.0f, 122.0f, 28.0f}, in.using_gamepad ? "[A] VOLTAR" : "« VOLTAR", false, look::kVolt) || in.confirm) {
        aero_mask_mode_ = false;
        audio.TriggerUiClick();
        return;
    }

    // Add / Delete layer controls
    const bool can_add = static_cast<int>(indices.size()) < AeroMaskLayer::kMaxMasks;
    const float btn_y = panel.y + 42.0f;
    if ((DrawInteractiveButton(Rectangle{px, btn_y, 210.0f, 32.0f}, can_add ? (in.using_gamepad ? "[X] NOVA MÁSCARA" : "+ NOVA MÁSCARA") : "MÁXIMO (8)", false, can_add ? look::kVolt : Color{56, 62, 74, 255}) || in.x_pressed) && can_add) {
        AeroMaskLayer m;
        m.target = target;
        m.shape = db.Vinyls().shapes.empty() ? std::string("rect") : db.Vinyls().shapes.front().id;
        if (target == 0) { m.pos_x = 0.94f; m.pos_y = 0.20f; }
        else if (target == 1) { m.pos_x = 0.05f; m.pos_y = 0.20f; }
        else if (target == 2) { m.pos_x = 0.50f; m.pos_y = 0.16f; }
        else if (target == 3) { m.pos_x = 0.12f; m.pos_y = 0.72f; }
        else {
            const int exs = car.exhaust_visual_style;
            if (exs == 27) { m.pos_x = 0.76f; m.pos_y = 0.58f; }
            else if (exs == 28 || exs == 29) { m.pos_x = 0.72f; m.pos_y = 0.30f; }
            else if (exs >= 30 && exs <= 39) { m.pos_x = 0.50f; m.pos_y = 0.18f; }
            else if (exs >= 40 && exs <= 49) { m.pos_x = 0.88f; m.pos_y = 0.26f; }
            else { m.pos_x = 0.05f; m.pos_y = 0.20f; }
        }
        m.scale_x = 0.16f;
        m.scale_y = 0.18f;
        m.positive = false;
        car.aero_masks.push_back(std::move(m));
        aero_mask_idx_ = static_cast<int>(indices.size());
        aero_mask_row_ = 2;
        audio.TriggerUiClick();
        return;
    }
    if (!indices.empty()) {
        aero_mask_idx_ = std::clamp(aero_mask_idx_, 0, static_cast<int>(indices.size()) - 1);
        if (DrawInteractiveButton(Rectangle{px + 220.0f, btn_y, 152.0f, 32.0f}, in.using_gamepad ? "[Y] APAGAR" : "APAGAR CAMADA", false, look::kCrimson) || in.y_pressed) {
            car.aero_masks.erase(car.aero_masks.begin() + static_cast<ptrdiff_t>(indices[static_cast<size_t>(aero_mask_idx_)]));
            aero_mask_idx_ = std::max(0, aero_mask_idx_ - 1);
            audio.TriggerUiClick();
            return;
        }
        if (DrawInteractiveButton(Rectangle{px + 380.0f, btn_y, pw - 380.0f, 32.0f}, in.using_gamepad ? "[ZL] LIMPAR" : "LIMPAR TODAS", false, Color{92, 34, 42, 240}) || in.subtab_prev) {
            car.aero_masks.erase(std::remove_if(car.aero_masks.begin(), car.aero_masks.end(),
                                                [target](const AeroMaskLayer& x) { return x.target == target; }),
                                 car.aero_masks.end());
            aero_mask_idx_ = 0;
            audio.TriggerUiClick();
            return;
        }
    }

    if (indices.empty()) {
        DrawTextWrapped("Cria uma ou mais camadas de máscara para recortar partes desta peça no carro:\n\n"
                        "• NEGATIVA (Apagar): apaga a parte da peça onde colocas a forma.\n"
                        "• POSITIVA (Mostrar): revela apenas a zona dentro da forma (ou recupera uma zona apagada).\n\n"
                        "Podes escolher qualquer formato de vinil, mover, redimensionar e rodar ao milímetro!",
                        Rectangle{px, btn_y + 52.0f, pw, 260.0f}, 16, Color{205, 214, 232, 255}, 14);
        if (DrawInteractiveButton(Rectangle{px, panel.y + panel.height - 46.0f, pw, 38.0f}, "« VOLTAR À PEÇA", true, look::kVolt)) {
            aero_mask_mode_ = false;
            audio.TriggerUiClick();
        }
        return;
    }

    // Layer selector strip (#1..#8), L and R on a controller
    const int layers = static_cast<int>(indices.size());
    if (layers > 1 && (in.tab_prev || in.tab_next)) {
        aero_mask_idx_ = (aero_mask_idx_ + (in.tab_next ? 1 : layers - 1)) % layers;
        audio.TriggerUiClick();
    }
    const float tab_y = btn_y + 40.0f;
    const float tw = std::min(60.0f, (pw - 4.0f * static_cast<float>(indices.size() - 1)) / static_cast<float>(indices.size()));
    for (size_t k = 0; k < indices.size(); ++k) {
        const AeroMaskLayer& lk = car.aero_masks[indices[k]];
        const bool sel = (static_cast<int>(k) == aero_mask_idx_);
        const Color col = lk.positive ? look::kIce : look::kCrimson;
        if (DrawInteractiveButton(Rectangle{px + static_cast<float>(k) * (tw + 4.0f), tab_y, tw, 28.0f},
                                  TextFormat("%s%zu", lk.positive ? "+" : "-", k + 1), sel, sel ? look::kVolt : col)) {
            aero_mask_idx_ = static_cast<int>(k);
            audio.TriggerUiClick();
        }
    }

    AeroMaskLayer& cur = car.aero_masks[indices[static_cast<size_t>(aero_mask_idx_)]];
    const auto& shapes = db.Vinyls().shapes;
    int shape_i = 0;
    for (size_t i = 0; i < shapes.size(); ++i) {
        if (shapes[i].id == cur.shape) { shape_i = static_cast<int>(i); break; }
    }

    // Gamepad navigation across 7 rows: 0=Mode, 1=Shape, 2=X, 3=Y, 4=W, 5=H, 6=Rot
    const float dt_m = std::min(0.05f, GetFrameTime());
    if (in.nav_up) { aero_mask_row_ = (aero_mask_row_ + 6) % 7; audio.TriggerUiClick(); }
    if (in.nav_down) { aero_mask_row_ = (aero_mask_row_ + 1) % 7; audio.TriggerUiClick(); }
    const int lr = in.nav_right ? 1 : (in.nav_left ? -1 : 0);
    if (lr != 0) {
        if (aero_mask_row_ == 0) { cur.positive = !cur.positive; audio.TriggerUiClick(); }
        else if (aero_mask_row_ == 1 && !shapes.empty()) {
            shape_i = (shape_i + lr + static_cast<int>(shapes.size())) % static_cast<int>(shapes.size());
            cur.shape = shapes[static_cast<size_t>(shape_i)].id;
            audio.TriggerUiClick();
        } else if (aero_mask_row_ == 2) cur.pos_x = std::clamp(cur.pos_x + lr * 0.015f, -0.35f, 1.35f);
        else if (aero_mask_row_ == 3) cur.pos_y = std::clamp(cur.pos_y + lr * 0.015f, -0.25f, 1.50f);
        else if (aero_mask_row_ == 4) cur.scale_x = std::clamp(cur.scale_x + lr * 0.015f, 0.02f, 1.20f);
        else if (aero_mask_row_ == 5) cur.scale_y = std::clamp(cur.scale_y + lr * 0.015f, 0.02f, 1.20f);
        else if (aero_mask_row_ == 6) cur.rotation_deg = std::clamp(cur.rotation_deg + lr * 3.0f, -180.0f, 180.0f);
    }
    if (aero_mask_row_ >= 2 && std::abs(in.left_stick.x) > 0.02f) {
        const float lsx = in.left_stick.x;
        const float d = (lsx * std::abs(lsx) * 0.50f + lsx * 0.18f) * dt_m;
        if (aero_mask_row_ == 2) cur.pos_x = std::clamp(cur.pos_x + d * 1.10f, -0.35f, 1.35f);
        else if (aero_mask_row_ == 3) cur.pos_y = std::clamp(cur.pos_y + d * 1.10f, -0.25f, 1.50f);
        else if (aero_mask_row_ == 4) cur.scale_x = std::clamp(cur.scale_x + d * 0.80f, 0.02f, 1.20f);
        else if (aero_mask_row_ == 5) cur.scale_y = std::clamp(cur.scale_y + d * 0.80f, 0.02f, 1.20f);
        else if (aero_mask_row_ == 6) cur.rotation_deg = std::clamp(cur.rotation_deg + d * 180.0f, -180.0f, 180.0f);
    }
    if (std::abs(in.right_stick.x) > 0.02f || std::abs(in.right_stick.y) > 0.02f) {
        const float rx = in.right_stick.x;
        const float ry = -in.right_stick.y;
        cur.pos_x = std::clamp(cur.pos_x + (rx * std::abs(rx) * 0.65f + rx * 0.20f) * dt_m, -0.35f, 1.35f);
        cur.pos_y = std::clamp(cur.pos_y + (ry * std::abs(ry) * 0.65f + ry * 0.20f) * dt_m, -0.25f, 1.50f);
    }

    // Row 0: Negative / Positive mode toggle
    const float r0_y = tab_y + 38.0f;
    const char* mode_lbl = cur.positive ? "MODO: POSITIVA (MOSTRAR DENTRO)" : "MODO: NEGATIVA (APAGAR PEÇA)";
    if (DrawInteractiveButton(Rectangle{px, r0_y, pw, 36.0f}, mode_lbl, aero_mask_row_ == 0, cur.positive ? look::kIce : look::kCrimson)) {
        cur.positive = !cur.positive;
        aero_mask_row_ = 0;
        audio.TriggerUiClick();
    }

    // Row 1: Vinyl shape selector with live mini thumbnail
    const float r1_y = r0_y + 44.0f;
    const Rectangle sh_box{px, r1_y, pw, 44.0f};
    DrawRectangleRec(sh_box, aero_mask_row_ == 1 ? Color{30, 36, 48, 245} : Color{16, 19, 26, 238});
    DrawRectangleLinesEx(sh_box, aero_mask_row_ == 1 ? 1.8f : 1.0f, aero_mask_row_ == 1 ? look::kVolt : Color{255, 255, 255, 52});
    if (DrawInteractiveButton(Rectangle{px + 4.0f, r1_y + 5.0f, 44.0f, 34.0f}, "<", false) && !shapes.empty()) {
        shape_i = (shape_i - 1 + static_cast<int>(shapes.size())) % static_cast<int>(shapes.size());
        cur.shape = shapes[static_cast<size_t>(shape_i)].id;
        aero_mask_row_ = 1;
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{px + pw - 48.0f, r1_y + 5.0f, 44.0f, 34.0f}, ">", false) && !shapes.empty()) {
        shape_i = (shape_i + 1) % static_cast<int>(shapes.size());
        cur.shape = shapes[static_cast<size_t>(shape_i)].id;
        aero_mask_row_ = 1;
        audio.TriggerUiClick();
    }
    if (HasVinylAtlas()) {
        rlPushMatrix();
        rlTranslatef(px + 74.0f, r1_y + 22.0f, 0.0f);
        DrawVinylFlat(cur.shape, 30.0f, 30.0f, false, cur.positive ? look::kIce : look::kCrimson);
        rlPopMatrix();
    }
    const std::string sh_name = shapes.empty() ? cur.shape : shapes[static_cast<size_t>(shape_i)].name;
    DrawTextFit(TextFormat("Forma (%d/%zu): %s", shape_i + 1, shapes.size(), sh_name.c_str()),
                px + 98.0f, r1_y + 13.0f, 16, pw - 156.0f, RAYWHITE);

    // Rows 2..6: Position X/Y, Width, Height, Rotation sliders
    const float sy = r1_y + 54.0f;
    float out_n = 0.0f;
    if (DrawSliderRow(Rectangle{px, sy, pw, 36.0f}, "Frente / Trás", TextFormat("%.0f%%", cur.pos_x * 100.0f),
                      (cur.pos_x + 0.35f) / 1.70f, aero_mask_row_ == 2, out_n)) {
        cur.pos_x = -0.35f + out_n * 1.70f;
        aero_mask_row_ = 2;
    }
    if (DrawSliderRow(Rectangle{px, sy + 42.0f, pw, 36.0f}, "Baixo / Alto", TextFormat("%.0f%%", cur.pos_y * 100.0f),
                      (cur.pos_y + 0.25f) / 1.75f, aero_mask_row_ == 3, out_n)) {
        cur.pos_y = -0.25f + out_n * 1.75f;
        aero_mask_row_ = 3;
    }
    if (DrawSliderRow(Rectangle{px, sy + 84.0f, pw, 36.0f}, "Largura", TextFormat("%.0f%%", cur.scale_x * 100.0f),
                      (cur.scale_x - 0.02f) / 1.18f, aero_mask_row_ == 4, out_n)) {
        cur.scale_x = 0.02f + out_n * 1.18f;
        aero_mask_row_ = 4;
    }
    if (DrawSliderRow(Rectangle{px, sy + 126.0f, pw, 36.0f}, "Altura", TextFormat("%.0f%%", cur.scale_y * 100.0f),
                      (cur.scale_y - 0.02f) / 1.18f, aero_mask_row_ == 5, out_n)) {
        cur.scale_y = 0.02f + out_n * 1.18f;
        aero_mask_row_ = 5;
    }
    if (DrawSliderRow(Rectangle{px, sy + 168.0f, pw, 36.0f}, "Rotação", TextFormat("%+.0f°", cur.rotation_deg),
                      (cur.rotation_deg + 180.0f) / 360.0f, aero_mask_row_ == 6, out_n)) {
        cur.rotation_deg = -180.0f + out_n * 360.0f;
        aero_mask_row_ = 6;
    }

    if (DrawInteractiveButton(Rectangle{px, panel.y + panel.height - 46.0f, pw, 38.0f}, "« VOLTAR À PEÇA", true, look::kVolt)) {
        aero_mask_mode_ = false;
        audio.TriggerUiClick();
    }
}

void UiScreens::DrawAeroPicker(const GameDatabase& db, OwnedCar& car, const OwnedCar& saved, const InputState& in, EngineAudioSynth& audio, Rectangle panel) {
    const int mask_target = aero_picker_kind_ == 1 ? 0 : (aero_picker_kind_ == 2 ? 1 : (aero_picker_kind_ == 3 ? 2 : 4));
    const char* title = aero_picker_kind_ == 1 ? "AERO FRONTAL" : (aero_picker_kind_ == 2 ? "DIFUSORES & DRAG" : (aero_picker_kind_ == 3 ? "SAIAS LATERAIS" : "ESCAPES"));
    if (aero_mask_mode_) {
        DrawAeroMaskEditor(db, car, mask_target, title, in, audio, panel);
        return;
    }
    const char* group = aero_picker_kind_ == 1 ? "front" : (aero_picker_kind_ == 2 ? "rear" : (aero_picker_kind_ == 3 ? "skirt" : "exhaust"));
    const char* jcat = aero_picker_kind_ == 1 ? "front_bumper" : (aero_picker_kind_ == 2 ? "rear_bumper" : (aero_picker_kind_ == 3 ? "side_skirt" : "exhaust_visual"));
    int* style_f = aero_picker_kind_ == 1 ? &car.front_bumper_style : (aero_picker_kind_ == 2 ? &car.rear_bumper_style : (aero_picker_kind_ == 3 ? &car.side_skirt_style : &car.exhaust_visual_style));
    float* dx_f = aero_picker_kind_ == 1 ? &car.front_dx : (aero_picker_kind_ == 2 ? &car.rear_dx : (aero_picker_kind_ == 3 ? &car.skirt_dx : &car.exhaust_dx));
    float* dy_f = aero_picker_kind_ == 1 ? &car.front_dy : (aero_picker_kind_ == 2 ? &car.rear_dy : (aero_picker_kind_ == 3 ? &car.skirt_dy : &car.exhaust_dy));
    float* sc_f = aero_picker_kind_ == 1 ? &car.front_scale : (aero_picker_kind_ == 2 ? &car.rear_scale : (aero_picker_kind_ == 3 ? &car.skirt_scale : &car.exhaust_scale));
    const bool has_rot = (aero_picker_kind_ == 4);
    float dx_min = -2.00f, dx_max = 2.00f;
    const CarDef* def = db.FindCar(car.car_id);
    if (has_rot && def != nullptr) {
        // From one end of the car to the other, wherever the pipe starts from
        const auto kit = def->visual.kits.find(car.bodykit_preset);
        const float from = ExhaustPlace::Of(def->visual, kit != def->visual.kits.end() ? kit->second : def->visual.anchors, *style_f).x;
        dx_min = std::min((-0.06f - from) * def->visual.length_m, *dx_f);
        dx_max = std::max((1.04f - from) * def->visual.length_m, *dx_f);
    }
    const float dy_min = -0.90f;
    const float dy_max = has_rot ? 1.40f : 0.90f;
    const int fit_rows = has_rot ? 4 : 3;

    const auto git = db.AeroParts().groups.find(group);
    if (git == db.AeroParts().groups.end() || git->second.empty()) {
        aero_picker_kind_ = 0;
        return;
    }
    const auto& items = git->second;
    const int n = static_cast<int>(items.size());
    constexpr int kCols = 5;
    constexpr int kPageSize = 20;
    const int pages = (n + kPageSize - 1) / kPageSize;
    aero_cursor_ = std::clamp(aero_cursor_, 0, n - 1);
    int page = aero_cursor_ / kPageSize;
    const int page_end = std::min(n, (page + 1) * kPageSize);
    const float px = panel.x + 12.0f;
    const float pw = panel.width - 24.0f;

    auto exhaust_zone = [](int st) {
        if (st == 27) return 1;
        if (st == 28 || st == 29) return 2;
        if (st >= 30 && st <= 39) return 3;
        if (ExhaustPlace::OnSkirt(st)) return 4;
        if (st == 49) return 5;
        return 0;
    };
    auto apply_style = [&](int new_st) {
        if (has_rot && *style_f >= 10 && exhaust_zone(*style_f) != exhaust_zone(new_st)) {
            *dx_f = 0.0f;
            *dy_f = 0.0f;
            car.exhaust_rot = 0.0f;
        }
        *style_f = new_st;
    };

    look::DisplayText(title, px, panel.y + 8.0f, 20, look::kVolt, false);
    if (pages > 1) {
        const char* pg_lbl = (has_rot && pages == 2)
            ? (page == 0 ? (in.using_gamepad ? "[ZL] LATERAIS »" : "LATERAIS (2/2) »") : (in.using_gamepad ? "[ZL] « TRASEIROS" : "« TRASEIROS (1/2)"))
            : TextFormat(in.using_gamepad ? "[ZL] PÁG %d/%d" : "PÁG %d/%d »", page + 1, pages);
        if (DrawInteractiveButton(Rectangle{panel.x + panel.width - 344.0f, panel.y + 6.0f, 142.0f, 28.0f}, pg_lbl, false, look::kIce) || in.subtab_prev) {
            page = (page + 1) % pages;
            aero_cursor_ = page * kPageSize;
            aero_fit_row_ = -1;
            apply_style(items[static_cast<size_t>(aero_cursor_)].style);
            audio.TriggerUiClick();
        }
    }
    if (DrawInteractiveButton(Rectangle{panel.x + panel.width - 196.0f, panel.y + 6.0f, 92.0f, 28.0f}, in.using_gamepad ? "[L] OEM" : "OEM / KIT", *style_f == 0) || in.tab_prev) {
        *style_f = 0;
        aero_fit_row_ = -1;
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{panel.x + panel.width - 98.0f, panel.y + 6.0f, 86.0f, 28.0f}, in.using_gamepad ? "[ZR] REPOR" : "REPOR", false, look::kCrimson) || in.subtab_next) {
        *dx_f = 0.0f;
        *dy_f = 0.0f;
        *sc_f = 1.0f;
        if (has_rot) car.exhaust_rot = 0.0f;
        audio.TriggerUiClick();
    }

    const float dt_fit = std::min(0.05f, GetFrameTime());
    const int before_c = aero_cursor_;
    if (aero_fit_row_ < 0) {
        if (in.nav_left) aero_cursor_ = std::max(0, aero_cursor_ - 1);
        if (in.nav_right) aero_cursor_ = std::min(n - 1, aero_cursor_ + 1);
        if (in.nav_up && aero_cursor_ >= kCols) aero_cursor_ -= kCols;
        if (in.nav_down) {
            if (aero_cursor_ + kCols < page_end) aero_cursor_ += kCols;
            else if (*style_f >= 10) aero_fit_row_ = 0;
            else if (page + 1 < pages) aero_cursor_ = std::min(n - 1, (page + 1) * kPageSize);
        }
        if (aero_cursor_ != before_c) {
            apply_style(items[static_cast<size_t>(aero_cursor_)].style);
            audio.TriggerUiClick();
        }
    } else {
        if (in.nav_up) {
            --aero_fit_row_;
            audio.TriggerUiClick();
        } else if (in.nav_down && aero_fit_row_ < fit_rows - 1) {
            ++aero_fit_row_;
            audio.TriggerUiClick();
        }
        // Smooth continuous adjustment via left stick OR precise steps via D-pad
        const float lsx = in.left_stick.x;
        float delta = 0.0f;
        if (std::abs(lsx) > 0.02f) {
            delta = (lsx * std::abs(lsx) * 0.55f + lsx * 0.20f) * dt_fit;
        } else if (in.nav_right || in.nav_left) {
            delta = in.nav_right ? 0.01f : -0.01f;
        }
        if (delta != 0.0f) {
            if (aero_fit_row_ == 0) *dx_f = std::clamp(*dx_f + delta * (dx_max - dx_min), dx_min, dx_max);
            else if (aero_fit_row_ == 1) *dy_f = std::clamp(*dy_f + delta * (dy_max - dy_min), dy_min, dy_max);
            else if (aero_fit_row_ == 2) *sc_f = std::clamp(*sc_f + delta * 2.05f, 0.35f, 2.40f);
            else if (aero_fit_row_ == 3 && has_rot) car.exhaust_rot = std::clamp(car.exhaust_rot + delta * 360.0f, -180.0f, 180.0f);
        }
    }
    // Right stick moves the installed part X/Y directly on the car smoothly at any time!
    if (*style_f >= 10 && (std::abs(in.right_stick.x) > 0.02f || std::abs(in.right_stick.y) > 0.02f)) {
        const float rx = in.right_stick.x;
        const float ry = -in.right_stick.y;
        *dx_f = std::clamp(*dx_f + (rx * std::abs(rx) * 1.30f + rx * 0.35f) * dt_fit, dx_min, dx_max);
        *dy_f = std::clamp(*dy_f + (ry * std::abs(ry) * 0.85f + ry * 0.25f) * dt_fit, dy_min, dy_max);
    }

    const int cur_page = aero_cursor_ / kPageSize;
    const int p_start = cur_page * kPageSize;
    const int p_end = std::min(n, p_start + kPageSize);
    const int p_rows = (p_end - p_start + kCols - 1) / kCols;
    const float gy = panel.y + 40.0f;
    const float gap = 5.0f;
    const float cw = (pw - gap * (kCols - 1)) / static_cast<float>(kCols);
    const float ch = p_rows <= 2 ? 78.0f : 56.0f;
    const Vector2 mp = GetMousePosition();
    const bool tap = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    for (int i = p_start; i < p_end; ++i) {
        const int li = i - p_start;
        const SpoilerItem& si = items[static_cast<size_t>(i)];
        const Rectangle box{px + static_cast<float>(li % kCols) * (cw + gap), gy + static_cast<float>(li / kCols) * (ch + gap), cw, ch};
        const bool active = (*style_f == si.style);
        const bool foc = (aero_fit_row_ < 0 && aero_cursor_ == i);
        const bool owned = saved.unlocked_items.count(std::string(jcat) + "_" + std::to_string(si.style)) > 0;
        DrawRectangleRec(box, active ? Color{34, 44, 58, 248} : Color{18, 21, 28, 240});
        DrawRectangleLinesEx(box, (active || foc) ? 1.8f : 1.0f, foc ? look::kVolt : (active ? look::kIce : Color{255, 255, 255, 42}));
        DrawAeroThumb(group, si.style, Rectangle{box.x + 4.0f, box.y + 3.0f, box.width - 8.0f, box.height - 6.0f});
        if (owned) DrawOwnedTick(Vector2{box.x + 11.0f, box.y + 11.0f});
        if (tap && CheckCollisionPointRec(mp, box)) {
            aero_cursor_ = i;
            aero_fit_row_ = -1;
            apply_style(si.style);
            audio.TriggerUiClick();
        }
    }

    const float info_y = gy + static_cast<float>(p_rows) * (ch + gap) + 4.0f;
    std::string p_name = *style_f == 0 ? "Original / Incluído no Kit" : "";
    std::string p_price = "Grátis";
    if (*style_f >= 10) {
        if (const SpoilerItem* cur = db.FindAeroPart(group, *style_f)) {
            p_name = cur->name;
            const bool owned = saved.unlocked_items.count(std::string(jcat) + "_" + std::to_string(cur->style)) > 0;
            p_price = owned ? "Já é teu" : FormatMoney(cur->price);
        }
    } else if (*style_f > 0) {
        if (const VisualPartDef* vp = db.FindVisualPart(jcat, *style_f)) {
            p_name = vp->name;
            const bool owned = saved.unlocked_items.count(std::string(jcat) + "_" + std::to_string(*style_f)) > 0;
            p_price = owned ? "Já é teu" : FormatMoney(vp->price);
        }
    }
    DrawTextFit(p_name, px, info_y, 17, pw - 115.0f, RAYWHITE);
    DrawText(p_price.c_str(), static_cast<int>(px + pw - MeasureText(p_price.c_str(), 16)), static_cast<int>(info_y + 1.0f), 16, look::kVolt);

    const float sy = info_y + 26.0f;
    if (*style_f >= 10) {
        float out_n = 0.0f;
        float n_dx = (*dx_f - dx_min) / (dx_max - dx_min);
        if (DrawSliderRow(Rectangle{px, sy, pw, 36.0f}, "Frente / Trás", TextFormat("%+.0f cm", *dx_f * 100.0f), n_dx, aero_fit_row_ == 0, out_n)) {
            *dx_f = dx_min + out_n * (dx_max - dx_min);
            aero_fit_row_ = 0;
        }
        float n_dy = (*dy_f - dy_min) / (dy_max - dy_min);
        if (DrawSliderRow(Rectangle{px, sy + 40.0f, pw, 36.0f}, "Baixo / Alto", TextFormat("%+.0f cm", *dy_f * 100.0f), n_dy, aero_fit_row_ == 1, out_n)) {
            *dy_f = dy_min + out_n * (dy_max - dy_min);
            aero_fit_row_ = 1;
        }
        float n_sc = (*sc_f - 0.35f) / 2.05f;
        if (DrawSliderRow(Rectangle{px, sy + 80.0f, pw, 36.0f}, "Tamanho", TextFormat("%.0f%%", *sc_f * 100.0f), n_sc, aero_fit_row_ == 2, out_n)) {
            *sc_f = 0.35f + out_n * 2.05f;
            aero_fit_row_ = 2;
        }
        if (has_rot) {
            float n_rot = (car.exhaust_rot + 180.0f) / 360.0f;
            if (DrawSliderRow(Rectangle{px, sy + 120.0f, pw, 36.0f}, "Inclinação", TextFormat("%+.0f°", car.exhaust_rot), n_rot, aero_fit_row_ == 3, out_n)) {
                car.exhaust_rot = -180.0f + out_n * 360.0f;
                aero_fit_row_ = 3;
            }
        }
        if (in.using_gamepad) {
            const float hint_y = sy + (has_rot ? 160.0f : 122.0f);
            DrawTextFit(aero_fit_row_ < 0 ? "[Stick Dir.] Mover peça   |   [A] Ajustar sliders   |   [B] Sair"
                                          : "[Stick Esq./D-Pad] Ajustar   |   [Stick Dir.] Mover   |   [B] Grelha",
                        px, hint_y, 13, pw, look::kIce);
        }
    } else {
        DrawTextFit(in.using_gamepad ? "Carrega [A] numa peça acima para instalar e ajustar posição/tamanho!"
                                     : "Escolhe uma peça acima para ajustar posição e tamanho diretamente no carro!",
                    px, sy + 40.0f, 15, pw, look::kSoft);
    }

    if (*style_f >= 10 && HasVinylAtlas()) {
        static constexpr const char* kAeroPaintShort[8] = {
            "ORIG", "CARRO", "PRETO", "BRANCO", "OURO", "VERM.", "LIMA", "AZUL"
        };
        int* paint_f = aero_picker_kind_ == 1 ? &car.front_paint : (aero_picker_kind_ == 2 ? &car.rear_paint : (aero_picker_kind_ == 3 ? &car.skirt_paint : &car.exhaust_paint));
        *paint_f = std::clamp(*paint_f, 0, 7);
        int mcnt = 0;
        for (const AeroMaskLayer& m : car.aero_masks) if (m.target == mask_target) ++mcnt;
        const bool behind = (car.aero_behind_mask & (1 << mask_target)) != 0;
        const float cw_btn = in.using_gamepad ? 150.0f : 114.0f;
        const float dw_btn = in.using_gamepad ? 118.0f : 98.0f;
        const float mw = 132.0f;
        if (DrawInteractiveButton(Rectangle{px, panel.y + panel.height - 46.0f, cw_btn, 38.0f},
                                  TextFormat(in.using_gamepad ? "[X] COR:%s" : "COR:%s", kAeroPaintShort[*paint_f]), *paint_f > 0, Color{102, 74, 168, 255}) || in.x_pressed) {
            *paint_f = (*paint_f + 1) % 8;
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{px + cw_btn + 6.0f, panel.y + panel.height - 46.0f, dw_btn, 38.0f},
                                  TextFormat(in.using_gamepad ? "[Y] %s" : "%s", behind ? "ATRÁS" : "FRENTE"), behind, Color{206, 118, 28, 255}) || in.y_pressed) {
            car.aero_behind_mask ^= (1 << mask_target);
            audio.TriggerUiClick();
        }
        const std::string mlbl = std::string(in.using_gamepad ? "[R] " : "") + (mcnt > 0 ? TextFormat("MÁSC.(%d)", mcnt) : "MÁSCARA");
        if (DrawInteractiveButton(Rectangle{px + cw_btn + dw_btn + 12.0f, panel.y + panel.height - 46.0f, mw, 38.0f}, mlbl.c_str(), false, look::kIce) || in.tab_next) {
            aero_mask_mode_ = true;
            aero_mask_idx_ = 0;
            aero_mask_row_ = 0;
            audio.TriggerUiClick();
        }
        const float ok_x = px + cw_btn + dw_btn + mw + 18.0f;
        const bool in_grid = (aero_fit_row_ < 0);
        const char* ok_lbl = in.using_gamepad ? (in_grid ? "[A] AJUST." : "OK [A]") : "CONCLUIR";
        const bool ok_clicked = DrawInteractiveButton(Rectangle{ok_x, panel.y + panel.height - 46.0f, px + pw - ok_x, 38.0f}, ok_lbl, true, look::kVolt);
        if (ok_clicked || in.confirm) {
            if (in.confirm && in_grid && !ok_clicked) {
                aero_fit_row_ = 0;
            } else {
                aero_picker_kind_ = 0;
                aero_fit_row_ = -1;
                aero_mask_mode_ = false;
            }
            audio.TriggerUiClick();
        }
    } else {
        const bool ok_clicked = DrawInteractiveButton(Rectangle{px, panel.y + panel.height - 46.0f, pw, 38.0f}, in.using_gamepad ? "INSTALAR / AJUSTAR [A]" : "CONCLUIR", true, look::kVolt);
        if (ok_clicked || in.confirm) {
            if (in.confirm && !ok_clicked && aero_fit_row_ < 0 && n > 0) {
                apply_style(items[static_cast<size_t>(std::clamp(aero_cursor_, 0, n - 1))].style);
                aero_fit_row_ = 0;
            } else {
                aero_picker_kind_ = 0;
                aero_fit_row_ = -1;
                aero_mask_mode_ = false;
            }
            audio.TriggerUiClick();
        }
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

    DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 8, 14, 200});
    const Rectangle md{sw * 0.5f - 340.0f, sh * 0.5f - 200.0f, 680.0f, 400.0f};
    const float x = md.x + 30.0f;
    const float inner = md.width - 60.0f;
    look::Box(md, Color{15, 20, 30, 252}, Color{65, 175, 245, 245}, 2.0f);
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
        DrawMeter(bar, done, Color{70, 185, 255, 255});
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

namespace {
Rectangle HalfOf(const Rectangle& r, int side) {
    const float w = (r.width - 10.0f) * 0.5f;
    return Rectangle{r.x + (w + 10.0f) * static_cast<float>(side), r.y, w, r.height};
}
}  // namespace

void UiScreens::DrawRevPads() const {
    if (rev_pads_.width <= 0.0f) return;
    look::TouchPad(HalfOf(rev_pads_, 1), showroom_.Running() ? "ACELERAR" : "LIGAR", Color{65, 235, 110, 255}, showroom_pedal_ > 0.0f);
    if (showroom_.Running()) look::TouchPad(HalfOf(rev_pads_, 0), "DESLIGAR", Color{235, 65, 65, 255}, false);
}

void UiScreens::RevEngine(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, const InputState& in, EngineAudioSynth& audio, float dt, const Rectangle& pads) {
    const std::string who = car.car_id + car.engine_id + car.camshaft_id;
    if (heard_car_ != who) {
        heard_car_ = who;
        showroom_.SetCar(StartStyleOf(db, car, stats));
    }
    // Holding the brake for a moment turns the key back
    showroom_brake_ = in.brake > 0.5f && in.throttle < 0.1f ? showroom_brake_ + dt : 0.0f;
    if (showroom_brake_ >= 1.0f) showroom_.TurnOff();
    bool gas = false;
    if (in.using_touch) {
        rev_pads_ = pads;
        const auto touch = [&](const Vector2& finger) {
            gas = gas || CheckCollisionPointRec(finger, HalfOf(pads, 1));
            if (showroom_.Running() && CheckCollisionPointRec(finger, HalfOf(pads, 0))) showroom_.TurnOff();
        };
        for (int i = 0; i < GetTouchPointCount(); ++i) touch(GetTouchPosition(i));
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) touch(GetMousePosition());   // a tap between two pictures
    }
    showroom_pedal_ = gas ? std::min(1.0f, showroom_pedal_ + dt / 0.16f) : 0.0f;
    const float throttle = std::max(in.throttle, showroom_pedal_);
    showroom_.Step(stats, throttle, 0.01f * static_cast<float>(GetRandomValue(0, 100)), dt);
    SynthControlParams sp;
    sp.engine = MakeEngineSound(db, car, stats, showroom_.Rpm(), showroom_.Throttle(), throttle > 0.2f && showroom_.Running() ? std::min(car.tuning.boost_target_bar, 0.6f) : 0.0f);
    showroom_.Tell(sp.engine);
    if (stats.diesel && !stats.hard_cut) sp.engine.cut = 0.0f;
    audio.SetParams(sp);
    const StartFeel feel = showroom_.Feel();
    Haptics::Instance().Feel(feel.low, feel.low_hz, feel.high, feel.high_hz);
}

void UiScreens::UpdateAndDrawShowroomExhaust(const OwnedCar& car, const ComputedCarStats& stats, const CarRenderAnchors& anchors, float rpm, float throttle, bool force_burst, float dt) {
    // Update active particles
    for (ShowroomFx& p : showroom_fx_) {
        p.life -= dt;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.radius = std::max(1.5f, p.radius + p.growth * dt);
        if (p.smoke) {
            p.vel.x *= 1.0f - std::min(0.85f, dt * 1.4f);
            p.vel.y -= 28.0f * dt;  // buoyant rise
        } else {
            p.vel.x *= 1.0f - std::min(0.85f, dt * 2.5f);
            p.vel.y *= 1.0f - std::min(0.85f, dt * 2.5f);
        }
    }
    showroom_fx_.erase(std::remove_if(showroom_fx_.begin(), showroom_fx_.end(), [](const ShowroomFx& p) { return p.life <= 0.0f; }), showroom_fx_.end());

    showroom_fx_cd_ = std::max(0.0f, showroom_fx_cd_ - dt);
    const bool has_pipe = (anchors.exhaust_screen_pos.x > 1.0f || anchors.exhaust_screen_pos.y > 1.0f);
    if (has_pipe && showroom_fx_cd_ <= 0.0f) {
        const Vector2 pipe = anchors.exhaust_screen_pos;
        const Vector2 dir = (anchors.exhaust_dir.x == 0.0f && anchors.exhaust_dir.y == 0.0f) ? Vector2{-1.0f, 0.0f} : anchors.exhaust_dir;
        const float redline = std::max(3000.0f, stats.redline_rpm);
        const bool diesel_puff = (stats.diesel || car.flame_style == 4) && throttle > 0.25f && rpm > stats.idle_rpm * 1.25f;
        const bool at_limiter = rpm >= redline * 0.92f && throttle > 0.45f;
        const bool lift_pop = showroom_prev_thr_ > 0.35f && throttle < 0.16f && showroom_prev_rpm_ > redline * 0.56f;
        const bool want_flame = (!stats.diesel && (force_burst || at_limiter || lift_pop)) || (stats.diesel && force_burst);

        auto rnd = [](float lo, float hi) -> float {
            return lo + (hi - lo) * (static_cast<float>(GetRandomValue(0, 1000)) / 1000.0f);
        };

        if (diesel_puff && showroom_fx_.size() < 160) {
            const float load = std::clamp((rpm - stats.idle_rpm) / std::max(1000.0f, redline - stats.idle_rpm), 0.2f, 1.0f);
            const int cnt = (car.flame_style == 4) ? 3 : 2;
            for (int i = 0; i < cnt; ++i) {
                ShowroomFx p;
                p.smoke = true;
                p.pos = Vector2{pipe.x + rnd(-4.0f, 4.0f), pipe.y + rnd(-4.0f, 4.0f)};
                const float spd = rnd(65.0f, 155.0f) * (0.6f + 0.6f * load);
                p.vel = Vector2{dir.x * spd + rnd(-18.0f, 18.0f), dir.y * spd - rnd(12.0f, 48.0f)};
                p.radius = rnd(8.0f, 14.0f) * (car.flame_style == 4 ? 1.25f : 1.0f);
                p.growth = rnd(38.0f, 78.0f);
                p.max_life = rnd(0.45f, 0.95f);
                p.life = p.max_life;
                const unsigned char tone = static_cast<unsigned char>(rnd(12.0f, car.flame_style == 4 ? 26.0f : 44.0f));
                p.color = Color{tone, tone, static_cast<unsigned char>(tone + 3), static_cast<unsigned char>(car.flame_style == 4 ? 235 : 195)};
                showroom_fx_.push_back(p);
            }
            showroom_fx_cd_ = 0.032f;
        }
        if (want_flame && showroom_fx_.size() < 180) {
            const int fs = std::clamp(car.flame_style, 0, 4);
            if (fs == 4) {
                // Extra-dense diesel burst + embers
                for (int i = 0; i < 4; ++i) {
                    ShowroomFx p;
                    p.smoke = (i < 3);
                    p.pos = Vector2{pipe.x + rnd(-3.0f, 3.0f), pipe.y + rnd(-3.0f, 3.0f)};
                    const float spd = rnd(90.0f, 220.0f);
                    p.vel = Vector2{dir.x * spd + rnd(-22.0f, 22.0f), dir.y * spd + rnd(-30.0f, 22.0f)};
                    p.radius = p.smoke ? rnd(10.0f, 18.0f) : rnd(4.0f, 7.0f);
                    p.growth = p.smoke ? rnd(55.0f, 95.0f) : -6.0f;
                    p.max_life = p.smoke ? rnd(0.50f, 0.90f) : rnd(0.14f, 0.24f);
                    p.life = p.max_life;
                    p.color = p.smoke ? Color{16, 16, 20, 235} : Color{255, 130, 32, 245};
                    showroom_fx_.push_back(p);
                }
            } else {
                for (int i = 0; i < 6; ++i) {
                    ShowroomFx p;
                    p.smoke = false;
                    p.pos = Vector2{pipe.x + rnd(-3.0f, 3.0f), pipe.y + rnd(-3.0f, 3.0f)};
                    const float spd = rnd(110.0f, 270.0f);
                    p.vel = Vector2{dir.x * spd + rnd(-16.0f, 16.0f), dir.y * spd + rnd(-20.0f, 20.0f)};
                    p.radius = (i == 0) ? rnd(6.0f, 10.0f) : rnd(8.0f, 15.0f);
                    p.growth = rnd(14.0f, 36.0f);
                    p.max_life = rnd(0.09f, 0.19f);
                    p.life = p.max_life;
                    if (fs == 1) p.color = (i == 0) ? Color{230, 250, 255, 250} : ((i % 2 == 0) ? Color{48, 222, 255, 245} : Color{32, 112, 255, 230});
                    else if (fs == 2) p.color = (i == 0) ? Color{248, 228, 255, 250} : ((i % 2 == 0) ? Color{218, 72, 255, 245} : Color{122, 42, 255, 230});
                    else if (fs == 3) p.color = (i == 0) ? Color{240, 255, 210, 250} : ((i % 2 == 0) ? Color{212, 255, 0, 245} : Color{36, 235, 110, 230});
                    else p.color = (i == 0) ? Color{195, 232, 255, 250} : ((i % 2 == 0) ? Color{255, 206, 62, 245} : Color{255, 82, 18, 235});
                    showroom_fx_.push_back(p);
                }
            }
            showroom_fx_cd_ = 0.055f;
        }
    }
    showroom_prev_rpm_ = rpm;
    showroom_prev_thr_ = throttle;

    if (showroom_fx_.empty()) return;
    const Texture2D& smoke = SmokeTexture();
    const Rectangle src{0.0f, 0.0f, static_cast<float>(smoke.width), static_cast<float>(smoke.height)};
    for (const ShowroomFx& p : showroom_fx_) {
        if (!p.smoke) continue;
        const float t = std::clamp(p.life / std::max(0.01f, p.max_life), 0.0f, 1.0f);
        const float fade_in = std::clamp((1.0f - t) * 7.0f, 0.0f, 1.0f);
        Color c = p.color;
        c.a = static_cast<unsigned char>(static_cast<float>(p.color.a) * t * fade_in * 0.85f);
        const float d = p.radius * 3.2f;
        DrawTexturePro(smoke, src, Rectangle{p.pos.x, p.pos.y, d, d * 0.86f}, Vector2{d * 0.5f, d * 0.43f}, t * 40.0f, c);
    }
    BeginBlendMode(BLEND_ADDITIVE);
    float flame_glow = 0.0f;
    for (const ShowroomFx& p : showroom_fx_) {
        if (p.smoke) continue;
        const float t = std::clamp(p.life / std::max(0.01f, p.max_life), 0.0f, 1.0f);
        flame_glow = std::max(flame_glow, t);
        Color c = p.color;
        c.a = static_cast<unsigned char>(static_cast<float>(p.color.a) * t);
        DrawGlow(p.pos, p.radius * 2.8f, p.radius * 1.6f, c);
        DrawGlow(p.pos, p.radius * 1.1f, p.radius * 0.7f, Color{255, 250, 236, c.a});
    }
    // Dynamic additive exhaust flame reflection on the garage/dyno floor & rear bumper
    if (flame_glow > 0.02f && has_pipe && car.flame_style != 4) {
        Color fc{255, 136, 36, 255};
        if (car.flame_style == 1) fc = Color{48, 214, 255, 255};
        else if (car.flame_style == 2) fc = Color{216, 78, 255, 255};
        else if (car.flame_style == 3) fc = Color{186, 255, 36, 255};
        const float floor_y = anchors.driven_tire_contact.y > 10.0f ? anchors.driven_tire_contact.y + 6.0f : anchors.exhaust_screen_pos.y + 42.0f;
        DrawGlow(Vector2{anchors.exhaust_screen_pos.x - 24.0f, floor_y}, 190.0f, 44.0f, Color{fc.r, fc.g, fc.b, static_cast<unsigned char>(105.0f * flame_glow)});
        DrawGlow(Vector2{anchors.exhaust_screen_pos.x + 8.0f, anchors.exhaust_screen_pos.y - 6.0f}, 96.0f, 68.0f, Color{fc.r, fc.g, fc.b, static_cast<unsigned char>(84.0f * flame_glow)});
    }
    EndBlendMode();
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
    const float after_title = DrawPageTitle("ESCOLHE O TEU PRIMEIRO CARRO") + 18.0f;
    DrawTextFit("Todos andam perto dos 120 CV. Ganha corridas, melhora-o e sobe na carreira.", after_title, 19.0f, 17, static_cast<float>(sw) - after_title - 24.0f, Color{190, 204, 228, 255});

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
    look::Box(card, Color{12, 16, 25, 238}, Color{82, 104, 146, 230}, 1.6f);
    DrawTextFit(def->name, card.x + 22.0f, card.y + 16.0f, 30, card.width - 44.0f, RAYWHITE);
    DrawTextFit(pick.tagline, card.x + 22.0f, card.y + 54.0f, 16, card.width - 44.0f, Color{250, 208, 92, 255});

    auto stat = [&](int row, const char* label, const std::string& value, float norm, Color col) {
        const float y = card.y + 94.0f + row * 47.0f;
        DrawText(Loc::TrC(label), static_cast<int>(card.x + 22.0f), static_cast<int>(y), 17, Color{172, 186, 212, 255});
        DrawText(value.c_str(), static_cast<int>(card.x + card.width - 22.0f - MeasureText(value.c_str(), 19)), static_cast<int>(y - 1), 19, RAYWHITE);
        DrawMeter(Rectangle{card.x + 22.0f, y + 23.0f, card.width - 44.0f, 11.0f}, std::max(norm, 0.05f), col);
    };
    stat(0, "Potência", TextFormat("%.0f CV", st.peak_hp), st.peak_hp / 160.0f, Color{236, 74, 74, 255});
    stat(1, "Binário", TextFormat("%.0f Nm", st.peak_torque_nm), st.peak_torque_nm / 200.0f, Color{240, 160, 44, 255});
    stat(2, "Peso", TextFormat("%.0f kg", st.total_weight_kg), 1.0f - (st.total_weight_kg - 700.0f) / 520.0f, Color{70, 200, 130, 255});
    stat(3, "Rotação máxima", TextFormat("%.0f rpm", st.redline_rpm), st.redline_rpm / 8200.0f, Color{70, 160, 245, 255});
    const std::string line = TextFormat("%s  |  %s  |  %zu velocidades", eng != nullptr ? eng->code.c_str() : "", def->drivetrain == "FWD" ? "Tração à frente" : (def->drivetrain == "RWD" ? "Tração atrás" : "Tração total"), def->gear_ratios.size());
    DrawTextFit(line, card.x + 22.0f, card.y + 288.0f, 17, card.width - 44.0f, Color{200, 212, 234, 255});
    DrawText(Loc::TrC("Dinheiro para começar"), static_cast<int>(card.x + 22.0f), static_cast<int>(card.y + 326.0f), 17, Color{172, 186, 212, 255});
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

namespace {
struct BrandOrigin {
    const char* code;
    Color accent;
};

BrandOrigin BrandOriginOf(const std::string& brand) {
    if (brand == "Nisano" || brand == "Toyoko" || brand == "Hondo" || brand == "MAZD-4" ||
        brand == "Mitsushiki" || brand == "Suba-R" || brand == "Suzu-K") {
        return {"JAP", Color{255, 62, 102, 255}};
    }
    if (brand == "F0RD-Snake" || brand == "Chevrol" || brand == "Dodg-R" || brand == "Pontik" ||
        brand == "Buik" || brand == "GM-C" || brand == "JIP-X" || brand == "Plymo") {
        return {"EUA", Color{62, 175, 255, 255}};
    }
    if (brand == "VolksV" || brand == "Bimmer" || brand == "Aud-4" || brand == "Merc-B" ||
        brand == "Opl" || brand == "PorshX") {
        return {"ALE", Color{255, 200, 48, 255}};
    }
    if (brand == "Abart-F" || brand == "Ferra-Red" || brand == "Lambo-R" || brand == "Lancy") {
        return {"ITA", Color{62, 230, 122, 255}};
    }
    if (brand == "Renalt" || brand == "Citron" || brand == "Peujo" || brand == "Bugat-I") {
        return {"FRA", Color{92, 198, 255, 255}};
    }
    if (brand == "McLar-N" || brand == "M1NI") {
        return {"GBR", Color{255, 134, 52, 255}};
    }
    if (brand == "S3AT") {
        return {"ESP", Color{255, 92, 68, 255}};
    }
    if (brand == "Volv-O" || brand == "Koenig-X" || brand == "S4AB") {
        return {"SUE", Color{86, 224, 255, 255}};
    }
    if (brand == "Skod-A") {
        return {"CZE", Color{118, 238, 136, 255}};
    }
    if (brand == "Blocks") {
        return {"BLK", Color{255, 200, 42, 255}};
    }
    return {"INT", Color{190, 200, 215, 255}};
}
}  // namespace

void UiScreens::HandleDealership(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& raw_in,
                                 EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 DragRaceSession& race_session, ParticleSystem& particles, float dt, int sw, int sh) {
    const bool choosing_test = show_test_modal_;
    const InputState in = choosing_test ? raw_in.WithoutMenu() : raw_in;
    g_pointer_blocked = choosing_test;
    car_renderer.EnsureAtlases(db);
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawTopHeader(db, save, TextFormat("CONCESSIONÁRIO: %d CARROS", static_cast<int>(db.BaseCars())), in.using_gamepad, sw);

    const bool want_back = in.cancel || header_back_clicked_;
    header_back_clicked_ = false;
    if (want_back) {
        if (dealer_cat_idx_ == 0 && !dealer_brand_.empty()) {
            dealer_brand_.clear();
            dealer_car_idx_ = 0;
            audio.TriggerUiClick();
            g_pointer_blocked = false;
            return;
        }
        if (!save.garage.empty()) {
            screen_ = AppScreen::GARAGE_HUB;
            audio.TriggerUiClick();
            g_pointer_blocked = false;
            return;
        }
    }

    // Build brand summary list (sorted by model count desc, then alphabetically)
    const auto in_class = [&](const CarDef& c) { return dealer_class_ < 0 || static_cast<int>(ClassOf(IndexOf(db, db.CreateStockOwnedCar(c, 0)))) == dealer_class_; };
    const auto versions_of = [&](const std::string& base) {
        std::vector<const CarDef*> out;
        for (const auto& c : db.Cars()) {
            if (c.ArtId() == base && in_class(c)) out.push_back(&c);
        }
        return out;
    };

    struct BrandSummary {
        std::string name;
        int total = 0;
        int matching = 0;
        int min_price = 0;
    };
    std::vector<BrandSummary> brands;
    {
        std::map<std::string, BrandSummary> bmap;
        for (size_t i = 0; i < db.BaseCars(); ++i) {
            const CarDef& c = db.Cars()[i];
            const std::string bname = c.manufacturer.empty() ? std::string("Outros") : c.manufacturer;
            auto& entry = bmap[bname];
            if (entry.name.empty()) entry.name = bname;
            ++entry.total;
            const std::vector<const CarDef*> vs = versions_of(c.id);
            if (!vs.empty()) {
                ++entry.matching;
                for (const CarDef* v : vs) {
                    if (entry.min_price == 0 || v->price < entry.min_price) entry.min_price = v->price;
                }
            }
        }
        brands.reserve(bmap.size());
        for (auto& kv : bmap) brands.push_back(std::move(kv.second));
        std::sort(brands.begin(), brands.end(), [](const BrandSummary& a, const BrandSummary& b) {
            if (a.total != b.total) return a.total > b.total;
            return a.name < b.name;
        });
    }

    // 10 Kinetic Street slanted tabs: MARCAS + TODOS + 8 categories (including BLOCKS!)
    constexpr int kTabs = 10;
    const char* cats[kTabs] = {"MARCAS", "TODOS", "JDM", "Muscle", "Euro", "Supercar", "PocketRocket", "ClassicSleeper", "PureSleeper", "Blocks"};
    const char* cat_names[kTabs] = {"MARCAS", "TODOS", "JDM", "MUSCLE", "EURO", "SUPER", "POCKET", "CLÁSSICOS", "SLEEPERS", "BLOCKS"};
    std::array<int, kTabs> cat_count{};
    cat_count[0] = static_cast<int>(brands.size());
    for (size_t i = 0; i < db.BaseCars(); ++i) {
        const CarDef& c = db.Cars()[i];
        ++cat_count[1];
        for (size_t k = 2; k < cat_count.size(); ++k) cat_count[k] += c.category == cats[k] ? 1 : 0;
    }

    if (in.tab_prev) {
        dealer_cat_idx_ = (dealer_cat_idx_ + kTabs - 1) % kTabs;
        dealer_car_idx_ = 0;
        dealer_brand_.clear();
        audio.TriggerUiClick();
    }
    if (in.tab_next) {
        dealer_cat_idx_ = (dealer_cat_idx_ + 1) % kTabs;
        dealer_car_idx_ = 0;
        dealer_brand_.clear();
        audio.TriggerUiClick();
    }

    const float tab_gap = 6.0f;
    const float tab_w = (static_cast<float>(sw) - 32.0f - tab_gap * static_cast<float>(kTabs - 1)) / static_cast<float>(kTabs);
    const Vector2 mouse = GetMousePosition();
    const bool tapped = !choosing_test && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    for (int c = 0; c < kTabs; ++c) {
        const Rectangle tr{16.0f + static_cast<float>(c) * (tab_w + tab_gap), 60.0f, tab_w, 34.0f};
        const bool active = dealer_cat_idx_ == c;
        const bool hov = !choosing_test && CheckCollisionPointRec(mouse, tr);
        look::SkewBlade(tr, 10.0f,
                        active ? look::kVolt : (hov ? Color{30, 34, 44, 240} : Color{10, 11, 15, 228}),
                        active ? BLANK : (hov ? look::kVolt : Color{255, 255, 255, 145}),
                        active ? 0.0f : 1.25f,
                        active ? look::kCrimson : Color{0, 0, 0, 90});
        const std::string lbl = TextFormat("%s (%d)", cat_names[c], cat_count[static_cast<size_t>(c)]);
        look::DisplayCentered(lbl, tr.x + tr.width * 0.5f, tr.y + 7.0f, 16, tr.width - 18.0f, active ? look::kInk : RAYWHITE, !active);
        if (hov && tapped) {
            dealer_cat_idx_ = c;
            dealer_car_idx_ = 0;
            dealer_brand_.clear();
            audio.TriggerUiClick();
        }
    }

    // ---- MANUFACTURER GRID (6 x 6 = all 36 brands on one screen!) -----------------------------------------
    if (dealer_cat_idx_ == 0 && dealer_brand_.empty() && !brands.empty()) {
        const int bcount = static_cast<int>(brands.size());
        constexpr int kCols = 6;
        const int rows = (bcount + kCols - 1) / kCols;
        dealer_brand_idx_ = std::clamp(dealer_brand_idx_, 0, bcount - 1);

        const int before = dealer_brand_idx_;
        if (in.nav_left) dealer_brand_idx_ = dealer_brand_idx_ > 0 ? dealer_brand_idx_ - 1 : bcount - 1;
        if (in.nav_right) dealer_brand_idx_ = (dealer_brand_idx_ + 1) % bcount;
        if (in.nav_up) dealer_brand_idx_ = dealer_brand_idx_ >= kCols ? dealer_brand_idx_ - kCols : dealer_brand_idx_;
        if (in.nav_down) dealer_brand_idx_ = dealer_brand_idx_ + kCols < bcount ? dealer_brand_idx_ + kCols : dealer_brand_idx_;
        if (dealer_brand_idx_ != before) audio.TriggerUiClick();

        // Top info bar + Class Filter blade
        const float bar_y = 102.0f;
        const std::string sub = dealer_class_ < 0
            ? TextFormat("FABRICANTES  //  ESCOLHE UMA MARCA PARA VER OS MODELOS (%d MARCAS)", bcount)
            : TextFormat("FABRICANTES  //  FILTRO ATIVO: CLASSE %s", ClassName(static_cast<CarClass>(dealer_class_)));
        look::DisplayFit(sub, 22.0f, bar_y + 3.0f, 18, 920.0f, RAYWHITE, 13, false);

        const Rectangle cls_btn{static_cast<float>(sw) - 210.0f, bar_y, 188.0f, 30.0f};
        const bool cls_hov = CheckCollisionPointRec(mouse, cls_btn);
        look::SkewBlade(cls_btn, 10.0f,
                        dealer_class_ >= 0 ? look::kCrimson : (cls_hov ? Color{34, 38, 48, 240} : Color{12, 14, 20, 232}),
                        dealer_class_ >= 0 ? BLANK : (cls_hov ? look::kVolt : Color{255, 255, 255, 140}),
                        dealer_class_ >= 0 ? 0.0f : 1.2f);
        const std::string cls_lbl = std::string(in.using_gamepad ? "[X] " : "") +
                                    (dealer_class_ < 0 ? std::string("CLASSE: TODAS") : "CLASSE " + std::string(ClassName(static_cast<CarClass>(dealer_class_))));
        look::DisplayCentered(cls_lbl, cls_btn.x + cls_btn.width * 0.5f, cls_btn.y + 5.0f, 16, cls_btn.width - 20.0f, RAYWHITE, false);
        if (in.x_pressed || (cls_hov && tapped)) {
            dealer_class_ = dealer_class_ >= static_cast<int>(CarClass::S2) ? -1 : dealer_class_ + 1;
            audio.TriggerUiClick();
        }

        // 6 x 6 Kinetic Street Brand Card Grid
        const float gx = 22.0f;
        const float gy = 138.0f;
        const float gap_x = 10.0f;
        const float gap_y = 9.0f;
        const float grid_w = static_cast<float>(sw) - 44.0f;
        const float grid_h = static_cast<float>(sh) - gy - 14.0f;
        const float cw = (grid_w - gap_x * static_cast<float>(kCols - 1)) / static_cast<float>(kCols);
        const float ch = (grid_h - gap_y * static_cast<float>(rows - 1)) / static_cast<float>(rows);

        int open_brand = in.confirm ? dealer_brand_idx_ : -1;
        const Vector2 moved = GetMouseDelta();
        for (int i = 0; i < bcount; ++i) {
            const BrandSummary& b = brands[static_cast<size_t>(i)];
            const BrandOrigin org = BrandOriginOf(b.name);
            const Rectangle r{gx + static_cast<float>(i % kCols) * (cw + gap_x),
                              gy + static_cast<float>(i / kCols) * (ch + gap_y), cw, ch};
            const bool hov = CheckCollisionPointRec(mouse, r);
            if (hov && (std::abs(moved.x) + std::abs(moved.y) > 0.5f)) dealer_brand_idx_ = i;
            if (hov && tapped) {
                dealer_brand_idx_ = i;
                open_brand = i;
            }
            const bool sel = (i == dealer_brand_idx_) || hov;
            const bool avail = b.matching > 0;

            if (sel) {
                DrawRectangleRec(Rectangle{r.x + 3.0f, r.y + 3.0f, r.width, r.height}, Color{255, 31, 110, 175});
            }
            DrawRectangleRec(r, sel ? Color{20, 23, 31, 246} : (avail ? Color{11, 13, 18, 236} : Color{10, 11, 15, 160}));
            DrawRectangleLinesEx(r, sel ? 1.8f : 1.0f, sel ? look::kVolt : (avail ? Color{255, 255, 255, 68} : Color{255, 255, 255, 24}));

            // Signature left accent bar
            const Color bar_c = sel ? look::kVolt : (avail ? org.accent : Color{80, 86, 98, 120});
            DrawRectangleRec(Rectangle{r.x, r.y, sel ? 4.0f : 3.0f, r.height}, bar_c);

            // Top-right origin badge (JAP, EUA, ALE, ITA, ...)
            const Rectangle badge{r.x + r.width - 39.0f, r.y + 6.0f, 32.0f, 16.0f};
            DrawRectangleRec(badge, avail ? Color{org.accent.r, org.accent.g, org.accent.b, 38} : Color{255, 255, 255, 12});
            DrawRectangleLinesEx(badge, 1.0f, avail ? Color{org.accent.r, org.accent.g, org.accent.b, 145} : Color{255, 255, 255, 28});
            DrawTextCentered(org.code, badge.x + badge.width * 0.5f, badge.y + 2.5f, 10, badge.width - 4.0f, avail ? org.accent : Color{110, 116, 128, 180});

            // 3D Metallic Brand Emblem (with crisp typography fallback if missing)
            if (HasBrandArt(b.name)) {
                const Rectangle logo_box{r.x + 10.0f, r.y + 4.0f, r.width - 48.0f, r.height - 24.0f};
                const Color logo_tint = avail ? WHITE : Color{150, 155, 165, 125};
                DrawBrandArt(b.name, logo_box, logo_tint);
            } else {
                look::DisplayFit(b.name, r.x + 12.0f, r.y + 18.0f, 24, r.width - 58.0f,
                                 sel ? look::kVolt : (avail ? RAYWHITE : Color{120, 126, 138, 170}), 15, true);
            }

            // Bottom row: model count + starting price
            const std::string cnt_s = dealer_class_ < 0
                ? (b.total == 1 ? std::string("1 MODELO") : std::string(TextFormat("%d MODELOS", b.total)))
                : (b.matching == 0 ? std::string("0 NESTA CLASSE") : std::string(TextFormat("%d / %d", b.matching, b.total)));
            DrawText(cnt_s.c_str(), static_cast<int>(r.x + 10.0f), static_cast<int>(r.y + r.height - 18.0f), 12,
                     avail ? (sel ? look::kVolt : Color{186, 194, 210, 255}) : Color{130, 96, 102, 200});

            if (avail && b.min_price > 0) {
                const std::string pr = FormatMoney(b.min_price) + "+";
                DrawText(pr.c_str(), static_cast<int>(r.x + r.width - 9.0f - MeasureText(pr.c_str(), 12)),
                         static_cast<int>(r.y + r.height - 18.0f), 12, Color{92, 238, 140, 255});
            }
            if (sel) {
                look::SlashTicks(r.x + r.width - 26.0f, r.y + 28.0f, 6.0f, 3, Color{212, 255, 0, 150});
            }
        }

        if (open_brand >= 0 && open_brand < bcount) {
            const BrandSummary& picked = brands[static_cast<size_t>(open_brand)];
            if (picked.matching > 0) {
                dealer_brand_ = picked.name;
                dealer_car_idx_ = 0;
                audio.TriggerUiClick();
            } else {
                ShowToast(picked.name + " não tem modelos na classe " + std::string(ClassName(static_cast<CarClass>(dealer_class_))) + ".", look::kCrimson);
                audio.TriggerUiClick();
            }
        }
        g_pointer_blocked = false;
        return;
    }

    // ---- CAR SHOWROOM (either inside a selected brand OR browsing Todos / category) ------------------------
    std::vector<const CarDef*> filtered;
    for (size_t i = 0; i < db.BaseCars(); ++i) {
        const CarDef& c = db.Cars()[i];
        if (dealer_cat_idx_ == 0) {
            if (c.manufacturer != dealer_brand_) continue;
        } else if (dealer_cat_idx_ >= 2 && c.category != cats[dealer_cat_idx_]) {
            continue;
        }
        const std::vector<const CarDef*> all = versions_of(c.id);
        if (all.empty()) continue;
        const auto wanted = dealer_version_.find(c.id);
        const auto found = wanted == dealer_version_.end() ? all.end() : std::find_if(all.begin(), all.end(), [&](const CarDef* v) { return v->id == wanted->second; });
        filtered.push_back(found != all.end() ? *found : all.front());
    }
    if (dealer_sort_ == 1) {
        std::stable_sort(filtered.begin(), filtered.end(), [](const CarDef* a, const CarDef* b) { return a->price < b->price; });
    } else if (dealer_sort_ == 2) {
        std::stable_sort(filtered.begin(), filtered.end(), [](const CarDef* a, const CarDef* b) { return a->price > b->price; });
    } else if (dealer_sort_ == 3) {
        std::stable_sort(filtered.begin(), filtered.end(), [&](const CarDef* a, const CarDef* b) {
            return db.ComputeCarStats(db.CreateStockOwnedCar(*a, 0)).peak_hp > db.ComputeCarStats(db.CreateStockOwnedCar(*b, 0)).peak_hp;
        });
    } else if (dealer_sort_ == 4) {
        std::stable_sort(filtered.begin(), filtered.end(), [](const CarDef* a, const CarDef* b) { return a->name < b->name; });
    } else if (dealer_class_ >= 0) {
        std::stable_sort(filtered.begin(), filtered.end(), [](const CarDef* a, const CarDef* b) { return a->price < b->price; });
    }
    static constexpr const char* kSortLbl[5] = {"PADRÃO", "PREÇO ↑", "PREÇO ↓", "CV ↓", "A-Z"};
    if (in.minus_pressed || DrawInteractiveButton(Rectangle{516.0f, 112.0f, 204.0f, 34.0f},
                                                  TextFormat(in.using_gamepad ? "[-] ORDEM: %s" : "ORDEM: %s", kSortLbl[dealer_sort_]),
                                                  dealer_sort_ != 0, look::kIce)) {
        dealer_sort_ = (dealer_sort_ + 1) % 5;
        dealer_car_idx_ = 0;
        audio.TriggerUiClick();
    }
    if (in.x_pressed || DrawInteractiveButton(Rectangle{925.0f, 654.0f, 155.0f, 40.0f}, "", dealer_class_ >= 0, tile::kRed)) {
        // The next class with cars to show, and back to all of them after the last
        dealer_class_ = dealer_class_ >= static_cast<int>(CarClass::S2) ? -1 : dealer_class_ + 1;
        dealer_car_idx_ = 0;
        audio.TriggerUiClick();
        g_pointer_blocked = false;
        return;
    }
    if (filtered.empty()) {
        const std::string scope = (dealer_cat_idx_ == 0 && !dealer_brand_.empty())
            ? ("da marca " + dealer_brand_)
            : std::string("desta categoria");
        DrawTextCentered("Nenhum carro " + scope + " é da classe " + std::string(ClassName(static_cast<CarClass>(dealer_class_))) + ".", sw * 0.5f, 320.0f, 24, 1000.0f, RAYWHITE);
        DrawTextCentered(in.using_gamepad ? "[X] Outra classe" : "Toca no botão da classe para ver outra", sw * 0.5f, 360.0f, 18, 1000.0f, Color{190, 204, 230, 255});
        if (dealer_cat_idx_ == 0 && !dealer_brand_.empty()) {
            if (DrawInteractiveButton(Rectangle{sw * 0.5f - 130.0f, 410.0f, 260.0f, 44.0f}, "« VOLTAR ÀS MARCAS", false, look::kVolt)) {
                dealer_brand_.clear();
                audio.TriggerUiClick();
            }
        }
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

    RevEngine(db, preview, stats, in, audio, dt, show_test_modal_ ? Rectangle{} : Rectangle{36.0f, 112.0f, 310.0f, 56.0f});

    // Draw selected car in showroom left
    CarRenderPose pose;
    pose.px_per_meter = 110.0f;
    pose.rear_bumper_screen_x = 95.0f;
    pose.ground_screen_y = sh * 0.65f;
    pose.beam = false;
    car_renderer.DrawCarShowroom(db, preview, pose);

    // Spec card bottom-left
    Rectangle info{36.0f, sh * 0.69f, 684.0f, 204.0f};
    look::Box(info, Color{14, 18, 26, 236}, Color{72, 90, 122, 220}, 1.8f);

    DrawText(TextFormat("#%03d  %s", sel_car->number, sel_car->name.c_str()),
             54, static_cast<int>(info.y + 12), 22, RAYWHITE);
    DrawText(TextFormat("Marca: %s  |  %s  |  Tração: %s  |  Peso: %.0f kg  |  Garagem: %zu",
                        sel_car->manufacturer.empty() ? "---" : sel_car->manufacturer.c_str(),
                        sel_car->category.c_str(), sel_car->drivetrain.c_str(), sel_car->weight_kg, save.garage.size()),
             54, static_cast<int>(info.y + 46), 15, Color{195, 210, 235, 255});
    DrawText(TextFormat("Motor: %s (%.0f CV / %.0f Nm)  |  Ralentim %.0f -> Redline %.0f RPM",
                        eng ? eng->code.c_str() : "", stats.peak_hp, stats.peak_torque_nm,
                        stats.idle_rpm, stats.redline_rpm),
             54, static_cast<int>(info.y + 76), 15, Color{95, 235, 145, 255});
    DrawClassBadge(IndexOf(db, preview), info.x + info.width - 98.0f, info.y + 11.0f, 32.0f);
    if (!sel_car->manufacturer.empty() && HasBrandArt(sel_car->manufacturer)) {
        DrawBrandArt(sel_car->manufacturer, Rectangle{info.x + info.width - 196.0f, info.y + 6.0f, 88.0f, 44.0f});
    }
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

    if (DrawInteractiveButton(Rectangle{278.0f, info.y + 148.0f, 214.0f, 46.0f}, in.using_gamepad ? "[+] Simular build" : "Simular build", false, Color{206, 118, 28, 255}) || in.plus_pressed) {
        audio.TriggerUiClick();
        OpenSimulator(save, save_mgr, preview);
        screen_ = AppScreen::UPGRADES_HUB;
        g_pointer_blocked = false;
        return;
    }
    const bool test_clicked = DrawInteractiveButton(Rectangle{54.0f, info.y + 148.0f, 214.0f, 46.0f},
                                                    in.using_gamepad ? "[Y] Testar na pista" : "Testar na pista", false, Color{58, 92, 190, 255});
    if (test_clicked || in.y_pressed) {
        show_test_modal_ = true;
        audio.TriggerUiClick();
    }
    bool buy_clicked = DrawInteractiveButton(Rectangle{502.0f, info.y + 148.0f, 198.0f, 46.0f},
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

    // Scrollable Car List on Right (with Brand Banner when inside a manufacturer!)
    Rectangle list_panel{745.0f, 108.0f, 515.0f, 594.0f};
    look::Box(list_panel, Color{10, 11, 15, 238}, Color{255, 255, 255, 95}, 1.3f);

    const bool in_brand = (dealer_cat_idx_ == 0 && !dealer_brand_.empty());
    float list_top = list_panel.y + 10.0f;
    int visible = 11;
    if (in_brand) {
        const BrandOrigin org = BrandOriginOf(dealer_brand_);
        DrawRectangleRec(Rectangle{list_panel.x, list_panel.y, list_panel.width, 3.0f}, look::kVolt);
        const Rectangle back_b{list_panel.x + 12.0f, list_panel.y + 10.0f, 134.0f, 34.0f};
        const bool bhov = !choosing_test && CheckCollisionPointRec(mouse, back_b);
        look::SkewBlade(back_b, 9.0f, bhov ? look::kVolt : Color{22, 26, 36, 240}, bhov ? BLANK : look::kVolt, bhov ? 0.0f : 1.25f);
        look::DisplayCentered("« MARCAS", back_b.x + back_b.width * 0.5f, back_b.y + 7.0f, 16, back_b.width - 16.0f, bhov ? look::kInk : look::kVolt, false);
        if (bhov && tapped) {
            dealer_brand_.clear();
            dealer_car_idx_ = 0;
            audio.TriggerUiClick();
            g_pointer_blocked = false;
            return;
        }
        if (HasBrandArt(dealer_brand_)) {
            DrawBrandArt(dealer_brand_, Rectangle{list_panel.x + 154.0f, list_panel.y + 7.0f, 74.0f, 40.0f});
            look::DisplayFit(dealer_brand_, list_panel.x + 234.0f, list_panel.y + 13.0f, 24, 168.0f, RAYWHITE, 15, true);
        } else {
            look::DisplayFit(dealer_brand_, list_panel.x + 158.0f, list_panel.y + 12.0f, 26, 245.0f, RAYWHITE, 16, true);
        }
        const std::string meta = TextFormat("%s  //  %d %s", org.code, static_cast<int>(filtered.size()), filtered.size() == 1 ? "MOD." : "MODS");
        look::DisplayText(meta, list_panel.x + list_panel.width - 14.0f - look::DisplayTextWidth(meta, 15), list_panel.y + 18.0f, 15, org.accent, false);
        DrawLineEx(Vector2{list_panel.x + 12.0f, list_panel.y + 52.0f}, Vector2{list_panel.x + list_panel.width - 12.0f, list_panel.y + 52.0f}, 1.0f, Color{255, 255, 255, 42});
        list_top = list_panel.y + 58.0f;
        visible = 10;
    }

    int start = std::clamp(dealer_car_idx_ - visible / 2, 0, std::max(0, static_cast<int>(filtered.size()) - visible));
    for (int i = 0; i < visible && (start + i) < static_cast<int>(filtered.size()); ++i) {
        int idx = start + i;
        const CarDef* item = filtered[idx];
        Rectangle row{list_panel.x + 10.0f, list_top + i * 48.0f, list_panel.width - 20.0f, 43.0f};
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
                              in.using_gamepad ? "[ZL] « -10" : "« -10", false, Color{50, 68, 98, 255}) || in.subtab_prev) {
        dealer_car_idx_ = std::max(0, dealer_car_idx_ - 10);
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{list_panel.x + 343.0f, list_panel.y + list_panel.height - 48.0f, 162.0f, 40.0f},
                              in.using_gamepad ? "+10 » [ZR]" : "+10 »", false, Color{50, 68, 98, 255}) || in.subtab_next) {
        dealer_car_idx_ = std::min(static_cast<int>(filtered.size()) - 1, dealer_car_idx_ + 10);
        audio.TriggerUiClick();
    }

    DrawInteractiveButton(Rectangle{925.0f, 654.0f, 155.0f, 40.0f}, (std::string(in.using_gamepad ? "[X] " : "") + (dealer_class_ < 0 ? std::string("Classe: todas") : "Classe " + std::string(ClassName(static_cast<CarClass>(dealer_class_))))).c_str(),
                          dealer_class_ >= 0, tile::kRed);

    if (choosing_test) {
        g_pointer_blocked = false;
        g_pad_menu.Begin(raw_in, 5, 0);
        DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 8, 14, 190});
        const Rectangle md{sw * 0.5f - 300.0f, 150.0f, 600.0f, 420.0f};
        look::Box(md, Color{15, 20, 30, 252}, Color{80, 155, 245, 245}, 2.0f);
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
    const bool picking_spoilers = show_spoiler_picker_;
    const bool picking_aero = aero_picker_kind_ != 0;
    if (want_back && aero_mask_mode_) {
        aero_mask_mode_ = false;
        audio.TriggerUiClick();
    } else if (want_back && picking_spoilers && spoiler_fit_row_ >= 0) {
        spoiler_fit_row_ = -1;
        audio.TriggerUiClick();
    } else if (want_back && picking_aero && aero_fit_row_ >= 0) {
        aero_fit_row_ = -1;
        audio.TriggerUiClick();
    } else if (want_back && (picking_rims || picking_spoilers || picking_aero)) {
        show_rim_picker_ = false;
        show_spoiler_picker_ = false;
        spoiler_fit_row_ = -1;
        aero_picker_kind_ = 0;
        aero_fit_row_ = -1;
        aero_mask_mode_ = false;
        audio.TriggerUiClick();
    } else if (want_back) {
        if (show_cart_modal_) {
            show_cart_modal_ = false;
            audio.TriggerUiClick();
        } else {
            auto pending = CollectCartItems(db, *saved_car, draft_car_);
            if (sim_on_ || pending.empty()) {
                FitForFree(db, *saved_car);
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

    constexpr int kTabs = 5;
    const char* tabs[kTabs] = {"1. Bodykit & Peças", "2. Pintura", "3. Vinis", "4. Jantes e Luzes", "5. Rebaixar"};
    const auto tab_place = [](int t) { return Rectangle{20.0f + static_cast<float>(t) * 249.0f, 62.0f, 238.0f, 36.0f}; };
    if (!show_cart_modal_ && !picking_rims && !picking_spoilers && !picking_aero && !in_window) {
        if (in.tab_prev) { vis_tab_idx_ = (vis_tab_idx_ + kTabs - 1) % kTabs; vis_row_idx_ = 0; audio.TriggerUiClick(); }
        if (in.tab_next) { vis_tab_idx_ = (vis_tab_idx_ + 1) % kTabs; vis_row_idx_ = 0; audio.TriggerUiClick(); }
    }

    for (int t = 0; t < kTabs; ++t) {
        if (DrawInteractiveButton(tab_place(t), tabs[t], vis_tab_idx_ == t) && !show_cart_modal_ && !picking_rims && !picking_spoilers && !picking_aero) {
            color_picker_.Close();
            vinyl_editor_.DropTrial(*car);
            vinyl_editor_.Reset();
            vis_tab_idx_ = t;
            vis_row_idx_ = 0;
            audio.TriggerUiClick();
        }
    }

    // Large live 2.5D preview on left with smooth Zoom (1.0x..3.6x) & Drag/Stick Pan!
    const Rectangle stage{0.0f, 102.0f, 708.0f, 554.0f};
    const Rectangle zoom_bar{20.0f, 612.0f, 258.0f, 34.0f};
    const Vector2 mouse_pos = GetMousePosition();
    if (!show_cart_modal_ && !picking_color && CheckCollisionPointRec(mouse_pos, stage) && !CheckCollisionPointRec(mouse_pos, zoom_bar)) {
        const float wheel = GetMouseWheelMove();
        if (std::abs(wheel) > 0.05f) {
            vis_zoom_ = std::clamp(vis_zoom_ + wheel * 0.35f, 1.0f, 3.6f);
            if (vis_zoom_ <= 1.02f) vis_pan_ = Vector2{0.0f, 0.0f};
        }
        if (vis_zoom_ > 1.02f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            vis_panning_ = true;
            vis_pan_last_ = mouse_pos;
        }
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) vis_panning_ = false;
    if (vis_panning_) {
        vis_pan_.x = std::clamp(vis_pan_.x + (mouse_pos.x - vis_pan_last_.x), -520.0f, 520.0f);
        vis_pan_.y = std::clamp(vis_pan_.y + (mouse_pos.y - vis_pan_last_.y), -340.0f, 340.0f);
        vis_pan_last_ = mouse_pos;
    }
    if (!picking_aero && !picking_spoilers && vis_zoom_ > 1.02f &&
        (std::abs(in.right_stick.x) > 0.12f || std::abs(in.right_stick.y) > 0.12f)) {
        vis_pan_.x = std::clamp(vis_pan_.x - in.right_stick.x * 420.0f * dt, -520.0f, 520.0f);
        vis_pan_.y = std::clamp(vis_pan_.y - in.right_stick.y * 320.0f * dt, -340.0f, 340.0f);
    }

    // Smart focus point on the car depending on which component/mask is being edited
    float foc_x = 0.50f, foc_y = 0.36f;
    if (aero_mask_mode_ && (picking_spoilers || picking_aero)) {
        const int mt = picking_spoilers ? 3 : (aero_picker_kind_ == 1 ? 0 : (aero_picker_kind_ == 2 ? 1 : (aero_picker_kind_ == 3 ? 2 : 4)));
        std::vector<const AeroMaskLayer*> ms;
        for (const AeroMaskLayer& m : car->aero_masks) if (m.target == mt) ms.push_back(&m);
        if (!ms.empty()) {
            const AeroMaskLayer& cm = *ms[static_cast<size_t>(std::clamp(aero_mask_idx_, 0, static_cast<int>(ms.size()) - 1))];
            foc_x = cm.pos_x;
            foc_y = cm.pos_y;
        }
    } else if (picking_spoilers) { foc_x = 0.12f; foc_y = 0.72f; }
    else if (aero_picker_kind_ == 1) { foc_x = 0.94f; foc_y = 0.22f; }
    else if (aero_picker_kind_ == 2) { foc_x = 0.05f; foc_y = 0.22f; }
    else if (aero_picker_kind_ == 3) { foc_x = 0.50f; foc_y = 0.16f; }
    else if (aero_picker_kind_ == 4) {
        const int exs = car->exhaust_visual_style;
        if (exs == 27) { foc_x = 0.76f; foc_y = 0.58f; }
        else if (exs == 28 || exs == 29) { foc_x = 0.72f; foc_y = 0.30f; }
        else if (exs >= 30 && exs <= 39) { foc_x = 0.50f; foc_y = 0.18f; }
        else if (ExhaustPlace::OnSkirt(exs)) { foc_x = 0.34f; foc_y = 0.20f; }
        else if (exs == 49) { foc_x = 0.88f; foc_y = 0.26f; }
        else { foc_x = 0.05f; foc_y = 0.20f; }
    }

    const CarDef* vis_cdef = db.FindCar(car->car_id);
    const float vis_len = vis_cdef != nullptr ? vis_cdef->visual.length_m : 4.4f;
    const float vis_hgt = vis_cdef != nullptr ? vis_cdef->visual.height_m : 1.35f;
    CarRenderPose pose;
    const float base_ppm = 114.0f;
    pose.px_per_meter = base_ppm * vis_zoom_;
    const float base_x0 = 85.0f;
    const float base_gy = sh * 0.65f;
    const float zt = std::clamp((vis_zoom_ - 1.0f) / 0.55f, 0.0f, 1.0f);
    const float target_x0 = 354.0f - foc_x * vis_len * pose.px_per_meter + vis_pan_.x;
    const float target_gy = 392.0f + foc_y * vis_hgt * pose.px_per_meter + vis_pan_.y;
    pose.rear_bumper_screen_x = base_x0 + (target_x0 - base_x0) * zt;
    pose.ground_screen_y = base_gy + (target_gy - base_gy) * zt;
    pose.headlights_on = true;
    const CarRenderAnchors on_screen = car_renderer.DrawCarShowroom(db, *car, pose);
    if (vis_tab_idx_ == 2) vinyl_editor_.DrawSelection(*car, on_screen);
    if (aero_mask_mode_ && (picking_spoilers || picking_aero) && HasVinylAtlas()) {
        const int mt = picking_spoilers ? 3 : (aero_picker_kind_ == 1 ? 0 : (aero_picker_kind_ == 2 ? 1 : (aero_picker_kind_ == 3 ? 2 : 4)));
        std::vector<const AeroMaskLayer*> ms;
        for (const AeroMaskLayer& m : car->aero_masks) if (m.target == mt) ms.push_back(&m);
        if (!ms.empty()) {
            const AeroMaskLayer& cm = *ms[static_cast<size_t>(std::clamp(aero_mask_idx_, 0, static_cast<int>(ms.size()) - 1))];
            const float cx = on_screen.body_origin.x + cm.pos_x * on_screen.body_size.x;
            const float cy = on_screen.body_origin.y - cm.pos_y * on_screen.body_size.y;
            const float mw = cm.scale_x * on_screen.body_size.x;
            const float mh = cm.scale_y * on_screen.body_size.y;
            const Color gc = cm.positive ? look::kIce : look::kCrimson;
            rlPushMatrix();
            rlTranslatef(cx, cy, 0.0f);
            rlRotatef(cm.rotation_deg, 0.0f, 0.0f, 1.0f);
            DrawVinylFlat(cm.shape, mw, mh, false, Color{gc.r, gc.g, gc.b, 62});
            DrawRectangleLinesEx(Rectangle{-mw * 0.5f, -mh * 0.5f, mw, mh}, 1.6f, Color{gc.r, gc.g, gc.b, 210});
            rlPopMatrix();
        }
    }

    // Keep zoomed car cleanly tucked behind the top header bar
    if (vis_zoom_ > 1.02f) {
        DrawRectangleRec(Video::Across(0.0f, 102.0f), Color{10, 11, 15, 232});
        DrawTopHeader(db, save, "PINTURA E DESIGN", in.using_gamepad, sw);
        for (int t = 0; t < kTabs; ++t) {
            DrawInteractiveButton(tab_place(t), tabs[t], vis_tab_idx_ == t);
        }
    }

    // Floating Zoom Toolbar on bottom-left of the car stage (Mouse, Touch & Gamepad friendly!)
    if (!show_cart_modal_ && !picking_color) {
        if (in.zoom_pressed) {
            vis_zoom_ = vis_zoom_ > 3.0f ? 1.0f : (vis_zoom_ > 1.5f ? 3.6f : 2.2f);
            if (vis_zoom_ <= 1.02f) vis_pan_ = Vector2{0.0f, 0.0f};
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{zoom_bar.x, zoom_bar.y, 40.0f, 34.0f}, "-", false)) {
            vis_zoom_ = std::clamp(vis_zoom_ - 0.5f, 1.0f, 3.6f);
            if (vis_zoom_ <= 1.02f) vis_pan_ = Vector2{0.0f, 0.0f};
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{zoom_bar.x + 44.0f, zoom_bar.y, 110.0f, 34.0f},
                                  TextFormat(in.using_gamepad ? "[R3] %.1fx" : "ZOOM %.1fx", vis_zoom_), vis_zoom_ > 1.05f, look::kIce)) {
            vis_zoom_ = vis_zoom_ > 1.5f ? 1.0f : 2.2f;
            if (vis_zoom_ <= 1.02f) vis_pan_ = Vector2{0.0f, 0.0f};
            audio.TriggerUiClick();
        }
        if (DrawInteractiveButton(Rectangle{zoom_bar.x + 158.0f, zoom_bar.y, 40.0f, 34.0f}, "+", false)) {
            vis_zoom_ = std::clamp(vis_zoom_ + 0.5f, 1.0f, 3.6f);
            audio.TriggerUiClick();
        }
        if (vis_zoom_ > 1.05f) {
            if (DrawInteractiveButton(Rectangle{zoom_bar.x + 202.0f, zoom_bar.y, 56.0f, 34.0f}, "1:1", false, look::kCrimson)) {
                vis_zoom_ = 1.0f;
                vis_pan_ = Vector2{0.0f, 0.0f};
                audio.TriggerUiClick();
            }
            DrawTextFit(in.using_gamepad ? "Analógico direito: mover a câmara" : "Arrasta no carro para mover a câmara", zoom_bar.x + 266.0f, zoom_bar.y + 9.0f, 14, 420.0f, look::kSoft);
        }
    }

    Rectangle panel{715.0f, 106.0f, 545.0f, 540.0f};
    look::Box(panel, Color{10, 11, 15, 240}, Color{255, 255, 255, 115}, 1.5f);
    DrawRectangleRec(Rectangle{panel.x, panel.y, panel.width, 3.0f}, look::kVolt);

    if (picking_rims) {
        DrawRimPicker(db, *car, *saved_car, in, audio, panel);
    } else if (picking_spoilers) {
        DrawSpoilerPicker(db, *car, *saved_car, in, audio, panel);
    } else if (picking_aero) {
        DrawAeroPicker(db, *car, *saved_car, in, audio, panel);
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
        // Only legacy hood & skirts without PNG aero remain locked inside bodykits; modular PNG front/rear/skirts/spoilers work ON TOP of any bodykit!
        auto in_kit = [&](int row) {
            if (kit_at <= 0) return false;
            if (row == 4) return true;  // hood
            if (row == 3 && !HasAeroArt("skirt")) return true;
            return false;
        };

        // Row 0 = complete body kit, then 9 clean part categories (Interior & Roll Cage removed!)
        struct CatMap { const char* label; const char* json_cat; int* field; const char* aero_group; int aero_kind; };
        CatMap cats[9] = {
            {"Aero / Frente [A]",   "front_bumper",   &car->front_bumper_style,   "front",   1},
            {"Difusor / Trás [A]",  "rear_bumper",    &car->rear_bumper_style,    "rear",    2},
            {"Saias Laterais [A]",  "side_skirt",     &car->side_skirt_style,     "skirt",   3},
            {"Capô",                "hood",           &car->hood_style,           nullptr,   0},
            {"Aileron [A] 20+Ajuste", "spoiler",      &car->spoiler_style,        nullptr,   0},
            {"Óticas Frontais",     "headlights",     &car->headlights_style,     nullptr,   0},
            {"Farolins Traseiros",  "taillights",     &car->taillights_style,     nullptr,   0},
            {"Jantes  [A] ver todas", "rims",         &car->rims_style,           nullptr,   0},
            {"Escapes [A]",         "exhaust_visual", &car->exhaust_visual_style, "exhaust", 4},
        };
        constexpr int kVisRows = 10;

        if (!show_cart_modal_) {
            if (in.nav_up) { vis_row_idx_ = (vis_row_idx_ + kVisRows - 1) % kVisRows; audio.TriggerUiClick(); }
            if (in.nav_down) { vis_row_idx_ = (vis_row_idx_ + 1) % kVisRows; audio.TriggerUiClick(); }
        }
        vis_row_idx_ = std::clamp(vis_row_idx_, 0, kVisRows - 1);

        constexpr int kSpoilerRow = 5;
        constexpr int kRimsRow = 8;
        const CarDef* cur_cdef = db.FindCar(car->car_id);
        bool open_picker = false;
        bool open_spoiler_picker = false;
        int open_aero_kind = 0;

        auto cycle_part = [&](int row, int dir) {
            if (show_cart_modal_) return;
            if (row == 0) {
                kit_at = (kit_at + dir + kit_count + 1) % (kit_count + 1);
                car->bodykit_preset = kits[static_cast<size_t>(kit_at)];
                if (kit_at > 0) {
                    // Keep any modular PNG aero (>= 10) or PNG spoiler (>= 2), reset only legacy procedural styles 1..9
                    if (car->front_bumper_style < 10) car->front_bumper_style = 0;
                    if (car->rear_bumper_style < 10) car->rear_bumper_style = 0;
                    if (car->side_skirt_style < 10) car->side_skirt_style = 0;
                    car->hood_style = 0;
                }
                audio.TriggerUiClick();
                return;
            }
            if (in_kit(row)) {
                ShowToast("Faz parte do kit. Volta à carroçaria de origem para mudar só esta peça.", Color{255, 180, 50, 255});
                return;
            }
            if (row == kSpoilerRow && cur_cdef != nullptr && HasSpoilerArt()) {
                const auto git = db.Spoilers().groups.find(SpoilerGroupFor(cur_cdef->visual.archetype));
                const int max_s = (git != db.Spoilers().groups.end() && !git->second.empty()) ? (1 + static_cast<int>(git->second.size())) : 9;
                const int total = max_s + 1;
                car->spoiler_style = (car->spoiler_style + dir + total) % total;
                audio.TriggerUiClick();
                return;
            }
            int ci = row - 1;
            std::vector<int> styles;
            if (kit_at == 0 || cats[ci].aero_group == nullptr || cats[ci].aero_kind == 4) {
                for (const auto& vp : db.VisualParts(cats[ci].json_cat)) styles.push_back(vp.style_index);
            } else {
                styles.push_back(0);
            }
            if (cats[ci].aero_group != nullptr && HasAeroArt(cats[ci].aero_group)) {
                const auto git = db.AeroParts().groups.find(cats[ci].aero_group);
                if (git != db.AeroParts().groups.end()) {
                    for (const auto& item : git->second) styles.push_back(item.style);
                }
            }
            if (styles.empty()) return;
            const int n = static_cast<int>(styles.size());
            int at = 0;
            while (at < n - 1 && styles[static_cast<size_t>(at)] != *cats[ci].field) ++at;
            *cats[ci].field = styles[static_cast<size_t>((at + dir + n) % n)];
            audio.TriggerUiClick();
        };

        if (!show_cart_modal_) {
            if (in.nav_left) cycle_part(vis_row_idx_, -1);
            if (in.nav_right) cycle_part(vis_row_idx_, +1);
            if (in.confirm) {
                if (vis_row_idx_ == kRimsRow) open_picker = true;
                else if (vis_row_idx_ == kSpoilerRow && HasSpoilerArt()) open_spoiler_picker = true;
                else if (vis_row_idx_ >= 1 && cats[vis_row_idx_ - 1].aero_group != nullptr && HasAeroArt(cats[vis_row_idx_ - 1].aero_group)) {
                    open_aero_kind = cats[vis_row_idx_ - 1].aero_kind;
                }
            }
        }

        // 3 Visual Looks bar at the top of Tab 1 (switch or save complete visual builds in 1 tap!)
        vis_look_slot_ = std::clamp(vis_look_slot_, 0, 2);
        const float lx0 = panel.x + 14.0f;
        const float ly0 = panel.y + 8.0f;
        DrawText("PERFIS:", static_cast<int>(lx0), static_cast<int>(ly0 + 8.0f), 14, look::kSoft);
        for (int ls = 0; ls < 3; ++ls) {
            const bool has_lk = car->looks[static_cast<size_t>(ls)].saved;
            const std::string llbl = has_lk ? std::string(TextFormat("LOOK %d *", ls + 1)) : std::string(TextFormat("LOOK %d", ls + 1));
            if (DrawInteractiveButton(Rectangle{lx0 + 68.0f + ls * 104.0f, ly0, 98.0f, 30.0f}, llbl.c_str(), vis_look_slot_ == ls,
                                      has_lk ? look::kIce : Color{54, 60, 74, 255})) {
                vis_look_slot_ = ls;
                if (has_lk) {
                    car->ApplyLook(car->looks[static_cast<size_t>(ls)]);
                    ShowToast(TextFormat("LOOK %d carregado! Confirma em baixo se houver peças por comprar.", ls + 1), look::kIce);
                } else {
                    ShowToast(TextFormat("LOOK %d vazio — carrega em GUARDAR para gravar o visual atual.", ls + 1), Color{250, 208, 84, 255});
                }
                audio.TriggerUiClick();
            }
        }
        if (DrawInteractiveButton(Rectangle{panel.x + panel.width - 144.0f, ly0, 130.0f, 30.0f},
                                  TextFormat("GUARDAR L%d", vis_look_slot_ + 1), false, Color{42, 165, 92, 255})) {
            const VisualLook snap = car->CaptureLook();
            car->looks[static_cast<size_t>(vis_look_slot_)] = snap;
            saved_car->looks[static_cast<size_t>(vis_look_slot_)] = snap;
            if (!sim_on_) save_mgr.Save(save);
            ShowToast(TextFormat("Visual guardado no LOOK %d!", vis_look_slot_ + 1), look::kVolt);
            audio.TriggerUiClick();
        }

        for (int i = 0; i < kVisRows; ++i) {
            Rectangle row{panel.x + 14.0f, panel.y + 44.0f + i * 48.0f, panel.width - 28.0f, 43.0f};
            Color bg = (i == 0)
                ? ((vis_row_idx_ == 0) ? Color{54, 42, 86, 248} : Color{32, 26, 52, 238})
                : ((vis_row_idx_ == i) ? Color{36, 52, 78, 245} : Color{22, 26, 36, 230});
            DrawRectangleRec(row, bg);
            if (vis_row_idx_ == i) DrawRectangleLinesEx(row, 2.0f, look::kVolt);

            if (i == 0) {
                const BodyKitDef* kit = kit_at > 0 ? db.FindBodyKit(car->bodykit_preset) : nullptr;
                const bool owned = kit == nullptr || kit->style == saved_car->bodykit_preset ||
                                   saved_car->unlocked_items.count("bodykit_" + std::to_string(kit->style)) > 0;
                DrawText("BODY KIT COMPLETO", static_cast<int>(row.x + 12), static_cast<int>(row.y + 13), 15, Color{255, 215, 75, 255});
                const char* kit_name = kit != nullptr ? kit->name.c_str() : "Carroçaria de origem";
                const std::string k_txt = owned ? TextFormat("[%d/%d] %s", kit_at, kit_count, kit_name)
                                                : TextFormat("[%d/%d] %s (+$%d)", kit_at, kit_count, kit_name, kit->price);
                DrawTextFit(k_txt, row.x + 178.0f, row.y + 12.0f, 16, row.width - 270.0f, Color{100, 240, 165, 255});
            } else {
                int ci = i - 1;
                int st_v = *cats[ci].field;
                std::string key = std::string(cats[ci].json_cat) + "_" + std::to_string(st_v);
                bool owned = (st_v == 0 || saved_car->unlocked_items.count(key) > 0);
                DrawText(cats[ci].label, static_cast<int>(row.x + 12), static_cast<int>(row.y + 13), 15, RAYWHITE);
                std::string p_name;
                if (i == kSpoilerRow && st_v >= 2 && cur_cdef != nullptr && HasSpoilerArt()) {
                    if (const SpoilerItem* sp = db.FindSpoilerFor(*cur_cdef, st_v)) {
                        p_name = owned ? sp->name : std::string(TextFormat("%s (+$%d)", sp->name.c_str(), sp->price));
                    }
                } else if (cats[ci].aero_group != nullptr && st_v >= 10 && HasAeroArt(cats[ci].aero_group)) {
                    if (const SpoilerItem* ap = db.FindAeroPart(cats[ci].aero_group, st_v)) {
                        p_name = owned ? ap->name : std::string(TextFormat("%s (+$%d)", ap->name.c_str(), ap->price));
                    }
                }
                if (p_name.empty()) {
                    const VisualPartDef* vp = db.FindVisualPart(cats[ci].json_cat, st_v);
                    p_name = (st_v == 0 && kit_at > 0 && i <= 5) ? std::string("Do Body Kit (+ [A] adicionar)")
                        : (!vp ? std::string("OEM")
                               : (owned ? std::string(vp->name)
                                        : std::string(TextFormat("%s (+$%d)", vp->name.c_str(), vp->price))));
                }
                if (in_kit(i)) p_name = "Incluído no kit";
                DrawTextFit(p_name, row.x + 178.0f, row.y + 12.0f, 16, row.width - 270.0f, in_kit(i) ? Color{128, 140, 164, 255} : Color{250, 210, 60, 255});
                const Rectangle name_area{row.x, row.y, row.width - 90.0f, row.height};
                if (!show_cart_modal_ && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), name_area)) {
                    vis_row_idx_ = i;
                    if (i == kRimsRow) open_picker = true;
                    else if (i == kSpoilerRow && HasSpoilerArt()) open_spoiler_picker = true;
                    else if (cats[ci].aero_group != nullptr && HasAeroArt(cats[ci].aero_group)) open_aero_kind = cats[ci].aero_kind;
                }
            }

            if (DrawInteractiveButton(Rectangle{row.x + row.width - 82.0f, row.y + 5.0f, 34.0f, 33.0f}, "<", false)) {
                vis_row_idx_ = i;
                cycle_part(i, -1);
            }
            if (DrawInteractiveButton(Rectangle{row.x + row.width - 42.0f, row.y + 5.0f, 34.0f, 33.0f}, ">", false)) {
                vis_row_idx_ = i;
                cycle_part(i, +1);
            }
        }
        if (open_aero_kind > 0) {
            aero_picker_kind_ = open_aero_kind;
            aero_fit_row_ = -1;
            const int cur_s = open_aero_kind == 1 ? car->front_bumper_style : (open_aero_kind == 2 ? car->rear_bumper_style : (open_aero_kind == 3 ? car->side_skirt_style : car->exhaust_visual_style));
            aero_cursor_ = std::max(0, cur_s - 10);
            audio.TriggerUiClick();
        }
        if (open_spoiler_picker && cur_cdef != nullptr) {
            show_spoiler_picker_ = true;
            spoiler_fit_row_ = -1;
            spoiler_cursor_ = std::max(0, car->spoiler_style - 2);
            audio.TriggerUiClick();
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
    } else if (vis_tab_idx_ == 4) {
        // What is chosen here is only seen, the car runs exactly the same
        constexpr int kRows = 2;
        constexpr float kStep = 5.0f;
        if (in.nav_up || in.nav_down) { vis_row_idx_ = (vis_row_idx_ + 1) % kRows; audio.TriggerUiClick(); }
        const float x = panel.x + 16.0f;
        const float w = panel.width - 32.0f;
        const CarDef* def = db.FindCar(car->car_id);
        const float room = def != nullptr ? std::floor(CarRenderer::DropRoomMm(*def, *car)) : 0.0f;
        const float way = in.nav_right ? 1.0f : (in.nav_left ? -1.0f : 0.0f);
        float drop = std::min(car->drop_mm, room), moved = 0.0f;
        if (vis_row_idx_ == 0 && way != 0.0f) car->drop_mm = drop = std::clamp(std::round(drop / kStep + way) * kStep, 0.0f, room);
        if (DrawSliderRow(Rectangle{x, panel.y + 16.0f, w, 46.0f}, "Rebaixar", TextFormat("%.0f mm", drop), room > 0.0f ? drop / room : 0.0f, vis_row_idx_ == 0, moved)) {
            vis_row_idx_ = 0;
            car->drop_mm = std::min(std::round(moved * room / kStep) * kStep, room);
        }
        const Rectangle reset{x, panel.y + 72.0f, w, 44.0f};
        if (vis_row_idx_ == 1) DrawFocusRow(reset);
        if (DrawInteractiveButton(reset, "Repor como saiu da fábrica", false, Color{96, 72, 150, 255}) || (vis_row_idx_ == 1 && in.confirm)) {
            car->drop_mm = 0.0f;
            audio.TriggerUiClick();
        }
        DrawTextFit("É só para a vista: não muda os tempos, a aderência nem a classe.", x + 4.0f, panel.y + 132.0f, 15, w, Color{165, 180, 205, 255});
        DrawTextFit("Quanto dá para rebaixar depende do carro, do kit e das rodas.", x + 4.0f, panel.y + 154.0f, 15, w, Color{165, 180, 205, 255});
    } else {
        constexpr int kRows = 10;
        if (in.nav_up) { vis_row_idx_ = (vis_row_idx_ + kRows - 1) % kRows; audio.TriggerUiClick(); }
        if (in.nav_down) { vis_row_idx_ = (vis_row_idx_ + 1) % kRows; audio.TriggerUiClick(); }
        const float x = panel.x + 16.0f;
        const float w = panel.width - 32.0f;
        float step = in.nav_right ? 0.04f : (in.nav_left ? -0.04f : 0.0f);
        float out_n = 0.0f;
        const bool toggle = in.confirm || in.nav_left || in.nav_right;

        auto cycle_row = [&](int row_idx, float ry, const char* label, const char* val_text, int& field, int count, Color val_col) {
            field = std::clamp(field, 0, count - 1);
            const Rectangle r{x, ry, w, 38.0f};
            DrawRectangleRec(r, vis_row_idx_ == row_idx ? Color{22, 24, 32, 246} : Color{11, 12, 16, 236});
            DrawRectangleLinesEx(r, vis_row_idx_ == row_idx ? 1.8f : 1.0f, vis_row_idx_ == row_idx ? look::kVolt : Color{62, 66, 78, 220});
            if (vis_row_idx_ == row_idx) DrawRectangleRec(Rectangle{r.x, r.y, 4.0f, r.height}, look::kVolt);
            DrawText(label, static_cast<int>(r.x + 12.0f), static_cast<int>(r.y + 11.0f), 15, RAYWHITE);
            DrawTextFit(val_text, r.x + 152.0f, r.y + 10.0f, 15, r.width - 242.0f, val_col);
            int dir = (vis_row_idx_ == row_idx) ? ((in.nav_right || in.confirm ? 1 : 0) - (in.nav_left ? 1 : 0)) : 0;
            if (DrawInteractiveButton(Rectangle{r.x + r.width - 82.0f, r.y + 3.5f, 34.0f, 31.0f}, "<", false)) {
                vis_row_idx_ = row_idx;
                dir = -1;
            }
            if (DrawInteractiveButton(Rectangle{r.x + r.width - 42.0f, r.y + 3.5f, 34.0f, 31.0f}, ">", false)) {
                vis_row_idx_ = row_idx;
                dir = +1;
            }
            if (dir != 0) {
                field = (field + dir + count) % count;
                audio.TriggerUiClick();
            }
        };

        const CarDef* wheel_car = db.FindCar(car->car_id);
        const ChassisDef& ch = wheel_car->chassis;
        const float max_rim = static_cast<float>(ch.MaxRim());
        const int rim_before = car->rim_size_inch;
        float rim_norm = (car->rim_size_inch - 10.0f) / (max_rim - 10.0f);
        if (vis_row_idx_ == 0 && step != 0.0f) rim_norm = std::clamp(rim_norm + (step > 0.0f ? 1.0f : -1.0f) / (max_rim - 10.0f), 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{x, panel.y + 12.0f, w, 38.0f}, "Tamanho da jante", TextFormat("%d\"", car->rim_size_inch), rim_norm, vis_row_idx_ == 0, out_n)) rim_norm = out_n;
        car->rim_size_inch = static_cast<int>(std::round(10.0f + rim_norm * (max_rim - 10.0f)));

        // The profile adds or takes rubber around the rim, as far as the wheel arches allow
        const float prof_lo = ch.MinProfile(car->rim_size_inch);
        const float prof_hi = std::max(prof_lo + 0.01f, ch.MaxProfile(car->rim_size_inch));
        if (car->rim_size_inch != rim_before) {
            car->tire_profile += (ch.RimRadius(rim_before) - ch.RimRadius(car->rim_size_inch)) / (ch.tire_width_mm * 0.001f);
        }
        car->tire_profile = std::clamp(car->tire_profile, prof_lo, prof_hi);
        float prof_norm = (car->tire_profile - prof_lo) / (prof_hi - prof_lo);
        if (vis_row_idx_ == 1 && step != 0.0f) prof_norm = std::clamp(prof_norm + step, 0.0f, 1.0f);
        if (DrawSliderRow(Rectangle{x, panel.y + 56.0f, w, 38.0f}, "Perfil do pneu",
                          TextFormat("%.0f / %.0f R%d", ch.tire_width_mm, car->tire_profile * 100.0f, car->rim_size_inch), prof_norm, vis_row_idx_ == 1, out_n)) prof_norm = out_n;
        car->tire_profile = prof_lo + prof_norm * (prof_hi - prof_lo);

        static constexpr const char* kTireStyleNames[9] = {
            "Automático (OEM / Drag)", "Borracha Lisa (Stealth)", "Letras Brancas Racing",
            "Letras Amarelas Drag Pro", "Letras Lima Ácido", "Letras Vermelhas Sport",
            "Faixa Branca (Whitewall)", "Faixa Vermelha (Redline)", "Faixa Lima (Voltline)"
        };
        cycle_row(2, panel.y + 100.0f, "Estilo de pneu", kTireStyleNames[std::clamp(car->tire_style, 0, 8)], car->tire_style, 9, look::kVolt);

        // Rim color + quick reset to factory finish
        if (DrawColorRow(Rectangle{x, panel.y + 144.0f, w - 104.0f, 40.0f}, "Cor das jantes", car->rim_painted ? ColorName(db, car->rim_color) : std::string("Original"),
                         car->rim_color, vis_row_idx_ == 3) || (vis_row_idx_ == 3 && in.confirm)) {
            vis_row_idx_ = 3;
            car->rim_painted = true;
            open_color(ColorTarget::RIMS);
        }
        const bool factory = vis_row_idx_ == 3 && (in.nav_left || in.nav_right);  // left or right on a controller goes back to the finish of the wheel
        if (DrawInteractiveButton(Rectangle{x + w - 98.0f, panel.y + 144.0f, 98.0f, 40.0f}, in.using_gamepad && vis_row_idx_ == 3 ? "< ORIG. >" : "ORIG.", !car->rim_painted, Color{96, 72, 150, 255}) || factory) {
            car->rim_painted = false;
            audio.TriggerUiClick();
        }

        static constexpr const char* kCaliperNames[8] = {
            "Automático (Travões)", "Vermelho Brembo", "Amarelo Cerâmica", "Lima Ácido",
            "Azul Motorsport", "Dourado Anodizado", "Roxo Racing", "Branco Pista"
        };
        cycle_row(4, panel.y + 190.0f, "Pinças de travão", kCaliperNames[std::clamp(car->caliper_style, 0, 7)], car->caliper_style, 8, look::kIce);

        static constexpr const char* kHeadlightNames[7] = {
            "Automático (Ótica)", "Branco Xenon LED", "Amarelo JDM / Le Mans",
            "Azul Gelo", "Vermelho Demon", "Lima Ácido", "Roxo UV"
        };
        cycle_row(5, panel.y + 236.0f, "Cor dos faróis", kHeadlightNames[std::clamp(car->headlight_color, 0, 6)], car->headlight_color, 7, look::kVolt);

        if (vis_row_idx_ == 6) DrawFocusRow(Rectangle{x, panel.y + 284.0f, w, 38.0f});
        if (DrawInteractiveButton(Rectangle{x, panel.y + 284.0f, w, 38.0f}, car->neon_enabled ? "Néon por baixo: LIGADO" : "Néon por baixo: DESLIGADO",
                                  car->neon_enabled, Color{0, 175, 225, 255}) || (vis_row_idx_ == 6 && toggle)) {
            car->neon_enabled = !car->neon_enabled;
            audio.TriggerUiClick();
        }
        if (DrawColorRow(Rectangle{x, panel.y + 328.0f, w, 40.0f}, "Cor do néon", ColorName(db, car->neon_color), car->neon_color, vis_row_idx_ == 7) ||
            (vis_row_idx_ == 7 && in.confirm)) {
            vis_row_idx_ = 7;
            car->neon_enabled = true;
            open_color(ColorTarget::NEON);
        }
        static constexpr const char* kNeonModeNames[4] = {
            "Fixo (Contínuo)", "Respiração Suave", "Reativo às RPM", "Estrobo Street"
        };
        cycle_row(8, panel.y + 374.0f, "Modo do néon", kNeonModeNames[std::clamp(car->neon_mode, 0, 3)], car->neon_mode, 4, look::kIce);

        static constexpr const char* kFlameNames[5] = {
            "Realista (Laranja / Azul)", "Metanol Azul Puro", "Titânio Violeta",
            "Verde Tóxico Ácido", "Diesel Fumo Extra-Denso"
        };
        static constexpr Color kFlameColors[5] = {
            Color{255, 175, 62, 255}, Color{62, 215, 255, 255}, Color{218, 92, 255, 255},
            Color{212, 255, 0, 255}, Color{176, 184, 198, 255}
        };
        cycle_row(9, panel.y + 420.0f, "Estilo de chamas", kFlameNames[std::clamp(car->flame_style, 0, 4)], car->flame_style, 5, kFlameColors[std::clamp(car->flame_style, 0, 4)]);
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
    RenderDraftCheckoutUi(db, save, save_mgr, *saved_car, draft_car_, show_cart_modal_, sim_on_, exit_garage,
                          audio, toast_msg, toast_col, raw_in, sw, sh);
    if (!toast_msg.empty()) ShowToast(toast_msg, toast_col);
    if (exit_garage) screen_ = parent_;
}

void UiScreens::HandleDynoRoom(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                               EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                               DynoSimulator& dyno_sim, float dt, int sw, int sh) {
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
    pose.rpm_norm = std::clamp((dyno_sim.CurrentRpm() - dyno_sim.Stats().idle_rpm) / std::max(1000.0f, dyno_sim.Stats().redline_rpm - dyno_sim.Stats().idle_rpm), 0.0f, 1.0f);
    CarRenderAnchors anc = car_renderer.DrawCarShowroom(db, *car, pose);
    UpdateAndDrawShowroomExhaust(*car, dyno_sim.Stats(), anc, dyno_sim.CurrentRpm(), dyno_sim.IsRunning() ? 1.0f : 0.0f,
                                 dyno_sim.JustBackfired() || (dyno_sim.IsRunning() && dyno_sim.NitroEnabled()), dt);

    // Controls bottom-left: Start Pull + Nitro + Live Quick Boost - / +
    const bool has_boost = dyno_sim.Stats().max_boost_bar > 0.05f;
    const float btn_y = sh * 0.74f;
    const float start_w = has_boost ? 182.0f : 265.0f;
    const float nos_w = has_boost ? 156.0f : 275.0f;
    if (DrawInteractiveButton(Rectangle{55.0f, btn_y, start_w, 48.0f}, in.using_gamepad ? "[A] TESTAR" : "INICIAR TESTE", true, Color{225, 95, 28, 255}) || in.confirm) {
        dyno_sim.Configure(db, *car, dyno_sim.NitroEnabled());
        dyno_sim.StartPull();
    }
    bool has_nos = (car->nos_id != "nos_none");
    if (DrawInteractiveButton(Rectangle{55.0f + start_w + 8.0f, btn_y, nos_w, 48.0f},
                              (std::string(in.using_gamepad ? "[X] " : "") + (dyno_sim.NitroEnabled() ? "NITRO: ON" : "NITRO: OFF")).c_str(),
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
    if (has_boost) {
        const float bx = 55.0f + start_w + nos_w + 16.0f;
        const float bw = 603.0f - bx;
        const Rectangle bstrip{bx, btn_y, bw, 48.0f};
        look::Box(bstrip, Color{10, 12, 18, 240}, look::kIce, 1.3f);
        bool bchg = false;
        if (DrawInteractiveButton(Rectangle{bx + 4.0f, btn_y + 5.0f, 38.0f, 38.0f}, "-", false, Color{58, 92, 165, 255}) || in.nav_left) {
            car->tuning.boost_target_bar = std::clamp(car->tuning.boost_target_bar - 0.10f, 0.0f, dyno_sim.Stats().max_boost_bar);
            bchg = true;
        }
        if (DrawInteractiveButton(Rectangle{bx + bw - 42.0f, btn_y + 5.0f, 38.0f, 38.0f}, "+", false, Color{58, 92, 165, 255}) || in.nav_right) {
            car->tuning.boost_target_bar = std::clamp(car->tuning.boost_target_bar + 0.10f, 0.0f, dyno_sim.Stats().max_boost_bar);
            bchg = true;
        }
        DrawTextCentered("BOOST", bx + bw * 0.5f, btn_y + 6.0f, 11, bw - 88.0f, look::kSoft);
        DrawTextCentered(TextFormat("%.2f bar", car->tuning.boost_target_bar), bx + bw * 0.5f, btn_y + 21.0f, 17, bw - 88.0f, look::kIce);
        if (bchg) {
            if (!sim_on_) save_mgr.Save(save);
            dyno_sim.Configure(db, *car, dyno_sim.NitroEnabled());
            dyno_sim.StartPull();
            audio.TriggerUiClick();
        }
    }

    // Concept B Kinetic Street Dyno Telemetry Cards
    const float card_y = sh * 0.825f;
    const float card_h = 104.0f;
    auto dyno_card = [&](float x, float w, const char* lbl, const std::string& big, const std::string& sub, Color acc) {
        const Rectangle r{x, card_y, w, card_h};
        look::Box(r, Color{9, 10, 13, 238}, Color{255, 255, 255, 110}, 1.3f);
        DrawRectangleRec(Rectangle{r.x, r.y, 4.0f, r.height}, acc);
        DrawText(lbl, static_cast<int>(r.x + 12.0f), static_cast<int>(r.y + 10.0f), 12, look::kSoft);
        look::DisplayFit(big, r.x + 12.0f, r.y + 28.0f, 34, r.width - 20.0f, acc, 16, true);
        DrawTextFit(sub, r.x + 12.0f, r.y + 74.0f, 13, r.width - 20.0f, Color{196, 200, 212, 240});
    };
    dyno_card(55.0f, 174.0f, "RPM // BOOST", TextFormat("%.0f", dyno_sim.CurrentRpm()), TextFormat("Boost %.2f bar", dyno_sim.CurrentBoostBar()), RAYWHITE);
    dyno_card(237.0f, 178.0f, "PICO POTÊNCIA", TextFormat("%.1f CV", dyno_sim.PeakHp()), TextFormat("@ %.0f RPM", dyno_sim.PeakHpRpm()), look::kVolt);
    dyno_card(423.0f, 180.0f, "PICO BINÁRIO", TextFormat("%.1f NM", dyno_sim.PeakTorqueNm()), TextFormat("@ %.0f RPM", dyno_sim.PeakTorqueRpm()), look::kCrimson);

    // Optional 2nd Garage Car Comparator
    std::vector<const OwnedCar*> others;
    const OwnedCar* cmp_car = nullptr;
    for (const OwnedCar& g : save.garage) {
        if (g.uid == car->uid) continue;
        others.push_back(&g);
        if (g.uid == dyno_compare_uid_) cmp_car = &g;
    }
    if (cmp_car == nullptr) dyno_compare_uid_ = 0;

    // Real-Time Concept B Dyno Graph Panel on Right (Acid Volt Lime HP + Electric Magenta Torque + Optional 2nd Car Overlay)
    Rectangle gbox{636.0f, 74.0f, 618.0f, 622.0f};
    look::Box(gbox, Color{9, 10, 13, 244}, Color{255, 255, 255, 125}, 1.5f);

    look::DisplayText("CURVAS DE POTÊNCIA", gbox.x + 18.0f, gbox.y + 12.0f, 22, RAYWHITE, true);
    if (!others.empty()) {
        std::string cmp_lbl = "COMPARAR: OFF";
        if (cmp_car != nullptr) {
            const CarDef* cd = db.FindCar(cmp_car->car_id);
            cmp_lbl = "VS: " + (!cmp_car->nickname.empty() ? cmp_car->nickname : (cd != nullptr ? cd->name : std::string("Carro")));
        }
        if (DrawInteractiveButton(Rectangle{gbox.x + 286.0f, gbox.y + 10.0f, 314.0f, 28.0f}, cmp_lbl.c_str(), cmp_car != nullptr, look::kIce) || in.y_pressed) {
            if (dyno_compare_uid_ == 0) {
                dyno_compare_uid_ = others.front()->uid;
            } else {
                size_t idx = 0;
                for (; idx < others.size(); ++idx) if (others[idx]->uid == dyno_compare_uid_) break;
                dyno_compare_uid_ = (idx + 1 < others.size()) ? others[idx + 1]->uid : 0;
            }
            cmp_car = nullptr;
            for (const OwnedCar* o : others) if (o->uid == dyno_compare_uid_) cmp_car = o;
            audio.TriggerUiClick();
        }
    }

    // Legend row
    look::SkewBlade(Rectangle{gbox.x + 20.0f, gbox.y + 44.0f, 14.0f, 9.0f}, 4.0f, look::kVolt);
    DrawText("CV ATUAL", static_cast<int>(gbox.x + 38.0f), static_cast<int>(gbox.y + 42.0f), 12, look::kVolt);
    look::SkewBlade(Rectangle{gbox.x + 116.0f, gbox.y + 44.0f, 14.0f, 9.0f}, 4.0f, look::kCrimson);
    DrawText("NM ATUAL", static_cast<int>(gbox.x + 134.0f), static_cast<int>(gbox.y + 42.0f), 12, look::kCrimson);
    if (cmp_car != nullptr) {
        look::SkewBlade(Rectangle{gbox.x + 224.0f, gbox.y + 44.0f, 14.0f, 9.0f}, 4.0f, look::kIce);
        DrawText("CV COMPARADO", static_cast<int>(gbox.x + 242.0f), static_cast<int>(gbox.y + 42.0f), 12, look::kIce);
        look::SkewBlade(Rectangle{gbox.x + 356.0f, gbox.y + 44.0f, 14.0f, 9.0f}, 4.0f, Color{255, 204, 72, 255});
        DrawText("NM COMPARADO", static_cast<int>(gbox.x + 374.0f), static_cast<int>(gbox.y + 42.0f), 12, Color{255, 204, 72, 255});
    }

    // Sample comparison car curve if selected
    struct CmpPt { float rpm, hp, tq; };
    std::vector<CmpPt> cmp_pts;
    ComputedCarStats cmp_stats{};
    if (cmp_car != nullptr) {
        cmp_stats = db.ComputeCarStats(*cmp_car);
        const ForcedInductionDef* cfi = db.FindForcedInduction(cmp_car->fi_id);
        const float target_b = std::clamp(cmp_car->tuning.boost_target_bar, 0.0f, cmp_stats.max_boost_bar);
        constexpr int kSteps = 48;
        cmp_pts.reserve(kSteps + 1);
        for (int i = 0; i <= kSteps; ++i) {
            const float f = static_cast<float>(i) / static_cast<float>(kSteps);
            const float r = cmp_stats.idle_rpm + f * (cmp_stats.redline_rpm - cmp_stats.idle_rpm);
            float b = 0.0f;
            if (target_b > 0.01f) {
                float min_r = (cfi != nullptr && cfi->type != "STOCK") ? cfi->min_spool_rpm_ratio : 0.26f;
                min_r *= cmp_stats.spool_lag;
                const float sp_start = cmp_stats.idle_rpm + (cmp_stats.redline_rpm - cmp_stats.idle_rpm) * min_r;
                float n = std::clamp((r - sp_start) / std::max(700.0f, cmp_stats.redline_rpm * 0.35f), 0.0f, 1.0f);
                if (cmp_stats.has_supercharger) n = 0.3f + 0.7f * f;
                b = target_b * n;
            }
            const float tq = db.SampleEngineTorqueNm(*cmp_car, r, b, false);
            const float hp = (tq * r) / 7127.0f;
            cmp_pts.push_back(CmpPt{r, hp, tq});
        }
    }

    Rectangle plot{gbox.x + 58.0f, gbox.y + 64.0f, gbox.width - 84.0f, gbox.height - 114.0f};
    DrawRectangleRec(plot, Color{6, 7, 10, 255});
    DrawRectangleLinesEx(plot, 1.0f, Color{58, 62, 74, 220});

    float min_rpm = dyno_sim.Stats().idle_rpm;
    float max_rpm = std::max(min_rpm + 1000.0f, dyno_sim.Stats().redline_rpm);
    float y_max = std::max({300.0f, dyno_sim.Stats().peak_hp * 1.38f, dyno_sim.Stats().peak_torque_nm * 1.35f,
                            dyno_sim.PeakHp() * 1.15f, dyno_sim.PeakTorqueNm() * 1.15f});
    if (cmp_car != nullptr) {
        min_rpm = std::min(min_rpm, cmp_stats.idle_rpm);
        max_rpm = std::max(max_rpm, cmp_stats.redline_rpm);
        y_max = std::max({y_max, cmp_stats.peak_hp * 1.25f, cmp_stats.peak_torque_nm * 1.25f});
    }
    y_max = std::ceil(y_max / 100.0f) * 100.0f;

    for (int gy = 0; gy <= 5; ++gy) {
        float py = plot.y + plot.height - (gy / 5.0f) * plot.height;
        DrawRectangle(static_cast<int>(plot.x), static_cast<int>(py), static_cast<int>(plot.width), 1, Color{42, 45, 54, 180});
        DrawText(TextFormat("%.0f", (gy / 5.0f) * y_max), static_cast<int>(plot.x - 46), static_cast<int>(py - 7), 12, Color{158, 164, 176, 255});
    }
    for (int gx = 0; gx <= 6; ++gx) {
        float px = plot.x + (gx / 6.0f) * plot.width;
        DrawRectangle(static_cast<int>(px), static_cast<int>(plot.y), 1, static_cast<int>(plot.height), Color{42, 45, 54, 150});
        float r_lbl = min_rpm + (gx / 6.0f) * (max_rpm - min_rpm);
        DrawText(TextFormat("%.0f", r_lbl), static_cast<int>(px - 16), static_cast<int>(plot.y + plot.height + 8), 12, Color{158, 164, 176, 255});
    }
    DrawText("ROTAÇÕES POR MINUTO (RPM)", static_cast<int>(plot.x + plot.width * 0.34f), static_cast<int>(plot.y + plot.height + 28), 13, look::kSoft);

    if (const float vtec = dyno_sim.Stats().vtec_rpm; vtec > min_rpm && vtec < max_rpm) {
        const float px = plot.x + (vtec - min_rpm) / (max_rpm - min_rpm) * plot.width;
        const bool in_now = dyno_sim.IsRunning() && dyno_sim.CurrentRpm() >= vtec;
        const Color c = in_now ? look::kCrimson : Color{210, 80, 120, 255};
        for (float py = plot.y + 26.0f; py < plot.y + plot.height; py += 12.0f) DrawLineEx(Vector2{px, py}, Vector2{px, std::min(py + 6.0f, plot.y + plot.height)}, 1.6f, c);
        DrawTextCentered(TextFormat("VTEC %.0f", vtec), px, plot.y + 6.0f, 15, 130.0f, c);
    }

    const float base_y = plot.y + plot.height;
    // Draw comparison car curves behind active car
    for (size_t i = 1; i < cmp_pts.size(); ++i) {
        const float x0 = plot.x + ((cmp_pts[i - 1].rpm - min_rpm) / (max_rpm - min_rpm)) * plot.width;
        const float x1 = plot.x + ((cmp_pts[i].rpm - min_rpm) / (max_rpm - min_rpm)) * plot.width;
        const float hp0 = base_y - (cmp_pts[i - 1].hp / y_max) * plot.height;
        const float hp1 = base_y - (cmp_pts[i].hp / y_max) * plot.height;
        const float tq0 = base_y - (cmp_pts[i - 1].tq / y_max) * plot.height;
        const float tq1 = base_y - (cmp_pts[i].tq / y_max) * plot.height;
        if (i % 2 == 1) DrawLineEx(Vector2{x0, tq0}, Vector2{x1, tq1}, 2.0f, Color{255, 204, 72, 185});
        DrawLineEx(Vector2{x0, hp0}, Vector2{x1, hp1}, 2.4f, Color{64, 212, 255, 215});
    }

    const auto& pts = dyno_sim.Samples();
    Vector2 peak_hp_pt{}, peak_tq_pt{};
    float best_hp = -1.0f, best_tq = -1.0f;
    for (size_t i = 1; i < pts.size(); ++i) {
        float x0 = plot.x + ((pts[i - 1].rpm - min_rpm) / (max_rpm - min_rpm)) * plot.width;
        float x1 = plot.x + ((pts[i].rpm - min_rpm) / (max_rpm - min_rpm)) * plot.width;

        float tq_y0 = base_y - (pts[i - 1].torque_nm / y_max) * plot.height;
        float tq_y1 = base_y - (pts[i].torque_nm / y_max) * plot.height;
        DrawTriangle(Vector2{x0, base_y}, Vector2{x1, base_y}, Vector2{x1, tq_y1}, Color{255, 31, 110, 28});
        DrawTriangle(Vector2{x0, base_y}, Vector2{x1, tq_y1}, Vector2{x0, tq_y0}, Color{255, 31, 110, 28});

        float hp_y0 = base_y - (pts[i - 1].power_hp / y_max) * plot.height;
        float hp_y1 = base_y - (pts[i].power_hp / y_max) * plot.height;
        DrawTriangle(Vector2{x0, base_y}, Vector2{x1, base_y}, Vector2{x1, hp_y1}, Color{212, 255, 0, 32});
        DrawTriangle(Vector2{x0, base_y}, Vector2{x1, hp_y1}, Vector2{x0, hp_y0}, Color{212, 255, 0, 32});

        DrawLineEx(Vector2{x0, tq_y0}, Vector2{x1, tq_y1}, 3.0f, look::kCrimson);
        DrawLineEx(Vector2{x0, hp_y0}, Vector2{x1, hp_y1}, 3.4f, look::kVolt);

        if (pts[i].power_hp > best_hp) { best_hp = pts[i].power_hp; peak_hp_pt = {x1, hp_y1}; }
        if (pts[i].torque_nm > best_tq) { best_tq = pts[i].torque_nm; peak_tq_pt = {x1, tq_y1}; }
    }
    if (best_tq > 0.0f) {
        DrawCircleV(peak_tq_pt, 7.5f, look::Faint(look::kCrimson, 0.30f));
        DrawCircleV(peak_tq_pt, 4.0f, look::kCrimson);
    }
    if (best_hp > 0.0f) {
        DrawCircleV(peak_hp_pt, 8.0f, look::Faint(look::kVolt, 0.32f));
        DrawCircleV(peak_hp_pt, 4.2f, look::kVolt);
    }
    if (cmp_car != nullptr) {
        const float my_hp = dyno_sim.PeakHp() > 1.0f ? dyno_sim.PeakHp() : dyno_sim.Stats().peak_hp;
        const float my_tq = dyno_sim.PeakTorqueNm() > 1.0f ? dyno_sim.PeakTorqueNm() : dyno_sim.Stats().peak_torque_nm;
        const float dhp = my_hp - cmp_stats.peak_hp;
        const float dtq = my_tq - cmp_stats.peak_torque_nm;
        const Rectangle dbox{plot.x + plot.width - 252.0f, plot.y + 8.0f, 244.0f, 44.0f};
        DrawRectangleRec(dbox, Color{10, 12, 18, 226});
        DrawRectangleLinesEx(dbox, 1.2f, look::kIce);
        DrawTextFit(TextFormat("DIFERENÇA: %+.0f CV  //  %+.0f NM", dhp, dtq), dbox.x + 8.0f, dbox.y + 6.0f, 13, dbox.width - 16.0f, dhp >= 0.0f ? look::kVolt : look::kCrimson);
        DrawTextFit(TextFormat("Outro: %.0f CV / %.0f NM / %.0f kg", cmp_stats.peak_hp, cmp_stats.peak_torque_nm, cmp_stats.total_weight_kg),
                    dbox.x + 8.0f, dbox.y + 24.0f, 12, dbox.width - 16.0f, look::kSoft);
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
        if (std::abs(race_session.TargetDistanceM() - kTwoMileM) < 1.0f) {
            const float two = tel.finish_time_sec - tel.reaction_time_sec;
            if (player_car->best_two_mile_sec <= 0.0f || two < player_car->best_two_mile_sec) player_car->best_two_mile_sec = two;
        }
        if (tel.mark_sec[1] > 0.0f &&
            (player_car->best_0_100_sec <= 0.0f || tel.mark_sec[1] < player_car->best_0_100_sec)) {
            player_car->best_0_100_sec = tel.mark_sec[1];
        }
        player_car->best_trap_kmh = std::max(player_car->best_trap_kmh, std::max(tel.finish_speed_kmh, tel.peak_speed_kmh));
    }

    // Evaluate Car Mastery goals (4 goals: 5 wins, sub-ET target, trap speed target, giant killer)
    auto eval_mastery = [&](OwnedCar* car) {
        if (car == nullptr) return;
        const int before = car->MasteryGoals();
        const int my_idx = IndexOf(db, *car);
        const int cls = std::clamp(static_cast<int>(ClassOf(my_idx)), 0, 6);
        static constexpr float kTargetEt[7] = {14.2f, 12.6f, 11.2f, 10.0f, 8.9f, 7.8f, 6.9f};
        static constexpr float kTargetKmh[7] = {155.0f, 180.0f, 205.0f, 230.0f, 260.0f, 295.0f, 335.0f};
        if (!tel.false_start_red_light && race_session.Player().finished && race_event_ != RaceEvent::ROLL) {
            if (tel.time_quarter_sec > 0.0f && tel.time_quarter_sec <= kTargetEt[cls]) car->mastery_sub_et = true;
            if (tel.finish_speed_kmh >= kTargetKmh[cls]) car->mastery_speed = true;
        }
        if (reward_summary_.player_won && race_session.HasOpponent()) {
            if (IndexOf(db, active_rival_car_) >= my_idx + 15) car->mastery_giant_killer = true;
        }
        if (car->MasteryGoals() > before) {
            ShowToast(car->IsLegend()
                          ? "MAESTRIA LENDA! Este carro agora rende +10% em todas as vitórias!"
                          : std::string("MAESTRIA SUBIU: ") + car->MasteryLabel() + TextFormat(" (%d/4)", car->MasteryGoals()),
                      look::kGold);
        }
    };

    // Reactive rival personality quote based on how the race ended
    auto make_rival_quote = [&]() {
        if (!race_session.HasOpponent()) return;
        const VehicleSimState& p = race_session.Player();
        const float margin = PhotoFinishMargin(race_session);
        if (p.telemetry.false_start_red_light) {
            rival_post_quote_ = active_rival_.name + ": \"Calma com o pedal! Queimaste o semáforo!\"";
        } else if (p.engine_blown) {
            rival_post_quote_ = active_rival_.name + ": \"Fumo a mais no capô... baixa a pressão desse turbo!\"";
        } else if (reward_summary_.player_won) {
            if (nemesis_active_) {
                rival_post_quote_ = active_rival_.name + ": \"Desta vez fechaste-me a boca. Respeito.\"";
            } else if (margin >= 0.0f && margin < 0.05f) {
                rival_post_quote_ = active_rival_.name + ": \"Por milésimos! Quero desforra já a seguir!\"";
            } else if (IndexOf(db, active_rival_car_) >= IndexOf(db, race_car_) + 15) {
                rival_post_quote_ = active_rival_.name + ": \"Como é que um carro dessa classe me passou?!\"";
            } else {
                rival_post_quote_ = active_rival_.name + ": \"Boa puxada... mas não fiques confortável.\"";
            }
        } else {
            const auto lost = save.rival_losses.find(active_rival_.id);
            if (lost != save.rival_losses.end() && lost->second >= 2) {
                rival_post_quote_ = active_rival_.name + ": \"Já vão duas seguidas! Agora sou o teu Nemesis.\"";
            } else if (margin >= 0.0f && margin < 0.05f) {
                rival_post_quote_ = active_rival_.name + ": \"Quase! Faltou-te uma ponta de nariz na meta.\"";
            } else {
                rival_post_quote_ = active_rival_.name + ": \"Volta para a oficina e traz mais cavalos.\"";
            }
        }
    };

    // Legend +10% cash bonus on winning payouts
    auto apply_legend_bonus = [&]() {
        if (player_car != nullptr && player_car->IsLegend() && reward_summary_.player_won && reward_summary_.cash_delta > 0) {
            const int extra = std::max(50, reward_summary_.cash_delta / 10);
            legend_bonus_paid_ = extra;
            reward_summary_.cash_delta += extra;
            save.money += extra;
        }
    };

    if (SettleEvent(db, save, save_mgr, race_session)) {
        if (player_car != nullptr) ++(reward_summary_.player_won ? player_car->wins : player_car->losses);
        apply_legend_bonus();
        eval_mastery(player_car);
        make_rival_quote();
        save_mgr.Save(save);
        return;
    }

    if (active_race_is_bracket_) {
        const int prize = BracketPrize(save);
        if (reward_summary_.player_won) {
            ++save.total_wins;
            if (player_car) player_car->wins++;
            ++save.bracket_round;
            save.money += prize;
            reward_summary_.cash_delta = prize;
            reward_summary_.headline = race_session.OpponentBrokeOut() ? "VITÓRIA: O RIVAL ANDOU DEPRESSA DEMAIS!" : "VITÓRIA NO HANDICAP!";
            apply_legend_bonus();
        } else {
            ++save.total_losses;
            if (player_car) player_car->losses++;
            save.bracket_round = 0;
            reward_summary_.headline = tel.false_start_red_light ? "DERROTA POR FALSA PARTIDA!" : race_session.PlayerBrokeOut() ? "DERROTA: ANDASTE MAIS DEPRESSA DO QUE DISSESTE!" : "DERROTA NO HANDICAP";
        }
        eval_mastery(player_car);
        make_rival_quote();
        save_mgr.Save(save);
        return;
    }

    if (!active_race_is_career_) {
        if (race_session.HasOpponent()) {
            reward_summary_.headline = race_session.Player().engine_blown
                                           ? "O MOTOR ESTOUROU!"
                                           : (tel.false_start_red_light ? "FALSA PARTIDA (RED LIGHT)!"
                                              : (race_session.Player().tire_blown ? "PNEU REBENTADO!"
                                                 : (reward_summary_.player_won ? "VITÓRIA NO DUELO DA GARAGEM!" : "O TEU OUTRO CARRO GANHOU!")));
        } else {
            reward_summary_.headline = race_session.Player().engine_blown
                                           ? "O MOTOR ESTOUROU!"
                                           : (tel.false_start_red_light ? "FALSA PARTIDA (RED LIGHT)!" : race_session.Player().tire_blown ? "PNEU REBENTADO!" : "PISTA LIVRE CONCLUÍDA");
        }
        eval_mastery(player_car);
        save_mgr.Save(save);
        return;
    }

    if (reward_summary_.player_won) {
        save.total_wins++;
        if (player_car) player_car->wins++;
        save.rival_losses.erase(active_rival_.id);
        const bool first_win = save.defeated_rivals.insert(active_rival_.id).second;
        int prize_money = first_win ? active_rival_.cash_reward : active_rival_.cash_reward / 2;
        if (nemesis_active_) {
            prize_money *= 2;
            save.nemesis_rival_id.clear();
            ++save.counters["nemesis_wins"];
        }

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
            reward_summary_.headline = nemesis_active_ ? "NEMESIS DERROTADO! PRÉMIO A DOBRAR (2x)!" : "VITÓRIA NA CORRIDA!";
        }
        apply_legend_bonus();
        if (opened_tier > 0) {
            career_tier_idx_ = opened_tier - 1;
            reward_summary_.headline = TextFormat("BOSS VENCIDO! ABRISTE O TIER %d", opened_tier);
        }
    } else {
        save.total_losses++;
        if (player_car) player_car->losses++;
        if (!active_rival_.id.empty()) {
            const int cnt = ++save.rival_losses[active_rival_.id];
            if (cnt >= 2 && save.nemesis_rival_id != active_rival_.id) {
                save.nemesis_rival_id = active_rival_.id;
                ShowToast(active_rival_.name + " tornou-se o teu NEMESIS! Vence-o para ganhar 2x!", look::kCrimson);
            }
        }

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

    eval_mastery(player_car);
    make_rival_quote();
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
        sp.rival_distance_m = session.Rules().versus && !session.Rules().remote_rival ? 0.0f : ost.position_m - pst.position_m;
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

void UiScreens::DrawRacePads(const PlayerSaveData& save, const InputState& in, bool can_stage) const {
    const auto draw_touch_pad = [](Rectangle r, const char* name, bool held, Color c) { look::TouchPad(r, name, c, held); };
    draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::SHIFT_DOWN, save.settings.touch), "CAIXA -", in.shift_down_pressed, Color{110, 155, 235, 255});
    if (can_stage) {
        draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::STAGE, save.settings.touch), "ALINHAR", in.stage_pressed, Color{245, 190, 45, 255});
    }
    draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::BRAKE, save.settings.touch), "TRAVÃO", in.brake > 0.2f, Color{235, 65, 65, 255});
    draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::CLUTCH, save.settings.touch), "EMBRAIAGEM", in.clutch > 0.2f, Color{235, 165, 45, 255});

    draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::NITRO, save.settings.touch), "NITRO", in.nitro_held, Color{55, 205, 255, 255});
    draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::SHIFT_UP, save.settings.touch), "CAIXA +", in.shift_up_pressed || in.slide_shift, Color{95, 215, 130, 255});
    draw_touch_pad(RaceTouchLayout::Of(RaceTouchLayout::THROTTLE, save.settings.touch), "ACELERADOR", in.throttle > 0.2f, Color{65, 235, 110, 255});
    look::SlideHints(RaceTouchLayout::Of(RaceTouchLayout::THROTTLE, save.settings.touch), in.slide_shift, in.slide_nitro);
    // Until it has been done a few times
    if (const auto done = save.counters.find("thumb_slides"); can_stage && (done == save.counters.end() || done->second < 4)) {
        const Rectangle tip{Video::Width() * 0.5f - 290.0f, 174.0f, 580.0f, 56.0f};
        look::Box(tip, Color{12, 16, 24, 226}, Color{65, 235, 110, 220}, 1.6f, 8.0f);
        DrawTextCentered("Sem largares o acelerador, desliza o dedo:", tip.x + tip.width * 0.5f, tip.y + 9.0f, 17, tip.width - 24.0f, RAYWHITE);
        DrawTextCentered("para a esquerda sobe a mudança, para cima abre o nitro", tip.x + tip.width * 0.5f, tip.y + 31.0f, 17, tip.width - 24.0f, Color{160, 244, 184, 255});
    }

    draw_touch_pad(RaceTouchLayout::Hud(), "HUD", false, Color{135, 150, 180, 255});
    draw_touch_pad(RaceTouchLayout::Pause(), "PAUSA", false, Color{205, 135, 75, 255});
}

void UiScreens::DrawPreRaceFaceOff(const GameDatabase& db, const PlayerSaveData& save, const DragRaceSession& session, float dt, int sw, int sh) {
    if (faceoff_sec_ <= 0.0f || !session.HasOpponent() || race_paused_ || session.Phase() == RacePhase::FINISHED) return;
    faceoff_sec_ = std::max(0.0f, faceoff_sec_ - dt);
    const float t_in = std::clamp((1.55f - faceoff_sec_) / 0.22f, 0.0f, 1.0f);
    const float t_out = std::clamp(faceoff_sec_ / 0.28f, 0.0f, 1.0f);
    const float alpha = std::min(t_in, t_out);
    if (alpha <= 0.01f) return;

    const float mid = static_cast<float>(sw) * 0.5f;
    const float band_y = static_cast<float>(sh) * 0.20f;
    const float band_h = 148.0f;
    const float slide = (1.0f - t_in) * 140.0f;

    // Frosted dark-glass diagonal VS card
    const Rectangle card{mid - 470.0f, band_y, 940.0f, band_h};
    const Color accent = nemesis_active_ ? look::kCrimson : (race_event_ == RaceEvent::KING_NIGHT ? Color{196, 72, 180, 255} : look::kGold);
    look::Box(card, look::Faint(Color{10, 14, 22, 232}, alpha), look::Faint(accent, alpha), 2.0f, 10.0f);
    look::CornerBrackets(card, look::Faint(accent, alpha), 16.0f, 2.6f);

    // Diagonal center slash behind VS
    DrawSlanted(Rectangle{mid - 38.0f, band_y + 4.0f, 76.0f, band_h - 8.0f}, 24.0f, look::Faint(accent, 0.22f * alpha));
    DrawTextCentered("VS", mid, band_y + 46.0f, 44, 80.0f, look::Faint(accent, alpha));

    // Left: Player info
    const CarDef* my_def = db.FindCar(race_car_.car_id);
    const std::string my_name = save.settings.pilot.empty() ? std::string("TU") : save.settings.pilot;
    DrawTextFit(my_name, card.x + 26.0f - slide, band_y + 18.0f, 24, 340.0f, look::Faint(look::kGood, alpha));
    DrawTextFit(my_def != nullptr ? my_def->name : std::string("O Teu Carro"), card.x + 26.0f - slide, band_y + 50.0f, 20, 340.0f, look::Faint(RAYWHITE, alpha));
    if (alpha > 0.7f) DrawClassBadge(IndexOf(db, race_car_), card.x + 26.0f - slide, band_y + 84.0f, 26.0f);

    // Right: Rival crest + name + class + Nemesis tag
    const CarDef* r_def = db.FindCar(active_rival_car_.car_id);
    const float rx = mid + 66.0f + slide;
    // Stylized geometric rival crest badge (2 initials)
    std::string init;
    for (char c : active_rival_.name) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
            init += static_cast<char>(c >= 'a' ? c - 'a' + 'A' : c);
            if (init.size() == 2) break;
        }
    }
    if (init.empty()) init = "RV";
    const Rectangle crest{rx, band_y + 18.0f, 52.0f, 52.0f};
    look::Box(crest, look::Faint(Color{28, 22, 34, 240}, alpha), look::Faint(accent, alpha), 1.8f, 8.0f);
    DrawTextCentered(init, crest.x + crest.width * 0.5f, crest.y + 14.0f, 24, 44.0f, look::Faint(accent, alpha));
    DrawTextFit(active_rival_.name, rx + 64.0f, band_y + 18.0f, 24, 320.0f, look::Faint(nemesis_active_ ? look::kCrimson : RAYWHITE, alpha));
    DrawTextFit(r_def != nullptr ? r_def->name : active_rival_.title, rx + 64.0f, band_y + 50.0f, 18, 320.0f, look::Faint(look::kSoft, alpha));
    if (alpha > 0.7f) {
        const float bw = DrawClassBadge(IndexOf(db, active_rival_car_), rx + 64.0f, band_y + 84.0f, 26.0f);
        if (nemesis_active_) {
            DrawText("NEMESIS 2x", static_cast<int>(rx + 74.0f + bw), static_cast<int>(band_y + 89.0f), 16, look::kCrimson);
        } else if (race_event_ == RaceEvent::KING_NIGHT) {
            DrawText(TextFormat("RONDA %d", save.koth_streak + 1), static_cast<int>(rx + 74.0f + bw), static_cast<int>(band_y + 89.0f), 16, Color{236, 128, 245, 255});
        }
    }

    // Provocation quote footer
    if (!faceoff_quote_.empty()) {
        DrawTextCentered(faceoff_quote_, mid, band_y + band_h - 26.0f, 15, card.width - 40.0f, look::Faint(Color{255, 224, 156, 255}, alpha));
    }
}

void UiScreens::HandleActiveRace(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                                 EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 ParticleSystem& particles, HudRenderer& hud_renderer,
                                 DragRaceSession& race_session, float dt, int sw, int sh) {
    if (online_racing_) {
        HandleOnlineRace(db, save, save_mgr, in, audio, car_renderer, track_renderer, particles, hud_renderer, race_session, dt, sw, sh);
        return;
    }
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
    const bool endless = race_session.Rules().endless && race_session.Phase() == RacePhase::RACING && !race_session.Player().finished;
    if (endless && !race_paused_ && (in.minus_pressed || end_tapped_)) {
        race_session.EndHere();
        slip_page_ = 2;
    } else if (in.hud_cycle_pressed) {
        save.hud_style = static_cast<HudStyle>((static_cast<int>(save.hud_style) + 1) % kHudStyles);
        save_mgr.Save(save);
        ShowToast(std::string("Velocímetro: ") + GaugeName(save.hud_style));
    }

    // Dismiss Face-Off intro immediately if player presses confirm, stage, pause, or mashes throttle
    if (faceoff_sec_ > 0.0f && (in.confirm || in.cancel || in.stage_pressed || in.pause_pressed || in.throttle > 0.6f)) {
        faceoff_sec_ = 0.0f;
    }

    // Allow instant staging skip during Burnout via Enter / touch ALINHAR
    if (race_session.Phase() == RacePhase::BURNOUT && (EnterPressed() || in.stage_pressed)) {
        race_session.ForceStagePlayer();
    }

    if (!race_session.HasOpponent() && IsKeyPressed(KEY_R) && race_session.Phase() != RacePhase::FINISHED) {
        RestartRun(db, save, race_session, particles);
    }

    if (in.pause_pressed && !foul_called_ && race_session.Phase() != RacePhase::FINISHED) {
        race_paused_ = !race_paused_;
    }
    const bool practice = !race_session.HasOpponent();
    if (FoulStands(race_session) && !practice && race_session.OutOfRetries(0)) {
        race_session.Disqualify(true, false);
        foul_called_ = false;
    }
    const bool held = race_paused_ || foul_called_;

    if (new_run_) {
        track_renderer.NewRun();
        new_run_ = false;
    }
    if (race_session.CoolingDown() && (in.confirm || in.cancel)) race_session.EndCoolDown();
    // Nobody has to watch the other car arrive. Not right away: the finger may still be on the button of the last gear
    const bool can_skip = !held && race_session.WaitingForRival();
    waited_sec_ = can_skip ? waited_sec_ + dt : 0.0f;
    if (waited_sec_ > kSkipAfterSec && (in.confirm || in.cancel || skip_tapped_)) {
        constexpr int kStepsPerPicture = 4;
        bool more = true;
        while (more) {
            for (int i = 0; i < kStepsPerPicture && more; ++i) more = race_session.HurryRival(db);
            recorder_.Add(race_session, DragRaceSession::kFixedDt * static_cast<float>(kStepsPerPicture));   // the replay shows it whole
        }
        race_session.ClearEvents();
        waited_sec_ = 0.0f;
    }
    skip_tapped_ = false;
    if (race_session.Phase() == RacePhase::RACING && race_session.Player().gear > heard_gear_ && race_session.Player().shift_grade != 0) {
        ++run_changes_;
        if (race_session.Player().shift_grade >= 2) ++run_good_changes_;
    }
    if (in.slide_shift && in.shift_up_pressed) ++save.counters["thumb_slides"];
    PlayRaceAudio(db, race_session, audio, in.throttle, held);
    if (!held) {
        recorder_.Add(race_session, dt);
        TraceRun(race_session);
    }

    if (!held) {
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
                             active_race_is_bracket_ ? BracketPrize(save) : active_race_is_challenge_ ? ChallengePrize(save) : race_event_ == RaceEvent::CUP ? cup_.prize : race_event_ == RaceEvent::ROLL ? roll_.prize : race_event_ == RaceEvent::KING_NIGHT ? koth_round_prize_ : race_event_ == RaceEvent::STREET ? (street_bet_ > 0 ? street_bet_ : -1) : active_rival_.cash_bet, sw, sh);

    DrawGhostGap(race_session, sw);
    if (!held) {
        DrawCoach(race_session, in, dt, sw);
        DrawStagingHelp(race_session, in, sw);
        DrawBackAtLine(race_session, sw);
        DrawPreRaceFaceOff(db, save, race_session, dt, sw, sh);
    }

    if (in.using_touch && !held && race_session.Phase() != RacePhase::FINISHED) DrawRacePads(save, in, race_session.Phase() == RacePhase::BURNOUT);
    end_tapped_ = false;
    if (!race_session.HasOpponent() && race_session.TargetDistanceM() > kMileM + 50.0f && !held && race_session.Phase() == RacePhase::RACING) DrawSpeedBoard(race_session);
    if (endless && !held) end_tapped_ = DrawInteractiveButton(Rectangle{static_cast<float>(sw) - 218.0f, 14.0f, 202.0f, 38.0f}, in.using_gamepad ? "[-] Terminar" : "Terminar", false, Color{165, 45, 48, 255});
    if (waited_sec_ > kSkipAfterSec) {
        const char* const label = in.using_gamepad ? "[A] Ver a folha de tempos" : in.using_touch ? "Ver a folha de tempos" : "Ver a folha de tempos (Enter)";
        skip_tapped_ = DrawInteractiveButton(Rectangle{static_cast<float>(sw) * 0.5f - 160.0f, 76.0f, 320.0f, 44.0f}, label, true, Color{38, 155, 85, 255});
    }

    if (foul_called_) {
        switch (DrawFoul(race_session, in, {}, true, practice, practice ? (test_drive_ ? "Voltar ao concessionário" : "Voltar à garagem") : GiveUpLabel(), dt, sw, sh)) {
            case FoulAnswer::AGAIN:
                audio.TriggerUiClick();
                BackToTheLine(save, race_session, particles);
                break;
            case FoulAnswer::PLAY_ON:
                audio.TriggerUiClick();
                race_session.PlayOn();
                foul_called_ = false;
                break;
            case FoulAnswer::GIVE_UP:
                audio.TriggerUiClick();
                foul_called_ = false;
                if (practice) {
                    save_mgr.Save(save);
                    screen_ = ScreenAfterRace(save);
                    return;
                }
                race_session.Disqualify(true, false);
                break;
            case FoulAnswer::NONE: break;
        }
    }

    // Pause Modal — Concept B Kinetic Street
    if (race_paused_ && race_session.Phase() != RacePhase::FINISHED) {
        DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 5, 8, 178});
        Rectangle pm{sw * 0.5f - 216.0f, sh * 0.5f - 182.0f, 432.0f, 364.0f};
        look::Box(pm, Color{10, 11, 15, 246}, look::kVolt, 1.8f);
        DrawRectangleRec(Rectangle{pm.x, pm.y, pm.width, 4.0f}, look::kVolt);
        look::CornerBrackets(pm, look::kVolt, 12.0f, 2.2f);
        look::DisplayCentered("CORRIDA EM PAUSA", pm.x + pm.width * 0.5f, pm.y + 18.0f, 26, pm.width - 40.0f, look::kVolt, true);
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
        if (DrawInteractiveButton(Rectangle{bx, by, bw, 46.0f}, save.traction_help ? "Controlo de tração: ligado" : "Controlo de tração: desligado", save.traction_help, Color{58, 92, 165, 255})) {
            save.traction_help = !save.traction_help;
            race_session.SetTractionHelp(save.traction_help);
            save_mgr.Save(save);
            audio.TriggerUiClick();
        }
        by += 55.0f;
        const bool leave = DrawInteractiveButton(Rectangle{bx, by, bw, 46.0f},
                                                 active_race_is_career_ ? "Desistir e voltar (perdes a aposta)" : active_race_is_bracket_ ? "Desistir (perdes a inscrição)" : active_race_is_challenge_ ? "Desistir do desafio" : race_event_ == RaceEvent::CUP ? "Desistir do torneio" : race_event_ == RaceEvent::KING_NIGHT ? "Desistir (perdes o pote)" : race_event_ == RaceEvent::STREET ? "Desistir (pagas a aposta)" : race_event_ == RaceEvent::ROLL ? "Desistir da corrida" : (test_drive_ ? "Voltar ao concessionário" : "Voltar à garagem"),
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
            if (!practice && race_session.OutOfRetries(0) && !reward_summary_.pink_slips) reward_summary_.headline = TextFormat("DESQUALIFICADO: %d FALSAS PARTIDAS!", race_session.FalseStarts(0));
            BuildRunGraph(race_session);
            photo_margin_ = PhotoFinishMargin(race_session);
            CountRun(db, save, race_session);
        }

        DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 5, 8, 192});
        Rectangle slip{sw * 0.5f - 344.0f, 42.0f, 688.0f, 640.0f};
        Color border_c = reward_summary_.player_won ? look::kVolt : look::kCrimson;
        look::Box(slip, Color{10, 11, 15, 248}, border_c, 2.0f);
        DrawRectangleRec(Rectangle{slip.x, slip.y, slip.width, 4.0f}, border_c);
        look::CornerBrackets(slip, border_c, 15.0f, 2.4f);

        const Rectangle hdr_blade{slip.x + 24.0f, slip.y + 14.0f, slip.width - 230.0f, 40.0f};
        look::SkewBlade(hdr_blade, 11.0f, border_c, BLANK, 0.0f, Color{0, 0, 0, 140});
        look::DisplayFit(reward_summary_.headline, hdr_blade.x + 18.0f, hdr_blade.y + 7.0f, 25, hdr_blade.width - 34.0f,
                         reward_summary_.player_won ? look::kInk : RAYWHITE, 15, !reward_summary_.player_won);

        if (!recorder_.Empty() && (DrawInteractiveButton(Rectangle{slip.x + slip.width - 194.0f, slip.y + 14.0f, 172.0f, 40.0f}, in.using_gamepad ? "[Y] Repetição" : "Repetição", false, Color{58, 92, 165, 255}) || in.y_pressed)) {
            audio.TriggerUiClick();
            OpenReplay(race_session, particles);
            return;
        }

        const TelemetryData& pt = race_session.Player().telemetry;
        const TelemetryData& ot = race_session.Opponent().telemetry;

        int ty = static_cast<int>(slip.y + 68);
        const bool pad = in.using_gamepad;
        if (in.tab_prev) slip_page_ = std::max(0, slip_page_ - 1);
        if (in.tab_next) slip_page_ = std::min(2, slip_page_ + 1);
        if (DrawInteractiveButton(Rectangle{slip.x + 26.0f, slip.y + 62.0f, 124.0f, 30.0f}, pad ? "[L] Folha" : "Folha", slip_page_ == 0, tile::kSteel)) slip_page_ = 0;
        if (DrawInteractiveButton(Rectangle{slip.x + 156.0f, slip.y + 62.0f, 110.0f, 30.0f}, "Gráfico", slip_page_ == 1, tile::kSteel)) slip_page_ = 1;
        if (DrawInteractiveButton(Rectangle{slip.x + 272.0f, slip.y + 62.0f, 196.0f, 30.0f}, pad ? "Velocidades [R]" : "Velocidades", slip_page_ == 2, tile::kSteel)) slip_page_ = 2;
        const bool times = slip_page_ == 0;
        if (slip_page_ == 2) DrawSpeedPage(Rectangle{slip.x + 26.0f, slip.y + 108.0f, slip.width - 52.0f, 400.0f}, race_session);
        if (slip_page_ == 1) DrawRunGraph(Rectangle{slip.x + 26.0f, slip.y + 104.0f, slip.width - 52.0f, 420.0f}, race_session);
        if (times && race_session.HasOpponent()) {
            ty += 30;   // below the tabs
            DrawText("TU", static_cast<int>(slip.x + 315), ty, 17, Color{95, 245, 135, 255});
            DrawText("RIVAL", static_cast<int>(slip.x + 495), ty, 17, Color{255, 105, 105, 255});
        }
        ty += race_session.HasOpponent() ? 30 : 34;

        auto slip_row = [&](const char* metric, const std::string& p_val, const std::string& o_val) {
            if (!times) return;
            DrawRectangle(static_cast<int>(slip.x + 26), ty - 6, static_cast<int>(slip.width - 52), 1, Color{36, 44, 60, 255});
            DrawText(metric, static_cast<int>(slip.x + 28), ty, 16, Color{205, 216, 235, 255});
            DrawText(p_val.c_str(), static_cast<int>(slip.x + 310), ty, 16, RAYWHITE);
            if (race_session.HasOpponent()) {
                DrawText(o_val.c_str(), static_cast<int>(slip.x + 490), ty, 16, Color{215, 195, 195, 255});
            }
            ty += 29;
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
        if (!reward_summary_.note.empty()) {
            const std::string full_note = legend_bonus_paid_ > 0 ? reward_summary_.note + "  (+Lenda " + FormatMoney(legend_bonus_paid_) + ")" : reward_summary_.note;
            DrawTextFit(full_note, slip.x + 28.0f, static_cast<float>(ty) + 4.0f, 17, slip.width - 56.0f, border_c);
        }
        if (ghost_beaten_ && ghost_gap_ < 0.0f) DrawText(TextFormat("Bateste o teu fantasma por %.3f s. O novo é este.", -ghost_gap_), static_cast<int>(slip.x + 28), ty + 4, 17, Color{96, 236, 136, 255});
        else if (ghost_beaten_) DrawText("Fica guardado como o teu fantasma, para correres contra ele.", static_cast<int>(slip.x + 28), ty + 4, 17, Color{160, 206, 255, 255});
        else if (ghost_gap_ > 0.0f) DrawText(TextFormat("O teu fantasma foi %.3f s mais rápido.", ghost_gap_), static_cast<int>(slip.x + 28), ty + 4, 17, Color{255, 170, 110, 255});
        if (active_race_is_challenge_ && reward_summary_.cash_delta > 0) DrawText(TextFormat("PRÉMIO: %s", FormatMoney(reward_summary_.cash_delta).c_str()), static_cast<int>(slip.x + 28), ty + 4, 17, border_c);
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
                     static_cast<int>(slip.x + 28), ty + 4, 17, border_c);
        }
        if (reward_summary_.career_mode) {
            if (reward_summary_.pink_slips) {
                DrawText(TextFormat("PINK SLIPS: %s (%s)",
                                    reward_summary_.player_won ? "RECEBESTE NA GARAGEM" : "PERDESTE DA GARAGEM",
                                    reward_summary_.car_transferred_name.c_str()),
                         static_cast<int>(slip.x + 28), ty + 6, 17, Color{255, 90, 200, 255});
            } else {
                const std::string bal = TextFormat("BALANÇO: %+d $  (Saldo: $%lld)", reward_summary_.cash_delta, static_cast<long long>(save.money))
                                        + (legend_bonus_paid_ > 0 ? std::string("  *LENDA +10%") : std::string());
                DrawTextFit(bal, slip.x + 28.0f, static_cast<float>(ty) + 6.0f, 17, slip.width - 56.0f,
                            reward_summary_.cash_delta >= 0 ? look::kGood : look::kBad);
            }
        }

        const Rectangle tip{slip.x + 22.0f, slip.y + slip.height - 134.0f, slip.width - 44.0f, 58.0f};
        if (times && race_session.HasOpponent() && !test_drive_ && !save.workshop.empty()) {
            const WorkshopCar& w = *std::min_element(save.workshop.begin(), save.workshop.end(), [](const WorkshopCar& a, const WorkshopCar& b) { return a.races_left < b.races_left; });
            const CarDef* wreck = db.FindCar(w.car.car_id);
            const std::string name = wreck != nullptr ? wreck->name : std::string("carro");
            DrawTextFit(w.races_left == 0 ? "Oficina: o " + name + " está pronto!" : "Oficina: o " + name + (w.races_left == 1 ? " fica pronto na próxima corrida" : TextFormat(" fica pronto daqui a %d corridas", w.races_left)),
                        tip.x + 6.0f, tip.y - 26.0f, 16, tip.width - 12.0f, w.races_left == 0 ? Color{104, 240, 140, 255} : Color{250, 208, 84, 255});
        } else if (times && !rival_post_quote_.empty()) {
            DrawTextFit(rival_post_quote_, tip.x + 6.0f, tip.y - 24.0f, 15, tip.width - 12.0f, Color{255, 214, 136, 255});
        }
        if (times) look::Box(tip, Color{18, 26, 40, 240}, look::kEdge, 1.2f, 6.0f);
        if (times) DrawTextWrapped("Dica: " + AdviseRun(race_session), Rectangle{tip.x + 14.0f, tip.y + 8.0f, tip.width - 28.0f, tip.height - 12.0f}, 16, Color{255, 220, 120, 255});

        const float by = slip.y + slip.height - 64.0f;
        const bool garage_duel = race_session.HasOpponent() && !active_race_is_career_ && !active_race_is_bracket_ && !active_race_is_challenge_ && race_event_ == RaceEvent::NONE;
        if (!race_session.HasOpponent() || garage_duel) {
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

void UiScreens::ShowScreen(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& input, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, ParticleSystem& particles,
                           HudRenderer& hud_renderer, DragRaceSession& race_session, DynoSimulator& dyno_sim, float dt, int screen_w, int screen_h, bool& out_quit_requested) {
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
            HandleMyCars(db, save, save_mgr, input, audio, car_renderer, track_renderer, race_session, particles, screen_w, screen_h);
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
            HandleDynoRoom(db, save, save_mgr, input, audio, car_renderer, track_renderer, dyno_sim, dt, screen_w, screen_h);
            break;
        case AppScreen::CAREER_SELECT:
            HandleCareerSelect(db, save, input, audio, car_renderer, track_renderer, race_session, particles, screen_w, screen_h);
            break;
        case AppScreen::FREE_RUN_SETUP:
            HandleFreeRunSetup(db, save, save_mgr, input, audio, car_renderer, track_renderer, race_session, particles, screen_w, screen_h);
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
        case AppScreen::ONLINE:
            HandleOnline(db, save, save_mgr, input, audio, car_renderer, track_renderer, screen_w, screen_h);
            break;
        case AppScreen::KING_NIGHT:
            HandleKingNight(db, save, save_mgr, input, audio, car_renderer, track_renderer, race_session, particles, screen_w, screen_h);
            break;
        case AppScreen::RACE_ACTIVE:
            HandleActiveRace(db, save, save_mgr, input, audio, car_renderer, track_renderer, particles, hud_renderer, race_session, dt, screen_w, screen_h);
            break;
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
    rev_pads_ = Rectangle{};
    TrackRenderer::SetGarageTheme(sim_on_ ? sim_save_.garage_theme : save.garage_theme);
    if (toast_timer_ > 0.0f) {
        toast_timer_ = std::max(0.0f, toast_timer_ - dt);
    }

    audio.SetParams(SynthControlParams{});  // silence, unless the screen below has an engine running
    if (title_.IsOpen()) {
        audio.SetLevels(save.settings.sound);
        audio.SetMusic(0.50f);
        if (title_.Draw(input, dt)) {
            title_.Leave();
            audio.TriggerBackfire(0.8f);
            curtain_ = 1.0f;
            curtain_page_ = -1;
        }
        return;
    }
    title_.Close();

    if (show_lang_picker_ || save.settings.language.empty()) {
        DrawLanguagePicker(save, save_mgr, input, audio, track_renderer, screen_w, screen_h, !save.settings.language.empty());
        return;
    }

    LoadGhosts(db, save_mgr);
    UpdateOnline(db, save, race_session, particles, dt);
    if (sim_on_) {
        const bool inside = screen_ == AppScreen::MECH_UPGRADES || screen_ == AppScreen::VISUAL_SHOP || screen_ == AppScreen::TUNING_MENU || screen_ == AppScreen::DYNO_ROOM ||
                            screen_ == AppScreen::FREE_RUN_SETUP || screen_ == AppScreen::RACE_ACTIVE;
        if (!inside) HandleSimulator(db, save, save_mgr, input, audio, car_renderer, track_renderer, dyno_sim, dt, screen_w, screen_h);
        else ShowScreen(db, sim_save_, save_mgr, input, audio, car_renderer, track_renderer, particles, hud_renderer, race_session, dyno_sim, dt, screen_w, screen_h, out_quit_requested);
    } else {
        ShowScreen(db, save, save_mgr, input, audio, car_renderer, track_renderer, particles, hud_renderer, race_session, dyno_sim, dt, screen_w, screen_h, out_quit_requested);
    }

    // Music between races, quieter while somebody revs an engine
    const bool racing = screen_ == AppScreen::RACE_ACTIVE;
    const bool quiet = screen_ == AppScreen::DYNO_ROOM || input.throttle > 0.1f || showroom_pedal_ > 0.0f;
    const GameSettings& options = sim_on_ ? sim_save_.settings : save.settings;
    audio.SetLevels(options.sound);
    audio.SetMusic(racing ? 0.0f : (quiet ? 0.12f : 0.50f));
    for (int i = 0; i < 2; ++i) {
        Haptics::Of(i).SetEnabled(options.vibration);
        Haptics::Of(i).Update(dt);
    }

    DrawRevPads();
    DrawCurtain(dt, screen_w, screen_h);
    if (!racing || reward_summary_.settled) {
        if (screen_ != AppScreen::RACE_ACTIVE && !sim_on_) DeliverRepairs(db, save, save_mgr);
        if (!sim_on_) CheckTrophies(db, save, save_mgr);
        DrawTrophyBanner(dt, screen_w);
    }

    if (toast_timer_ > 0.0f && !toast_text_.empty()) {
        int tw = MeasureText(toast_text_.c_str(), 17);
        Rectangle tr{screen_w * 0.5f - (tw + 36) * 0.5f, screen_ == AppScreen::RACE_ACTIVE ? 70.0f : (banner_sec_ > 0.0f ? 64.0f : 9.0f), static_cast<float>(tw + 36), 36.0f};
        look::Box(tr, Color{10, 14, 22, 240}, toast_color_, 2.0f);
        DrawText(toast_text_.c_str(), static_cast<int>(tr.x + 18), static_cast<int>(tr.y + 10), 17, toast_color_);
    }
}

}  // namespace drag
