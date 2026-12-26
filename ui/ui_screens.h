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
#include "color_picker.h"
#include "hud_renderer.h"
#include "vinyl_editor.h"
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
    STARTER_SELECT = 9,
    MY_CARS = 10,
    HELP = 11
};

// How far the player is in every career, in one line
std::string CareerProgress(const GameDatabase& db, const PlayerSaveData& save);

struct RaceDistance {
    const char* label;
    float meters;
};
inline constexpr RaceDistance kDistances[3] = {
    {"1/4 de milha  -  402 metros", kQuarterMileM},
    {"1/2 milha  -  804 metros", kHalfMileM},
    {"1 milha  -  1609 metros", kMileM},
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
                         DynoSimulator& dyno_sim, HudRenderer& hud_renderer, float dt, int sw, int sh, bool& quit_req);

    void DrawRimPicker(const GameDatabase& db, OwnedCar& car, const OwnedCar& saved, const InputState& in, EngineAudioSynth& audio, Rectangle panel);
    void DrawEngineSwapWarning(const GameDatabase& db, const OwnedCar& car, const InputState& in, EngineAudioSynth& audio, int sw, int sh);
    void DrawUpdateModal(const InputState& in, EngineAudioSynth& audio, int sw, int sh, bool& quit_req);

    void HandleStarterSelect(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                             EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                             int sw, int sh);

    void HandleMyCars(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& raw_in,
                      EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, int sw, int sh);

    void HandleDealership(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                          EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                          DragRaceSession& race_session, ParticleSystem& particles, float dt, int sw, int sh);

    void HandleMechUpgrades(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                            EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                            float dt, int sw, int sh);

    void HandleVisualShop(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                          EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                          float dt, int sw, int sh);

    void HandleTuningMenu(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                          EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                          int sw, int sh);

    void DrawGearChart(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, Rectangle card) const;
    void DrawEngineMapCard(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, Rectangle card) const;
    void DrawChassisCard(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, Rectangle card) const;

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

    // Free run, career race (with a rival) or test drive of a car that is still for sale
    // Test drives are free; the others pay for the fuel they burn
    void StartRun(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles, const OwnedCar& car, const RivalDef* rival,
                  float distance_m, bool test, const RaceRules& rules);
    // The day a rival races on: it changes after every race
    static uint32_t DayOf(const PlayerSaveData& save, const std::string& rival_id);
    static float CarStamp(const OwnedCar& car, const ComputedCarStats& stats);  // changes when the car does
    static void DrawConditions(const RaceConditions& c, Rectangle box);

    // Handicap races: rival, his time and what is at stake in this round
    void PrepareBracket(const GameDatabase& db, const PlayerSaveData& save, const OwnedCar& car);
    int BracketPrize(const PlayerSaveData& save) const;

    void HandleHelp(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, int sw, int sh);
    void RestartRun(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles);

    // Choices over the list of engines. Returns where the list starts
    float DrawEngineFilters(const GameDatabase& db, const std::string& stock_id, const InputState& in, EngineAudioSynth& audio, Rectangle list);
    void DrawRepairWindow(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, int sw, int sh);
    void DrawSellWindow(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, int sw, int sh);
    // State of the parts that wear, over the car in the main menu
    void DrawConditionPanel(const GameDatabase& db, const OwnedCar& car, Rectangle box) const;
    // Asks before a race with a part that is about to break
    void DrawWearWarning(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, int sw, int sh);
    // True when the race has to wait for the answer of the player
    bool HoldForWear(const GameDatabase& db, const OwnedCar& car);
    // To the garage, on the best car there is for this class
    void AskForClassCar(const GameDatabase& db, const PlayerSaveData& save, const std::string& class_name);

    void DrawHudPicker(const GameDatabase& db, const OwnedCar& car, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                       EngineAudioSynth& audio, const HudRenderer& hud_renderer, int sw, int sh);

    // Lets the player hear a car that stands still: idle, and up to the limiter with the throttle
    void RevEngine(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, const InputState& in, EngineAudioSynth& audio, float dt,
                   bool idle_audible);

    // The clutch, engine, turbo, gearbox and tyres stay as worn as the run left them
    void KeepWear(PlayerSaveData& save, const DragRaceSession& race_session);

    // Setups: the parts, tuning and looks of a car, to repeat on another one of the same model
    void DrawSetups(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh);

    // Saved games: choose, start or delete one
    void OpenSaves(const GameDatabase& db, const PlayerSaveData& save, SaveManager& save_mgr);
    void DrawSaves(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh);

    void SettleRaceOutcome(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, DragRaceSession& race_session);

    AppScreen screen_ = AppScreen::GARAGE_HUB;
    int hub_cursor_ = 0;
    int garage_cursor_ = 0;
    AppScreen garage_from_ = AppScreen::GARAGE_HUB;  // the warning before a race sends the player to the repairs and back
    std::string garage_class_;   // the career sent the player here for a car of this class, empty = came from the menu
    int starter_idx_ = 0;
    bool show_saves_ = false;
    float showroom_rpm_ = 900.0f;

    // Dealership state
    int dealer_cat_idx_ = 0;
    int dealer_car_idx_ = 0;
    std::string heard_car_;      // whose engine is running in the showroom

    // Mechanical upgrades state
    int mech_tab_idx_ = 0;
    int mech_item_idx_ = 0;
    int engine_type_ = 0;        // filters and order of the engine list, 0 = all of them, by price
    int engine_trait_ = 0;
    int engine_sort_ = 0;
    std::string swap_engine_id_;  // engine waiting for the player to accept the swap

    // Visual shop state
    int vis_tab_idx_ = 0;
    int vis_row_idx_ = 0;
    bool show_rim_picker_ = false;
    int rim_cursor_ = 0;
    enum class ColorTarget : int { PAINT = 0, PEARL = 1, RIMS = 2, NEON = 3 };
    ColorPicker color_picker_;
    ColorTarget color_target_ = ColorTarget::PAINT;
    VinylEditor vinyl_editor_;

    // Tuning state
    int tune_tab_ = 0;           // gearbox, engine, chassis, lights
    int tune_row_idx_ = 0;
    float tune_stamp_ = 0.0f;    // changes with every setting, to know when to simulate again
    float tune_wait_ = 0.0f;
    float tune_time_sec_ = 0.0f;
    float tune_before_sec_ = 0.0f;
    int tune_car_uid_ = -1;

    // Career & Race setup state
    int career_idx_ = 0;
    int career_tier_idx_ = 0;
    int career_rival_idx_ = -1;  // -1 = the first one still to beat
    bool career_pink_slips_ = false;
    int free_run_dist_idx_ = 0;  // index in kDistances
    bool free_bracket_ = false;  // the free run page shows the handicap races
    uint32_t free_day_ = 0;
    struct BracketSetup {
        uint32_t day = 0;        // what it was prepared for
        int distance = -1;
        int car_uid = -1;
        float car_power = 0.0f;
        RivalDef rival;
        RaceConditions conditions;
        float rival_time = 0.0f;
        float my_time = 0.0f;    // announced by the player
        float expected = 0.0f;   // what the car should do
    };
    BracketSetup bracket_;
    // What both cars should do on the day of the race that is selected in the career
    struct Forecast {
        std::string rival_id;
        uint32_t day = 0;
        float stamp = 0.0f;
        float wait = 0.0f;       // worked out once the selection stands still for a moment
        float mine = 0.0f;
        float theirs = 0.0f;
    };
    Forecast forecast_;
    bool active_race_is_bracket_ = false;
    int help_tab_ = 0;
    int help_topic_ = 0;

    bool active_race_is_career_ = false;
    RivalDef active_rival_{};
    OwnedCar active_rival_car_{};
    RaceRewardSummary reward_summary_{};
    bool race_paused_ = false;
    OwnedCar race_car_{};        // the car on the strip, kept even if pink slips take it from the garage
    bool test_drive_ = false;
    struct SlotView {
        bool used = false;
        PlayerSaveData game;
    };
    std::vector<SlotView> slot_views_;
    int slot_cursor_ = 0;
    int slot_delete_ = -1;       // slot waiting for "yes, delete it"
    bool show_setups_ = false;
    int setup_cursor_ = 0;       // 0 = "save this car", then the saved ones
    int setup_apply_ = -1;       // saved setup waiting for the player to accept its price
    bool show_test_modal_ = false;
    bool show_hud_picker_ = false;

    // Draft preview & shopping cart state (Mech & Visual shops charge money only on checkout)
    OwnedCar draft_car_{};
    int draft_car_uid_ = -1;
    bool show_cart_modal_ = false;
    bool show_sell_modal_ = false;
    bool show_repair_modal_ = false;
    bool show_wear_warning_ = false;
    bool wear_accepted_ = false; // "race anyway": the page behind starts the race by itself
    bool show_ota_modal_ = false;
    bool header_back_clicked_ = false;

    std::string toast_text_;
    Color toast_color_{80, 235, 130, 255};
    float toast_timer_ = 0.0f;
};

}  // namespace drag
