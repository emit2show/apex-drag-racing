// Races for two on the same screen: each player chooses a car and has half of the picture. In the mode for children the
// throttle is all there is: the car leaves on the green, changes gear by itself and never breaks
#include "ui_screens.h"
#include "../core/video.h"
#include "hud_art.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"
#include "../core/haptics.h"
#include "../core/player_pads.h"

#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr float kHalf = VersusTouchLayout::kHalf;
constexpr float kSceneScale = 0.80f;    // of the usual race, so that half of the height shows the whole car and the tree
constexpr float kSceneTop = 232.0f;     // where each half starts to look
constexpr Color kOurs[2] = {{70, 226, 128, 255}, {255, 158, 48, 255}};
constexpr Color kSoft{190, 204, 228, 255};

const char* SeatName(Seat seat, int player) {
    switch (seat) {
        case Seat::PAD_ONE: return "Comando 1";
        case Seat::PAD_TWO: return "Comando 2";
        case Seat::TOUCH: return player == 0 ? "Ecrã, metade de cima" : "Ecrã, metade de baixo";
        case Seat::KEYS: return "Teclado";
        case Seat::KEYS_LEFT: return "Teclado, lado esquerdo";
        case Seat::KEYS_RIGHT: return "Teclado, setas";
    }
    return "";
}

std::string HowToDrive(Seat seat, bool kid) {
    if (kid) {
        const char* const what = seat == Seat::TOUCH ? "Basta ter o dedo na sua metade do ecrã" : (seat == Seat::PAD_ONE || seat == Seat::PAD_TWO ? "Qualquer botão acelera" : "Qualquer tecla do seu lado acelera");
        return std::string(what) + ". Arranca sempre bem, as mudanças entram sozinhas na altura certa e nada avaria.";
    }
    switch (seat) {
        case Seat::PAD_ONE:
        case Seat::PAD_TWO: return "[ZR] acelera, [ZL] trava, [L] embraiagem, [R] sobe, [B] desce, [X] nitro. Com um só Joy-Con: [A] acelera, [B] trava, [SL] embraiagem, [SR] sobe, [Y] desce.";
        case Seat::TOUCH: return "Os botões de conduzir aparecem na sua metade do ecrã.";
        case Seat::KEYS: return "[W] acelera, [S] trava, [Shift] embraiagem, [E] sobe, [Q] desce, [N] nitro.";
        case Seat::KEYS_LEFT: return "[W] acelera, [S] trava, [Shift] embraiagem, [E] sobe, [Q] desce, [X] nitro.";
        case Seat::KEYS_RIGHT: return "[Cima] acelera, [Baixo] trava, [Shift] embraiagem, [Direita] sobe, [Esquerda] desce, [Ctrl] nitro.";
    }
    return "";
}

// Only the rows of one half are painted. The window may be larger than the picture, and the picture is in its middle
void CutTo(float y, float height) {
    rlDrawRenderBatchActive();
    rlEnableScissorTest();
#ifdef __SWITCH__
    const Rectangle picture{0.0f, 0.0f, static_cast<float>(GetRenderWidth()), static_cast<float>(GetRenderHeight())};
#else
    const Rectangle picture = GetCanvasInWindow();
#endif
    const float k = picture.height / 720.0f;
    const int top = static_cast<int>(picture.y + y * k), bottom = static_cast<int>(picture.y + (y + height) * k);
    rlScissor(static_cast<int>(picture.x), GetRenderHeight() - bottom, static_cast<int>(picture.width), bottom - top);
}

void CutNothing() {
    rlDrawRenderBatchActive();
    rlDisableScissorTest();
}

void DrawPill(const std::string& text, float cx, float y, int size, Color ink, Color back) {
    const float w = static_cast<float>(MeasureText(text.c_str(), size)) + 36.0f;
    DrawRectangleRounded(Rectangle{cx - w * 0.5f, y, w, static_cast<float>(size) + 16.0f}, 0.4f, 6, back);
    DrawText(text.c_str(), static_cast<int>(cx - w * 0.5f + 18.0f), static_cast<int>(y + 8.0f), size, ink);
}

}  // namespace

VersusControls UiScreens::Controls() const {
    VersusControls v;
    if (screen_ == AppScreen::VERSUS) v.mode = VersusControls::Mode::MENU;
    else if (screen_ == AppScreen::RACE_ACTIVE && versus_racing_) v.mode = VersusControls::Mode::RACE;
    v.kid = versus_kid_;
    v.swapped = versus_swapped_;
    return v;
}

const std::vector<size_t>& UiScreens::VersusList(int source) const { return versus_lists_[static_cast<size_t>(source - 1)]; }

void UiScreens::PickVersusCar(const GameDatabase& db, const PlayerSaveData& save, size_t player) {
    VersusSide& side = versus_[player];
    const int count = static_cast<int>(side.source == 0 ? save.garage.size() : VersusList(side.source).size());
    side.index = (side.index % count + count) % count;
    side.car = side.source == 0 ? save.garage[static_cast<size_t>(side.index)] : db.CreateStockOwnedCar(db.Cars()[VersusList(side.source)[static_cast<size_t>(side.index)]], 0);
}

void UiScreens::OpenVersus(const GameDatabase& db, const PlayerSaveData& save) {
    if (versus_lists_.empty()) {
        versus_lists_.resize(static_cast<size_t>(kCarClasses));
        std::vector<std::pair<int, size_t>> cars;
        for (size_t i = 0; i < db.Cars().size(); ++i) {
            if (db.Cars()[i].version_of.empty()) cars.emplace_back(IndexOf(db, db.CreateStockOwnedCar(db.Cars()[i], 0)), i);
        }
        std::sort(cars.begin(), cars.end());
        for (const auto& [index, at] : cars) versus_lists_[static_cast<size_t>(ClassOf(index))].push_back(at);
        versus_lists_.erase(std::remove_if(versus_lists_.begin(), versus_lists_.end(), [](const std::vector<size_t>& l) { return l.empty(); }), versus_lists_.end());
    }
    int mine = 0;
    for (size_t i = 0; i < save.garage.size(); ++i) {
        if (save.garage[i].uid == save.active_car_uid) mine = static_cast<int>(i);
    }
    versus_[0].source = versus_[1].source = 0;
    versus_[0].index = mine;
    versus_[1].index = mine + 1;    // the next one of the garage, or the same if there is only one
    for (size_t i = 0; i < 2; ++i) PickVersusCar(db, save, i);
    versus_kid_ = save.settings.versus_kid;
    versus_day_ = static_cast<uint32_t>(GetRandomValue(1, 1000000));
    versus_score_ = {};
    screen_ = AppScreen::VERSUS;
}

void UiScreens::LeaveVersus() {
    versus_racing_ = false;
    race_paused_ = false;
    PlayerPads::Leave();
    screen_ = AppScreen::GARAGE_HUB;
}

void UiScreens::HandleVersus(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                             DragRaceSession& race_session, ParticleSystem& particles, int sw, int sh) {
    if (save.garage.empty()) {
        LeaveVersus();
        return;
    }
    if (!PageHeader(db, save, "DOIS JOGADORES", in, audio, track_renderer, sw, sh)) {
        const AppScreen to = screen_;
        LeaveVersus();
        screen_ = to;
        return;
    }
    const bool pad = in.using_gamepad;
    const float lists = static_cast<float>(versus_lists_.size() + 1);

    g_pad_menu.Begin(in, 80, 2, true);
    for (size_t i = 0; i < 2; ++i) {
        VersusSide& side = versus_[i];
        const Rectangle p{20.0f + 628.0f * static_cast<float>(i), 64.0f, 612.0f, 450.0f};
        look::Box(p, Color{14, 18, 28, 246}, Color{kOurs[i].r, kOurs[i].g, kOurs[i].b, 150}, 1.6f);
        DrawRibbon(i == 0 ? "JOGADOR 1" : "JOGADOR 2", p.x + 12.0f, p.y + 12.0f, 32.0f, kOurs[i]);
        const char* const seat = SeatName(in.seat[i], static_cast<int>(i));
        DrawTextFit(seat, p.x + p.width - 20.0f - static_cast<float>(std::min(300, MeasureText(seat, 18))), p.y + 20.0f, 18, 300.0f, kSoft);

        if (const CarDef* def = db.FindCar(side.car.car_id)) {
            CarRenderPose pose;
            pose.px_per_meter = std::min(92.0f, (p.width - 80.0f) / def->visual.length_m);
            pose.rear_bumper_screen_x = p.x + (p.width - def->visual.length_m * pose.px_per_meter) * 0.5f;
            pose.ground_screen_y = p.y + 206.0f;
            pose.beam = false;
            car_renderer.DrawCar(db, side.car, pose);
            const ComputedCarStats st = db.ComputeCarStats(side.car);
            DrawClassBadge(IndexOf(db, side.car), p.x + 20.0f, p.y + 220.0f, 28.0f);
            DrawTextFit(def->name, p.x + 104.0f, p.y + 224.0f, 21, 270.0f, RAYWHITE);
            const std::string numbers = TextFormat("%.0f CV  |  %.0f kg  |  %s", st.peak_hp, st.total_weight_kg, side.car.Drive(*def).c_str());
            DrawTextFit(numbers, p.x + p.width - 20.0f - static_cast<float>(std::min(220, MeasureText(numbers.c_str(), 16))), p.y + 227.0f, 16, 220.0f, kSoft);
        }

        int move = (in.driver[i].next_car ? 1 : 0) - (in.driver[i].prev_car ? 1 : 0);
        if (DrawInteractiveButton(Rectangle{p.x + 20.0f, p.y + 262.0f, 84.0f, 50.0f}, "<", false)) --move;
        const int count = static_cast<int>(side.source == 0 ? save.garage.size() : VersusList(side.source).size());
        const std::string list = side.source == 0 ? "Da garagem" : "Classe " + std::string(ClassName(ClassOf(IndexOf(db, db.CreateStockOwnedCar(db.Cars()[VersusList(side.source).front()], 0)))));
        const bool turn = DrawInteractiveButton(Rectangle{p.x + 112.0f, p.y + 262.0f, 388.0f, 50.0f}, (list + TextFormat("  (%d de %d)", side.index + 1, count)).c_str(), false, tile::kSteel);
        if (DrawInteractiveButton(Rectangle{p.x + 508.0f, p.y + 262.0f, 84.0f, 50.0f}, ">", false)) ++move;
        if (turn) {
            side.source = (side.source + 1) % static_cast<int>(lists);
            side.index = 0;
            PickVersusCar(db, save, i);
            audio.TriggerUiClick();
        } else if (move != 0) {
            side.index += move;
            PickVersusCar(db, save, i);
            audio.TriggerUiClick();
        }

        const bool kid = versus_kid_[i];
        if (DrawInteractiveButton(Rectangle{p.x + 20.0f, p.y + 322.0f, 572.0f, 54.0f}, kid ? "MODO KID: LIGADO" : "Modo kid: desligado", kid, Color{206, 62, 150, 255})) {
            versus_kid_[i] = save.settings.versus_kid[i] = !kid;
            save_mgr.Save(save);
            audio.TriggerUiClick();
        }
        DrawTextWrapped(HowToDrive(in.seat[i], versus_kid_[i]), Rectangle{p.x + 22.0f, p.y + 386.0f, 568.0f, 58.0f}, 16, versus_kid_[i] ? Color{255, 176, 226, 255} : kSoft);
    }

    static constexpr const char* kLengths[3] = {"1/4 de milha", "1/2 milha", "1 milha"};
    for (int d = 0; d < 3; ++d) {
        if (DrawInteractiveButton(Rectangle{20.0f + 205.0f * static_cast<float>(d), 526.0f, 202.0f, 52.0f}, kLengths[d], versus_distance_ == d, Color{38, 138, 235, 255})) {
            versus_distance_ = d;
            audio.TriggerUiClick();
        }
    }
    const RaceConditions day = db.RollConditions(versus_day_);
    if (DrawInteractiveButton(Rectangle{648.0f, 526.0f, 612.0f, 52.0f}, (day.place + ", " + WeatherName(day.weather) + "  -  mudar de pista").c_str(), false, tile::kSteel)) {
        ++versus_day_;
        audio.TriggerUiClick();
    }
#ifdef __SWITCH__
    constexpr bool kJoyCon = true;
#else
    constexpr bool kJoyCon = false;
#endif
    const PlayerPads::Pairing pairing = PlayerPads::Now();
    const float half = kJoyCon ? 302.0f : 612.0f;
    if (DrawInteractiveButton(Rectangle{20.0f, 588.0f, half, 64.0f}, "Trocar os comandos entre os dois", versus_swapped_, tile::kSteel)) {
        versus_swapped_ = !versus_swapped_;
        audio.TriggerUiClick();
    }
    const bool pair = kJoyCon && DrawInteractiveButton(Rectangle{330.0f, 588.0f, 302.0f, 64.0f}, pairing == PlayerPads::Pairing::HALVES ? "Juntar os dois Joy-Con" : "Separar os dois Joy-Con", false, tile::kSteel);
    const bool go = DrawInteractiveButton(Rectangle{648.0f, 588.0f, 612.0f, 64.0f}, pad ? "[+] ARRANCAR" : "ARRANCAR", true, Color{38, 155, 85, 255});
    g_pad_menu.End();

    const char* const tip = in.pads >= 2 ? "Quem tem o outro comando escolhe o seu carro com esquerda e direita. Aqui não se ganha nem se perde dinheiro."
#if defined(__SWITCH__)
                                         : "Com um par de Joy-Con, carrega em Separar e dá um a cada jogador. Outros comandos: basta ligá-los. Também se joga pelo ecrã.";
#elif defined(__ANDROID__)
                                         : "Cada um conduz na sua metade do ecrã. Se ligares comandos por Bluetooth, ficam com eles por ordem.";
#else
                                         : "Podes ligar um ou dois comandos. Sem eles, os dois jogam no mesmo teclado.";
#endif
    DrawTextCentered(tip, static_cast<float>(sw) * 0.5f, 676.0f, 17, static_cast<float>(sw) - 60.0f, kSoft);

    if (pair) {
        const Color warn{255, 190, 90, 255};
        audio.TriggerUiClick();
        if (pairing == PlayerPads::Pairing::HALVES) {
            if (PlayerPads::Join()) ShowToast("Os dois Joy-Con são outra vez um só comando.");
        } else if (pairing == PlayerPads::Pairing::ON_CONSOLE) {
            ShowToast("Primeiro tira os Joy-Con dos lados da consola.", warn);
        } else if (pairing == PlayerPads::Pairing::NONE) {
            ShowToast("Não encontrei nenhum par de Joy-Con.", warn);
        } else if (PlayerPads::Split()) {
            ShowToast("Separados: um Joy-Con para cada um, deitados.");
        } else {
            ShowToast("Não consegui separar os Joy-Con.", warn);
        }
    } else if (go || in.plus_pressed) {
        StartVersus(db, save, race_session, particles);
        audio.TriggerBackfire(0.6f);
    }
}

void UiScreens::StartVersus(const GameDatabase& db, const PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles) {
    RaceRules rules;
    rules.versus = true;
    rules.conditions = db.RollConditions(versus_day_);
    rules.traction_help = save.traction_help;
    rules.player_kid = versus_kid_[0];
    rules.opponent_kid = versus_kid_[1];
    const auto chute = [&](const OwnedCar& c) { return save.settings.chutes && ClassOf(IndexOf(db, c)) >= CarClass::S2; };
    rules.player_chute = chute(versus_[0].car);
    rules.opponent_chute = chute(versus_[1].car);
    race_car_ = versus_[0].car;
    active_rival_car_ = versus_[1].car;
    // Nothing of what happens here counts for the game
    race_event_ = RaceEvent::NONE;
    test_drive_ = true;
    active_race_is_career_ = active_race_is_bracket_ = active_race_is_challenge_ = false;
    race_ghost_on_ = false;
    reward_summary_ = RaceRewardSummary{};
    race_paused_ = false;
    show_hud_picker_ = show_replay_ = false;
    versus_racing_ = true;
    versus_counted_ = false;
    versus_shown_ = 0.0f;
    heard_other_gear_ = 1;
    ResetTrace();
    particles.Clear();
    versus_smoke_.Clear();
    const float meters = kDistances[versus_distance_].meters;
    race_session.Initialize(db, race_car_, &active_rival_car_, 0.99f, meters, rules);
    std::swap(rules.player_kid, rules.opponent_kid);
    std::swap(rules.player_chute, rules.opponent_chute);
    versus_view_.Initialize(db, active_rival_car_, &race_car_, 0.99f, meters, rules);
    screen_ = AppScreen::RACE_ACTIVE;
}

void UiScreens::HandleVersusRace(const GameDatabase& db, PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 ParticleSystem& particles, const HudRenderer& hud_renderer, DragRaceSession& race_session, float dt, int sw, int sh) {
    const bool over = race_session.Phase() == RacePhase::FINISHED;
    if (in.pause_pressed && !over && !foul_called_) race_paused_ = !race_paused_;
    if (FoulStands(race_session)) {
        const bool first = race_session.OutOfRetries(0) && race_session.JumpedStart(0), second = race_session.OutOfRetries(1) && race_session.JumpedStart(1);
        if (first || second) {
            race_session.Disqualify(first, second);
            foul_called_ = false;
        }
    }
    const bool held = race_paused_ || foul_called_;
    if (race_session.CoolingDown() && (in.confirm || in.cancel)) race_session.EndCoolDown();
    if (new_run_) {
        track_renderer.NewRun();
        versus_track_.NewRun();
        new_run_ = false;
    }

    PlayRaceAudio(db, race_session, audio, in.driver[0].throttle, held, in.driver[1].throttle);
    const VehicleSimState& other = race_session.Opponent();
    if (!held) {
        // What the second player hears and feels
        Haptics& hands = Haptics::Of(1);
        if (other.gear != heard_other_gear_) {
            audio.TriggerShift(0.6f);
            hands.Pulse(0.7f, 0.10f);
            heard_other_gear_ = other.gear;
        }
        if (other.wheel_slip_ratio > 0.12f) hands.Rumble(std::min(0.7f, 0.18f + other.wheel_slip_ratio * 0.35f));
        if (other.nitro_firing || other.rev_limiter_timer > 0.0f) hands.Rumble(0.5f);
        if (other.just_blew_engine) {
            audio.TriggerEngineExplosion();
            hands.Pulse(1.0f, 0.6f);
        }
        particles.Update(dt);
        versus_smoke_.Update(dt);
    }

    versus_view_.ShowFrame(race_session.MirrorFrame());
    const float step = held ? 0.0f : dt;
    CutTo(0.0f, kHalf);
    track_renderer.SetSplit(kSceneScale, kSceneTop, 0.0f);
    track_renderer.DrawDragStripScene(db, race_session, race_car_, &active_rival_car_, car_renderer, particles, step, sw, sh);
    CutTo(kHalf, kHalf);
    versus_track_.SetSinceStep(track_renderer.SinceStep());
    versus_track_.SetSplit(kSceneScale, kSceneTop, kHalf);
    versus_track_.DrawDragStripScene(db, versus_view_, active_rival_car_, &race_car_, car_renderer, versus_smoke_, step, sw, sh);
    CutNothing();
    race_session.ClearEvents();

    DrawVersusHud(db, save, in, hud_renderer, race_session, 0);
    DrawVersusHud(db, save, in, hud_renderer, versus_view_, 1);
    DrawVersusMiddle(race_session, sw);

    if (in.using_touch && !held && !over) {
        const Rectangle r = VersusTouchLayout::Pause(versus_kid_);
        look::Box(r, Color{14, 18, 28, 200}, Color{205, 135, 75, 255}, 2.0f);
        DrawTextCentered("PAUSA", r.x + r.width * 0.5f, r.y + 12.0f, 16, r.width, RAYWHITE);
    }

    if (foul_called_) {
        const bool both = race_session.JumpedStart(0) && race_session.JumpedStart(1);
        const char* const give_up = both ? "Desistir os dois" : race_session.JumpedStart(0) ? "Desistir: ganha o JOGADOR 2" : "Desistir: ganha o JOGADOR 1";
        const FoulAnswer answer = DrawFoul(race_session, in, {"JOGADOR 1", "JOGADOR 2"}, true, false, give_up, dt, sw, sh);
        if (answer == FoulAnswer::AGAIN) {
            audio.TriggerUiClick();
            BackToTheLine(save, race_session, particles);
            versus_smoke_.Clear();
            heard_other_gear_ = 1;
        } else if (answer == FoulAnswer::GIVE_UP) {
            audio.TriggerUiClick();
            foul_called_ = false;
            race_session.Disqualify(race_session.JumpedStart(0), race_session.JumpedStart(1));
        }
        return;
    }
    DrawBackAtLine(race_session, sw);
    if (race_paused_ && !over) {
        DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{0, 0, 0, 160});
        const Rectangle pm{static_cast<float>(sw) * 0.5f - 210.0f, static_cast<float>(sh) * 0.5f - 150.0f, 420.0f, 300.0f};
        DrawRectangleRec(pm, Color{16, 20, 30, 250});
        DrawTextCentered("CORRIDA EM PAUSA", pm.x + pm.width * 0.5f, pm.y + 20.0f, 23, pm.width - 40.0f, RAYWHITE);
        g_pad_menu.Begin(in, 81, 0);
        auto row = [&](int i, const char* text, Color c) { return DrawInteractiveButton(Rectangle{pm.x + 40.0f, pm.y + 62.0f + 55.0f * static_cast<float>(i), pm.width - 80.0f, 46.0f}, text, false, c); };
        const bool resume = row(0, "Continuar corrida", Color{42, 138, 245, 255});
        const bool again = row(1, "Recomeçar", Color{42, 138, 245, 255});
        const bool change = row(2, "Mudar de carros", Color{58, 92, 165, 255});
        const bool leave = row(3, "Voltar à garagem", Color{165, 45, 48, 255});
        g_pad_menu.End();
        if (resume || (in.cancel && !in.pause_pressed)) {
            race_paused_ = false;
        } else if (again) {
            StartVersus(db, save, race_session, particles);
        } else if (change) {
            race_paused_ = versus_racing_ = false;
            screen_ = AppScreen::VERSUS;
        } else if (leave) {
            LeaveVersus();
        }
        return;
    }
    if (over) {
        const PageFrame middle(false);
        DrawVersusResult(db, save, in, audio, race_session, particles, dt, Video::kPointsW, sh);
    }
}

void UiScreens::DrawVersusHud(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, const HudRenderer& hud_renderer, const DragRaceSession& view, size_t player) const {
    const float top = kHalf * static_cast<float>(player);
    const float y0 = top + (player == 1 ? 26.0f : 8.0f);    // clear of the strip in the middle
    const VehicleSimState& st = view.Player();
    const ComputedCarStats& stats = view.PlayerStats();
    const OwnedCar& car = player == 0 ? race_car_ : active_rival_car_;
    const bool kid = versus_kid_[player];
    const Seat seat = in.seat[player];
    const bool fingers = seat == Seat::TOUCH && !kid;
    const float across = Video::Width(), mid = across * 0.5f;
    const RacePhase phase = view.Phase();

    // Who is here
    const CarDef* const def = db.FindCar(car.car_id);
    const Rectangle plate{14.0f, y0, 262.0f, 42.0f};
    DrawRectangleRounded(plate, 0.25f, 6, Color{9, 12, 19, 214});
    DrawRectangleRec(Rectangle{plate.x, plate.y + 6.0f, 5.0f, plate.height - 12.0f}, kOurs[player]);
    DrawText(player == 0 ? "JOGADOR 1" : "JOGADOR 2", 28, static_cast<int>(y0 + 6.0f), 16, kOurs[player]);
    if (kid) DrawText("MODO KID", static_cast<int>(plate.x + plate.width - 12.0f) - MeasureText("MODO KID", 14), static_cast<int>(y0 + 7.0f), 14, Color{255, 130, 214, 255});
    if (def != nullptr) DrawTextFit(def->name, 28.0f, y0 + 24.0f, 14, 240.0f, kSoft);

    // The gauge of the player, smaller, and its lights
    const HudStyle style = save.hud_style;
    const Rectangle b = GaugeBounds(style);
    HudLayout l;
    l.gauge_scale = std::min(300.0f / b.width, 158.0f / b.height);
    const float gw = b.width * l.gauge_scale, gh = b.height * l.gauge_scale;
    const Vector2 c{across - (fingers ? 326.0f : 10.0f) - gw * 0.5f, top + kHalf - 8.0f - gh * 0.5f - (player == 0 ? 20.0f : 0.0f)};
    l.gauge = Rectangle{c.x - gw * 0.5f, c.y - gh * 0.5f, gw, gh};
    l.canvas = Vector2{c.x + (hud::kWidth * 0.5f - b.x - b.width * 0.5f) * l.gauge_scale, c.y + (hud::kHeight * 0.5f - b.y - b.height * 0.5f) * l.gauge_scale};
    l.lights_on = !GaugeHasLights(style);
    const Vector2 size = save.settings.hud.light_style == LightStyle::LAMP ? Vector2{50.0f, 50.0f} : Vector2{148.0f, 40.0f};
    l.lights = Rectangle{c.x - size.x * 0.5f, l.gauge.y - size.y - 2.0f, size.x, size.y};
    l.cam_scale = 0.75f;
    l.cam = Rectangle{l.gauge.x - 60.0f, l.gauge.y + gh - 34.0f, 74.0f * l.cam_scale, 36.0f * l.cam_scale};
    const GaugeInput gauge{st, stats, car.tuning.launch_control_rpm, view.PlayerEt(), save.settings.hud.colors[static_cast<size_t>(style)], save.settings.hud.light_colors, view.TreeLightStep()};
    hud_renderer.DrawInstruments(style, gauge, save.settings.hud, l, stats.vtec_rpm > 0.0f);

    if (fingers && phase != RacePhase::FINISHED && !IsRacePaused()) {
        static constexpr const char* kNames[VersusTouchLayout::COUNT] = {"CAIXA -", "NITRO", "TRAVÃO", "EMBRAIAGEM", "CAIXA +", "ACELERADOR"};
        static constexpr Color kInks[VersusTouchLayout::COUNT] = {{110, 155, 235, 255}, {55, 205, 255, 255}, {235, 65, 65, 255}, {235, 165, 45, 255}, {95, 215, 130, 255}, {65, 235, 110, 255}};
        const DriverInput& d = in.driver[player];
        const bool held[VersusTouchLayout::COUNT] = {d.shift_down, d.nitro, d.brake > 0.2f, d.clutch > 0.2f, d.shift_up, d.throttle > 0.2f};
        for (int i = 0; i < VersusTouchLayout::COUNT; ++i) {
            const Rectangle r = VersusTouchLayout::Of(static_cast<int>(player), i);
            look::TouchPad(r, kNames[i], kInks[i], held[i]);
            if (i == VersusTouchLayout::THROTTLE) look::SlideHints(r, d.shift_up, d.nitro);
        }
    } else if (!kid) {
        // Only what can go wrong
        struct Bar { const char* label; float norm; Color col; };
        const float cold = std::abs(st.tire_temp_c - stats.optimal_tire_temp_c);
        std::vector<Bar> bars = {{"Pneus", (st.tire_temp_c - 20.0f) / (stats.optimal_tire_temp_c + 50.0f), cold <= 14.0f ? Color{52, 232, 104, 255} : (st.tire_temp_c < stats.optimal_tire_temp_c ? Color{74, 168, 255, 255} : Color{255, 70, 52, 255})},
                                 {"Motor", (st.engine_temp_c - 75.0f) / std::max(25.0f, stats.max_safe_temp_c - 65.0f), st.engine_temp_c >= stats.max_safe_temp_c - 8.0f ? Color{255, 70, 52, 255} : Color{70, 214, 140, 255}},
                                 {"Embr.", st.clutch_health, st.clutch_health < 0.4f ? Color{255, 70, 52, 255} : Color{96, 200, 255, 255}}};
        if (st.nos_capacity_sec > 0.01f) bars.push_back({"Nitro", st.nos_shot ? st.nos_remaining_sec / st.nos_capacity_sec : (st.nos_bottles > 0 ? 1.0f : 0.0f), Color{64, 208, 255, 255}});
        const Rectangle strip{14.0f, top + kHalf - (player == 0 ? 62.0f : 42.0f), 16.0f + 112.0f * static_cast<float>(bars.size()), 34.0f};
        DrawRectangleRounded(strip, 0.3f, 6, Color{9, 12, 19, 214});
        for (size_t i = 0; i < bars.size(); ++i) {
            const float x = strip.x + 12.0f + 112.0f * static_cast<float>(i);
            DrawText(bars[i].label, static_cast<int>(x), static_cast<int>(strip.y + 4.0f), 13, kSoft);
            DrawMeter(Rectangle{x, strip.y + 20.0f, 100.0f, 8.0f}, bars[i].norm, bars[i].col);
        }
    }

    // What to do now, and what has just happened
    const Color back{12, 16, 24, 226};
    const Color good{72, 250, 132, 255}, warn{255, 206, 80, 255}, bad{255, 84, 70, 255};
    const bool lights = phase == RacePhase::TREE_COUNTDOWN || (phase == RacePhase::RACING && view.RaceClockSec() < 1.2f);
    const float line = top + (player == 0 ? 10.0f : (lights ? 42.0f : 25.0f));   // below what is in the middle
    const bool pressing = in.driver[player].throttle > 0.1f;
    if (race_paused_ || foul_called_ || phase == RacePhase::FINISHED || view.Restaging()) return;
    if (kid) {
        const char* const press = seat == Seat::TOUCH ? "TOCA NO ECRÃ!" : "CARREGA NUM BOTÃO!";
        if (st.finished) DrawPill("CHEGASTE!", mid, line, 34, good, back);
        else if (phase == RacePhase::BURNOUT || phase == RacePhase::STAGING) DrawPill("A aquecer os pneus...", mid, line, 24, warn, back);
        else if (!pressing && std::fmod(GetTime(), 0.6) < 0.42) DrawPill(press, mid, line, 34, warn, back);
        else if (pressing && phase == RacePhase::TREE_COUNTDOWN) DrawPill("PREPARA! NÃO LARGUES!", mid, line, 28, good, back);
        return;
    }
    if (st.engine_blown) DrawPill("O MOTOR PARTIU!", mid, line, 26, bad, back);
    else if (st.tire_blown) DrawPill("REBENTOU UM PNEU!", mid, line, 26, bad, back);
    else if (st.finished) DrawPill(TextFormat("%.3f s  a  %.0f km/h", st.telemetry.finish_time_sec, st.telemetry.finish_speed_kmh), mid, line, 28, good, back);
    else if (phase == RacePhase::BURNOUT && st.staged) DrawPill("Na linha. À espera do outro...", mid, line, 20, kSoft, back);
    else if (phase == RacePhase::BURNOUT) DrawPill(TextFormat("Trava e acelera para aquecer: %.0f°C de %.0f°C. Depois larga o travão", st.tire_temp_c, stats.optimal_tire_temp_c), mid + 60.0f, line, 18, st.tire_temp_c > stats.optimal_tire_temp_c - 14.0f ? good : warn, back);
    else if (phase == RacePhase::TREE_COUNTDOWN && !st.telemetry.false_start_red_light) DrawPill("Embraiagem e acelerador a fundo. Larga a embraiagem no VERDE", mid + 40.0f, line, 18, warn, back);
    else if (st.telemetry.false_start_red_light && view.RaceClockSec() < 4.0f) DrawPill("FALSA PARTIDA!", mid, line, 28, bad, back);
    else if (st.telemetry.reaction_recorded && view.RaceClockSec() < 1.9f) DrawPill(TextFormat("Reação: %.3f s", st.telemetry.reaction_time_sec), mid, line, 22, good, back);
    else if (st.rev_warning > 0.45f || st.engine_risk > 0.08f) DrawPill("MOTOR NO LIMITE!", mid, line, 24, bad, back);
    else if (st.tire_risk > 0.12f) DrawPill("PNEUS A ARDER!", mid, line, 24, bad, back);
    else if (st.shift_grade_timer > 0.0f) DrawPill(st.shift_grade == 3 ? "PASSAGEM PERFEITA!" : (st.shift_grade == 2 ? "Boa passagem" : (st.shift_grade == 1 ? "Cedo demais" : "Tarde demais")), mid, line, 22, st.shift_grade == 3 ? good : warn, back);
}

void UiScreens::DrawVersusMiddle(const DragRaceSession& session, int sw) const {
    DrawRectangleRec(Video::Across(kHalf - 3.0f, 6.0f), Color{10, 13, 20, 255});
    const float mid = static_cast<float>(sw) * 0.5f;
    const Rectangle bar{mid - 360.0f, kHalf - 20.0f, 720.0f, 40.0f};
    const bool tree = session.Phase() == RacePhase::TREE_COUNTDOWN || (session.Phase() == RacePhase::RACING && session.RaceClockSec() < 1.2f);
    if (tree) {
        // The same lights for both, large enough for small eyes
        const int lit = session.SharedLights();
        const Rectangle box{mid - 170.0f, kHalf - 36.0f, 340.0f, 72.0f};
        DrawRectangleRounded(box, 0.5f, 8, Color{10, 13, 20, 250});
        DrawRectangleRoundedLinesEx(box, 0.5f, 8, 2.0f, Color{84, 96, 122, 255});
        for (int i = 0; i < 4; ++i) {
            const bool green = i == 3;
            const bool on = green ? lit == 5 : lit == i + 2;
            const Color c = green ? Color{60, 255, 110, 255} : Color{255, 176, 32, 255};
            const Vector2 at{box.x + 50.0f + 80.0f * static_cast<float>(i), kHalf};
            if (on) DrawCircleGradient(static_cast<int>(at.x), static_cast<int>(at.y), 46.0f, Color{c.r, c.g, c.b, 150}, Color{c.r, c.g, c.b, 0});
            DrawCircleV(at, 25.0f, on ? c : Color{static_cast<unsigned char>(c.r / 6), static_cast<unsigned char>(c.g / 6), static_cast<unsigned char>(c.b / 6), 255});
        }
        return;
    }
    DrawRectangleRounded(bar, 0.4f, 6, Color{10, 13, 20, 246});
    DrawText(TextFormat("%.2f", session.RaceClockSec()), static_cast<int>(bar.x + 18.0f), static_cast<int>(kHalf) - 11, 22, RAYWHITE);
    const char* const length = kDistances[versus_distance_].meters > kHalfMileM + 50.0f ? "1 milha" : (kDistances[versus_distance_].meters > kQuarterMileM + 50.0f ? "1/2 milha" : "1/4 milha");
    DrawText(length, static_cast<int>(bar.x + bar.width - 88.0f), static_cast<int>(kHalf) - 8, 16, kSoft);
    const float x = bar.x + 104.0f, w = bar.width - 216.0f;
    DrawRectangleRec(Rectangle{x, kHalf - 2.0f, w, 4.0f}, Color{50, 58, 78, 255});
    const float at[2] = {session.Player().position_m, session.Opponent().position_m};
    for (int i = 0; i < 2; ++i) {
        const float t = std::clamp(at[i] / session.TargetDistanceM(), 0.0f, 1.0f);
        DrawPoly(Vector2{x + w * t, kHalf + (i == 0 ? -10.0f : 10.0f)}, 3, 10.0f, i == 0 ? 90.0f : -90.0f, kOurs[i]);
    }
}

void UiScreens::DrawDuelResult(const GameDatabase& db, const DragRaceSession& race_session, const std::array<std::string, 2>& names, const std::array<int, 2>& score, const std::string& title, int sw, int sh) const {
    const bool nobody = race_session.NobodyWon();
    const size_t winner = race_session.PlayerWon() ? 0 : 1;
    DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{4, 8, 16, 150});
    if (!nobody) {
        const float t = static_cast<float>(GetTime());
        for (int i = 0; i < 90; ++i) {
            const float seed = static_cast<float>(i);
            const float fall = std::fmod(seed * 0.137f + t * (0.22f + 0.02f * std::fmod(seed, 7.0f)), 1.0f);
            const float x = Video::Left() + std::fmod(seed * 97.3f, Video::Width()) + 18.0f * std::sin(t * 2.0f + seed);
            const Color c = ColorFromHSV(std::fmod(seed * 47.0f, 360.0f), 0.75f, 1.0f);
            DrawRectanglePro(Rectangle{x, fall * (static_cast<float>(sh) + 40.0f) - 20.0f, 9.0f, 15.0f}, Vector2{4.5f, 7.5f}, t * 160.0f + seed * 40.0f, c);
        }
    }
    const float mid = static_cast<float>(sw) * 0.5f;
    const Rectangle box = kDuelBox;
    look::Box(box, Color{14, 18, 28, 250}, nobody ? Color{120, 132, 160, 255} : kOurs[winner], 2.5f);
    DrawTextCentered(title, mid, box.y + 22.0f, 44, box.width - 60.0f, nobody ? RAYWHITE : kOurs[winner]);

    const VehicleSimState* const cars[2] = {&race_session.Player(), &race_session.Opponent()};
    if (cars[0]->finished && cars[1]->finished) {
        const float apart = std::abs(cars[0]->telemetry.finish_time_sec - cars[1]->telemetry.finish_time_sec);
        const bool foul = cars[winner]->telemetry.finish_time_sec > cars[1 - winner]->telemetry.finish_time_sec;
        DrawTextCentered(foul ? names[1 - winner] + " chegou primeiro, mas fez falsa partida." : std::string(TextFormat("Por %.3f segundos", apart)), mid, box.y + 78.0f, 20, box.width - 60.0f, kSoft);
    } else if (!nobody) {
        const VehicleSimState& lost = *cars[1 - winner];
        const bool out = lost.telemetry.false_start_red_light;
        DrawTextCentered(names[1 - winner] + (out ? (race_session.OutOfRetries(1 - winner) ? " foi desqualificado, com quatro falsas partidas." : " fez falsa partida e desistiu.") : lost.engine_blown ? " partiu o motor." : " não chegou à meta."), mid, box.y + 78.0f, 20, box.width - 60.0f, kSoft);
    }

    for (size_t i = 0; i < 2; ++i) {
        const VehicleSimState& st = *cars[i];
        const TelemetryData& t = st.telemetry;
        const Rectangle col{box.x + 24.0f + 360.0f * static_cast<float>(i), box.y + 114.0f, 352.0f, 252.0f};
        DrawRectangleRec(col, Color{22, 28, 42, 255});
        DrawRectangleRec(Rectangle{col.x, col.y, col.width, 4.0f}, kOurs[i]);
        DrawText(names[i].c_str(), static_cast<int>(col.x + 16.0f), static_cast<int>(col.y + 16.0f), 20, kOurs[i]);
        const std::string wins = TextFormat("%d vitória%s", score[i], score[i] == 1 ? "" : "s");
        DrawText(wins.c_str(), static_cast<int>(col.x + col.width - 16.0f) - MeasureText(wins.c_str(), 18), static_cast<int>(col.y + 17.0f), 18, RAYWHITE);
        if (const CarDef* def = db.FindCar((i == 0 ? race_car_ : active_rival_car_).car_id)) DrawTextFit(def->name, col.x + 16.0f, col.y + 44.0f, 16, col.width - 32.0f, kSoft);
        const auto secs = [](bool there, float v) { return there ? std::string(TextFormat("%.3f s", v)) : std::string("--"); };
        const std::pair<const char*, std::string> rows[5] = {{"Tempo total", secs(st.finished, t.finish_time_sec)},
                                                            {"Reação", t.false_start_red_light ? std::string("falsa partida") : secs(t.reaction_recorded, t.reaction_time_sec)},
                                                            {"100 metros", secs(t.time_330ft_sec > 0.0f, t.time_330ft_sec)},
                                                            {"Na meta", st.finished ? std::string(TextFormat("%.0f km/h", t.finish_speed_kmh)) : std::string("--")},
                                                            {"Força máxima", TextFormat("%.2f G", t.peak_accel_g)}};
        for (int r = 0; r < 5; ++r) {
            const float y = col.y + 78.0f + 33.0f * static_cast<float>(r);
            DrawRectangle(static_cast<int>(col.x + 14.0f), static_cast<int>(y) - 7, static_cast<int>(col.width - 28.0f), 1, Color{44, 54, 74, 255});
            DrawText(rows[r].first, static_cast<int>(col.x + 16.0f), static_cast<int>(y), 17, kSoft);
            DrawText(rows[r].second.c_str(), static_cast<int>(col.x + col.width - 16.0f) - MeasureText(rows[r].second.c_str(), 19), static_cast<int>(y) - 1, 19, RAYWHITE);
        }
    }
}

void UiScreens::DrawVersusResult(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, DragRaceSession& race_session, ParticleSystem& particles, float dt, int sw, int sh) {
    const bool nobody = race_session.NobodyWon();
    const size_t winner = race_session.PlayerWon() ? 0 : 1;
    if (!versus_counted_) {
        versus_counted_ = true;
        if (!nobody) ++versus_score_[winner];
        audio.TriggerCheer(1.0f);
    }
    versus_shown_ += dt;
    // Whoever was still pressing the throttle does not close the page without seeing it
    const bool awake = versus_shown_ > 1.4f;

    DrawDuelResult(db, race_session, {"JOGADOR 1", "JOGADOR 2"}, versus_score_, nobody ? "NINGUÉM CHEGOU À META" : (winner == 0 ? "GANHOU O JOGADOR 1!" : "GANHOU O JOGADOR 2!"), sw, sh);
    const bool pad = in.using_gamepad;
    const InputState calm = awake ? in : in.WithoutMenu();
    g_pointer_blocked = !awake;
    g_pad_menu.Begin(calm, 82, 0);
    const bool again = DrawInteractiveButton(Rectangle{kDuelBox.x + 24.0f, kDuelBox.y + 384.0f, 712.0f, 62.0f}, "OUTRA CORRIDA", true, Color{38, 155, 85, 255});
    const bool change = DrawInteractiveButton(Rectangle{kDuelBox.x + 24.0f, kDuelBox.y + 456.0f, 352.0f, 52.0f}, pad ? "[X] Mudar de carros" : "Mudar de carros", false, Color{58, 92, 165, 255});
    const bool leave = DrawInteractiveButton(Rectangle{kDuelBox.x + 384.0f, kDuelBox.y + 456.0f, 352.0f, 52.0f}, pad ? "[B] Voltar à garagem" : "Voltar à garagem", false, Color{120, 48, 52, 255});
    g_pad_menu.End();
    g_pointer_blocked = false;
    if (again) {
        audio.TriggerUiClick();
        StartVersus(db, save, race_session, particles);
    } else if (change || calm.x_pressed) {
        audio.TriggerUiClick();
        versus_racing_ = false;
        screen_ = AppScreen::VERSUS;
    } else if (leave || calm.cancel) {
        audio.TriggerUiClick();
        LeaveVersus();
    }
}

}  // namespace drag
