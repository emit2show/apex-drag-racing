#pragma once

#include "../audio/engine_synth.h"
#include "../core/game_db.h"
#include "../core/input_manager.h"
#include "../core/save_manager.h"
#include "../core/types.h"
#include "../physics/drag_physics.h"
#include "../physics/dyno_sim.h"
#include "../render/car_renderer.h"
#include "../render/particle_system.h"
#include "../render/track_renderer.h"
#include "hud_renderer.h"
#include <string>

namespace drag {

enum class AppScreen : int {
    GARAGE_HUB = 0,
    DEALERSHIP = 1,
    MECH_UPGRADES = 2,
    VISUAL_SHOP = 3,
    TUNING_MENU = 4,
    DYNO_ROOM = 5,
    CAREER_SELECT = 6,
    FREE_RUN_SETUP = 7,
    RACE_ACTIVE = 8,
    STARTER_SELECT = 9
};

struct RaceRewardSummary {
    bool settled = false;
    bool career_mode = false;
    bool pink_slips = false;
    bool player_won = false;
    int cash_delta = 0;
    std::string car_transferred_name;
    std::string headline;
};

class UiScreens {
public:
    void Initialize(const GameDatabase& db, PlayerSaveData& save);

    void UpdateAndDraw(GameDatabase& db,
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
                       bool& out_quit_requested);

    AppScreen CurrentScreen() const { return screen_; }
    int HubCursor() const { return hub_cursor_; }
    bool IsRacePaused() const { return race_paused_; }
    OwnedCar* GetActiveCar(PlayerSaveData& save) const;

private:
    void ShowToast(const std::string& msg, Color col = Color{80, 235, 130, 255});
    void DrawTopHeader(const GameDatabase& db, const PlayerSaveData& save, const char* title, bool using_gamepad, int sw);

    void HandleGarageHub(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                         EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                         DynoSimulator& dyno_sim, float dt, int sw, int sh, bool& quit_req);

    void DrawRimPicker(const GameDatabase& db, OwnedCar& car, const OwnedCar& saved, const InputState& in, EngineAudioSynth& audio, Rectangle panel);
    void DrawUpdateModal(const InputState& in, EngineAudioSynth& audio, int sw, int sh, bool& quit_req);

    void HandleStarterSelect(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                             EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                             int sw, int sh);

    void HandleDealership(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                          EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                          int sw, int sh);

    void HandleMechUpgrades(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                            EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                            int sw, int sh);

    void HandleVisualShop(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                          EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                          int sw, int sh);

    void HandleTuningMenu(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                          EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                          int sw, int sh);

    void HandleDynoRoom(GameDatabase& db, PlayerSaveData& save, const InputState& in,
                        EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                        DynoSimulator& dyno_sim, int sw, int sh);

    void HandleCareerSelect(GameDatabase& db, PlayerSaveData& save, const InputState& in,
                            EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                            DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh);

    void HandleFreeRunSetup(GameDatabase& db, PlayerSaveData& save, const InputState& in,
                            EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                            DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh);

    void HandleActiveRace(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                          EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                          ParticleSystem& particles, HudRenderer& hud_renderer,
                          DragRaceSession& race_session, float dt, int sw, int sh);

    void SettleRaceOutcome(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, DragRaceSession& race_session);

    AppScreen screen_ = AppScreen::GARAGE_HUB;
    int hub_cursor_ = 0;
    int starter_idx_ = 0;
    bool show_new_game_modal_ = false;
    float showroom_rpm_ = 900.0f;

    // Dealership state
    int dealer_cat_idx_ = 0;
    int dealer_car_idx_ = 0;

    // Mechanical upgrades state
    int mech_tab_idx_ = 0;
    int mech_item_idx_ = 0;

    // Visual shop state
    int vis_tab_idx_ = 0;
    int vis_row_idx_ = 0;
    bool show_rim_picker_ = false;
    int rim_cursor_ = 0;
    int selected_vinyl_idx_ = 0;
    bool paint_use_hsv_ = false;

    // Tuning state
    int tune_row_idx_ = 0;

    // Career & Race setup state
    int career_tier_idx_ = 0;
    int career_rival_idx_ = 0;
    bool career_pink_slips_ = false;
    int free_run_dist_idx_ = 0;  // 0 = 1/4 mile (402m), 1 = 1/2 mile (804m)

    bool active_race_is_career_ = false;
    RivalDef active_rival_{};
    OwnedCar active_rival_car_{};
    RaceRewardSummary reward_summary_{};
    bool race_paused_ = false;

    // Draft preview & shopping cart state (Mech & Visual shops charge money only on checkout)
    OwnedCar draft_car_{};
    int draft_car_uid_ = -1;
    bool show_cart_modal_ = false;
    bool show_sell_modal_ = false;
    bool show_ota_modal_ = false;
    bool header_back_clicked_ = false;

    std::string toast_text_;
    Color toast_color_{80, 235, 130, 255};
    float toast_timer_ = 0.0f;
};

}  // namespace drag
