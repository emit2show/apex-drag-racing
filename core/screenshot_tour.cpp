#include "app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <string>

namespace drag {

namespace {

enum class TourStage : int {
    GARAGE = 0,
    GOTO_DEALER,
    DEALER,
    GOTO_MECH,
    MECH,
    GOTO_VISUAL,
    VISUAL,
    GOTO_TUNING,
    TUNING,
    GOTO_DYNO,
    DYNO,
    GOTO_CAREER,
    CAREER,
    RACE,
    RESULTS,
    SCRIPT,
    CATALOG,
    DONE
};

OwnedCar BuildShowcaseCar(const GameDatabase& db, const std::string& car_id, int uid, int style_seed,
                          RGBAColor paint, PaintFinish finish, bool neon) {
    const CarDef* def = db.FindCar(car_id);
    if (def == nullptr) def = &db.Cars().front();
    OwnedCar car = db.CreateStockOwnedCar(*def, uid);

    car.intake_id = "intake_s3";
    car.exhaust_id = "exhaust_s3";
    car.camshaft_id = "cam_s2";
    car.internals_id = "internals_s3";
    car.ecu_id = "ecu_s3";
    car.weight_id = "weight_s2";
    car.clutch_id = "clutch_s3";
    car.tires_id = "tires_s4";
    car.fi_id = "fi_single_pro";
    car.nos_id = "nos_100";
    car.tuning.launch_control_rpm = 7200.0f;

    car.front_bumper_style = (style_seed + 3) % 10;
    car.rear_bumper_style = (style_seed + 2) % 10;
    car.side_skirt_style = (style_seed + 4) % 10;
    car.hood_style = (style_seed + 1) % 10;
    car.spoiler_style = (style_seed + 6) % 10;
    car.bodykit_preset = style_seed == 1 ? 4 : 5;
    car.headlights_style = (style_seed + 2) % 10;
    car.taillights_style = (style_seed + 5) % 10;
    car.rims_style = 10 + (style_seed * 37 + 58) % 100;
    car.exhaust_visual_style = (style_seed + 3) % 10;
    car.interior_style = (style_seed + 8) % 10;
    car.rim_size_inch = std::min(19, def->chassis.MaxRim());
    car.tire_profile = def->chassis.MinProfile(car.rim_size_inch) * 0.4f + def->chassis.MaxProfile(car.rim_size_inch) * 0.6f;
    car.rim_color = RGBAColor{30, 32, 36, 255};
    car.paint_color = paint;
    car.paint_finish = finish;
    car.window_tint = 0.75f;
    car.neon_enabled = neon;
    car.neon_color = RGBAColor{0, 220, 255, 230};

    VinylLayer stripe;
    stripe.shape = "twin";
    stripe.pos_x = 0.50f;
    stripe.pos_y = 0.45f;
    stripe.scale_x = 0.80f;
    stripe.scale_y = 0.10f;
    stripe.color = RGBAColor{245, 245, 250, 220};
    car.vinyls.push_back(stripe);

    VinylLayer number;
    number.shape = "numberdisc";
    number.pos_x = 0.55f;
    number.pos_y = 0.50f;
    number.scale_x = 0.16f;
    number.scale_y = 0.30f;
    number.color = RGBAColor{20, 20, 24, 235};
    car.vinyls.push_back(number);
    return car;
}

// The rest of the tour is a list of presses on the gamepad and pictures to take. One letter is one press:
// A B X Y, U D L R on the d-pad, l r shoulders, z Z triggers, P pause, + and -; "." waits and anything longer is a picture
constexpr const char* kScript[] = {
    ".", "A", "Z", "Z", ".", "08b_carreira_milha.png", "Y", ".", "08e_carreira_classes.png", "r", "r", "r", ".", ".", ".", ".", "08f_classe_b.png", "l", "l", "l", "A", ".", "01c_garagem_classe.png", "B", "Y", "B",
    // Test drive from the dealership, and another gauge from the pause menu
    "D", "D", "A", ".", "01b_garagem.png", "R", "+", ".", "01d_vender.png", "R", "A", ".", "B", "D", "D", "D", "D", "D", "A", "D", "D", "Y", ".", "02b_testar.png", "D", "A", ".", ".", ".", ".", ".", ".", "02c_teste.png",
    "P", ".", "D", "D", "10c_pausa_teste.png", "A", ".", ".", "18_velocimetro.png", "R", "R", ".", ".", "18b_velocimetro.png", "A", ".", "D", "D", "D", "D", "A", ".", "B",
    // Engine swap: the parts of the old engine must not follow
    "U", "U", "U", "U", "A", "l", "D", ".", "03h_chassis.png", "l", "D", "D", ".", "03g_arrefecimento.png", "l", ".", "03f_tracao.png", "l", "l", ".", "03j_motores.png", "R", "R", "R", "R", "R", ".", "03k_motores_v8.png", "L", "L", "L", "L", "L", "Y", "X", ".", "03l_motores_vtec.png", "A", ".", "03c_aviso_motor.png", "A", ".", "03d_motor_novo.png", "-", ".", "03e_orcamento.png", "B", "+", "B",
    // Paint, vinyls and wheels
    "D", "A", "r", ".", "04c_pintura.png", "D", "A", ".", "04d_cores.png", "r", ".", "04e_rgb.png", "l", "R", "D", ".", "A",
    "r", ".", "04f_camadas.png", "D", ".", "04g_camada.png", "U", "A", ".", "04h_catalogo.png", "r", "r", "D", "R", ".", "04i_catalogo.png", "A", ".", "R", "R", ".", "04j_colocar.png",
    "Y", ".", "04k_cor_vinil.png", "R", "A", "X", "A", ".", "04l_camadas.png", "r", ".", "04m_rodas.png", "B", ".",
    // Keep the setup of this car and look at its price again
    "X", ".", "A", "D", ".", "20_setups.png", "A", ".", "20b_aplicar_setup.png", "B", "B",
    // Tuning: every tab, then the automatic one
    "D", "A", "r", ".", "D", "D", ".", ".", ".", "06c_motor.png", "r", "D", "D", "D", "D", "D", ".", "06d_chassis.png", "r", ".", "06b_luzes.png", "r", "Y", ".", ".", ".", ".", ".", "06e_automatica.png", "B",
    // Worn tyres: the menu shows it, and the race asks first
    "!", ".", "21_estado.png", "U", "U", "U", "U", "A", ".", "A", ".", "21b_aviso_desgaste.png", "D", "A", ".", ".", ".", "21c_corre_assim.png", "P", ".", "D", "D", "D", "D", "A", ".", ".", "21d_depois.png",
    "A", ".", "A", ".", "A", ".", ".", "21e_reparar.png", "A", ".", ".", "21f_reparado.png", "B", ".", ".", "B", ".",
    "D", "A", "X", ".", "01e_reparar.png", "B", ".", "01f_garagem.png", "B", "U",
    // Handicap race
    "A", ".", "07b_treino.png", "r", ".", "R", "R", ".", "07c_handicap.png", "A", ".", ".", ".", ".", "07d_handicap_pista.png", "P", ".", "D", "D", "D", "A", ".",
    // Help
    "U", "U", "U", "A", ".", "07e_ajuda_carro.png", "r", ".", "07f_ajuda.png", "r", "r", ".", "07g_ajuda.png", "l", "l", "r", "r", "r", "r", ".", "07h_ajuda.png", "B",
    // Saved games, and out through the menu
    "U", "A", ".", ".", "19_jogos.png", "D", "A", ".", "19b_jogo_novo.png", "Y", ".", "U", "A", ".", "U", ".", "A", "."};

const char* PressScripted(InputState& in, const char* step) {
    if (step[1] != '\0') return step;
    switch (step[0]) {
        case 'A': in.confirm = true; break;
        case 'B': in.cancel = true; break;
        case 'X': in.x_pressed = in.special_action = true; break;
        case 'Y': in.y_pressed = in.special_action = true; break;
        case 'U': in.nav_up = true; break;
        case 'D': in.nav_down = true; break;
        case 'L': in.nav_left = true; break;
        case 'R': in.nav_right = true; break;
        case 'l': in.tab_prev = true; break;
        case 'r': in.tab_next = true; break;
        case 'z': in.subtab_prev = true; break;
        case 'Z': in.subtab_next = true; break;
        case 'P': in.pause_pressed = true; break;
        case '+': in.plus_pressed = true; break;
        case '-': in.minus_pressed = true; break;
        default: break;
    }
    return nullptr;
}

bool CheckEngineSwap(const OwnedCar& car) {
    const auto old_kit = car.engine_kits.find("eng_rb26dett");
    const bool ok = car.engine_id != "eng_rb26dett" && car.intake_id == "intake_stock" && car.fi_id == "fi_stock" && old_kit != car.engine_kits.end() &&
                    old_kit->second.intake_id == "intake_s3" && car.vinyls.size() == 3;
    if (!ok) {
        TraceLog(LOG_ERROR, "FAILED: motor %s, admissao %s, %d vinis", car.engine_id.c_str(), car.intake_id.c_str(), static_cast<int>(car.vinyls.size()));
    }
    return ok;
}

bool ExportFrame(const std::string& dir, const char* name) {
    Image img = LoadImageFromScreen();
    std::string path = dir + "/" + name;
    bool ok = ExportImage(img, path.c_str());
    UnloadImage(img);
    std::printf("[TOUR] %s %s\n", ok ? "Saved" : "FAILED", path.c_str());
    return ok;
}

}  // namespace

int DragRacingApp::RunSceneryShots(const std::string& out_dir) {
    MakeDirectory(out_dir.c_str());
    const OwnedCar mine = BuildShowcaseCar(db_, "car_001_r34", 1, 1, RGBAColor{24, 92, 235, 255}, PaintFinish::PEARL, false);
    const CarDef* other = db_.FindCar("car_021_charger_69");
    const OwnedCar theirs = db_.CreateStockOwnedCar(other != nullptr ? *other : db_.Cars().front(), 2);

    std::vector<RaceConditions> days;
    auto add = [&](const TrackPlace& p, Weather weather, Hour hour) {
        RaceConditions c;
        c.place = p.name;
        c.where = p.where;
        c.scene = p.id;
        c.weather = weather;
        c.hour = hour;
        days.push_back(c);
    };
    for (size_t i = 0; i < db_.Places().size(); ++i) add(db_.Places()[i], Weather::CLEAR, static_cast<Hour>(i % 3));
    for (size_t i = 0; i < db_.Places().size(); ++i) {
        const TrackPlace& p = db_.Places()[i];
        for (size_t w = 1; w < p.weather.size(); ++w) {
            if (p.weather[w] > 0) add(p, static_cast<Weather>(w), static_cast<Hour>((i + w) % 3));
        }
    }

    constexpr float kFrame = 1.0f / 60.0f;
    for (const RaceConditions& day : days) {
        RaceRules rules;
        rules.conditions = day;
        rules.traction_help = true;
        race_session_.Initialize(db_, mine, &theirs, 0.8f, kQuarterMileM, rules);
        race_session_.ForceStagePlayer();
        particles_.Clear();
        for (int frame = 0; frame < 60 * 12; ++frame) {
            VehicleControlInput in;
            in.throttle = 1.0f;
            in.clutch = race_session_.Phase() == RacePhase::TREE_COUNTDOWN ? 1.0f : 0.0f;
            in.shift_up = race_session_.Player().rpm > race_session_.Player().best_shift_rpm && frame % 3 == 0;
            race_session_.StepFixed(db_, in);
            in.shift_up = false;
            race_session_.StepFixed(db_, in);
            const bool last = race_session_.Phase() == RacePhase::RACING && race_session_.RaceClockSec() > 4.0f;
            particles_.Update(kFrame);
            // Smoke and spray live for about a second: only what shows in the picture has to be drawn
            if (race_session_.Phase() != RacePhase::RACING || race_session_.RaceClockSec() < 3.0f) continue;
            car_renderer_.BeginFrame();
            BeginDrawing();
            track_renderer_.DrawDragStripScene(db_, race_session_, mine, &theirs, car_renderer_, particles_, kFrame, GetScreenWidth(), GetScreenHeight());
            race_session_.ClearEvents();
            EndDrawing();
            if (last) break;
        }
        ExportFrame(out_dir, TextFormat("%s_%d_%d.png", day.scene.c_str(), static_cast<int>(day.weather), static_cast<int>(day.hour)));
    }
    return 0;
}

int DragRacingApp::RunScreenshotTour(const std::string& out_dir) {
    if (!initialized_) return 1;
    audio_.SetMasterVolume(0.0f);

    // Showcase garage: tuned & customized cars so the layered renderer is visible in the captures
    {
        PlayerSaveData fresh;
        save_mgr_.ResetToNewGame(fresh);
        UiScreens intro;
        intro.Initialize(db_, fresh);
        bool quit = false;
        for (int f = 0; f < 6; ++f) {
            InputState idle;
            idle.using_gamepad = true;
            BeginDrawing();
            intro.UpdateAndDraw(db_, fresh, save_mgr_, idle, audio_, car_renderer_, track_renderer_, particles_, hud_renderer_,
                                race_session_, dyno_sim_, 1.0f / 60.0f, kScreenWidth, kScreenHeight, quit);
            EndDrawing();
        }
        ExportFrame(out_dir, "00_jogo_novo.png");
    }

    save_.choosing_starter = false;
    save_.garage.clear();
    save_.garage.push_back(BuildShowcaseCar(db_, "car_001_r34", 1, 0, RGBAColor{28, 70, 190, 255}, PaintFinish::PEARL, true));
    save_.garage.push_back(BuildShowcaseCar(db_, "car_004_supra_mk4", 2, 3, RGBAColor{230, 120, 20, 255}, PaintFinish::METALLIC, false));
    save_.garage.push_back(BuildShowcaseCar(db_, "car_021_charger_69", 3, 5, RGBAColor{20, 20, 22, 255}, PaintFinish::MATTE, false));
    save_.next_uid = 4;
    save_.active_car_uid = 1;
    save_.last_career = "quarter";
    save_.money = 250000;
    ui_.Initialize(db_, save_);

    const float frame_dt = 1.0f / 60.0f;
    TourStage stage = TourStage::GARAGE;
    int stage_frames = 0;
    int frame = 0;
    int hud_shots = 0;
    int pause_frames = 0;
    bool quit_requested = false;
    bool launch_shot = false;
    bool tree_shot = false;
    bool burnout_shot = false;

    auto next_stage = [&](TourStage s) {
        stage = s;
        stage_frames = 0;
    };

    // Navigate the real hub menu: back out to the hub, move the cursor, then confirm (edge-triggered input)
    auto goto_hub_item = [&](InputState& in, int item, TourStage arrive_stage, AppScreen expected) {
        bool even = (frame % 2) == 0;
        if (ui_.CurrentScreen() == expected && stage_frames > 2) {
            next_stage(arrive_stage);
            return;
        }
        if (ui_.CurrentScreen() != AppScreen::GARAGE_HUB) {
            in.cancel = even;
        } else if (ui_.HubCursor() != item) {
            in.nav_down = even;
        } else {
            in.confirm = even;
        }
    };

    while (!WindowShouldClose() && !quit_requested && stage != TourStage::DONE && frame < 60 * 240) {
        InputState in;
        in.using_gamepad = true;
        const char* shot_name = nullptr;

        switch (stage) {
            case TourStage::GARAGE:
                in.throttle = (stage_frames > 20) ? 0.65f : 0.0f;
                if (stage_frames == 70) shot_name = "01_garagem.png";
                if (stage_frames > 72) next_stage(TourStage::GOTO_DEALER);
                break;
            case TourStage::GOTO_DEALER:
                goto_hub_item(in, 7, TourStage::DEALER, AppScreen::DEALERSHIP);
                break;
            case TourStage::DEALER:
                if (stage_frames == 6 || stage_frames == 10 || stage_frames == 14) in.nav_down = true;
                if (stage_frames == 50) shot_name = "02_concessionario.png";
                if (stage_frames > 52) next_stage(TourStage::GOTO_MECH);
                break;
            case TourStage::GOTO_MECH:
                goto_hub_item(in, 3, TourStage::MECH, AppScreen::MECH_UPGRADES);
                break;
            case TourStage::MECH:
                if (stage_frames == 40) shot_name = "03_upgrades_mecanicos.png";
                if (stage_frames == 44 || stage_frames == 48) in.tab_prev = true;
                if (stage_frames > 50 && stage_frames < 68 && stage_frames % 2 == 0) in.nav_down = true;
                if (stage_frames == 80) shot_name = "03b_caixas.png";
                if (stage_frames > 82) next_stage(TourStage::GOTO_VISUAL);
                break;
            case TourStage::GOTO_VISUAL:
                goto_hub_item(in, 4, TourStage::VISUAL, AppScreen::VISUAL_SHOP);
                break;
            case TourStage::VISUAL:
                if (stage_frames == 40) shot_name = "04_oficina_visual.png";
                if (stage_frames >= 42 && stage_frames < 58 && stage_frames % 2 == 0) in.nav_down = true;
                if (stage_frames == 60 || stage_frames == 160) in.confirm = true;
                if (stage_frames == 64 || stage_frames == 68) in.tab_next = true;
                if (stage_frames == 72 || stage_frames == 74 || stage_frames == 76) in.nav_right = true;
                if (stage_frames == 100) shot_name = "04b_jantes.png";
                if (stage_frames == 166 || stage_frames == 170) in.tab_next = true;
                if (stage_frames == 210) shot_name = "05_oficina_visual_pecas.png";
                if (stage_frames == 214) in.cancel = true;
                if (stage_frames == 226) shot_name = "05b_carrinho.png";
                if (stage_frames == 228) in.confirm = true;
                if (stage_frames == 240 && ui_.CurrentScreen() != AppScreen::GARAGE_HUB) {
                    TraceLog(LOG_ERROR, "FAILED: o carrinho nao respondeu ao comando");
                    return 1;
                }
                if (stage_frames > 240) next_stage(TourStage::GOTO_TUNING);
                break;
            case TourStage::GOTO_TUNING:
                goto_hub_item(in, 5, TourStage::TUNING, AppScreen::TUNING_MENU);
                break;
            case TourStage::TUNING:
                if (stage_frames == 40) shot_name = "06_tuning.png";
                if (stage_frames == 44) in.nav_up = true;
                if (stage_frames == 48) in.confirm = true;
                if (stage_frames == 70) shot_name = "06b_luzes.png";
                if (stage_frames == 74) in.confirm = true;
                if (stage_frames > 78) next_stage(TourStage::GOTO_DYNO);
                break;
            case TourStage::GOTO_DYNO:
                goto_hub_item(in, 6, TourStage::DYNO, AppScreen::DYNO_ROOM);
                break;
            case TourStage::DYNO:
                if (stage_frames == 10) in.confirm = true;
                if (stage_frames == 60 * 7) shot_name = "07_dyno.png";
                if (stage_frames > 60 * 7 + 2) next_stage(TourStage::GOTO_CAREER);
                break;
            case TourStage::GOTO_CAREER:
                goto_hub_item(in, 0, TourStage::CAREER, AppScreen::CAREER_SELECT);
                break;
            case TourStage::CAREER:
                if (stage_frames == 40) shot_name = "08_carreira.png";
                if (stage_frames == 44 || stage_frames == 74) in.nav_down = true;
                if (stage_frames == 72) shot_name = "08c_carreira_rival2.png";
                if (stage_frames == 102) shot_name = "08d_carreira_rival3.png";
                if (stage_frames == 106 || stage_frames == 110) in.nav_up = true;
                if (stage_frames == 114) in.confirm = true;
                if (stage_frames > 116 && ui_.CurrentScreen() == AppScreen::RACE_ACTIVE) {
                    next_stage(TourStage::RACE);
                }
                break;
            case TourStage::RACE: {
                const VehicleSimState& p = race_session_.Player();
                switch (race_session_.Phase()) {
                    case RacePhase::BURNOUT:
                        if (stage_frames < 60 * 4) {
                            in.brake = 1.0f;
                            in.throttle = 0.92f;
                            if (!burnout_shot && stage_frames == 60 * 3) {
                                shot_name = "09_burnout.png";
                                burnout_shot = true;
                            }
                        } else {
                            in.throttle = (p.position_m < -0.25f) ? 0.30f : 0.0f;
                            in.brake = (p.position_m >= -0.25f) ? 0.8f : 0.0f;
                        }
                        break;
                    case RacePhase::STAGING:
                        if (p.position_m < -0.1f) in.throttle = 0.25f;
                        else in.brake = 1.0f;
                        break;
                    case RacePhase::TREE_COUNTDOWN:
                        in.clutch = 1.0f;
                        in.throttle = 0.80f;
                        if (pause_frames < 24) {
                            if (pause_frames == 0) in.pause_pressed = true;
                            if (pause_frames == 8) in.nav_down = true;
                            if (pause_frames == 14) shot_name = "10b_pausa.png";
                            if (pause_frames == 16) in.nav_up = true;
                            if (pause_frames == 20) in.confirm = true;
                            if (++pause_frames == 24 && ui_.IsRacePaused()) {
                                TraceLog(LOG_ERROR, "FAILED: a pausa nao respondeu ao comando");
                                return 1;
                            }
                        }
                        if (!tree_shot && race_session_.TreeLightStep() >= 2) {
                            shot_name = "10_semaforo.png";
                            tree_shot = true;
                        }
                        break;
                    case RacePhase::RACING: {
                        in.throttle = 1.0f;
                        in.clutch = 0.0f;
                        in.nitro_held = p.gear >= 3;
                        if (p.rpm > p.best_shift_rpm && p.shift_timer <= 0.0f && (frame % 3) == 0) in.shift_up_pressed = true;
                        float t = race_session_.RaceClockSec();
                        if (!launch_shot && t > 0.55f) {
                            shot_name = "11_arranque.png";
                            launch_shot = true;
                        } else if (hud_shots < 4 && t > 2.0f + hud_shots * 1.6f) {
                            static const char* kHudShots[4] = {
                                "12_hud_estilo_1.png", "13_hud_estilo_2.png",
                                "14_hud_estilo_3.png", "15_hud_estilo_4.png"};
                            shot_name = kHudShots[hud_shots];
                            ++hud_shots;
                        } else if (hud_shots > 0 && hud_shots < 4 && t > 1.2f + hud_shots * 1.6f &&
                                   t < 1.2f + hud_shots * 1.6f + frame_dt * 1.05f) {
                            in.hud_cycle_pressed = true;
                        }
                        break;
                    }
                    case RacePhase::FINISHED:
                        next_stage(TourStage::RESULTS);
                        break;
                }
                break;
            }
            case TourStage::RESULTS:
                if (stage_frames == 60 * 3) shot_name = "16_resultado.png";
                if (stage_frames > 60 * 3 + 2) next_stage(TourStage::SCRIPT);
                break;
            case TourStage::SCRIPT:
                if (stage_frames % 4 == 0) {
                    const size_t step = static_cast<size_t>(stage_frames / 4);
                    if (step >= std::size(kScript)) {
                        TraceLog(LOG_ERROR, "FAILED: o menu nao deixou sair do jogo");
                        return 1;
                    }
                    if (kScript[step][0] == '!') save_.garage.front().health[save_.garage.front().WearKey(WearPart::TIRES)] = 0.06f;
                    else shot_name = PressScripted(in, kScript[step]);
                }
                if (ui_.CurrentScreen() == AppScreen::RACE_ACTIVE && !ui_.IsRacePaused()) {
                    in.throttle = 1.0f;
                    if (race_session_.Phase() == RacePhase::BURNOUT) in.stage_pressed = true;
                }
                break;
            case TourStage::CATALOG:
            case TourStage::DONE:
                break;
        }

        if (stage == TourStage::CATALOG) break;

        if (in.shift_up_pressed) pending_shift_up_ = true;

        physics_accumulator_ += static_cast<double>(frame_dt);
        while (physics_accumulator_ >= static_cast<double>(DragRaceSession::kFixedDt)) {
            if (ui_.CurrentScreen() == AppScreen::RACE_ACTIVE && !ui_.IsRacePaused()) {
                VehicleControlInput v_in;
                v_in.throttle = in.throttle;
                v_in.brake = in.brake;
                v_in.clutch = in.clutch;
                v_in.shift_up = pending_shift_up_;
                v_in.shift_down = false;
                v_in.nitro = in.nitro_held;
                race_session_.StepFixed(db_, v_in);
            } else if (ui_.CurrentScreen() == AppScreen::DYNO_ROOM) {
                dyno_sim_.StepFixed(db_, DragRaceSession::kFixedDt);
            }
            pending_shift_up_ = false;
            physics_accumulator_ -= static_cast<double>(DragRaceSession::kFixedDt);
        }

        audio_.UpdateStream();

        car_renderer_.BeginFrame();
        BeginDrawing();
        ClearBackground(Color{10, 13, 20, 255});
        ui_.UpdateAndDraw(db_, save_, save_mgr_, in, audio_,
                          car_renderer_, track_renderer_, particles_, hud_renderer_,
                          race_session_, dyno_sim_, frame_dt,
                          kScreenWidth, kScreenHeight, quit_requested);
        EndDrawing();

        if (shot_name != nullptr) ExportFrame(out_dir, shot_name);

        ++frame;
        ++stage_frames;
    }

    if (save_.garage.size() != 2) {
        TraceLog(LOG_ERROR, "FAILED: a venda na garagem nao funcionou");
        return 1;
    }
    if (save_.garage.empty() || !CheckEngineSwap(save_.garage.front())) return 1;

    // Catalog sheets: every car in cars.json drawn by the procedural layered renderer (stock spec)
    const auto& cars = db_.Cars();
    const int cols = 5;
    const int rows = 5;
    const int per_sheet = cols * rows;
    const int sheets = static_cast<int>((cars.size() + per_sheet - 1) / per_sheet);
    for (int s = 0; s < sheets; ++s) {
        car_renderer_.BeginFrame();
        BeginDrawing();
        ClearBackground(Color{228, 230, 234, 255});
        DrawText(TextFormat("CATÁLOGO DE CARROS - FOLHA %d / %d (%zu modelos em data/cars.json)", s + 1, sheets, cars.size()),
                 20, 10, 20, Color{30, 34, 44, 255});
        const float cell_w = kScreenWidth / static_cast<float>(cols);
        const float cell_h = (kScreenHeight - 40.0f) / static_cast<float>(rows);
        for (int i = 0; i < per_sheet; ++i) {
            size_t idx = static_cast<size_t>(s * per_sheet + i);
            if (idx >= cars.size()) break;
            const CarDef& def = cars[idx];
            OwnedCar car = db_.CreateStockOwnedCar(def, 1000 + static_cast<int>(idx));
            int cx = i % cols;
            int cy = i / cols;
            float x0 = cx * cell_w;
            float y0 = 40.0f + cy * cell_h;
            DrawRectangleLinesEx(Rectangle{x0 + 3.0f, y0 + 3.0f, cell_w - 6.0f, cell_h - 6.0f}, 1.0f, Color{170, 175, 185, 255});

            CarRenderPose pose;
            pose.px_per_meter = std::min((cell_w - 30.0f) / std::max(def.visual.length_m, 3.0f), 50.0f);
            pose.rear_bumper_screen_x = x0 + (cell_w - def.visual.length_m * pose.px_per_meter) * 0.5f;
            pose.ground_screen_y = y0 + cell_h - 26.0f;
            pose.headlights_on = false;
            car_renderer_.DrawCar(db_, car, pose);

            DrawText(TextFormat("%d. %s", def.number, def.name.c_str()), static_cast<int>(x0 + 8.0f),
                     static_cast<int>(y0 + cell_h - 20.0f), 10, Color{25, 28, 36, 255});
            DrawText(TextFormat("%s | %.0f kg", def.drivetrain.c_str(), def.weight_kg), static_cast<int>(x0 + 8.0f),
                     static_cast<int>(y0 + 8.0f), 10, Color{90, 96, 110, 255});
        }
        EndDrawing();
        ExportFrame(out_dir, TextFormat("%02d_catalogo_%d.png", 17 + s, s + 1));
    }

    // 23. Body kits: a spread of cars and kits on wheels, the film and game kits first
    {
        struct KitDemo { const char* id; int kit; };
        const KitDemo demos[16] = {{"car_006_rx7_fd", 5}, {"car_004_supra_mk4", 5}, {"car_021_charger_69", 5}, {"car_019_350z_z33", 5},
                                   {"car_001_r34", 6}, {"car_037_m3_e46", 6}, {"car_029_corvette_c6zr1", 6}, {"car_015_evo_ix", 5},
                                   {"car_048_205_gti", 2}, {"car_042_quattro_s1", 4}, {"car_061_saxo_cup", 2}, {"car_107_impala_ss96", 2},
                                   {"car_113_cobra_427", 4}, {"car_087_beetle_67", 3}, {"car_060_jesko", 2}, {"car_112_bel_air_57", 3}};
        car_renderer_.BeginFrame();
        BeginDrawing();
        ClearBackground(Color{52, 57, 70, 255});
        for (int i = 0; i < 16; ++i) {
            const CarDef* def = db_.FindCar(demos[i].id);
            if (def == nullptr) continue;
            OwnedCar car = db_.CreateStockOwnedCar(*def, 2000 + i);
            car.bodykit_preset = demos[i].kit;
            CarRenderPose pose;
            pose.px_per_meter = 52.0f;
            pose.rear_bumper_screen_x = (i % 4) * 320.0f + 160.0f - def->visual.length_m * 26.0f;
            pose.ground_screen_y = (i / 4) * 180.0f + 135.0f;
            pose.headlights_on = false;
            car_renderer_.DrawCar(db_, car, pose);
            const BodyKitDef* kit = db_.FindBodyKit(demos[i].kit);
            DrawText(TextFormat("%s - %s", def->name.c_str(), kit != nullptr ? kit->name.c_str() : ""), (i % 4) * 320 + 12, (i / 4) * 180 + 156, 14, RAYWHITE);
        }
        EndDrawing();
        ExportFrame(out_dir, "23_kits.png");
    }

    // 22. Stock vs Full Aesthetic Custom + 10 Rim Styles Comparison Sheet!
    {
        BeginDrawing();
        ClearBackground(Color{16, 20, 28, 255});
        DrawText("PERSONALIZAÇÃO ESTÉTICA HD: ORIGEM (STOCK) vs MODIFICADO (PINTURA, JANTES, BODYKIT, ROLL CAGE & NÉON)",
                 24, 14, 19, Color{245, 205, 45, 255});

        struct PairDemo {
            const char* id;
            RGBAColor mod_paint;
            PaintFinish finish;
            int rim_style;
            RGBAColor rim_col;
            int hood;
            int f_bump;
            int r_bump;
            int wing;
            const char* mod_desc;
        };
        const PairDemo demos[4] = {
            {"car_001_r34", RGBAColor{24, 92, 235, 255}, PaintFinish::PEARL, 1, RGBAColor{212, 162, 68, 255}, 1, 5, 3, 4,
             "Pintura Azul Perolada + Jantes TE37 Bronze 19\" + Capô Carbono + Intercooler FMIC + Asa GT + Roll Cage + Néon"},
            {"car_021_charger_69", RGBAColor{235, 98, 20, 255}, PaintFinish::METALLIC, 6, RGBAColor{220, 224, 232, 255}, 5, 1, 5, 0,
             "Laranja Hemi Metálico + Jantes Drag Weld Beadlock + Supercharger Blower Cromado + Paraquedas Drag + Slicks"},
            {"car_061_saxo_cup", RGBAColor{238, 202, 28, 255}, PaintFinish::SOLID, 7, RGBAColor{240, 242, 246, 255}, 2, 3, 2, 8,
             "Amarelo Racing + Jantes Rally Turbofan Brancas + Splitter Time Attack + Capô Ventilado + Asa Teto + Vinil"},
            {"car_060_jesko", RGBAColor{42, 225, 95, 255}, PaintFinish::PEARL, 9, RGBAColor{30, 32, 38, 255}, 0, 6, 3, 9,
             "Verde Ácido Perolado + Jantes Forged Y-Spoke 20\" + Canards Carbono + Difusor + Pinças Cerâmicas + Néon"}
        };

        for (int row = 0; row < 4; ++row) {
            const CarDef* def = db_.FindCar(demos[row].id);
            if (def == nullptr) continue;
            float y_top = 44.0f + row * 136.0f;
            DrawRectangleRounded(Rectangle{20.0f, y_top, 1240.0f, 128.0f}, 0.08f, 6, Color{24, 29, 40, 255});
            DrawRectangleRoundedLinesEx(Rectangle{20.0f, y_top, 1240.0f, 128.0f}, 0.08f, 6, 1.2f, Color{58, 70, 94, 255});

            // Left: Stock Gray Reference Spec
            OwnedCar stock = db_.CreateStockOwnedCar(*def, 2000 + row);
            stock.paint_color = RGBAColor{170, 176, 184, 255};
            stock.paint_finish = PaintFinish::METALLIC;
            stock.rim_color = RGBAColor{198, 204, 212, 255};
            stock.window_tint = 0.22f;

            CarRenderPose p_stock;
            p_stock.px_per_meter = std::min(255.0f / std::max(def->visual.length_m, 3.6f), 58.0f);
            p_stock.rear_bumper_screen_x = 55.0f;
            p_stock.ground_screen_y = y_top + 114.0f;
            p_stock.headlights_on = false;
            car_renderer_.DrawCar(db_, stock, p_stock);
            DrawText(TextFormat("STOCK: %s", def->name.c_str()), 36, static_cast<int>(y_top + 6), 13, Color{190, 198, 212, 255});

            // Right: Fully Customized Build
            OwnedCar mod = stock;
            mod.paint_color = demos[row].mod_paint;
            mod.pearl_color = RGBAColor{180, 240, 255, 255};
            mod.paint_finish = demos[row].finish;
            mod.rims_style = demos[row].rim_style;
            mod.rim_color = demos[row].rim_col;
            mod.rim_size_inch = std::min(19, def->chassis.MaxRim());
            mod.tire_profile = def->chassis.MinProfile(mod.rim_size_inch);
            mod.brakes_id = "brakes_s3";
            mod.tires_id = "tires_s4";
            mod.hood_style = demos[row].hood;
            mod.front_bumper_style = demos[row].f_bump;
            mod.rear_bumper_style = demos[row].r_bump;
            mod.side_skirt_style = 3;
            mod.spoiler_style = demos[row].wing;
            mod.interior_style = 5;
            mod.window_tint = 0.48f;
            mod.neon_enabled = (row == 0 || row == 3);
            mod.neon_color = (row == 0) ? RGBAColor{0, 225, 255, 235} : RGBAColor{80, 255, 120, 235};
            mod.tuning.ride_height_offset_mm = -18.0f;

            VinylLayer st;
            st.shape = (row % 2 == 0) ? "twin" : "bolt";
            st.pos_x = 0.48f;
            st.pos_y = 0.40f;
            st.scale_x = 0.56f;
            st.scale_y = 0.12f;
            st.color = RGBAColor{245, 248, 255, 215};
            mod.vinyls.push_back(st);

            CarRenderPose p_mod = p_stock;
            p_mod.rear_bumper_screen_x = 645.0f;
            p_mod.headlights_on = true;
            car_renderer_.DrawCar(db_, mod, p_mod);
            DrawText("MODIFICADO:", 485, static_cast<int>(y_top + 6), 13, Color{95, 235, 145, 255});
            DrawText(demos[row].mod_desc, 582, static_cast<int>(y_top + 7), 11, Color{225, 232, 245, 255});
        }

        // Bottom strip: All 10 Custom Rim Styles side-by-side
        DrawText("10 ESTILOS DE JANTES PERSONALIZÁVEIS (COR, POLEGADAS 14\"-21\", PERFIL DE PNEU, SLICKS & PINÇAS):",
                 24, 598, 14, Color{185, 210, 245, 255});
        const char* rim_names[10] = {
            "0: OEM 5-Raios", "1: Volk TE37", "2: Advan Sport", "3: BBS Mesh", "4: Twin-5 Split",
            "5: Deep Dish", "6: Weld Beadlock", "7: Rally Turbofan", "8: Muscle Cragar", "9: Forged Y-GT3"
        };
        const Color rim_cols[10] = {
            Color{205,210,218,255}, Color{212,160,65,255}, Color{230,235,242,255}, Color{235,195,55,255}, Color{85,92,104,255},
            Color{215,65,55,255}, Color{45,48,55,255}, Color{240,242,246,255}, Color{195,202,212,255}, Color{70,185,245,255}
        };
        for (int r = 0; r < 10; ++r) {
            float cx = 74.0f + r * 124.0f;
            float cy = 656.0f;
            CarRenderer::DrawWheelShowcase(Vector2{cx, cy}, 34.0f, 0.36f, r, rim_cols[r],
                                           Color{225, 42, 42, 255}, 0.28f, (r == 6));
            DrawText(rim_names[r], static_cast<int>(cx - 50), 698, 10, Color{215, 222, 235, 255});
        }
        EndDrawing();
        ExportFrame(out_dir, "22_comparacao_stock_vs_modificado.png");
    }

    return 0;
}

}  // namespace drag
