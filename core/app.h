#pragma once

#include "../audio/engine_synth.h"
#include "../physics/drag_physics.h"
#include "../physics/dyno_sim.h"
#include "../render/car_renderer.h"
#include "../render/particle_system.h"
#include "../render/track_renderer.h"
#include "../ui/hud_renderer.h"
#include "../ui/ui_screens.h"
#include "game_db.h"
#include "input_manager.h"
#include "save_manager.h"
#include "types.h"

namespace drag {

class DragRacingApp {
public:
    static constexpr int kScreenWidth = 1280;
    static constexpr int kScreenHeight = 720;

    bool Initialize(bool fixed_window = false);   // fixed: for the automatic pictures
    void Run();
    void Shutdown();

    // Headless automated validation of JSON DB, fixed-timestep physics, dyno, and save system
    int RunHeadlessValidation();
    int RunScreenshotTour(const std::string& out_dir, const std::string& from);  // from = a word of the script, empty = all of it
    int RunSceneryShots(const std::string& out_dir);  // the same race on every strip, under every weather

private:
    GameDatabase db_;
    SaveManager save_mgr_;
    PlayerSaveData save_;
    InputManager input_mgr_;

    EngineAudioSynth audio_;
    CarRenderer car_renderer_;
    TrackRenderer track_renderer_;
    ParticleSystem particles_;
    HudRenderer hud_renderer_;
    DragRaceSession race_session_;
    DynoSimulator dyno_sim_;
    UiScreens ui_;

    double physics_accumulator_ = 0.0;
    std::array<std::array<bool, 2>, 2> pending_versus_{};   // changes of gear of both players, up and down
    bool pending_shift_up_ = false;
    bool pending_shift_down_ = false;
    void LoadUiFont();               // sharp for the pixels that the screen has now
    void DrawFrameRate(float dt);
    Font ui_font_{};
    Font display_font_{};
    int ui_font_size_ = 0;
    float rate_sec_ = 0.0f;          // the pictures of the last half second
    int rate_count_ = 0;
    float rate_shown_ = 0.0f;
    bool initialized_ = false;
};

}  // namespace drag
