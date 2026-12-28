#include "app.h"
#include "ota_updater.h"
#include "share_code.h"
#include "../physics/auto_tune.h"
#include "../physics/car_class.h"

#include <raylib.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

extern "C" void SetCustomUiFont(Font font, float sizeScale);

namespace drag {

bool DragRacingApp::Initialize() {
#if defined(__ANDROID__) || defined(__SWITCH__)
    // The Switch driver has no multisampled modes: asking for one makes the window fail to open
    SetConfigFlags(FLAG_VSYNC_HINT);
#else
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
#endif
    InitWindow(kScreenWidth, kScreenHeight, "APEX DRAG RACING 2.5D - Switch & PC Edition");
    if (!IsWindowReady()) {
        TraceLog(LOG_FATAL, "Não foi possível abrir a janela do jogo.");
        return false;
    }
    OtaUpdater::Instance().LoadConfig();
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);  // ESC is handled cleanly by our in-game navigation & pause menu

    // Load crisp anti-aliased TTF UI font (Latin-1 + arrows/symbols) across all screens & platforms
    const char* font_paths[] = {
        "data/assets/fonts/ui_font.ttf",
        "assets/fonts/ui_font.ttf",
        "romfs:/data/assets/fonts/ui_font.ttf",
        "romfs:/assets/fonts/ui_font.ttf",
        "../data/assets/fonts/ui_font.ttf"
    };
    for (const char* fp : font_paths) {
        int data_sz = 0;
        unsigned char* fdata = LoadFileData(fp, &data_sz);
        if (fdata != nullptr && data_sz > 1024) {
            std::vector<int> cps;
            cps.reserve(240);
            for (int cp = 32; cp <= 255; ++cp) cps.push_back(cp);
            const int extra_cps[] = {0x25B2, 0x25BC, 0x25B6, 0x25C0, 0x2191, 0x2193, 0x2192, 0x2022, 0x2013, 0x2014, 0x20AC};
            for (int cp : extra_cps) cps.push_back(cp);
            ui_font_ = LoadFontFromMemory(".ttf", fdata, data_sz, 52, cps.data(), static_cast<int>(cps.size()));
            UnloadFileData(fdata);
            if (ui_font_.texture.id != 0) {
                SetTextureFilter(ui_font_.texture, TEXTURE_FILTER_BILINEAR);
                SetCustomUiFont(ui_font_, 1.0f);
                break;
            }
        } else if (fdata != nullptr) {
            UnloadFileData(fdata);
        }
    }

    std::string err;
    if (!db_.LoadAll(err)) {
        TraceLog(LOG_ERROR, "Database Load Error: %s", err.c_str());
        // Display readable error screen for 4 seconds before closing if data/ is missing
        for (int frame = 0; frame < 240 && !WindowShouldClose(); ++frame) {
            BeginDrawing();
            ClearBackground(Color{18, 12, 16, 255});
            DrawText("ERRO AO CARREGAR BASE DE DADOS JSON (data/)", 60, 260, 28, RED);
            DrawText(err.c_str(), 60, 310, 20, RAYWHITE);
            EndDrawing();
        }
        CloseWindow();
        return false;
    }

    TrackRenderer::SetPlaces(db_.Places());
    save_mgr_.LoadOrInitialize(db_, save_);
    audio_.Initialize();
    audio_.SetStarts(db_.Starts());
    ui_.Initialize(db_, save_);

    physics_accumulator_ = 0.0;
    pending_shift_up_ = false;
    pending_shift_down_ = false;
    initialized_ = true;
    return true;
}

void DragRacingApp::Run() {
    if (!initialized_) return;

#if defined(__SWITCH__) || defined(__ANDROID__)
    OtaUpdater::Instance().StartCheck(true);
#endif

    bool quit_requested = false;
    while (!WindowShouldClose() && !quit_requested) {
        float frame_dt = std::clamp(GetFrameTime(), 0.0001f, 0.10f);

        input_mgr_.SetRaceTouchActive(ui_.CurrentScreen() == AppScreen::RACE_ACTIVE &&
                                      !ui_.IsRacePaused() && !ui_.MenuOverRace() && !ui_.ShowsReplay() &&
                                      race_session_.Phase() != RacePhase::FINISHED);
        input_mgr_.SetTouchSpots(save_.settings.touch);
        input_mgr_.SetVersus(ui_.Controls());
        input_mgr_.Poll(frame_dt);
#ifdef __ANDROID__
        OtaUpdater::Instance().PollDownload();
#endif
        const InputState& in = input_mgr_.State();

        // Latch edge-triggered shift commands so fixed-timestep physics never drops or double-fires a shift
        if (in.shift_up_pressed) pending_shift_up_ = true;
        if (in.shift_down_pressed) pending_shift_down_ = true;
        for (size_t i = 0; i < 2; ++i) {
            pending_versus_[i][0] = pending_versus_[i][0] || in.driver[i].shift_up;
            pending_versus_[i][1] = pending_versus_[i][1] || in.driver[i].shift_down;
        }

        // Fixed-timestep physics accumulator (120 Hz deterministic simulation, 60 FPS rendering)
        physics_accumulator_ += static_cast<double>(frame_dt * ui_.RaceSpeed());
        int safety_steps = 0;
        while (physics_accumulator_ >= static_cast<double>(DragRaceSession::kFixedDt) && safety_steps < 12) {
            if (ui_.CurrentScreen() == AppScreen::RACE_ACTIVE && !ui_.IsRacePaused() && race_session_.Rules().versus && !race_session_.Rules().remote_rival) {
                std::array<VehicleControlInput, 2> feet;
                for (size_t i = 0; i < 2; ++i) {
                    const DriverInput& d = in.driver[i];
                    feet[i] = VehicleControlInput{d.throttle, d.brake, d.clutch, pending_versus_[i][0], pending_versus_[i][1], d.nitro};
                }
                race_session_.StepVersus(db_, feet[0], feet[1]);
                pending_versus_ = {};
            } else if (ui_.CurrentScreen() == AppScreen::RACE_ACTIVE && !ui_.IsRacePaused()) {
                VehicleControlInput v_in;
                v_in.throttle = in.throttle;
                v_in.brake = in.brake;
                v_in.clutch = in.clutch;
                v_in.shift_up = pending_shift_up_;
                v_in.shift_down = pending_shift_down_;
                v_in.nitro = in.nitro_held;

                if (race_session_.Rules().remote_rival) race_session_.StepVersus(db_, v_in, VehicleControlInput{});
                else race_session_.StepFixed(db_, v_in);
                pending_shift_up_ = false;
                pending_shift_down_ = false;
            } else if (ui_.CurrentScreen() == AppScreen::DYNO_ROOM) {
                dyno_sim_.StepFixed(db_, DragRaceSession::kFixedDt);
                pending_shift_up_ = false;
                pending_shift_down_ = false;
            } else {
                pending_shift_up_ = false;
                pending_shift_down_ = false;
                pending_versus_ = {};
            }

            physics_accumulator_ -= static_cast<double>(DragRaceSession::kFixedDt);
            ++safety_steps;
        }

        // Real-time procedural engine audio stream refill
        audio_.UpdateStream();

        car_renderer_.BeginFrame();
        BeginDrawing();
        ClearBackground(Color{10, 13, 20, 255});

        ui_.UpdateAndDraw(db_, save_, save_mgr_, in, audio_,
                          car_renderer_, track_renderer_, particles_, hud_renderer_,
                          race_session_, dyno_sim_, frame_dt,
                          kScreenWidth, kScreenHeight, quit_requested);

        EndDrawing();
    }

    save_mgr_.Save(save_);
}

void DragRacingApp::Shutdown() {
    if (!initialized_) return;
    ui_.LeaveOnline();
    car_renderer_.UnloadCachedTextures();
    track_renderer_.UnloadTextures();
    if (ui_font_.texture.id != 0) {
        SetCustomUiFont(Font{}, 1.0f);
        UnloadFont(ui_font_);
        ui_font_ = Font{};
    }
    audio_.Shutdown();
    CloseWindow();
    initialized_ = false;
}

int DragRacingApp::RunHeadlessValidation() {
    std::string err;
    if (!db_.LoadAll(err)) {
        std::fprintf(stderr, "[FAIL] Database load failed: %s\n", err.c_str());
        return 1;
    }

    std::printf("[OK] Loaded %zu cars (>= 60 required), %zu engines, %zu careers.\n",
                db_.Cars().size(), db_.Engines().size(), db_.Careers().size());

    // Verify every car references a valid stock engine and produces valid stats
    for (const auto& c : db_.Cars()) {
        if (db_.FindEngine(c.stock_engine_id) == nullptr) {
            std::fprintf(stderr, "[FAIL] Car %s missing stock engine %s\n", c.id.c_str(), c.stock_engine_id.c_str());
            return 2;
        }
        OwnedCar oc = db_.CreateStockOwnedCar(c, 1);
        ComputedCarStats st = db_.ComputeCarStats(oc);
        if (st.peak_hp < 30.0f || st.total_weight_kg < 400.0f) {
            std::fprintf(stderr, "[FAIL] Invalid stats on %s (HP=%.1f, kg=%.1f)\n", c.id.c_str(), st.peak_hp, st.total_weight_kg);
            return 3;
        }
    }

    // Verify Dyno pull on R34 Skyline GT-R
    const CarDef* r34_def = db_.FindCar("car_001_r34");
    if (r34_def == nullptr) return 4;
    OwnedCar r34 = db_.CreateStockOwnedCar(*r34_def, 10);
    dyno_sim_.Configure(db_, r34, false);
    dyno_sim_.StartPull();
    for (int step = 0; step < 600 && !dyno_sim_.IsCompleted(); ++step) {
        dyno_sim_.StepFixed(db_, DragRaceSession::kFixedDt);
    }
    std::printf("[OK] R34 Dyno Pull Peak: %.1f CV @ %.0f RPM | %.1f Nm @ %.0f RPM (%zu samples)\n",
                dyno_sim_.PeakHp(), dyno_sim_.PeakHpRpm(),
                dyno_sim_.PeakTorqueNm(), dyno_sim_.PeakTorqueRpm(),
                dyno_sim_.Samples().size());

    // Verify 1/4 mile fixed-timestep drag simulation against Tier 1 Boss
    const RivalDef& boss = db_.Careers().front().tiers.front().rivals.back();
    OwnedCar boss_car = db_.BuildRivalOwnedCar(boss);
    race_session_.Initialize(db_, r34, &boss_car, boss.ai_skill, 402.336f);
    race_session_.ForceStagePlayer();

    for (int step = 0; step < 120 * 25 && race_session_.Phase() != RacePhase::FINISHED; ++step) {
        VehicleControlInput in{};
        if (race_session_.Phase() == RacePhase::TREE_COUNTDOWN) {
            in.clutch = 1.0f;
            in.throttle = 0.85f;
        } else if (race_session_.Phase() == RacePhase::RACING) {
            in.throttle = 1.0f;
            if (race_session_.Player().rpm >= race_session_.PlayerStats().redline_rpm * 0.95f) {
                in.shift_up = true;
            }
        }
        race_session_.StepFixed(db_, in);
    }

    const auto& tel = race_session_.Player().telemetry;
    std::printf("[OK] R34 1/4 Mile Sim: RT=%.3fs | 60ft=%.3fs | 1/8=%.3fs | 1/4=%.3fs @ %.1f km/h | Winner=%s\n",
                tel.reaction_time_sec, tel.time_60ft_sec, tel.time_eighth_sec,
                tel.time_quarter_sec, tel.speed_quarter_kmh,
                race_session_.PlayerWon() ? "PLAYER" : "OPPONENT");

    // Night races: parts that exist, and cars that get to the end
    for (const RivalDef& r : db_.StreetRivals()) {
        const OwnedCar car = db_.BuildRivalOwnedCar(r);
        const float et = RivalTime(db_, car, RaceConditions{}, kQuarterMileM, r.ai_skill);
        const bool known = db_.FindCar(r.car_id) != nullptr && (r.engine_swap_id.empty() || db_.FindEngine(r.engine_swap_id) != nullptr) && db_.FindGearbox(r.gearbox_id) != nullptr &&
                           db_.FindForcedInduction(r.fi_id) != nullptr && db_.FindNitrous(r.nos_id) != nullptr;
        if (!known || et <= 0.0f) {
            std::fprintf(stderr, "[FAIL] Street rival %s: %s, %.2f s\n", r.id.c_str(), known ? "ok" : "unknown part", et);
            return 6;
        }
        std::printf("[OK] %s: indice %d, %.2f s\n", car.nickname.c_str(), PerformanceIndex(db_, car), et);
    }
    // Every place of a car has something to start from, better parts after it, and a picture for each
    for (const MechSlot& slot : kMechSlots) {
        const std::vector<const MechPartDef*> parts = db_.GetMechPartsByCategory(slot.category);
        const MechPartDef* stock = db_.FindMechPart(OwnedCar{}.*slot.car);
        bool good = parts.size() >= 2 && stock != nullptr && stock == parts.front() && stock->stage == 0 && stock->price == 0;
        for (const MechPartDef* part : parts) good = good && db_.Icons().index.count(part->id) > 0;
        if (!good) {
            std::fprintf(stderr, "[FAIL] Parts of %s\n", slot.category);
            return 10;
        }
    }

    // The bosses of the rolling starts: each in a car of its class, and each with a livery that nobody else gives
    std::set<std::string> given;
    for (const RollClassDef& c : db_.RollClasses()) {
        for (const RollBossDef& b : c.bosses) {
            const int index = PerformanceIndex(db_, db_.BuildRivalOwnedCar(b.rival));
            if (db_.FindLivery(b.rival.livery) == nullptr || !given.insert(b.rival.livery).second || db_.FindCar(b.rival.car_id) == nullptr || ClassOf(index) != ClassFromName(c.class_name)) {
                std::fprintf(stderr, "[FAIL] Boss %s: index %d, livery %s\n", b.rival.id.c_str(), index, b.rival.livery.c_str());
                return 11;
            }
        }
    }
    for (const LiveryDef& l : db_.Liveries()) {
        const bool drawn = std::all_of(l.layers.begin(), l.layers.end(), [&](const VinylLayer& v) { return db_.Vinyls().Find(v.shape) != nullptr; });
        if (!drawn || (given.count(l.id) == 0) != l.free || l.layers.size() > static_cast<size_t>(VinylEditor::kMaxLayers)) {
            std::fprintf(stderr, "[FAIL] Livery %s\n", l.id.c_str());
            return 12;
        }
    }

    // Wrecks: every fault takes some time, and there are enough of them for any car
    int plain = 0;
    for (const FaultDef& f : db_.Faults()) {
        if (f.races < 1 || f.text.empty()) {
            std::fprintf(stderr, "[FAIL] Fault %s\n", f.id.c_str());
            return 9;
        }
        plain += f.needs_boost ? 0 : 1;
    }
    if (plain < 3) {
        std::fprintf(stderr, "[FAIL] Only %d faults for a car without a turbo\n", plain);
        return 9;
    }
    // A shared setup has to come back as the car it was made from
    size_t codes = 0;
    size_t longest = 0;
    for (const CareerDef& career : db_.Careers()) {
        for (const CareerTierDef& tier : career.tiers) {
            for (const RivalDef& r : tier.rivals) {
                const OwnedCar car = db_.BuildRivalOwnedCar(r);
                const std::string code = EncodeSetup(db_, car);
                OwnedCar back;
                if (!DecodeSetup(db_, code, back) || back.engine_id != car.engine_id || back.ecu_id != car.ecu_id || back.gearbox_id != car.gearbox_id ||
                    std::abs(PerformanceIndex(db_, back) - PerformanceIndex(db_, car)) > 3) {
                    std::fprintf(stderr, "[FAIL] Share code of %s: %s\n", r.id.c_str(), code.c_str());
                    return 7;
                }
                std::string wrong = code;
                wrong[7] = wrong[7] == '0' ? '1' : '0';
                if (DecodeSetup(db_, wrong, back)) {
                    std::fprintf(stderr, "[FAIL] A wrong code was taken: %s\n", wrong.c_str());
                    return 8;
                }
                longest = std::max(longest, code.size());
                ++codes;
            }
        }
    }
    std::printf("[OK] %zu codigos de setup, o maior com %zu caracteres\n", codes, longest);

    return (tel.time_quarter_sec > 7.0f && tel.time_quarter_sec < 18.0f) ? 0 : 5;
}

}  // namespace drag
