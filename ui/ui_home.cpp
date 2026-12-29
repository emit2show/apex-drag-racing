// The main menu and the workshop, made of tiles
#include "ui_screens.h"
#include "../core/video.h"
#include "mech_illustrations.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"
#include "../core/ota_updater.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace drag {

namespace {

constexpr float kTop = 116.0f;
constexpr float kHeight = 536.0f;
constexpr float kGap = 8.0f;
constexpr float kLeftX = 28.0f;
constexpr float kLeftW = 268.0f;
constexpr float kMidX = kLeftX + kLeftW + kGap;
constexpr float kMidW = 540.0f;
constexpr float kRightX = kMidX + kMidW + kGap;
constexpr float kRightW = 1280.0f - 28.0f - kRightX;
constexpr Rectangle kStagePads{524.0f, 222.0f, 310.0f, 56.0f};    // over the car. Not at the foot of the screen: there phones take the finger for a way home

Rectangle Middle() { return Rectangle{kMidX, kTop, kMidW, kHeight}; }
Rectangle LeftTile(int row) { return Rectangle{kLeftX, kTop + static_cast<float>(row) * (kHeight + kGap) * 0.5f, kLeftW, (kHeight - kGap) * 0.5f}; }

// Tiles of the right column, from top to bottom, each with its share of the height
std::vector<Rectangle> RightColumn(const std::vector<float>& shares) {
    float total = 0.0f;
    for (float s : shares) total += s;
    const float room = kHeight - kGap * static_cast<float>(shares.size() - 1);
    std::vector<Rectangle> out;
    float y = kTop;
    for (float s : shares) {
        out.push_back(Rectangle{kRightX, y, kRightW, room * s / total});
        y += out.back().height + kGap;
    }
    return out;
}

void DrawCarInTile(CarRenderer& renderer, const GameDatabase& db, const OwnedCar& car, Rectangle r, float ground) {
    const CarDef* def = db.FindCar(car.car_id);
    if (def == nullptr) return;
    CarRenderPose pose;
    pose.px_per_meter = std::min(118.0f, (r.width - 34.0f) / def->visual.length_m);
    pose.rear_bumper_screen_x = r.x + (r.width - def->visual.length_m * pose.px_per_meter) * 0.5f;
    pose.ground_screen_y = r.y + r.height * ground;
    pose.beam = false;
    if (def->visual.anchors.Valid()) {
        CarRenderPose mirror = pose;
        mirror.reflection = true;
        renderer.DrawCar(db, car, mirror);
        const float h = r.y + r.height - pose.ground_screen_y;
        DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(pose.ground_screen_y), static_cast<int>(r.width), static_cast<int>(h), Color{30, 33, 44, 190}, Color{14, 16, 22, 255});
    }
    renderer.DrawCar(db, car, pose);
}

std::string Hundredths(float t) { return t > 0.0f ? std::string(TextFormat("%.2f s", t)) : std::string("--"); }

}  // namespace

int UiScreens::RunTiles(const std::vector<Tile>& tiles, int page, const InputState& in, EngineAudioSynth& audio, bool blocked, const std::function<void(const Tile&)>& draw_stage) {
    const int before = tile_nav_.Focus();
    int pressed = -1;
    if (!blocked) {
        const bool same = tile_page_ == page;
        tile_nav_.Begin(in, page, 0);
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
    // The tiles of a page that has just opened come up one after the other
    const float age = static_cast<float>(GetTime() - page_since_);
    auto draw = [&](const Tile& still, bool focused) {
        Tile t = still;
        const float at = std::clamp((age - 0.05f - (t.rect.x + t.rect.y * 0.6f) * 0.00012f) / 0.26f, 0.0f, 1.0f);
        t.rect.y += (1.0f - at) * (1.0f - at) * 46.0f;
        DrawTileBack(t, focused);
        if (t.stage) draw_stage(t);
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
        if (b.x > a.x + a.width - 2.0f) in.nav_right = true;
        else if (b.x + b.width < a.x + 2.0f) in.nav_left = true;
        else if (b.y > a.y) in.nav_down = true;
        else in.nav_up = true;
        return;
    }
    in.tab_next = true;
}

void UiScreens::OpenShop(const OwnedCar& car, int category, int slot, AppScreen back) {
    shop_category_ = std::max(0, category);
    shop_level_ = slot >= 0 ? 2 : (category >= 0 ? 1 : 0);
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
        dealer_cat_idx_ = 0;
        dealer_car_idx_ = 0;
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

    // ---- Garage Inspect mode: full showroom zoom with live engine rev & torque chassis vibration ----
    if (inspect_mode_) {
        RevEngine(db, *active, stats, in, audio, dt, Rectangle{static_cast<float>(sw) - 340.0f, 74.0f, 310.0f, 54.0f});
        DrawRectangleGradientV(static_cast<int>(Video::Left()), 54, static_cast<int>(Video::Width()), 110, Color{6, 8, 13, 140}, Color{6, 8, 13, 0});
        DrawRectangleGradientV(static_cast<int>(Video::Left()), sh - 210, static_cast<int>(Video::Width()), 210, Color{6, 8, 13, 0}, Color{6, 8, 13, 210});
        DrawTopHeader(db, save, "INSPECIONAR CARRO", in.using_gamepad, sw);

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
            pose.light_sweep = std::fmod(now * 0.22f, 1.35f) - 0.15f;
            car_renderer.DrawCarShowroom(db, *active, pose);
        }

        // Floating frosted-glass telemetry & Mastery checklist card
        const Rectangle card{28.0f, static_cast<float>(sh) - 166.0f, static_cast<float>(sw) - 56.0f, 138.0f};
        look::Box(card, Color{10, 14, 22, 214}, look::kEdge, 1.5f, 10.0f);
        look::CornerBrackets(card, look::kGold, 14.0f, 2.2f);
        const float bx = card.x + 20.0f;
        const float bw = DrawClassBadge(IndexOf(db, *active), bx, card.y + 16.0f, 32.0f);
        DrawTextFit(!active->nickname.empty() ? active->nickname : (cdef != nullptr ? cdef->name : std::string()), bx + bw + 14.0f, card.y + 18.0f, 26, 480.0f, RAYWHITE);
        DrawMasteryBadge(*active, bx + bw + 510.0f, card.y + 18.0f, 28.0f);
        const EngineDef* edef = db.FindEngine(active->engine_id);
        DrawTextFit(TextFormat("%.0f CV @ %.0f rpm  |  %.0f Nm  |  %.0f kg  |  %s  |  %s  |  1/4 milha: %s",
                               stats.peak_hp, stats.peak_hp_rpm, stats.peak_torque_nm, stats.total_weight_kg,
                               cdef != nullptr ? active->Drive(*cdef).c_str() : "RWD",
                               edef != nullptr ? edef->code.c_str() : "",
                               Hundredths(active->best_quarter_sec).c_str()),
                    bx, card.y + 58.0f, 17, card.width - 230.0f, look::kSoft);

        // 4 Mastery goals strip
        const char* const goals_lbl[4] = {"5 vitórias", "Tempo classe", "Velocidade", "Matar gigante"};
        const bool goals_ok[4] = {active->wins >= 5, active->mastery_sub_et, active->mastery_speed, active->mastery_giant_killer};
        DrawText("MAESTRIA:", static_cast<int>(bx), static_cast<int>(card.y + 96.0f), 15, look::kGold);
        float gx = bx + 98.0f;
        for (int g = 0; g < 4; ++g) {
            const float gw = 166.0f;
            const Rectangle pill{gx, card.y + 90.0f, gw, 28.0f};
            look::Box(pill, goals_ok[g] ? Color{26, 62, 44, 232} : Color{18, 22, 34, 210}, goals_ok[g] ? look::kGood : look::kEdge, 1.2f, 6.0f);
            DrawTextCentered(std::string(goals_ok[g] ? "+ " : "o ") + goals_lbl[g], pill.x + pill.width * 0.5f, pill.y + 6.0f, 14, gw - 10.0f, goals_ok[g] ? look::kGood : look::kSoft);
            gx += gw + 8.0f;
        }

        const bool exit_btn = DrawInteractiveButton(Rectangle{card.x + card.width - 196.0f, card.y + 82.0f, 176.0f, 40.0f},
                                                    in.using_gamepad ? "[B] Voltar" : "Sair", false, look::kCrimson);
        if (exit_btn || in.cancel || header_back_clicked_ || IsKeyPressed(KEY_I)) {
            header_back_clicked_ = false;
            inspect_mode_ = false;
            audio.TriggerUiClick();
        }
        return;
    }

    DrawRectangleGradientV(static_cast<int>(Video::Left()), 54, static_cast<int>(Video::Width()), sh - 54, Color{7, 10, 16, 112}, Color{6, 8, 14, 164});
    DrawTopHeader(db, save, "APEX DRAG RACING", in.using_gamepad, sw);

    RevEngine(db, *active, stats, in, audio, dt, show_ota_modal_ || offer_guided_ || home_tab_ != 1 ? Rectangle{} : kStagePads);

    // ---- Tabs ------------------------------------------------------------------------------------------------------
    constexpr int kTabs = 4;
    const char* const names[kTabs] = {"COMPRAR E VENDER", "GARAGEM", "LET'S RACE", "OPÇÕES"};
    const bool window = show_ota_modal_ || offer_guided_;
    int want = home_tab_;
    if (!window && in.tab_prev) want = (home_tab_ + kTabs - 1) % kTabs;
    if (!window && in.tab_next) want = (home_tab_ + 1) % kTabs;
    const float tab_w = 236.0f;
    const float tab_x = (static_cast<float>(sw) - tab_w * kTabs) * 0.5f;
    if (in.using_gamepad) {
        DrawTextCentered("[L]", tab_x - 26.0f, 74.0f, 19, 40.0f, Color{160, 174, 204, 255});
        DrawTextCentered("[R]", tab_x + tab_w * kTabs + 28.0f, 74.0f, 19, 40.0f, Color{160, 174, 204, 255});
    }
    for (int t = 0; t < kTabs; ++t) {
        const Rectangle r{tab_x + tab_w * static_cast<float>(t), 64.0f, tab_w - 6.0f, 38.0f};
        const bool on = home_tab_ == t;
        const bool over = !window && CheckCollisionPointRec(GetMousePosition(), r);
        const Rectangle tab{r.x, r.y, tab_w + 6.0f, r.height};
        look::ArrowTab(tab, on ? Color{96, 72, 22, 242} : over ? Color{36, 46, 68, 232} : Color{16, 21, 32, 224}, on ? look::kGold : look::kEdge, on ? 2.4f : 1.3f);
        if (on) look::ArrowTab(Rectangle{tab.x - 2.0f, tab.y - 2.0f, tab.width + 4.0f, tab.height + 4.0f}, BLANK, look::Faint(look::kGold, 0.28f), 3.4f);
        DrawTextCentered(names[t], tab.x + tab.width * 0.5f + 4.0f, r.y + 9.0f, 21, tab.width - 48.0f, on ? Color{255, 226, 150, 255} : Color{206, 216, 236, 255});
        if (over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) want = t;
    }
    if (want != home_tab_) {
        home_tab_ = want;
        audio.TriggerUiClick();
    }

    // ---- What each tab has: the first tile is the one in the middle ------------------------------------------------
    const CareerDef& career = db.Careers()[static_cast<size_t>(LastCareer(db, save))];
    const CareerTierDef& tier = career.tiers[static_cast<size_t>(std::clamp(save.UnlockedTier(career.id), 1, static_cast<int>(career.tiers.size())) - 1)];
    const RivalDef& rival = tier.rivals[static_cast<size_t>(NextRival(save, career, tier))];
    const OwnedCar rival_car = db.BuildRivalOwnedCar(rival);
    const CarDef* rival_def = db.FindCar(rival.car_id);
    const UpdatePhase update = OtaUpdater::Instance().Status().phase;
    const bool news = update == UpdatePhase::AVAILABLE || update == UpdatePhase::READY;
    // The showroom window changes car every few seconds
    const CarDef& showcase = db.Cars()[static_cast<size_t>(GetTime() / 5.0) * 7u % db.Cars().size()];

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
        add(Middle(), "CONCESSIONÁRIO", TextFormat("%zu carros, e podes testar todos antes de comprar", db.BaseCars()), TileIcon::NONE, tile::kSteel, MenuAction::DEALER, true);
        add(LeftTile(0), "PARA A TUA\nCARREIRA", tier.class_name.empty() ? std::string("A carreira sem limite aceita qualquer carro") : "Os carros da classe " + tier.class_name + ", a que o teu tier pede", TileIcon::FLAG, tile::kRed, MenuAction::DEALER_CAREER);
        add(LeftTile(1), "VENDER", save.garage.size() == 1 ? std::string("Tens um carro na garagem") : TextFormat("Tens %zu carros na garagem", save.garage.size()), TileIcon::TAG, tile::kCoal, MenuAction::SELL);
        static constexpr const char* const kClasses[6] = {"CLASSE D", "CLASSE C", "CLASSE B", "CLASSE A", "CLASSE S1", "CLASSE S2"};
        const std::vector<Rectangle> rows = RightColumn({1.25f, 1, 1, 1, 1, 1, 1});
        add(rows[0], "CARROS USADOS", "Com peças montadas, e mais baratos", TileIcon::KEY, tile::kGreen, MenuAction::USED_CARS);
        for (int c = 0; c < 6; ++c) {
            const ClassStock& stock = dealer_stock_[static_cast<size_t>(c)];
            const RGBAColor k = ClassColor(static_cast<CarClass>(c));
            add(rows[static_cast<size_t>(c) + 1], kClasses[c], TextFormat("%d carros, desde %s", stock.count, FormatMoney(stock.from).c_str()), TileIcon::CAR,
                Color{static_cast<unsigned char>(k.r * 0.62f), static_cast<unsigned char>(k.g * 0.62f), static_cast<unsigned char>(k.b * 0.62f), 255},
                static_cast<MenuAction>(static_cast<int>(MenuAction::DEALER_D) + c));
        }
    } else if (home_tab_ == 1) {
        const std::string mine = TextFormat("%.0f CV  |  %.0f kg  |  %s  |  1/4 de milha: %s", stats.peak_hp, stats.total_weight_kg, cdef != nullptr ? active->Drive(*cdef).c_str() : "", Hundredths(active->best_quarter_sec).c_str());
        add(Middle(), "OS MEUS CARROS", mine, TileIcon::NONE, tile::kCoal, MenuAction::MY_CARS, true);
        add(LeftTile(0), "MELHORIAS\nE AFINAÇÃO", "Peças, motores, conversões e acertos", TileIcon::WRENCH, tile::kRed, MenuAction::UPGRADES);
        add(LeftTile(1), "PINTURA\nE DESIGN", "Cores, vinis, jantes e néon", TileIcon::BRUSH, tile::kSteel, MenuAction::PAINT);
        const std::vector<Rectangle> rows = RightColumn({1.9f, 1, 1, 1, 1});
        add(rows[0], "BANCO DE\nPOTÊNCIA", TextFormat("%.0f CV às %.0f rpm, %.0f Nm às %.0f rpm", stats.peak_hp, stats.peak_hp_rpm, stats.peak_torque_nm, stats.peak_torque_rpm), TileIcon::GAUGE, tile::kGreen, MenuAction::DYNO);
        add(rows[1], "SETUPS GUARDADOS", "Guarda este carro e repete-o noutro igual", TileIcon::FOLDER, tile::kCoal, MenuAction::SETUPS);
        add(rows[2], "CONSELHOS", "O que mais ajudava o teu carro", TileIcon::BULB, tile::kCoal, MenuAction::ADVICE);
        add(rows[3], "FOTOGRAFIA", "O teu carro em qualquer pista e a qualquer hora", TileIcon::CAMERA, tile::kSteel, MenuAction::PHOTO);
        add(rows[4], "TROFÉUS E PARTILHA", TextFormat("%zu de %zu troféus", save.trophies.size(), db.Trophies().size()), TileIcon::TROPHY, tile::kCoal, MenuAction::RECORDS);
    } else if (home_tab_ == 2) {
        const bool fits = tier.class_name.empty() || ClassOf(IndexOf(db, *active)) == ClassFromName(tier.class_name);
        const std::string next = "A seguir: " + rival.name + (fits ? ", prémio " + FormatMoney(rival.cash_reward) : ". Pede um carro da classe " + tier.class_name);
        add(Middle(), "CARREIRA", next, TileIcon::NONE, tile::kRed, MenuAction::CAREER, true);
        add(LeftTile(0), "DESAFIO\nALEATÓRIO", "Escolhes a classe, a sorte dá-te o carro", TileIcon::DICE, tile::kSteel, MenuAction::CHALLENGE);
        add(LeftTile(1), "PISTA LIVRE", "Treina com o teu carro, sem rival nem apostas", TileIcon::ROAD, tile::kCoal, MenuAction::FREE_RUN);
        const std::vector<Rectangle> rows = RightColumn({1.08f, 1.08f, 1.08f, 1, 1, 1, 1, 1});
        const bool done = save.daily_done == Today();
        add(rows[0], "DESAFIO DO DIA", done ? std::string("Vencido! Amanhã há outro") : "Hoje é a classe " + std::string(ClassName(DailyClass())) + ", e paga o triplo", TileIcon::CALENDAR, done ? tile::kCoal : tile::kGreen, MenuAction::DAILY);
        const std::string koth_hint = save.koth_pot > 0
            ? TextFormat("Série %d  |  Pote: %s  (Recolhe ou arrisca!)", save.koth_streak, FormatMoney(save.koth_pot).c_str())
            : (save.koth_best_streak > 0 ? TextFormat("Arrisca até 5x de noite  |  Recorde: %d vitórias", save.koth_best_streak) : std::string("Série noturna até 5x: recolhe o pote ou arrisca tudo"));
        add(rows[1], "REI DA NOITE", koth_hint, TileIcon::MOON, Color{154, 48, 128, 255}, MenuAction::KING_NIGHT);
        add(rows[2], "ONLINE", around_.Known() ? WhoIsAround() : "Contra um amigo, cada um em sua casa", TileIcon::KEY, tile::kRed, MenuAction::ONLINE);
        add(rows[3], "DOIS JOGADORES", "No mesmo ecrã, com modo kid", TileIcon::FLAG, tile::kSteel, MenuAction::VERSUS);
        add(rows[4], "TORNEIO", cup_.running ? std::string("Estás a meio de um: continua") : std::string("Oito carros, três rondas, uma taça"), TileIcon::TROPHY, cup_.running ? tile::kGreen : tile::kSteel, MenuAction::CUP);
        add(rows[5], "CLANDESTINAS", "De noite, a dinheiro ou pelo carro", TileIcon::MOON, Color{78, 44, 132, 255}, MenuAction::STREET);
        add(rows[6], "ARRANQUE LANÇADO", "Lado a lado, três buzinas e a fundo", TileIcon::HORN, tile::kCoal, MenuAction::ROLL);
        add(rows[7], "HANDICAP", save.bracket_round > 0 ? TextFormat("Vais com %d vitórias seguidas", save.bracket_round) : "Ganha quem é mais regular", TileIcon::CLOCK, tile::kCoal, MenuAction::HANDICAP);
    } else {
        add(Middle(), "JOGOS GUARDADOS", TextFormat("Estás na gravação %d de %d", save_mgr.Slot() + 1, SaveManager::kSlots), TileIcon::NONE, tile::kCoal, MenuAction::SAVES, true);
        add(LeftTile(0), "AJUDA", "Guia de afinação, problemas e soluções", TileIcon::QUESTION, tile::kRed, MenuAction::HELP);
        add(LeftTile(1), "VELOCÍMETRO", GaugeName(save.hud_style), TileIcon::GAUGE, tile::kCoal, MenuAction::HUD);
        const std::vector<Rectangle> rows = RightColumn({1.9f, 1, 1, 1});
        add(rows[0], news ? "NOVA\nVERSÃO!" : "ATUALIZAÇÕES", news ? "A versão " + OtaUpdater::Instance().Status().latest + " está pronta" : std::string("Tens a versão ") + OtaUpdater::kAppVersion, TileIcon::ARROW_DOWN, news ? tile::kGreen : tile::kCoal, MenuAction::UPDATES);
        add(rows[1], "PASSAR O JOGO", "Entre a Switch, o telemóvel e o PC, pelo Wi-Fi", TileIcon::DISK, tile::kSteel, MenuAction::SYNC);
        add(rows[2], "DEFINIÇÕES", "Imagem, áudio, vibração, ajudas e botões", TileIcon::COG, tile::kCoal, MenuAction::SETTINGS);
        add(rows[3], "SAIR", "Grava e fecha o jogo", TileIcon::POWER, tile::kCoal, MenuAction::QUIT);
    }

    // Reserve Inspect pill rect in Garage tab so clicking it does not also trigger the center tile
    const Rectangle inspect_pill{kMidX + kMidW - 146.0f, kTop + 66.0f, 128.0f, 28.0f};
    const bool clicked_inspect = !window && home_tab_ == 1 &&
        ((CheckCollisionPointRec(GetMousePosition(), inspect_pill) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_I) || in.minus_pressed);

    const int action = RunTiles(tiles, 100 + home_tab_, in, audio, window || clicked_inspect, [&](const Tile& t) {
        const Rectangle r = t.rect;
        auto caption = [&](int index, const std::string& name, const std::string& right) {
            DrawClassBadge(index, r.x + 20.0f, r.y + 26.0f, 32.0f);
            const float rw = right.empty() ? 0.0f : static_cast<float>(MeasureText(right.c_str(), 17)) + 14.0f;
            DrawTextFit(name, r.x + 114.0f, r.y + 31.0f, 23, r.width - 136.0f - rw, RAYWHITE);
            if (!right.empty()) DrawText(right.c_str(), static_cast<int>(r.x + r.width - 6.0f - rw), static_cast<int>(r.y + 34.0f), 17, Color{190, 204, 230, 255});
        };
        if (home_tab_ == 0) {
            const OwnedCar shown = db.CreateStockOwnedCar(showcase, 0);
            DrawCarInTile(car_renderer, db, shown, r, 0.68f);
            caption(IndexOf(db, shown), showcase.name, FormatMoney(showcase.price));
        } else if (home_tab_ == 1) {
            DrawCarInTile(car_renderer, db, *active, r, 0.68f);
            caption(IndexOf(db, *active), !active->nickname.empty() ? active->nickname : (cdef != nullptr ? cdef->name : std::string()), save.garage.size() > 1 ? std::string(TextFormat("%zu carros", save.garage.size())) : std::string());
            DrawMasteryBadge(*active, r.x + 20.0f, r.y + 66.0f, 26.0f);
            // Subtle "Inspecionar" showroom button
            const bool hov = !window && CheckCollisionPointRec(GetMousePosition(), inspect_pill);
            look::Box(inspect_pill, hov ? Color{42, 54, 80, 236} : Color{14, 19, 30, 210}, hov ? look::kGold : look::kEdge, 1.3f, 6.0f);
            DrawTextCentered(in.using_gamepad ? "[-] Inspecionar" : "Inspecionar", inspect_pill.x + inspect_pill.width * 0.5f, inspect_pill.y + 6.0f, 15, inspect_pill.width - 10.0f, hov ? look::kGold : look::kSoft);
        } else if (home_tab_ == 2) {
            DrawCarInTile(car_renderer, db, rival_car, r, 0.66f);
            const bool is_nemesis = !save.nemesis_rival_id.empty() && save.nemesis_rival_id == rival.id;
            caption(IndexOf(db, rival_car), rival_def != nullptr ? rival_def->name : std::string(), is_nemesis ? "NEMESIS 2x" : (rival.is_boss ? "BOSS" : ""));
            DrawTextFit(std::string(career.ByClass() ? "Por classes" : "Sem limite") + "  |  " + career.name + "  |  tier " + std::to_string(tier.tier), r.x + 21.0f, r.y + 66.0f, 17, r.width - 40.0f, Color{230, 214, 216, 255});
            DrawSteps(Rectangle{r.x + 20.0f, r.y + 92.0f, r.width - 40.0f, 6.0f}, BeatenIn(save, tier), static_cast<int>(tier.rivals.size()), Color{92, 226, 134, 255});
        } else {
            DrawTileIcon(TileIcon::DISK, Vector2{r.x + 92.0f, r.y + 112.0f}, 150.0f);
            const std::string lines[5] = {"Dinheiro: " + FormatMoney(save.money), TextFormat("Carros: %zu", save.garage.size()), TextFormat("Vitórias: %d", save.total_wins), TextFormat("Derrotas: %d", save.total_losses),
                                          TextFormat("Pink slips: %d  |  Rei da Noite: %d", save.pinkslips_won, save.koth_best_streak)};
            for (int i = 0; i < 5; ++i) DrawTextFit(lines[i], r.x + 176.0f, r.y + 44.0f + static_cast<float>(i) * 31.0f, 22, r.width - 200.0f, i == 0 ? Color{108, 242, 146, 255} : Color{226, 234, 248, 255});
            DrawTextWrapped(CareerProgress(db, save), Rectangle{r.x + 24.0f, r.y + 236.0f, r.width - 48.0f, 60.0f}, 16, Color{198, 212, 236, 255});
        }
    });

    if (clicked_inspect) {
        inspect_mode_ = true;
        audio.TriggerUiClick();
        return;
    }

    // ---- Foot of the page ------------------------------------------------------------------------------------------
    const Rectangle foot{kLeftX, 664.0f, 1280.0f - kLeftX * 2.0f, 42.0f};
    DrawPanel(foot);
    const std::string progress = CareerProgress(db, save) + TextFormat("  |  Vitórias: %d", save.total_wins);
    DrawTextFit(news ? "Há uma versão nova do jogo: " + OtaUpdater::Instance().Status().latest : progress, foot.x + 16.0f, foot.y + 13.0f, 16, foot.width * 0.62f, news ? Color{104, 240, 140, 255} : Color{182, 196, 222, 255});
    if (in.using_gamepad) {
        const char* const keys = news ? "[A] Escolher   [Y] Atualizar" : "[A] Escolher   [L] [R] Separadores";
        look::Text(keys, foot.x + foot.width - 16.0f - look::TextWidth(keys, 16), foot.y + 13.0f, 16, Color{222, 230, 246, 255});
    } else if (news && !window && DrawInteractiveButton(Rectangle{foot.x + foot.width - 190.0f, foot.y + 5.0f, 180.0f, 32.0f}, "Atualizar", true, Color{38, 155, 85, 255})) {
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
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawRectangleGradientV(static_cast<int>(Video::Left()), 54, static_cast<int>(Video::Width()), sh - 54, Color{7, 10, 16, 112}, Color{6, 8, 14, 164});
    DrawTopHeader(db, save, "MELHORIAS E AFINAÇÃO", in.using_gamepad, sw);
    if (screen_ != AppScreen::UPGRADES_HUB) return;
    if (in.cancel && !show_auto_build_) {
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }
    const CarDef* cdef = db.FindCar(active->car_id);
    const EngineDef* engine = db.FindEngine(active->engine_id);
    const ComputedCarStats stats = db.ComputeCarStats(*active);
    RevEngine(db, *active, stats, in, audio, dt, show_auto_build_ ? Rectangle{} : kStagePads);

    std::vector<Tile> tiles;
    auto add = [&](Rectangle r, const char* title, const std::string& hint, TileIcon icon, Color color, MenuAction action, bool stage = false) {
        tiles.push_back(Tile{r, title, hint, icon, color, static_cast<int>(action), stage});
    };
    DrawRibbon(cdef != nullptr ? cdef->name : std::string(), kLeftX, 66.0f, 36.0f);
    add(Middle(), "MECÂNICA", "Escolhe as peças uma a uma", TileIcon::NONE, tile::kRed, MenuAction::MECH, true);
    add(LeftTile(0), "MELHORIA\nAUTOMÁTICA", "Sobe ou desce de classe, o jogo escolhe as peças", TileIcon::MAGIC, tile::kCoal, MenuAction::AUTO_UPGRADE);
    add(LeftTile(1), "KITS E\nCARROÇARIA", "Para-choques, capô, aileron e interior", TileIcon::WING, tile::kSteel, MenuAction::BODYKITS);
    const std::vector<Rectangle> rows = RightColumn({2.0f, 1, 1, 1});
    add(rows[0], "AFINAÇÃO", "Caixa, motor, chassis e luzes de mudança", TileIcon::SLIDERS, tile::kGreen, MenuAction::TUNING);
    add(rows[1], "TROCAR DE MOTOR", engine != nullptr ? "Agora: " + engine->code + ", " + engine->name : std::string(), TileIcon::GEARS, tile::kCoal, MenuAction::SWAP);
    add(rows[2], "BANCO DE POTÊNCIA", TextFormat("%.0f CV e %.0f Nm", stats.peak_hp, stats.peak_torque_nm), TileIcon::GAUGE, tile::kCoal, MenuAction::DYNO);
    add(rows[3], "SETUPS GUARDADOS", "Guarda este carro e repete-o noutro igual", TileIcon::FOLDER, tile::kCoal, MenuAction::SETUPS);

    const int action = RunTiles(tiles, 110, in, audio, show_auto_build_, [&](const Tile& t) {
        const Rectangle r = t.rect;
        DrawCarInTile(car_renderer, db, *active, r, 0.70f);
        DrawClassBadge(IndexOf(db, *active), r.x + 20.0f, r.y + 26.0f, 32.0f);
        if (engine != nullptr) DrawTextFit(EngineSummary(*engine), r.x + 21.0f, r.y + 68.0f, 16, r.width - 42.0f, Color{236, 222, 222, 255});
        DrawTextFit(engine != nullptr ? engine->code : std::string(), r.x + 114.0f, r.y + 31.0f, 23, r.width - 136.0f, RAYWHITE);
    });

    const Rectangle foot{kLeftX, 664.0f, 1280.0f - kLeftX * 2.0f, 42.0f};
    DrawPanel(foot);
    DrawTextFit(TextFormat("%.0f CV às %.0f rpm  |  %.0f Nm às %.0f rpm  |  %.0f kg  |  passagens em %.0f ms", stats.peak_hp, stats.peak_hp_rpm, stats.peak_torque_nm, stats.peak_torque_rpm, stats.total_weight_kg, stats.shift_duration_sec * 1000.0f),
                foot.x + 16.0f, foot.y + 13.0f, 16, foot.width - 340.0f, Color{182, 196, 222, 255});
    if (in.using_gamepad) {
        const char* const keys = "[A] Escolher   [B] Voltar";
        look::Text(keys, foot.x + foot.width - 16.0f - look::TextWidth(keys, 16), foot.y + 13.0f, 16, Color{222, 230, 246, 255});
    }
    if (show_auto_build_) DrawAutoBuild(db, save, in, audio, sw, sh);
    else DoAction(static_cast<MenuAction>(action), db, save, save_mgr, dyno_sim, quit_req);
}

}  // namespace drag
