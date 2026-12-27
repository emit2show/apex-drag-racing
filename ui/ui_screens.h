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
#include "../physics/run_recorder.h"
#include "ui_shop.h"
#include "ui_tiles.h"
#include "vinyl_editor.h"
#include <functional>
#include <string>
#include <vector>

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
    HELP = 11,
    UPGRADES_HUB = 12,
    CHALLENGE_SETUP = 13
};

// Everything a tile of the menus can do
enum class MenuAction : int {
    NONE, MY_CARS, UPGRADES, PAINT, DYNO, SETUPS, ADVICE, DEALER, SELL, DEALER_CAREER, DEALER_D, DEALER_C, DEALER_B, DEALER_A, DEALER_S1, DEALER_S2,
    CAREER, CHALLENGE, FREE_RUN, DAILY, HANDICAP, SAVES, HUD, HELP, UPDATES, TRACTION, QUIT, AUTO_UPGRADE, BODYKITS, MECH, TUNING, SWAP
};

// Rivals of a tier already beaten, without the boss, and the first one still to beat
int BeatenIn(const PlayerSaveData& save, const CareerTierDef& tier);
int NextRival(const PlayerSaveData& save, const CareerDef& career, const CareerTierDef& tier);

// Days since 1970, and the class of the challenge of today
int Today();
CarClass DailyClass();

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
    static constexpr int kConversion = 5;  // category of the shop with engines, turbos and driven wheels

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
    // How fast the race runs: the lesson slows it down when there is something to do
    float RaceSpeed() const;
    bool ShowsReplay() const { return show_replay_; }
    // Presses the button that brings the gamepad closer to a tile, and A once it is there
    void SteerTo(MenuAction action, InputState& in) const;
    bool IsRacePaused() const { return race_paused_; }
    OwnedCar* GetActiveCar(PlayerSaveData& save) const;

private:
    void ShowToast(const std::string& msg, Color col = Color{80, 235, 130, 255});
    void DrawTopHeader(const GameDatabase& db, const PlayerSaveData& save, const char* title, bool using_gamepad, int sw);

    void HandleGarageHub(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                         EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                         DynoSimulator& dyno_sim, HudRenderer& hud_renderer, float dt, int sw, int sh, bool& quit_req);

    void HandleUpgradesHub(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer,
                           TrackRenderer& track_renderer, DynoSimulator& dyno_sim, float dt, int sw, int sh, bool& quit_req);
    // Draws a page of tiles and moves the focus between them. Returns the action of the one that was pressed
    int RunTiles(const std::vector<Tile>& tiles, int page, const InputState& in, EngineAudioSynth& audio, bool blocked, const std::function<void(const Tile&)>& draw_stage);
    void DoAction(MenuAction action, GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, DynoSimulator& dyno_sim, bool& quit_req);
    // The shop, on its first page (-1, -1), on a category or on the parts of one place of the car
    void OpenShop(const OwnedCar& car, int category, int slot, AppScreen back);
    void DrawAutoBuild(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, int sw, int sh);

    void LoadGhosts(const GameDatabase& db, const SaveManager& save_mgr);
    const GhostRun* FindGhost(int car_uid, float distance_m) const;
    bool GhostRace(const DragRaceSession& session) const { return !session.HasOpponent() && !test_drive_ && !session.Rules().coached; }
    void ResetTrace();
    void TraceRun(const DragRaceSession& session);
    void SettleGhost(const PlayerSaveData& save, const SaveManager& save_mgr, const DragRaceSession& session);
    GhostView GhostNow(const DragRaceSession& session) const;
    void DrawGhostGap(const DragRaceSession& session, int sw) const;
    void StartGuidedRun(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles);
    void DrawCoach(const DragRaceSession& session, const InputState& in, float dt, int sw);
    void DrawGuidedOffer(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles, const InputState& in, EngineAudioSynth& audio, int sw, int sh);
    void OpenReplay(const DragRaceSession& session, ParticleSystem& particles);
    void HandleReplay(const GameDatabase& db, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, ParticleSystem& particles, float dt, int sw, int sh);
    void PlayRaceAudio(const GameDatabase& db, const DragRaceSession& session, EngineAudioSynth& audio, float throttle, bool silent) const;

    void OpenChallenge(const GameDatabase& db, bool daily);
    void RollChallenge(const GameDatabase& db);
    void HandleChallenge(GameDatabase& db, PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                         DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh);
    int ChallengePrize(const PlayerSaveData& save) const { return challenge_.daily && save.daily_done == Today() ? 0 : challenge_.prize; }
    // Pays the challenge that has just been raced. False if it was another kind of race
    bool SettleChallenge(PlayerSaveData& save, SaveManager& save_mgr, const DragRaceSession& race_session);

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
    void DrawSellWindow(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, int sw, int sh);
    static int LastCareer(const GameDatabase& db, const PlayerSaveData& save);
    // To the garage, on the best car there is for this class
    void AskForClassCar(const GameDatabase& db, const PlayerSaveData& save, const std::string& class_name);

    void DrawHudPicker(const GameDatabase& db, const OwnedCar& car, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                       EngineAudioSynth& audio, const HudRenderer& hud_renderer, int sw, int sh);

    // Lets the player hear a car that stands still: idle, and up to the limiter with the throttle
    void RevEngine(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, const InputState& in, EngineAudioSynth& audio, float dt,
                   bool idle_audible);

    // Setups: the parts, tuning and looks of a car, to repeat on another one of the same model
    void DrawSetups(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh);

    // Saved games: choose, start or delete one
    void OpenSaves(const GameDatabase& db, const PlayerSaveData& save, SaveManager& save_mgr);
    void DrawSaves(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh);

    void SettleRaceOutcome(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, DragRaceSession& race_session);

    AppScreen screen_ = AppScreen::GARAGE_HUB;
    int home_tab_ = 1;           // buy and sell, garage, race, options
    PadMenu tile_nav_;
    int tile_page_ = 0;
    std::vector<Tile> shown_tiles_;
    struct ClassStock {
        int count = 0;
        int from = 0;            // price of the cheapest
    };
    std::vector<ClassStock> dealer_stock_;   // cars on sale by class, counted once
    AppScreen parent_ = AppScreen::GARAGE_HUB;     // where the paint shop, the tuning and the dyno go back to
    AppScreen shop_back_ = AppScreen::UPGRADES_HUB;
    bool show_auto_build_ = false;
    AutoBuild auto_build_;
    struct ChallengeSetup {
        bool ready = false;
        bool daily = false;
        int car_class = 0;
        int distance = 0;        // index in kDistances
        uint32_t seed = 1;
        RivalDef mine;           // the build the player borrows
        RivalDef rival;
        OwnedCar my_car;
        RaceConditions conditions;
        float my_time = 0.0f;
        float rival_time = 0.0f;
        int prize = 0;
    };
    ChallengeSetup challenge_;
    bool active_race_is_challenge_ = false;

    int ghosts_slot_ = -1;          // saved game the ghosts were read from
    std::vector<GhostRun> ghosts_;
    bool use_ghost_ = true;
    bool race_ghost_on_ = false;
    GhostRun race_ghost_;           // the one of this run, a copy: a better run replaces the original
    GhostRun trace_;                // the run in progress
    float trace_last_sec_ = 0.0f;
    float trace_last_m_ = 0.0f;
    float ghost_gap_ = 0.0f;
    bool ghost_beaten_ = false;
    bool offer_guided_ = false;
    float coach_speed_ = 1.0f;
    RunRecorder recorder_;
    DragRaceSession replay_;
    bool show_replay_ = false;
    float replay_time_ = 0.0f;
    float replay_speed_ = 1.0f;
    size_t replay_index_ = 0;
    int garage_cursor_ = 0;
    std::string garage_class_;   // the career sent the player here for a car of this class, empty = came from the menu
    int starter_idx_ = 0;
    bool show_saves_ = false;
    float showroom_rpm_ = 900.0f;

    // Dealership state
    int dealer_cat_idx_ = 0;
    int dealer_car_idx_ = 0;
    int dealer_class_ = -1;      // -1 = every class
    std::string heard_car_;      // whose engine is running in the showroom

    // Mechanical upgrades state
    int shop_level_ = 0;         // categories, places of the car, parts
    int shop_category_ = 0;
    int shop_cursor_ = 0;        // among the places of the category
    int mech_tab_idx_ = 0;       // the place whose parts are shown, a ShopSlot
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
    bool show_ota_modal_ = false;
    bool header_back_clicked_ = false;

    std::string toast_text_;
    Color toast_color_{80, 235, 130, 255};
    float toast_timer_ = 0.0f;
};

}  // namespace drag
