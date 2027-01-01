#pragma once

#include "../audio/engine_start.h"
#include "../audio/engine_synth.h"
#include "../core/game_db.h"
#include "../core/input_manager.h"
#include "../core/save_manager.h"
#include "face_off.h"
#include "title_screen.h"
#include "../core/net_race.h"
#include "../core/race_list.h"
#include "../core/save_sync.h"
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
#include <array>
#include <functional>
#include <map>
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
    CHALLENGE_SETUP = 13,
    CUP = 14,
    STREET = 15,
    ROLL = 16,
    USED_CARS = 17,
    RECORDS = 18,
    PHOTO = 19,
    SETTINGS = 20,
    VERSUS = 21,
    ONLINE = 22,
    KING_NIGHT = 23
};

// Everything a tile of the menus can do
enum class MenuAction : int {
    NONE, MY_CARS, UPGRADES, PAINT, DYNO, SETUPS, ADVICE, DEALER, SELL, DEALER_CAREER, DEALER_D, DEALER_C, DEALER_B, DEALER_A, DEALER_S1, DEALER_S2,
    CAREER, CHALLENGE, FREE_RUN, DAILY, HANDICAP, SAVES, HUD, HELP, UPDATES, QUIT, AUTO_UPGRADE, BODYKITS, MECH, TUNING, SWAP,
    CUP, STREET, ROLL, USED_CARS, RECORDS, PHOTO, SETTINGS, SYNC, VERSUS, ONLINE, KING_NIGHT
};

// Rivals of a tier already beaten, without the boss, and the first one still to beat
int BeatenIn(const PlayerSaveData& save, const CareerTierDef& tier);
int NextRival(const PlayerSaveData& save, const CareerDef& career, const CareerTierDef& tier);

// Seconds between two cars that crossed the line almost together, or below 0
float PhotoFinishMargin(const DragRaceSession& session);

// Days since 1970, and the class of the challenge of today
int Today();
CarClass DailyClass();

// How far the player is in every career, in one line
std::string CareerProgress(const GameDatabase& db, const PlayerSaveData& save);

struct RaceDistance {
    const char* label;
    float meters;
};
inline constexpr RaceDistance kDistances[5] = {
    {"1/4 de milha  -  402 metros", kQuarterMileM},
    {"1/2 milha  -  804 metros", kHalfMileM},
    {"1 milha  -  1609 metros", kMileM},
    {"2 milhas  -  3219 metros", kTwoMileM},
    {"Pista sem fim", kEndlessM},      // only for training
};
inline constexpr int kRaceDistances = 3;       // the ones there are races of
inline constexpr int kTimedDistances = 4;

// Races with rules of their own, apart from the career
enum class RaceEvent : int { NONE = 0, CUP, STREET, ROLL, KING_NIGHT };

// Eight cars, three rounds. Every entry keeps its number from the first round to the final
struct Cup {
    struct Entry {
        RivalDef driver;             // of the rivals
        OwnedCar car;
        float time = 0.0f;
        bool player = false;
    };
    bool running = false;
    bool won = false;
    bool lost = false;
    int distance = 0;
    int round = 0;                   // 0 quarter-finals, 1 semi-finals, 2 final
    int fee = 0;
    int prize = 0;
    int car_uid = -1;
    std::vector<Entry> entries;
    std::array<std::vector<int>, 4> rounds;   // who is in each round, two by two; the last one is the champion
    RaceConditions conditions;
    // How the car of the player comes out of each race
    float engine_c = 0.0f;
    float tire_c = 0.0f;
    int bottles = -1;
};

// The run that has just ended, by distance, for the graph of the time slip
struct RunGraph {
    static constexpr int kPoints = 160;
    struct Change {
        float at = 0.0f;             // share of the distance
        int gear = 0;
        int grade = 0;
    };
    bool ready = false;
    bool has_other = false;
    bool other_is_ghost = false;
    std::array<float, kPoints> mine{};
    std::array<float, kPoints> other{};
    std::array<float, kPoints> gap{};       // seconds ahead of the other, below 0 = behind
    std::array<float, kPoints> slip{};
    std::vector<Change> changes;
    float top_kmh = 100.0f;
};

struct RaceRewardSummary {
    bool settled = false;
    bool career_mode = false;
    bool pink_slips = false;
    bool player_won = false;
    int cash_delta = 0;
    std::string car_transferred_name;
    std::string headline;
    std::string note;            // what was won or lost, for the races with rules of their own
};

class UiScreens {
public:
    static constexpr int kConversion = 5;  // category of the shop with engines, turbos and driven wheels

    void Initialize(const GameDatabase& db, PlayerSaveData& save);
    void OpenTitle() { title_.Open(); }     // before the menus, when the game starts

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
    bool IsRacePaused() const { return race_paused_ || foul_called_; }
    // The race uses all of a wide screen, the pages stay in the middle
    bool SideToSide() const { return title_.IsOpen() || (screen_ == AppScreen::RACE_ACTIVE && !show_hud_picker_); }
    const NetRace& Online() const { return net_; }
    void LeaveOnline();     // at the end of the game: says goodbye and waits for the threads
    bool MenuOverRace() const { return online_racing_ && online_menu_; }
    // Who commands what when there are two players
    VersusControls Controls() const;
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
    bool GhostRace(const DragRaceSession& session) const { return !session.HasOpponent() && !test_drive_ && !session.Rules().coached && !session.Rules().endless; }
    void ResetTrace();
    void DrawSpeedPage(Rectangle box, const DragRaceSession& session) const;
    void DrawSpeedBoard(const DragRaceSession& session) const;
    void TraceRun(const DragRaceSession& session);
    void SettleGhost(const PlayerSaveData& save, const SaveManager& save_mgr, const DragRaceSession& session);
    GhostView GhostNow(const DragRaceSession& session) const;
    void DrawGhostGap(const DragRaceSession& session, int sw) const;
    void StartGuidedRun(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles);
    void DrawCoach(const DragRaceSession& session, const InputState& in, float dt, int sw);
    // What to do in front of the beams, and the horns of a rolling start
    void DrawStagingHelp(const DragRaceSession& session, const InputState& in, int sw) const;
    void DrawGuidedOffer(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles, const InputState& in, EngineAudioSynth& audio, int sw, int sh);
    void OpenReplay(const DragRaceSession& session, ParticleSystem& particles);
    void HandleReplay(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, ParticleSystem& particles, float dt, int sw, int sh);
    void PlayRaceAudio(const GameDatabase& db, const DragRaceSession& session, EngineAudioSynth& audio, float throttle, bool silent, float rival_throttle = -1.0f);
    void SavePhotoOf(const std::function<void(int, int)>& draw, PlayerSaveData& save, SaveManager& save_mgr);

    // The time slip: its graph, and what it is made of
    void BuildRunGraph(const DragRaceSession& session);
    void DrawRunGraph(Rectangle box, const DragRaceSession& session) const;

    // Tournament, night races and rolling starts
    bool SettleEvent(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const DragRaceSession& race_session);
    void AbandonEvent(PlayerSaveData& save, SaveManager& save_mgr);
    AppScreen ScreenAfterRace(const PlayerSaveData& save) const;
    void StartEvent(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles, RaceEvent event, const RivalDef& rival, float meters, RaceRules rules);
    void PrepareCup(const GameDatabase& db, PlayerSaveData& save);
    void HandleCup(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                   DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh);
    void HandleStreet(GameDatabase& db, PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, DragRaceSession& race_session,
                      ParticleSystem& particles, int sw, int sh);
    void HandleRoll(GameDatabase& db, PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, DragRaceSession& race_session,
                    ParticleSystem& particles, int sw, int sh);
    void HandleKingNight(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                         DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh);
    void DrawPreRaceFaceOff(const GameDatabase& db, const PlayerSaveData& save, const DragRaceSession& session, float dt, int sw, int sh);
    bool PageHeader(const GameDatabase& db, const PlayerSaveData& save, const char* title, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, int sw, int sh);

    // Used cars
    void FillMarket(const GameDatabase& db, const PlayerSaveData& save);
    void HandleUsedCars(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, float dt, int sw, int sh);

    // Trophies, records and codes to share
    void CountRun(const GameDatabase& db, PlayerSaveData& save, const DragRaceSession& session);
    void CheckTrophies(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr);
    void DrawTrophyBanner(float dt, int sw);
    void HandleRecords(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, int sw, int sh);
    void DrawSharePage(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio);

    void HandlePhoto(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                     ParticleSystem& particles, float dt, int sw, int sh);

    // Two players far from each other: the code, the lobby with both cars, the race and its result
    enum class OnlinePage { HOME, NAME, CODE };
    void OpenOnline(const PlayerSaveData& save);
    void HandleOnline(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, int sw, int sh);
    void DrawOnlineName(PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, int sw);
    void DrawOnlineCode(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, int sw);
    void DrawOnlineLobby(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh);
    void DrawOnlineReveal(const GameDatabase& db, const PlayerSaveData& save, const OwnedCar& mine, CarRenderer& car_renderer, int sw, int sh);
    void UpdateOnline(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles, float dt);
    void StartOnlineRace(const GameDatabase& db, const PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles);
    void HandleOnlineRace(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                          ParticleSystem& particles, const HudRenderer& hud_renderer, DragRaceSession& race_session, float dt, int sw, int sh);
    NetRace::Person Me(const PlayerSaveData& save) const;
    std::string WhoIsAround() const;    // empty while it is not known
    void DrawOpenRaces(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, const Rectangle& box);
    NetRace net_;
    RaceList around_;
    int around_page_ = 0;
    OnlinePage online_page_ = OnlinePage::HOME;
    std::string online_typed_;
    std::string online_name_;       // of the other one, as it was written on the screen
    int online_index_ = 0;          // place in the garage of the car that races: the one in use
    bool online_away_ = false;      // gone from the lobby to the garage or the shop: every way out of there leads back
    bool online_told_ = false;      // that the other one is ready
    void FindOnlineCar(const PlayerSaveData& save);
    void PrepareOnlineCar(MenuAction where, const PlayerSaveData& save);
    OwnedCar online_theirs_;
    bool online_theirs_ok_ = false;
    int online_seen_car_ = 0;
    int online_seen_race_ = 0;
    std::array<int, 2> online_score_{};
    std::array<int, 2> online_series_{};   // the best of three that is going on
    bool online_racing_ = false;    // the race on the screen is one of these
    bool online_menu_ = false;      // over a race that does not stop
    bool online_counted_ = false;
    float online_shown_ = 0.0f;
    float online_say_in_ = 0.0f;    // until our car is told again
    float online_both_ = 0.0f;      // seconds with both ready
    int online_known_ = -1;         // the last car of the other one that was shown: until then only its shape is seen
    FaceOff face_off_;

    void DrawCarsOnStrip(const GameDatabase& db, CarRenderer& car_renderer, const RaceConditions& conditions, const Rectangle& view, const OwnedCar& mine, const OwnedCar* theirs, bool settled) const;
    void DrawCarsTable(const GameDatabase& db, const Rectangle& table, const RaceConditions& conditions, const OwnedCar& mine_car, const OwnedCar& their_car) const;

    // The page of the result of a race between two people
    void DrawDuelResult(const GameDatabase& db, const DragRaceSession& race_session, const std::array<std::string, 2>& names, const std::array<int, 2>& score, const std::string& title, int sw, int sh) const;
    void DrawRacePads(const PlayerSaveData& save, const InputState& in, bool can_stage) const;

    // Two players: choosing the cars, the race on a split screen and its result
    void OpenVersus(const GameDatabase& db, const PlayerSaveData& save);
    void LeaveVersus();
    const std::vector<size_t>& VersusList(int source) const;   // cars on sale of a class, from the slowest to the quickest
    void PickVersusCar(const GameDatabase& db, const PlayerSaveData& save, size_t player);
    void HandleVersus(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                      DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh);
    void StartVersus(const GameDatabase& db, const PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles);
    void HandleVersusRace(const GameDatabase& db, PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                          ParticleSystem& particles, const HudRenderer& hud_renderer, DragRaceSession& race_session, float dt, int sw, int sh);
    void DrawVersusHud(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, const HudRenderer& hud_renderer, const DragRaceSession& view, size_t player) const;
    void DrawVersusMiddle(const DragRaceSession& session, int sw) const;
    void DrawVersusResult(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, DragRaceSession& race_session, ParticleSystem& particles, float dt, int sw, int sh);

    void HandleSettings(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, float dt, int sw, int sh);
    void DrawLanguagePicker(PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                            EngineAudioSynth& audio, TrackRenderer& track_renderer, int sw, int sh, bool allow_cancel);
    void DrawTouchEditor(PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, float dt, int sh);
    // The page that has just opened comes in from behind a slanted curtain
    void DrawCurtain(float dt, int sw, int sh);

    void OpenChallenge(const GameDatabase& db, bool daily);
    void RollChallenge(const GameDatabase& db);
    void HandleChallenge(GameDatabase& db, PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                         DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh);
    int ChallengePrize(const PlayerSaveData& save) const { return challenge_.daily && save.daily_done == Today() ? 0 : challenge_.prize; }
    // Pays the challenge that has just been raced. False if it was another kind of race
    bool SettleChallenge(PlayerSaveData& save, SaveManager& save_mgr, const DragRaceSession& race_session);

    void DrawRimPicker(const GameDatabase& db, OwnedCar& car, const OwnedCar& saved, const InputState& in, EngineAudioSynth& audio, Rectangle panel);
    void DrawSpoilerPicker(const GameDatabase& db, OwnedCar& car, const OwnedCar& saved, const InputState& in, EngineAudioSynth& audio, Rectangle panel);
    void DrawAeroPicker(const GameDatabase& db, OwnedCar& car, const OwnedCar& saved, const InputState& in, EngineAudioSynth& audio, Rectangle panel);
    void DrawAeroMaskEditor(const GameDatabase& db, OwnedCar& car, int target, const char* title, const InputState& in, EngineAudioSynth& audio, Rectangle panel);
    void DrawEngineSwapWarning(const GameDatabase& db, const OwnedCar& car, const InputState& in, EngineAudioSynth& audio, int sw, int sh);
    void DrawUpdateModal(const InputState& in, EngineAudioSynth& audio, int sw, int sh, bool& quit_req);

    void HandleStarterSelect(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                             EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                             int sw, int sh);

    void HandleMyCars(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& raw_in,
                      EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                      DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh);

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

    void HandleDynoRoom(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                        EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                        DynoSimulator& dyno_sim, float dt, int sw, int sh);

    void HandleCareerSelect(GameDatabase& db, PlayerSaveData& save, const InputState& in,
                            EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                            DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh);

    void ShowScreen(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& input, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, ParticleSystem& particles,
                    HudRenderer& hud_renderer, DragRaceSession& race_session, DynoSimulator& dyno_sim, float dt, int screen_w, int screen_h, bool& out_quit_requested);
    void OpenSimulator(const PlayerSaveData& save, SaveManager& save_mgr, const OwnedCar& car);
    void CloseSimulator(PlayerSaveData& save, SaveManager& save_mgr);
    void FitForFree(const GameDatabase& db, OwnedCar& car);
    void HandleSimulator(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                         DynoSimulator& dyno_sim, float dt, int sw, int sh);
    void DrawGhostCar(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, OwnedCar& car, const GhostRun& ghost, const InputState& in, EngineAudioSynth& audio, int sw, int sh);
    void HandleFreeRunSetup(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                            EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                            DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh);

    void HandleActiveRace(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                          EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                          ParticleSystem& particles, HudRenderer& hud_renderer,
                          DragRaceSession& race_session, float dt, int sw, int sh);

    // Free run, career race (with a rival) or test drive of a car that is still for sale
    // Test drives are free; the others pay for the fuel they burn
    void StartRun(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles, const OwnedCar& car, const RivalDef* rival,
                  float distance_m, bool test, const RaceRules& rules, const OwnedCar* custom_opp = nullptr);
    // The day a rival races on: it changes after every race
    static uint32_t DayOf(const PlayerSaveData& save, const std::string& rival_id);
    static float CarStamp(const OwnedCar& car, const ComputedCarStats& stats);  // changes when the car does
    static void DrawConditions(const RaceConditions& c, Rectangle box);

    // Handicap races: rival, his time and what is at stake in this round
    void PrepareBracket(const GameDatabase& db, const PlayerSaveData& save, const OwnedCar& car);
    int BracketPrize(const PlayerSaveData& save) const;

    void HandleHelp(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, int sw, int sh);
    // A false start stops the race: back to the line, or it is lost
    enum class FoulAnswer { NONE, AGAIN, GIVE_UP, PLAY_ON };
    bool FoulStands(const DragRaceSession& race_session);
    // `names`: of each lane, empty = the one who is reading. `ask`: the ones who may answer
    FoulAnswer DrawFoul(const DragRaceSession& race_session, const InputState& in, const std::array<std::string, 2>& names, bool ask, bool practice, const char* give_up, float dt, int sw, int sh);
    void BackToTheLine(PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles);
    void DrawBackAtLine(const DragRaceSession& race_session, int sw) const;
    const char* GiveUpLabel() const;
    void RestartRun(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles);

    // Choices over the list of engines. Returns where the list starts
    float DrawEngineFilters(const GameDatabase& db, const std::string& stock_id, const InputState& in, EngineAudioSynth& audio, Rectangle list);
    void DrawSellWindow(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, int sw, int sh);
    static int LastCareer(const GameDatabase& db, const PlayerSaveData& save);
    // To the garage, on the best car there is for this class
    void AskForClassCar(const GameDatabase& db, const PlayerSaveData& save, const std::string& class_name);

    void DrawHudPicker(const GameDatabase& db, const OwnedCar& car, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                       EngineAudioSynth& audio, const HudRenderer& hud_renderer, float dt, int sw, int sh);
    void DrawHudEditor(const GameDatabase& db, const OwnedCar& car, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                       EngineAudioSynth& audio, const HudRenderer& hud_renderer, float dt, int sw, int sh);
    int hud_row_ = 0;               // colours of the gauge: numbers, needle or background
    bool edit_hud_ = false;         // placing the gauge and its lights
    int hud_piece_ = 0;             // 0 gauge, 1 lights, 2 VTEC
    bool hud_drag_ = false;
    float hud_panel_y_ = 12.0f;

    // Lets the player hear a car that stands still: the throttle starts it and takes it up to the limiter
    // `pads`: where two buttons for the thumbs fit, throttle and key, when there is no controller in the hands
    void RevEngine(const GameDatabase& db, const OwnedCar& car, const ComputedCarStats& stats, const InputState& in, EngineAudioSynth& audio, float dt, const Rectangle& pads);
    void DrawRevPads() const;
    void UpdateAndDrawShowroomExhaust(const OwnedCar& car, const ComputedCarStats& stats, const CarRenderAnchors& anchors, float rpm, float throttle, bool force_burst, float dt);

    // Setups: the parts, tuning and looks of a car, to repeat on another one of the same model
    void DrawSetups(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh);

    // Saved games: choose, start or delete one
    void OpenSaves(const GameDatabase& db, const PlayerSaveData& save, SaveManager& save_mgr);
    void DrawSaves(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh);

    // The game being played, to and from another device
    void OpenSync(const PlayerSaveData& save, SaveManager& save_mgr);
    void DrawSync(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh);
    void DrawSyncGame(const GameDatabase& db, const PlayerSaveData& game, const std::string& title, bool newest, Rectangle r, CarRenderer& car_renderer) const;

    void SettleRaceOutcome(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, DragRaceSession& race_session);

    AppScreen screen_ = AppScreen::GARAGE_HUB;
    TitleScreen title_;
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
    bool new_run_ = true;           // the strip has to be swept before the next picture
    int replay_view_ = 0;           // 0 = changes by itself, then side, wheel and finish line
    float photo_finish_sec_ = 0.0f; // time left with the picture of the line stopped
    bool photo_finish_shown_ = false;
    float photo_margin_ = -1.0f;    // seconds between both cars when it was a photo finish, or below 0
    int heard_gear_ = 1;            // what the sounds of the race have already played
    int heard_tree_ = 0;
    bool heard_launch_ = false;
    bool heard_finish_ = false;
    int run_changes_ = 0;           // gear changes of this run, and how many were at the right point
    int run_good_changes_ = 0;
    RunGraph graph_;
    int slip_page_ = 0;             // 0 = times, 1 = graph

    RaceEvent race_event_ = RaceEvent::NONE;
    Cup cup_;
    int street_idx_ = 0;
    int street_stake_ = 0;          // index of the bet; the last one is car against car
    int street_bet_ = 0;
    int roll_distance_ = 1;
    int roll_speed_ = 1;            // 0 = 60 km/h, 1 = 100 km/h
    uint32_t roll_seed_ = 0;
    struct RollSetup {
        float stamp = -1.0f;        // what it was prepared for
        RivalDef rival;
        RaceConditions conditions;
        float mine = 0.0f;
        float theirs = 0.0f;
        int prize = 0;
    };
    RollSetup roll_;
    bool roll_quick_ = false;       // a race with anybody instead of the bosses
    int roll_class_ = -1;           // -1 = that of the car in use
    int roll_boss_ = 0;
    void DrawRollBosses(GameDatabase& db, PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, DragRaceSession& race_session, ParticleSystem& particles);

    struct UsedCar {
        std::string key;
        OwnedCar car;
        int price = 0;
        int worth = 0;              // new, with the same parts
        std::string story;
        std::vector<std::string> faults;   // a wreck, when there are any
        int races = 0;                     // in the workshop before it can be used
    };
    static constexpr int kWorkshopBays = 2;
    static OwnedCar WornCar(const OwnedCar& car, float wear);
    void DeliverRepairs(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr);
    std::string market_key_;
    std::vector<UsedCar> market_;
    int market_idx_ = 0;

    int records_tab_ = 0;
    int records_scroll_ = 0;
    int records_distance_ = 0;
    std::string typed_code_;
    int key_cursor_ = 0;
    std::vector<std::string> new_trophies_;   // names waiting for their banner
    float banner_sec_ = 0.0f;

    struct PhotoSetup {
        int place = 0;
        int hour = 2;
        int weather = 0;
        int pose = 0;
        float zoom = 1.25f;
        Vector2 shift{0.0f, 0.0f};
        bool hide = false;
        int row = 0;
        float run_m = 40.0f;
        int car_uid = -1;
    };
    PhotoSetup photo_;
    DragRaceSession photo_session_;

    struct VersusSide {
        int source = 0;             // 0 = the garage, then each class of the dealer
        int index = 0;
        OwnedCar car;
    };
    std::array<VersusSide, 2> versus_{};
    std::vector<std::vector<size_t>> versus_lists_;
    int versus_distance_ = 0;
    uint32_t versus_day_ = 1;
    bool versus_swapped_ = false;
    bool versus_racing_ = false;    // the race on the screen is one of these
    std::array<bool, 2> versus_kid_{};
    std::array<int, 2> versus_score_{};
    bool versus_counted_ = false;
    float versus_shown_ = 0.0f;     // seconds since the result came up
    int heard_other_gear_ = 1;
    DragRaceSession versus_view_;   // the same race, seen by the second player
    TrackRenderer versus_track_;
    ParticleSystem versus_smoke_;

    bool edit_touch_ = false;
    bool show_video_ = false;       // how the picture is made on this machine
    int video_row_ = 0;
    bool show_audio_ = false;       // the levels of each kind of sound
    int audio_row_ = 0;
    float audio_demo_ = -1.0f;      // seconds of the run that lets each level be heard, below 0 = silent
    void DrawVideoSettings(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, int sw, int sh);
    void DrawAudioLevels(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, float dt, int sw, int sh);
    void PlayAudioDemo(const GameDatabase& db, const PlayerSaveData& save, EngineAudioSynth& audio, float dt);
    int touch_sel_ = 6;
    int touch_preset_ = 0;
    bool touch_drag_ = false;

    int curtain_page_ = -1;         // the page that was drawn last
    float curtain_ = 0.0f;          // 1 = closed, 0 = open
    bool curtain_back_ = false;
    double page_since_ = 0.0;       // when the tiles of this page came in
    float replay_time_ = 0.0f;
    float replay_speed_ = 1.0f;
    size_t replay_index_ = 0;
    int garage_cursor_ = 0;
    std::string garage_class_;   // the career sent the player here for a car of this class, empty = came from the menu
    int starter_idx_ = 0;
    bool show_saves_ = false;
    bool slot_copy_ = false;         // there is a copy of the game that was in this place before the last swap
    bool show_sync_ = false;
    SaveSync sync_;
    bool sync_typing_ = false;
    std::string sync_typed_;
    PlayerSaveData sync_theirs_;     // the game of the other device
    bool sync_read_ = false;
    bool sync_settled_ = false;
    int sync_keep_ = -1;             // waiting for a yes: 1 this game stays, 0 the other one
    std::string sync_problem_;
    // The engine of the car on show: off until the throttle is touched, and off again a while after it is left alone
    EngineStart showroom_;
    float showroom_brake_ = 0.0f;    // seconds of holding the brake
    float showroom_pedal_ = 0.0f;    // the throttle under the thumb
    Rectangle rev_pads_{};           // on this frame, empty = none
    struct ShowroomFx {
        Vector2 pos{0.0f, 0.0f};
        Vector2 vel{0.0f, 0.0f};
        float radius = 8.0f;
        float growth = 24.0f;
        float life = 0.0f;
        float max_life = 0.3f;
        Color color{255, 160, 40, 240};
        bool smoke = false;
    };
    std::vector<ShowroomFx> showroom_fx_;
    float showroom_prev_rpm_ = 0.0f;
    float showroom_prev_thr_ = 0.0f;
    float showroom_fx_cd_ = 0.0f;

    // Dealership state
    int dealer_cat_idx_ = 0;     // 0 = Marcas (grid), 1 = Todos, 2..8 = categorias
    int dealer_car_idx_ = 0;
    int dealer_brand_idx_ = 0;
    std::string dealer_brand_;   // non-empty when browsing models of a selected manufacturer
    int dealer_class_ = -1;      // -1 = every class
    int dealer_sort_ = 0;        // 0 = padrão, 1 = preço ↑, 2 = preço ↓, 3 = potência ↓, 4 = nome A-Z
    std::map<std::string, std::string> dealer_version_;  // which engine is chosen for the models that have several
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
    int vis_look_slot_ = 0;
    bool show_rim_picker_ = false;
    int rim_cursor_ = 0;
    bool show_spoiler_picker_ = false;
    int spoiler_cursor_ = 0;
    int spoiler_fit_row_ = -1;   // -1 = picking wing in grid, 0..3 = adjusting dx/dy/scale/rot sliders
    int aero_picker_kind_ = 0;   // 0 = closed, 1 = front, 2 = rear, 3 = skirt, 4 = exhaust
    int aero_cursor_ = 0;
    int aero_fit_row_ = -1;
    bool aero_mask_mode_ = false;
    int aero_mask_idx_ = 0;
    int aero_mask_row_ = 0;
    float vis_zoom_ = 1.0f;
    Vector2 vis_pan_{0.0f, 0.0f};
    bool vis_panning_ = false;
    Vector2 vis_pan_last_{0.0f, 0.0f};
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
    int free_garage_rival_uid_ = 0;  // 0 = solo/ghost, >0 = race against your own garage car on Lane 2
    int dyno_compare_uid_ = 0;       // 0 = none, >0 = overlay another garage car's HP/Torque curve on Dyno
    uint32_t free_day_ = 0;      // track and weather of the training chosen by hand, 0 = the one of the ghost or the usual one
    bool show_ghost_car_ = false;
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
    bool foul_called_ = false;      // the race is stopped after a false start, waiting for an answer
    float foul_shown_ = 0.0f;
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
    bool sim_on_ = false;           // trying a build: the screens work with sim_save_ and nothing is written
    PlayerSaveData sim_save_;
    std::vector<GhostRun> sim_ghosts_;   // the real ones, meanwhile
    bool show_test_modal_ = false;
    bool show_hud_picker_ = false;

    // Draft preview & shopping cart state (Mech & Visual shops charge money only on checkout)
    OwnedCar draft_car_{};
    int draft_car_uid_ = -1;
    bool show_cart_modal_ = false;
    bool show_sell_modal_ = false;
    bool show_compare_modal_ = false;
    bool show_lang_picker_ = false;
    int lang_cursor_ = 0;
    bool show_ota_modal_ = false;
    bool header_back_clicked_ = false;

    // V1.0 features: Inspect mode, X-Ray cutaway, Face-Off, Rei da Noite, Nemesis & Online 2.0
    bool inspect_mode_ = false;
    float waited_sec_ = 0.0f;       // since only the other car is still racing
    bool end_tapped_ = false;       // the button that ends a run on the strip without an end
    bool skip_tapped_ = false;      // the button that goes straight to the time slip
    bool show_xray_ = false;
    float faceoff_sec_ = 0.0f;
    std::string faceoff_quote_;
    std::string rival_post_quote_;
    bool nemesis_active_ = false;
    int legend_bonus_paid_ = 0;

    // Rei da Noite (King of the Hill) prepared round
    float koth_stamp_ = -1.0f;
    int koth_prep_streak_ = -1;
    RivalDef koth_rival_{};
    RaceConditions koth_conditions_{};
    int koth_round_prize_ = 0;

    // Online 2.0 quick reactions & garage respect
    int online_my_react_ = -1;
    float online_my_react_sec_ = 0.0f;
    int online_other_react_ = -1;
    float online_other_react_sec_ = 0.0f;
    int online_respected_car_ = -1;
    int online_react_cursor_ = 0;

    std::string toast_text_;
    Color toast_color_{80, 235, 130, 255};
    float toast_timer_ = 0.0f;
};

}  // namespace drag
