// Kinetic Street / Brutalist Graphic Showroom Hub (Concept B):
// Giant dynamic wall stencil, asymmetric slanted top nav blades, left brutalist telemetry stack & bottom kinetic blade bar.
#include "ui_screens.h"
#include "../core/video.h"
#include "mech_illustrations.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"
#include "../core/ota_updater.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <string>

namespace drag {

namespace {

constexpr float kMarginX = 34.0f;
constexpr float kFullW = 1280.0f - kMarginX * 2.0f;   // 1212
constexpr float kGap = 10.0f;
constexpr float kSubRowY = 528.0f;
constexpr float kSubRowH = 36.0f;
constexpr float kMainRowY = 576.0f;
constexpr float kMainRowH = 68.0f;
constexpr Rectangle kStagePads{948.0f, 92.0f, 298.0f, 44.0f};  // top-right, clear of car and bottom gesture bar

// Row of equal-width slanted blades
std::vector<Rectangle> BladeRow(float y, float h, int count, float x_start = kMarginX, float total_w = kFullW) {
    const float w = (total_w - kGap * static_cast<float>(count - 1)) / static_cast<float>(count);
    std::vector<Rectangle> out;
    out.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        out.push_back(Rectangle{x_start + static_cast<float>(i) * (w + kGap), y, w, h});
    }
    return out;
}

// Row where the final blade (primary hero CTA) takes extra width (e.g. "CORRER AGORA »")
std::vector<Rectangle> MainBladesWithHero(int normal_count, float hero_w) {
    const float rem = kFullW - hero_w - kGap * static_cast<float>(normal_count);
    const float w = rem / static_cast<float>(std::max(1, normal_count));
    std::vector<Rectangle> out;
    out.reserve(static_cast<size_t>(normal_count + 1));
    for (int i = 0; i < normal_count; ++i) {
        out.push_back(Rectangle{kMarginX + static_cast<float>(i) * (w + kGap), kMainRowY, w, kMainRowH});
    }
    out.push_back(Rectangle{kMarginX + kFullW - hero_w, kMainRowY, hero_w, kMainRowH});
    return out;
}

std::string UpperAscii(const std::string& s) {
    std::string out = s;
    for (char& ch : out) {
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    }
    return out;
}

// Short iconic stencil tag for the garage wall behind the car (e.g. "R34 // 01", "SAXO // 042")
std::string WallTagForCar(const CarDef* def) {
    if (def == nullptr) return "APEX // 01";
    // Grab the most iconic token from car_id (e.g. car_001_r34 -> R34, car_004_supra_mk4 -> SUPRA)
    std::string token;
    const std::string& id = def->id;
    size_t p1 = id.find('_');
    if (p1 != std::string::npos) {
        size_t p2 = id.find('_', p1 + 1);
        if (p2 != std::string::npos) {
            size_t p3 = id.find('_', p2 + 1);
            token = id.substr(p2 + 1, p3 == std::string::npos ? std::string::npos : p3 - p2 - 1);
        }
    }
    if (token.empty()) {
        size_t sp = def->name.find(' ');
        token = def->name.substr(0, sp == std::string::npos ? 6 : sp);
    }
    token = UpperAscii(token);
    if (token.size() > 7) token = token.substr(0, 7);
    return std::string(TextFormat("%s // %02d", token.c_str(), std::max(1, def->number)));
}

void DrawMoodyUndergroundBackdrop(int /*sw*/, int sh, const std::string& wall_stencil) {
    const float left = Video::Left();
    const float vw = Video::Width();
    // Subtle contrast vignette over our brutalist architectural concrete garage so raw concrete & ceiling LEDs shine
    DrawRectangleRec(Rectangle{left, 0.0f, vw, static_cast<float>(sh)}, Color{7, 8, 11, 42});
    DrawRectangleGradientH(static_cast<int>(left), 0, 390, sh, Color{7, 8, 11, 182}, Color{7, 8, 11, 0});
    DrawRectangleGradientV(static_cast<int>(left), 0, static_cast<int>(vw), 108, Color{7, 8, 11, 155}, Color{7, 8, 11, 0});
    DrawRectangleGradientV(static_cast<int>(left), sh - 235, static_cast<int>(vw), 235, Color{7, 8, 11, 0}, Color{7, 8, 11, 218});

    // GIANT brutalist stencil watermark painted across the raw concrete wall behind the car
    if (!wall_stencil.empty()) {
        look::DisplayFit(wall_stencil, 316.0f, 124.0f, 208, 930.0f, Color{255, 255, 255, 42}, 88, false);
    }
}

CarRenderAnchors DrawCarOnConcrete(CarRenderer& renderer, const GameDatabase& db, const OwnedCar& car, float light_sweep, float rpm_norm = 0.0f) {
    const CarDef* def = db.FindCar(car.car_id);
    if (def == nullptr) return CarRenderAnchors{};
    CarRenderPose pose;
    // Large, unobstructed side-profile centerpiece positioned cleanly between left telemetry & right edge
    pose.px_per_meter = std::min(156.0f, 680.0f / def->visual.length_m);
    const float car_w = def->visual.length_m * pose.px_per_meter;
    pose.rear_bumper_screen_x = 300.0f + (930.0f - car_w) * 0.50f;
    pose.ground_screen_y = 468.0f;
    pose.beam = false;  // Crisp showroom LED lens glow (keeps front bumper & headlight optics sharp)
    pose.light_sweep = light_sweep;
    pose.rpm_norm = rpm_norm;

    if (def->visual.anchors.Valid()) {
        CarRenderPose mirror = pose;
        mirror.reflection = true;
        mirror.beam = false;
        renderer.DrawCar(db, car, mirror);
        // Smooth damp-concrete floor reflection fade preserving the wet floor sheen cleanly above bottom blades
        DrawRectangleGradientV(static_cast<int>(Video::Left()), static_cast<int>(pose.ground_screen_y),
                               static_cast<int>(Video::Width()), 62, Color{10, 11, 15, 148}, Color{8, 9, 12, 242});
        DrawRectangleRec(Rectangle{Video::Left(), pose.ground_screen_y + 62.0f, Video::Width(), 210.0f}, Color{8, 9, 12, 238});
    }
    // Crisp dark contact occlusion under tires & sills
    DrawEllipse(static_cast<int>(pose.rear_bumper_screen_x + car_w * 0.5f), static_cast<int>(pose.ground_screen_y + 3.0f),
                car_w * 0.49f, 12.0f, Color{0, 0, 0, 200});
    return renderer.DrawCar(db, car, pose);
}

// Concept B left-side brutalist telemetry readout (giant italic number + hairline + diagonal /// ticks + grey micro-label)
void DrawBrutalistStat(float x, float y, const std::string& value, const char* label, Color num_col = RAYWHITE) {
    look::DisplayFit(value, x, y, 48, 224.0f, num_col, 24, true);
    const float line_y = y + 50.0f;
    DrawLineEx(Vector2{x, line_y}, Vector2{x + 194.0f, line_y}, 1.3f, Color{255, 255, 255, 135});
    look::SlashTicks(x + 200.0f, line_y - 12.0f, 12.0f, 3, Color{255, 255, 255, 130});
    DrawText(label, static_cast<int>(x), static_cast<int>(line_y + 5.0f), 12, look::kSoft);
}

// Concept B top-right skewed stark-white money tag with diagonal ticks beneath
void DrawMoneyBlade(const std::string& money_txt, float right_x, float y, bool sim_mode) {
    const float w = std::max(146.0f, look::DisplayTextWidth(money_txt, 25) + 46.0f);
    const Rectangle r{right_x - w, y, w, 38.0f};
    look::SkewBlade(r, 13.0f, sim_mode ? look::kIce : RAYWHITE, BLANK, 0.0f, Color{0, 0, 0, 145});
    look::DisplayCentered(money_txt, r.x + r.width * 0.5f, r.y + 6.0f, 25, r.width - 24.0f, look::kInk, false);
    look::SlashTicks(r.x + r.width - 42.0f, r.y + r.height + 5.0f, 7.0f, 6, Color{255, 255, 255, 140});
}

std::string Hundredths(float t) { return t > 0.0f ? std::string(TextFormat("%.2fs", t)) : std::string("--"); }

}  // namespace

int UiScreens::RunTiles(const std::vector<Tile>& tiles, int page, const InputState& in, EngineAudioSynth& audio, bool blocked, const std::function<void(const Tile&)>& draw_stage) {
    const int before = tile_nav_.Focus();
    int pressed = -1;
    if (!blocked) {
        const bool same = tile_page_ == page;
        tile_nav_.Begin(in, page, 0, true);
        for (const Tile& t : tiles) tile_nav_.Add(t.rect);
        tile_nav_.End();
        if (same && tile_nav_.Focus() != before) audio.TriggerUiClick();
        if (tile_nav_.Press()) pressed = tile_nav_.Focus();
        const Vector2 mouse = GetMousePosition();
        const bool on_pads = rev_pads_.width > 0.0f && CheckCollisionPointRec(mouse, rev_pads_);
        for (size_t i = 0; i < tiles.size(); ++i) {
            if (on_pads || !CheckCollisionPointRec(mouse, tiles[i].rect)) continue;
            const Vector2 moved = GetMouseDelta();
            if (std::abs(moved.x) + std::abs(moved.y) > 0.5f) tile_nav_.SetFocus(static_cast<int>(i));
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                tile_nav_.SetFocus(static_cast<int>(i));
                pressed = static_cast<int>(i);
            }
        }
    }
    if (tile_page_ != page) page_since_ = GetTime();
    tile_page_ = page;
    shown_tiles_ = tiles;
    const int focus = std::clamp(tile_nav_.Focus(), 0, static_cast<int>(tiles.size()) - 1);
    const float now = static_cast<float>(GetTime());
    const float age = static_cast<float>(GetTime() - page_since_);

    // Draw stage callback first (if provided) so car & left telemetry sit cleanly behind bottom blades
    if (draw_stage && !tiles.empty()) draw_stage(tiles.front());

    auto draw = [&](const Tile& still, bool focused) {
        Tile t = still;
        const float at = std::clamp((age - 0.02f - (t.rect.x * 0.00008f)) / 0.18f, 0.0f, 1.0f);
        t.rect.y += (1.0f - at) * (1.0f - at) * 22.0f;
        if (focused) t.rect.y -= 3.0f;
        DrawTileBack(t, focused);
        DrawTileFront(t, focused, now);
    };
    for (size_t i = 0; i < tiles.size(); ++i) {
        if (static_cast<int>(i) != focus) draw(tiles[i], false);
    }
    draw(tiles[static_cast<size_t>(focus)], true);
    if (pressed < 0) return static_cast<int>(MenuAction::NONE);
    audio.TriggerUiClick();
    return tiles[static_cast<size_t>(pressed)].action;
}

void UiScreens::SteerTo(MenuAction action, InputState& in) const {
    const int focus = std::clamp(tile_nav_.Focus(), 0, std::max(0, static_cast<int>(shown_tiles_.size()) - 1));
    for (size_t i = 0; i < shown_tiles_.size(); ++i) {
        if (shown_tiles_[i].action != static_cast<int>(action)) continue;
        if (static_cast<int>(i) == focus) {
            in.confirm = true;
            return;
        }
        const Rectangle a = shown_tiles_[static_cast<size_t>(focus)].rect;
        const Rectangle b = shown_tiles_[i].rect;
        if (b.y > a.y + a.height * 0.5f) in.nav_down = true;
        else if (b.y + b.height * 0.5f < a.y) in.nav_up = true;
        else if (b.x > a.x) in.nav_right = true;
        else in.nav_left = true;
        return;
    }
    in.tab_next = true;
}

void UiScreens::OpenShop(const OwnedCar& car, int category, int slot, AppScreen back) {
    shop_category_ = std::max(0, category);
    shop_level_ = slot >= 0 ? 2 : 1;
    mech_tab_idx_ = std::max(0, slot);
    mech_item_idx_ = -1;
    shop_cursor_ = 0;
    draft_car_ = car;
    draft_car_uid_ = car.uid;
    show_cart_modal_ = false;
    header_back_clicked_ = false;
    shop_back_ = back;
    screen_ = AppScreen::MECH_UPGRADES;
}

void UiScreens::DoAction(MenuAction action, GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, DynoSimulator& dyno_sim, bool& quit_req) {
    const OwnedCar* active = GetActiveCar(save);
    if (active == nullptr) return;
    parent_ = screen_ == AppScreen::UPGRADES_HUB ? AppScreen::UPGRADES_HUB : AppScreen::GARAGE_HUB;
    auto open_dealer = [&](int class_filter) {
        dealer_class_ = class_filter;
        dealer_cat_idx_ = class_filter >= 0 ? 1 : 0;  // 0 = Marcas grid, 1 = Todos when filtering by class
        dealer_car_idx_ = 0;
        dealer_brand_idx_ = 0;
        dealer_brand_.clear();
        header_back_clicked_ = false;
        screen_ = AppScreen::DEALERSHIP;
    };
    auto open_visual = [&](int tab) {
        vis_tab_idx_ = tab;
        vis_row_idx_ = 0;
        draft_car_ = *active;
        draft_car_uid_ = active->uid;
        show_cart_modal_ = false;
        header_back_clicked_ = false;
        screen_ = AppScreen::VISUAL_SHOP;
    };
    switch (action) {
        case MenuAction::NONE: break;
        case MenuAction::SELL:
        case MenuAction::MY_CARS:
            garage_cursor_ = 0;
            for (size_t i = 0; i < save.garage.size(); ++i) {
                if (save.garage[i].uid == active->uid) garage_cursor_ = static_cast<int>(i);
            }
            garage_class_.clear();
            screen_ = AppScreen::MY_CARS;
            if (action == MenuAction::SELL) ShowToast("Escolhe o carro que queres vender.");
            break;
        case MenuAction::UPGRADES: screen_ = AppScreen::UPGRADES_HUB; break;
        case MenuAction::PAINT: open_visual(1); break;
        case MenuAction::BODYKITS: open_visual(0); break;
        case MenuAction::MECH: OpenShop(*active, -1, -1, parent_); break;
        case MenuAction::SWAP: OpenShop(*active, kConversion, 11, parent_); break;
        case MenuAction::AUTO_UPGRADE:
            show_auto_build_ = true;
            auto_build_ = AutoBuild{};
            break;
        case MenuAction::TUNING:
            tune_tab_ = 0;
            tune_row_idx_ = 0;
            screen_ = AppScreen::TUNING_MENU;
            break;
        case MenuAction::DYNO:
            dyno_sim.Configure(db, *active, false);
            dyno_sim.StartPull();
            screen_ = AppScreen::DYNO_ROOM;
            break;
        case MenuAction::SETUPS:
            show_setups_ = true;
            setup_cursor_ = 0;
            setup_apply_ = -1;
            screen_ = AppScreen::GARAGE_HUB;
            break;
        case MenuAction::ADVICE:
        case MenuAction::HELP:
            help_tab_ = action == MenuAction::ADVICE ? 0 : 1;
            help_topic_ = 0;
            screen_ = AppScreen::HELP;
            break;
        case MenuAction::DEALER: open_dealer(-1); break;
        case MenuAction::DEALER_CAREER: {
            const CareerDef& c = db.Careers()[static_cast<size_t>(LastCareer(db, save))];
            const std::string& cls = c.tiers[static_cast<size_t>(std::clamp(save.UnlockedTier(c.id), 1, static_cast<int>(c.tiers.size())) - 1)].class_name;
            open_dealer(cls.empty() ? -1 : static_cast<int>(ClassFromName(cls)));
            break;
        }
        case MenuAction::DEALER_D:
        case MenuAction::DEALER_C:
        case MenuAction::DEALER_B:
        case MenuAction::DEALER_A:
        case MenuAction::DEALER_S1:
        case MenuAction::DEALER_S2: open_dealer(static_cast<int>(action) - static_cast<int>(MenuAction::DEALER_D)); break;
        case MenuAction::CAREER:
            career_idx_ = LastCareer(db, save);
            career_tier_idx_ = save.UnlockedTier(db.Careers()[static_cast<size_t>(career_idx_)].id) - 1;
            career_rival_idx_ = -1;
            screen_ = AppScreen::CAREER_SELECT;
            break;
        case MenuAction::CHALLENGE:
        case MenuAction::DAILY: OpenChallenge(db, action == MenuAction::DAILY); break;
        case MenuAction::FREE_RUN:
        case MenuAction::HANDICAP:
            free_bracket_ = action == MenuAction::HANDICAP;
            screen_ = AppScreen::FREE_RUN_SETUP;
            break;
        case MenuAction::SAVES: OpenSaves(db, save, save_mgr); break;
        case MenuAction::SYNC: OpenSync(save, save_mgr); break;
        case MenuAction::HUD: show_hud_picker_ = true; break;
        case MenuAction::UPDATES: {
            const UpdatePhase phase = OtaUpdater::Instance().Status().phase;
            show_ota_modal_ = true;
            if (phase != UpdatePhase::AVAILABLE && phase != UpdatePhase::READY) OtaUpdater::Instance().StartCheck(false);
            break;
        }
        case MenuAction::CUP: screen_ = AppScreen::CUP; break;
        case MenuAction::STREET: screen_ = AppScreen::STREET; break;
        case MenuAction::ROLL: screen_ = AppScreen::ROLL; break;
        case MenuAction::KING_NIGHT:
            koth_stamp_ = -1.0f;
            screen_ = AppScreen::KING_NIGHT;
            break;
        case MenuAction::USED_CARS: screen_ = AppScreen::USED_CARS; break;
        case MenuAction::RECORDS:
            records_scroll_ = 0;
            screen_ = AppScreen::RECORDS;
            break;
        case MenuAction::PHOTO: screen_ = AppScreen::PHOTO; break;
        case MenuAction::VERSUS: OpenVersus(db, save); break;
        case MenuAction::ONLINE: OpenOnline(save); break;
        case MenuAction::SETTINGS:
            edit_touch_ = show_audio_ = show_video_ = false;
            screen_ = AppScreen::SETTINGS;
            break;
        case MenuAction::QUIT:
            save_mgr.Save(save);
            quit_req = true;
            break;
    }
}

void UiScreens::HandleGarageHub(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                                EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                DynoSimulator& dyno_sim, HudRenderer& hud_renderer, float dt, int sw, int sh, bool& quit_req) {
    if (save.garage.empty()) {
        screen_ = AppScreen::DEALERSHIP;
        return;
    }
    if (show_hud_picker_) {
        if (const OwnedCar* shown = GetActiveCar(save)) DrawHudPicker(db, *shown, save, save_mgr, in, audio, hud_renderer, dt, sw, sh);
        else show_hud_picker_ = false;
        return;
    }
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    if (show_sync_ || show_saves_ || show_setups_) {
        if (show_sync_) DrawSync(db, save, save_mgr, in, audio, car_renderer, sw, sh);
        else if (show_setups_) DrawSetups(db, save, save_mgr, in, audio, car_renderer, sw, sh);
        else DrawSaves(db, save, save_mgr, in, audio, car_renderer, sw, sh);
        return;
    }
    const OwnedCar* active = GetActiveCar(save);
    if (active == nullptr) return;
    const CarDef* cdef = db.FindCar(active->car_id);
    const ComputedCarStats stats = db.ComputeCarStats(*active);

    // ---- Garage Inspect mode: unobstructed full-zoom showcase with live rev & Mastery ----
    if (inspect_mode_) {
        DrawMoodyUndergroundBackdrop(sw, sh, WallTagForCar(cdef));
        RevEngine(db, *active, stats, in, audio, dt, Rectangle{static_cast<float>(sw) - 340.0f, 76.0f, 306.0f, 50.0f});
        DrawTopHeader(db, save, "INSPECIONAR", in.using_gamepad, sw);

        if (cdef != nullptr) {
            const float now = static_cast<float>(GetTime());
            const float rev_norm = showroom_.Running() ? std::clamp((showroom_.Rpm() - stats.idle_rpm) / std::max(1000.0f, stats.redline_rpm - stats.idle_rpm), 0.0f, 1.0f) : 0.0f;
            const float torque_rock = showroom_.Throttle() * 1.15f + (showroom_.Running() ? std::sin(now * (26.0f + 34.0f * rev_norm)) * (0.06f + 0.14f * rev_norm) : 0.0f);
            CarRenderPose pose;
            pose.px_per_meter = std::min(190.0f, (static_cast<float>(sw) - 220.0f) / cdef->visual.length_m);
            pose.rear_bumper_screen_x = (static_cast<float>(sw) - cdef->visual.length_m * pose.px_per_meter) * 0.5f;
            pose.ground_screen_y = static_cast<float>(sh) * 0.67f + (showroom_.Running() ? std::sin(now * 48.0f) * (0.5f + 1.1f * rev_norm) : 0.0f);
            pose.chassis_pitch_deg = torque_rock;
            pose.beam = true;
            pose.rpm_norm = rev_norm;
            pose.light_sweep = std::fmod(now * 0.22f, 1.35f) - 0.15f;
            const CarRenderAnchors anc = car_renderer.DrawCarShowroom(db, *active, pose);
            UpdateAndDrawShowroomExhaust(*active, stats, anc, showroom_.Rpm(), showroom_.Throttle(), false, dt);
        }

        const Rectangle card{34.0f, static_cast<float>(sh) - 160.0f, static_cast<float>(sw) - 68.0f, 132.0f};
        look::Box(card, Color{9, 10, 13, 232}, Color{255, 255, 255, 130}, 1.5f);
        DrawRectangleRec(Rectangle{card.x, card.y, 4.0f, card.height}, look::kVolt);
        const float bx = card.x + 20.0f;
        const float bw = DrawClassBadge(IndexOf(db, *active), bx, card.y + 14.0f, 30.0f);
        look::DisplayFit(!active->nickname.empty() ? active->nickname : (cdef != nullptr ? cdef->name : std::string()), bx + bw + 14.0f, card.y + 14.0f, 28, 480.0f, RAYWHITE);
        DrawMasteryBadge(*active, bx + bw + 510.0f, card.y + 16.0f, 26.0f);
        const EngineDef* edef = db.FindEngine(active->engine_id);
        const VehicleSetup vsetup = VehicleSetup::Build(db, *active, stats);
        const float fp = vsetup.front_share * 100.0f;
        const float df250 = vsetup.DownforceKgAt250();
        const std::string rec_s =
            std::string("1/4M: ") + Hundredths(active->best_quarter_sec) +
            (active->best_0_100_sec > 0.0f ? TextFormat("  //  0-100: %.2fs", active->best_0_100_sec) : "") +
            (active->best_trap_kmh > 0.0f ? TextFormat("  //  MÁX: %.0f km/h", active->best_trap_kmh) : "");
        DrawTextFit(TextFormat("%.0f CV  //  %.0f Nm  //  %.0f kg (%.0f/%.0f)  //  AERO %+.0f kgf  //  %s  //  %s",
                               stats.peak_hp, stats.peak_torque_nm, stats.total_weight_kg, fp, 100.0f - fp, df250,
                               cdef != nullptr ? active->Drive(*cdef).c_str() : "RWD",
                               rec_s.c_str()),
                    bx, card.y + 54.0f, 16, card.width - 230.0f, look::kSoft);
        (void)edef;

        const char* const goals_lbl[4] = {"5 VITÓRIAS", "TEMPO CLASSE", "VELOCIDADE", "MATAR GIGANTE"};
        const bool goals_ok[4] = {active->wins >= 5, active->mastery_sub_et, active->mastery_speed, active->mastery_giant_killer};
        look::DisplayText("MAESTRIA:", bx, card.y + 88.0f, 18, look::kVolt, false);
        float gx = bx + 92.0f;
        for (int g = 0; g < 4; ++g) {
            const float gw = 162.0f;
            const Rectangle pill{gx, card.y + 84.0f, gw, 28.0f};
            look::SkewBlade(pill, 8.0f, goals_ok[g] ? look::kVolt : Color{18, 20, 26, 225}, goals_ok[g] ? look::kInk : Color{90, 94, 108, 200}, 1.2f);
            look::DisplayCentered(goals_lbl[g], pill.x + pill.width * 0.5f, pill.y + 6.0f, 15, gw - 16.0f, goals_ok[g] ? look::kInk : look::kSoft, false);
            gx += gw + 8.0f;
        }

        const bool exit_btn = DrawInteractiveButton(Rectangle{card.x + card.width - 196.0f, card.y + 78.0f, 176.0f, 38.0f},
                                                    in.using_gamepad ? "[B] VOLTAR" : "SAIR", false, look::kCrimson);
        if (exit_btn || in.cancel || header_back_clicked_ || IsKeyPressed(KEY_I)) {
            header_back_clicked_ = false;
            inspect_mode_ = false;
            audio.TriggerUiClick();
        }
        return;
    }

    // ---- Prepare active tab context -------------------------------------------------------------------------------
    const CareerDef& career = db.Careers()[static_cast<size_t>(LastCareer(db, save))];
    const CareerTierDef& tier = career.tiers[static_cast<size_t>(std::clamp(save.UnlockedTier(career.id), 1, static_cast<int>(career.tiers.size())) - 1)];
    const RivalDef& rival = tier.rivals[static_cast<size_t>(NextRival(save, career, tier))];
    const OwnedCar rival_car = db.BuildRivalOwnedCar(rival);
    const CarDef* rival_def = db.FindCar(rival.car_id);
    const UpdatePhase update = OtaUpdater::Instance().Status().phase;
    const bool news = update == UpdatePhase::AVAILABLE || update == UpdatePhase::READY;
    const CarDef& showcase = db.Cars()[static_cast<size_t>(GetTime() / 5.0) * 7u % db.Cars().size()];

    // Dynamic brutalist wall stencil changes per tab & car!
    std::string wall_tag = WallTagForCar(cdef);
    if (home_tab_ == 0) wall_tag = WallTagForCar(&showcase);
    else if (home_tab_ == 2) wall_tag = WallTagForCar(rival_def);
    else if (home_tab_ == 3) wall_tag = std::string("APEX // ") + OtaUpdater::kAppVersion;
    DrawMoodyUndergroundBackdrop(sw, sh, wall_tag);

    // ---- Concept B Unified Top Asymmetric Slanted Blade Bar (y = 20..60) ------------------------------------------
    constexpr int kTabs = 4;
    const char* const tab_names[kTabs] = {"LOJA", "GARAGEM", "CORRER", "OPÇÕES"};
    const bool window = show_ota_modal_ || offer_guided_;
    int want = home_tab_;
    if (!window && in.tab_prev) want = (home_tab_ + kTabs - 1) % kTabs;
    if (!window && in.tab_next) want = (home_tab_ + 1) % kTabs;

    float tx = 36.0f;
    if (in.using_gamepad) {
        DrawText("[L]", 12, 32, 16, look::kSoft);
    }
    for (int t = 0; t < kTabs; ++t) {
        const float tw = (t == 1) ? 148.0f : 134.0f;
        const Rectangle r{tx, 20.0f, tw, 40.0f};
        const bool on = home_tab_ == t;
        const bool over = !window && CheckCollisionPointRec(GetMousePosition(), r);
        look::SkewBlade(r, 13.0f,
                        on ? look::kVolt : over ? Color{32, 35, 44, 240} : Color{10, 11, 15, 224},
                        on ? BLANK : over ? look::kVolt : Color{255, 255, 255, 210},
                        on ? 0.0f : 1.7f,
                        on ? look::kCrimson : Color{0, 0, 0, 120});
        look::DisplayCentered(tab_names[t], r.x + r.width * 0.5f, r.y + 8.0f, 23, r.width - 26.0f,
                              on ? look::kInk : RAYWHITE, !on);
        if (over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) want = t;
        tx += tw + 8.0f;
    }
    if (in.using_gamepad) {
        DrawText("[R]", static_cast<int>(tx + 4.0f), 32, 16, look::kSoft);
        tx += 34.0f;
    }

    // Inline brutalist APEX DRAG RACING emblem badge (just like Concept B mockup!)
    const Rectangle brand{tx + 12.0f, 22.0f, 148.0f, 36.0f};
    look::SkewBlade(brand, 11.0f, Color{10, 11, 15, 200}, Color{255, 255, 255, 110}, 1.2f);
    look::DisplayCentered("APEX", brand.x + brand.width * 0.5f, brand.y + 2.0f, 19, brand.width - 20.0f, RAYWHITE, false);
    DrawTextCentered("DRAG RACING", brand.x + brand.width * 0.5f - 2.0f, brand.y + 21.0f, 10, brand.width - 20.0f, look::kVolt);

    // Way out in the corner: consoles and phones close games on their own
#if defined(__SWITCH__) || defined(__ANDROID__)
    const Rectangle way_out{static_cast<float>(sw) - 32.0f, 20.0f, 0.0f, 0.0f};
#else
    const Rectangle way_out{static_cast<float>(sw) - 32.0f - 92.0f, 20.0f, 92.0f, 40.0f};
#endif

    // Top-right skewed stark-white money blade
    DrawMoneyBlade(sim_on_ ? std::string("SIMULAÇÃO") : FormatMoney(save.money), way_out.x - (way_out.width > 0.0f ? 8.0f : 0.0f), 20.0f, sim_on_);

    if (want != home_tab_) {
        home_tab_ = want;
        audio.TriggerUiClick();
    }

    RevEngine(db, *active, stats, in, audio, dt, show_ota_modal_ || offer_guided_ || home_tab_ != 1 ? Rectangle{} : kStagePads);

    // ---- Build Bottom Kinetic Blades for each tab -----------------------------------------------------------------
    std::vector<Tile> tiles;
    auto add = [&](Rectangle r, const char* title, const std::string& hint, TileIcon icon, Color color, MenuAction action, bool stage = false) {
        tiles.push_back(Tile{r, title, hint, icon, color, static_cast<int>(action), stage});
    };

    if (home_tab_ == 0) {
        if (dealer_stock_.empty()) {
            dealer_stock_.resize(static_cast<size_t>(kCarClasses));
            for (const CarDef& car : db.Cars()) {
                ClassStock& stock = dealer_stock_[static_cast<size_t>(ClassOf(IndexOf(db, db.CreateStockOwnedCar(car, 0))))];
                ++stock.count;
                if (stock.from == 0 || car.price < stock.from) stock.from = car.price;
            }
        }
        const auto main = MainBladesWithHero(3, 350.0f);
        add(main[3], "CONCESSIONÁRIO", "", TileIcon::NONE, look::kVolt, MenuAction::DEALER, true);
        add(main[0], "P/ CARREIRA", tier.class_name.empty() ? "Sem limite" : "Classe " + tier.class_name, TileIcon::FLAG, look::kCrimson, MenuAction::DEALER_CAREER);
        add(main[1], "CARROS USADOS", "Com peças montadas", TileIcon::KEY, look::kGood, MenuAction::USED_CARS);
        add(main[2], "VENDER", TextFormat("%zu na garagem", save.garage.size()), TileIcon::TAG, tile::kCoal, MenuAction::SELL);
        static constexpr const char* const kClasses[6] = {"CLASSE D", "CLASSE C", "CLASSE B", "CLASSE A", "CLASSE S1", "CLASSE S2"};
        const auto sub = BladeRow(kSubRowY, kSubRowH, 6);
        for (int c = 0; c < 6; ++c) {
            const RGBAColor k = ClassColor(static_cast<CarClass>(c));
            add(sub[static_cast<size_t>(c)], kClasses[c], "", TileIcon::NONE, Color{k.r, k.g, k.b, 255},
                static_cast<MenuAction>(static_cast<int>(MenuAction::DEALER_D) + c));
        }
    } else if (home_tab_ == 1) {
        const auto main = MainBladesWithHero(4, 340.0f);
        add(main[4], "CORRER AGORA", "", TileIcon::NONE, look::kVolt, MenuAction::CAREER, true);
        add(main[0], "OFICINA", "Peças, motor & afinação", TileIcon::WRENCH, look::kCrimson, MenuAction::UPGRADES);
        add(main[1], "DESIGN & VINIS", "Pintura, kits & jantes", TileIcon::BRUSH, look::kIce, MenuAction::PAINT);
        add(main[2], "DYNO", TextFormat("%.0f CV / %.0f Nm", stats.peak_hp, stats.peak_torque_nm), TileIcon::GAUGE, look::kGood, MenuAction::DYNO);
        add(main[3], "OS MEUS CARROS", TextFormat("%zu %s", save.garage.size(), save.garage.size() == 1 ? "carro" : "carros"), TileIcon::CAR, tile::kCoal, MenuAction::MY_CARS);
        const auto sub = BladeRow(kSubRowY, kSubRowH, 4);
        add(sub[0], "SETUPS", "", TileIcon::FOLDER, tile::kCoal, MenuAction::SETUPS);
        add(sub[1], "CONSELHOS", "", TileIcon::BULB, tile::kCoal, MenuAction::ADVICE);
        add(sub[2], "FOTOGRAFIA", "", TileIcon::CAMERA, look::kIce, MenuAction::PHOTO);
        add(sub[3], TextFormat("TROFÉUS (%zu/%zu)", save.trophies.size(), db.Trophies().size()), "", TileIcon::TROPHY, look::kVolt, MenuAction::RECORDS);
    } else if (home_tab_ == 2) {
        const auto main = MainBladesWithHero(5, 310.0f);
        add(main[5], "CARREIRA", "", TileIcon::NONE, look::kVolt, MenuAction::CAREER, true);
        const bool done = save.daily_done == Today();
        add(main[0], "DESAFIO DIA", done ? "Concluído" : "3x prémio", TileIcon::CALENDAR, done ? tile::kCoal : look::kGood, MenuAction::DAILY);
        add(main[1], "REI DA NOITE", save.koth_pot > 0 ? FormatMoney(save.koth_pot) : "Até 5x", TileIcon::MOON, look::kCrimson, MenuAction::KING_NIGHT);
        add(main[2], "ONLINE", around_.Known() ? WhoIsAround() : "Salas", TileIcon::KEY, look::kCrimson, MenuAction::ONLINE);
        add(main[3], "2 JOGADORES", "Ecrã dividido", TileIcon::FLAG, look::kIce, MenuAction::VERSUS);
        add(main[4], "PISTA LIVRE", "Treino & fantasma", TileIcon::ROAD, tile::kCoal, MenuAction::FREE_RUN);
        const auto sub = BladeRow(kSubRowY, kSubRowH, 5);
        add(sub[0], "DESAFIO ALEATÓRIO", "", TileIcon::DICE, look::kIce, MenuAction::CHALLENGE);
        add(sub[1], "TORNEIO", "", TileIcon::TROPHY, cup_.running ? look::kGood : tile::kCoal, MenuAction::CUP);
        add(sub[2], "CLANDESTINAS", "", TileIcon::MOON, look::kCrimson, MenuAction::STREET);
        add(sub[3], "ARRANQUE LANÇADO", "", TileIcon::HORN, tile::kCoal, MenuAction::ROLL);
        add(sub[4], "HANDICAP", "", TileIcon::CLOCK, tile::kCoal, MenuAction::HANDICAP);
    } else {
        const auto main = MainBladesWithHero(3, 340.0f);
        add(main[3], "JOGOS GUARDADOS", "", TileIcon::NONE, look::kVolt, MenuAction::SAVES, true);
        add(main[0], "VELOCÍMETRO", GaugeName(save.hud_style), TileIcon::GAUGE, look::kIce, MenuAction::HUD);
        add(main[1], news ? "NOVA VERSÃO!" : "ATUALIZAÇÕES", OtaUpdater::kAppVersion, TileIcon::ARROW_DOWN, news ? look::kGood : tile::kCoal, MenuAction::UPDATES);
        add(main[2], "DEFINIÇÕES", "Vídeo, áudio & controlos", TileIcon::COG, tile::kCoal, MenuAction::SETTINGS);
        const auto sub = BladeRow(kSubRowY, kSubRowH, 3);
        add(sub[0], "PASSAR O JOGO (WI-FI)", "", TileIcon::DISK, look::kIce, MenuAction::SYNC);
        add(sub[1], "AJUDA & GUIA", "", TileIcon::QUESTION, look::kCrimson, MenuAction::HELP);
        add(sub[2], "SAIR DO JOGO", "", TileIcon::POWER, tile::kCoal, MenuAction::QUIT);
    }

    if (way_out.width > 0.0f) add(way_out, "SAIR", "", TileIcon::NONE, look::kCrimson, MenuAction::QUIT);

    const Rectangle inspect_pill{kStagePads.x + kStagePads.width - 156.0f, kStagePads.y + kStagePads.height + 10.0f, 156.0f, 32.0f};
    const Rectangle theme_pill{inspect_pill.x - 178.0f, inspect_pill.y, 170.0f, 32.0f};
    const bool clicked_inspect = !window && home_tab_ == 1 &&
        ((CheckCollisionPointRec(GetMousePosition(), inspect_pill) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_I) || in.minus_pressed);
    const bool clicked_theme = !window && home_tab_ == 1 &&
        (CheckCollisionPointRec(GetMousePosition(), theme_pill) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT));

    const float live_rev_norm = showroom_.Running()
        ? std::clamp((showroom_.Rpm() - stats.idle_rpm) / std::max(1000.0f, stats.redline_rpm - stats.idle_rpm), 0.0f, 1.0f)
        : 0.0f;
    const float sweep = std::fmod(static_cast<float>(GetTime()) * 0.18f, 1.45f) - 0.15f;
    const int action = RunTiles(tiles, 100 + home_tab_, in, audio, window || clicked_inspect || clicked_theme, [&](const Tile&) {
        if (home_tab_ == 0) {
            const OwnedCar shown = db.CreateStockOwnedCar(showcase, 0);
            const ComputedCarStats sst = db.ComputeCarStats(shown);
            DrawCarOnConcrete(car_renderer, db, shown, sweep);
            DrawClassBadge(IndexOf(db, shown), 40.0f, 104.0f, 32.0f);
            look::DisplayFit(UpperAscii(showcase.name), 40.0f, 144.0f, 24, 245.0f, RAYWHITE, 14, true);
            DrawBrutalistStat(40.0f, 186.0f, FormatMoney(showcase.price), "PREÇO", look::kVolt);
            DrawBrutalistStat(40.0f, 274.0f, TextFormat("%.0f CV", sst.peak_hp), "POTÊNCIA");
            DrawBrutalistStat(40.0f, 362.0f, shown.Drive(showcase), "TRAÇÃO", look::kIce);
        } else if (home_tab_ == 1) {
            const CarRenderAnchors anc = DrawCarOnConcrete(car_renderer, db, *active, sweep, live_rev_norm);
            UpdateAndDrawShowroomExhaust(*active, stats, anc, showroom_.Rpm(), showroom_.Throttle(), false, dt);
            // Left brutalist telemetry stack (exact Concept B!)
            const float bw = DrawClassBadge(IndexOf(db, *active), 40.0f, 104.0f, 32.0f);
            DrawMasteryBadge(*active, 40.0f + bw + 8.0f, 106.0f, 28.0f);
            const std::string cname = !active->nickname.empty() ? active->nickname : (cdef != nullptr ? cdef->name : std::string());
            look::DisplayFit(UpperAscii(cname), 40.0f, 144.0f, 24, 245.0f, RAYWHITE, 14, true);
            DrawBrutalistStat(40.0f, 186.0f, TextFormat("%.0f CV", stats.peak_hp), "POTÊNCIA", look::kIce);
            DrawBrutalistStat(40.0f, 274.0f, TextFormat("%.0f NM", stats.peak_torque_nm), "BINÁRIO");
            if (active->best_quarter_sec > 0.0f) {
                DrawBrutalistStat(40.0f, 362.0f, Hundredths(active->best_quarter_sec), "1/4 MILHA", look::kVolt);
                if (active->best_0_100_sec > 0.0f || active->best_trap_kmh > 0.0f) {
                    const std::string sub_rec =
                        (active->best_0_100_sec > 0.0f ? std::string(TextFormat("0-100: %.2fs", active->best_0_100_sec)) : std::string()) +
                        (active->best_0_100_sec > 0.0f && active->best_trap_kmh > 0.0f ? "  |  " : "") +
                        (active->best_trap_kmh > 0.0f ? std::string(TextFormat("%.0f km/h", active->best_trap_kmh)) : std::string());
                    DrawTextFit(sub_rec, 40.0f, 444.0f, 13, 240.0f, look::kSoft);
                }
            } else {
                DrawBrutalistStat(40.0f, 362.0f, TextFormat("%.0f KG", stats.total_weight_kg), "PESO");
            }
            static constexpr const char* kThemeShort[4] = {"BETÃO", "JDM NÉON", "HANGAR", "ESTÚDIO"};
            const bool th_hov = !window && CheckCollisionPointRec(GetMousePosition(), theme_pill);
            look::SkewBlade(theme_pill, 10.0f, th_hov ? look::kIce : Color{10, 11, 15, 224}, th_hov ? BLANK : Color{255, 255, 255, 165}, 1.4f);
            look::DisplayCentered(TextFormat("GARAGEM: %s", kThemeShort[std::clamp(save.garage_theme, 0, 3)]),
                                  theme_pill.x + theme_pill.width * 0.5f, theme_pill.y + 6.0f, 15, theme_pill.width - 18.0f, th_hov ? look::kInk : look::kIce, !th_hov);
            const bool hov = !window && CheckCollisionPointRec(GetMousePosition(), inspect_pill);
            look::SkewBlade(inspect_pill, 10.0f, hov ? look::kVolt : Color{10, 11, 15, 224}, hov ? BLANK : Color{255, 255, 255, 165}, 1.4f);
            look::DisplayCentered(in.using_gamepad ? "[-] INSPECIONAR" : "INSPECIONAR", inspect_pill.x + inspect_pill.width * 0.5f, inspect_pill.y + 6.0f, 17, inspect_pill.width - 20.0f, hov ? look::kInk : RAYWHITE, !hov);
        } else if (home_tab_ == 2) {
            const ComputedCarStats rst = db.ComputeCarStats(rival_car);
            DrawCarOnConcrete(car_renderer, db, rival_car, sweep);
            const bool is_nemesis = !save.nemesis_rival_id.empty() && save.nemesis_rival_id == rival.id;
            const float bw = DrawClassBadge(IndexOf(db, rival_car), 40.0f, 104.0f, 32.0f);
            if (is_nemesis || rival.is_boss) {
                const Rectangle tag{40.0f + bw + 8.0f, 106.0f, 128.0f, 28.0f};
                look::SkewBlade(tag, 9.0f, is_nemesis ? look::kCrimson : look::kVolt);
                look::DisplayCentered(is_nemesis ? "NEMESIS 2x" : "BOSS", tag.x + tag.width * 0.5f, tag.y + 5.0f, 18, tag.width - 14.0f, is_nemesis ? RAYWHITE : look::kInk, false);
            }
            look::DisplayFit(UpperAscii(rival.name), 40.0f, 144.0f, 24, 245.0f, look::kCrimson, 14, true);
            DrawTextFit(rival_def != nullptr ? rival_def->name : std::string(), 40.0f, 170.0f, 14, 240.0f, look::kSoft);
            DrawBrutalistStat(40.0f, 198.0f, FormatMoney(rival.cash_reward), "PRÉMIO", look::kVolt);
            DrawBrutalistStat(40.0f, 286.0f, TextFormat("%.0f CV", rst.peak_hp), "RIVAL POTÊNCIA");
            DrawTextFit(TextFormat("%s  //  TIER %d", career.name.c_str(), tier.tier), 40.0f, 376.0f, 13, 240.0f, look::kSoft);
            DrawSteps(Rectangle{40.0f, 398.0f, 210.0f, 8.0f}, BeatenIn(save, tier), static_cast<int>(tier.rivals.size()), look::kVolt);
        } else {
            const CarRenderAnchors anc = DrawCarOnConcrete(car_renderer, db, *active, sweep, live_rev_norm);
            UpdateAndDrawShowroomExhaust(*active, stats, anc, showroom_.Rpm(), showroom_.Throttle(), false, dt);
            look::DisplayText("PERFIL", 40.0f, 102.0f, 30, look::kVolt, true);
            DrawTextFit(TextFormat("GRAVAÇÃO %d DE %d", save_mgr.Slot() + 1, SaveManager::kSlots), 40.0f, 136.0f, 14, 230.0f, look::kSoft);
            DrawBrutalistStat(40.0f, 168.0f, TextFormat("%d V / %d D", save.total_wins, save.total_losses), "VITÓRIAS / DERROTAS");
            DrawBrutalistStat(40.0f, 256.0f, TextFormat("%zu %s", save.garage.size(), save.garage.size() == 1 ? "CARRO" : "CARROS"), "GARAGEM", look::kIce);
            DrawBrutalistStat(40.0f, 344.0f, TextFormat("%d  /  %d", save.pinkslips_won, save.koth_best_streak), "PINK SLIPS / REI DA NOITE", look::kCrimson);
        }
    });

    if (clicked_theme) {
        static constexpr const char* kThemeFull[4] = {
            "Garagem: Betão Subterrâneo", "Garagem: Oficina JDM Néon Tóquio",
            "Garagem: Hangar Drag Pôr-do-Sol", "Garagem: Estúdio Escuro Minimalista"
        };
        save.garage_theme = (save.garage_theme + 1) % 4;
        TrackRenderer::SetGarageTheme(save.garage_theme);
        if (!sim_on_) save_mgr.Save(save);
        ShowToast(kThemeFull[save.garage_theme], look::kIce);
        audio.TriggerUiClick();
        return;
    }
    if (clicked_inspect) {
        inspect_mode_ = true;
        audio.TriggerUiClick();
        return;
    }

    // Minimalist floating monochrome footer hairline (zero heavy box!)
    DrawLineEx(Vector2{kMarginX, 666.0f}, Vector2{kMarginX + kFullW, 666.0f}, 1.0f, Color{255, 255, 255, 42});
    const std::string progress = CareerProgress(db, save) + TextFormat("  //  VITÓRIAS: %d", save.total_wins);
    DrawTextFit(news ? "NOVA VERSÃO DISPONÍVEL: " + OtaUpdater::Instance().Status().latest : progress, kMarginX, 676.0f, 14, kFullW * 0.65f, news ? look::kVolt : look::kSoft);
    if (in.using_gamepad) {
        const char* const keys = news ? "[A] ESCOLHER   [Y] ATUALIZAR" : "[A] ESCOLHER   [L] [R] SEPARADORES";
        look::Text(keys, kMarginX + kFullW - look::TextWidth(keys, 14), 676.0f, 14, Color{220, 224, 232, 235});
    } else if (news && !window && DrawInteractiveButton(Rectangle{kMarginX + kFullW - 176.0f, 670.0f, 176.0f, 30.0f}, "ATUALIZAR", true, look::kVolt)) {
        DoAction(MenuAction::UPDATES, db, save, save_mgr, dyno_sim, quit_req);
    }

    if (show_ota_modal_) DrawUpdateModal(in, audio, sw, sh, quit_req);
    else if (in.y_pressed) DoAction(MenuAction::UPDATES, db, save, save_mgr, dyno_sim, quit_req);
    else if (in.x_pressed) DoAction(MenuAction::SETUPS, db, save, save_mgr, dyno_sim, quit_req);
    else DoAction(static_cast<MenuAction>(action), db, save, save_mgr, dyno_sim, quit_req);
}

void UiScreens::HandleUpgradesHub(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer,
                                  TrackRenderer& track_renderer, DynoSimulator& dyno_sim, float dt, int sw, int sh, bool& quit_req) {
    const OwnedCar* active = GetActiveCar(save);
    if (active == nullptr) {
        screen_ = AppScreen::DEALERSHIP;
        return;
    }
    const CarDef* cdef = db.FindCar(active->car_id);
    const EngineDef* engine = db.FindEngine(active->engine_id);
    const ComputedCarStats stats = db.ComputeCarStats(*active);

    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    const std::string eng_stencil = engine != nullptr ? (UpperAscii(engine->code) + " // " + UpperAscii(engine->layout)) : WallTagForCar(cdef);
    DrawMoodyUndergroundBackdrop(sw, sh, eng_stencil);
    DrawTopHeader(db, save, "OFICINA", in.using_gamepad, sw);
    if (screen_ != AppScreen::UPGRADES_HUB) return;
    if (in.cancel && !show_auto_build_) {
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }
    RevEngine(db, *active, stats, in, audio, dt, show_auto_build_ ? Rectangle{} : kStagePads);

    std::vector<Tile> tiles;
    auto add = [&](Rectangle r, const char* title, const std::string& hint, TileIcon icon, Color color, MenuAction action, bool stage = false) {
        tiles.push_back(Tile{r, title, hint, icon, color, static_cast<int>(action), stage});
    };
    const auto main = MainBladesWithHero(3, 360.0f);
    add(main[3], "LOJA MECÂNICA", "", TileIcon::NONE, look::kVolt, MenuAction::MECH, true);
    add(main[0], "AFINAÇÃO", "Caixa, ECU, boost & suspensão", TileIcon::SLIDERS, look::kGood, MenuAction::TUNING);
    add(main[1], "TROCAR MOTOR", engine != nullptr ? engine->code : std::string(), TileIcon::GEARS, look::kCrimson, MenuAction::SWAP);
    add(main[2], "KITS / VISUAL", "Carroçaria, capô & aileron", TileIcon::WING, look::kIce, MenuAction::BODYKITS);
    const auto sub = BladeRow(kSubRowY, kSubRowH, 3);
    add(sub[0], "MELHORIA AUTOMÁTICA", "", TileIcon::MAGIC, look::kVolt, MenuAction::AUTO_UPGRADE);
    add(sub[1], "BANCO DE POTÊNCIA", "", TileIcon::GAUGE, look::kGood, MenuAction::DYNO);
    add(sub[2], "SETUPS GUARDADOS", "", TileIcon::FOLDER, tile::kCoal, MenuAction::SETUPS);

    const float upg_rev = showroom_.Running()
        ? std::clamp((showroom_.Rpm() - stats.idle_rpm) / std::max(1000.0f, stats.redline_rpm - stats.idle_rpm), 0.0f, 1.0f)
        : 0.0f;
    const float sweep = std::fmod(static_cast<float>(GetTime()) * 0.18f, 1.45f) - 0.15f;
    const int action = RunTiles(tiles, 110, in, audio, show_auto_build_, [&](const Tile&) {
        const CarRenderAnchors anc = DrawCarOnConcrete(car_renderer, db, *active, sweep, upg_rev);
        UpdateAndDrawShowroomExhaust(*active, stats, anc, showroom_.Rpm(), showroom_.Throttle(), false, dt);
        DrawClassBadge(IndexOf(db, *active), 40.0f, 104.0f, 32.0f);
        look::DisplayFit(engine != nullptr ? UpperAscii(engine->code) : std::string(), 40.0f, 144.0f, 26, 245.0f, look::kVolt, 14, true);
        if (engine != nullptr) DrawTextFit(EngineSummary(*engine), 40.0f, 174.0f, 13, 245.0f, look::kSoft);
        DrawBrutalistStat(40.0f, 202.0f, TextFormat("%.0f CV", stats.peak_hp), "POTÊNCIA", look::kIce);
        DrawBrutalistStat(40.0f, 290.0f, TextFormat("%.0f NM", stats.peak_torque_nm), "BINÁRIO");
        DrawBrutalistStat(40.0f, 378.0f, TextFormat("%.0f MS", stats.shift_duration_sec * 1000.0f), "PASSAGEM DE CAIXA");
    });

    DrawLineEx(Vector2{kMarginX, 666.0f}, Vector2{kMarginX + kFullW, 666.0f}, 1.0f, Color{255, 255, 255, 42});
    DrawTextFit(TextFormat("%.0f CV @ %.0f rpm  //  %.0f Nm @ %.0f rpm  //  %.0f kg", stats.peak_hp, stats.peak_hp_rpm, stats.peak_torque_nm, stats.peak_torque_rpm, stats.total_weight_kg),
                kMarginX, 676.0f, 14, kFullW - 300.0f, look::kSoft);
    if (in.using_gamepad) {
        const char* const keys = "[A] ESCOLHER   [B] VOLTAR";
        look::Text(keys, kMarginX + kFullW - look::TextWidth(keys, 14), 676.0f, 14, Color{220, 224, 232, 235});
    }
    if (show_auto_build_) DrawAutoBuild(db, save, in, audio, sw, sh);
    else DoAction(static_cast<MenuAction>(action), db, save, save_mgr, dyno_sim, quit_req);
}

}  // namespace drag
