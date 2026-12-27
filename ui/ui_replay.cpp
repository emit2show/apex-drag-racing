// What surrounds a race: the ghost of the best run, the lesson of the first one and the replay at the end
#include "ui_screens.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr float kGhostStep = 1.0f / 20.0f;   // seconds between two positions of a ghost
constexpr Color kAhead{96, 236, 136, 255};
constexpr Color kBehind{255, 104, 88, 255};

float ElapsedSec(const DragRaceSession& session) {
    const TelemetryData& t = session.Player().telemetry;
    if (!t.reaction_recorded) return 0.0f;
    return std::max(0.0f, (session.Player().finished ? t.finish_time_sec : session.RaceClockSec()) - t.reaction_time_sec);
}

constexpr float kPhotoFinishSec = 2.8f;

// Where the ghost was at a time, and when it went by a place
float GhostPosition(const GhostRun& g, float t) {
    const float at = std::max(0.0f, t / kGhostStep);
    const size_t i = static_cast<size_t>(at);
    if (i + 1 < g.position_m.size()) return g.position_m[i] + (g.position_m[i + 1] - g.position_m[i]) * (at - static_cast<float>(i));
    // Over the line it goes on at the speed it had
    const size_t n = g.position_m.size();
    return g.position_m[n - 1] + (g.position_m[n - 1] - g.position_m[n - 2]) * (at - static_cast<float>(n - 1));
}

float GhostTimeAt(const GhostRun& g, float position_m) {
    const auto it = std::lower_bound(g.position_m.begin(), g.position_m.end(), position_m);
    if (it == g.position_m.begin()) return 0.0f;
    if (it == g.position_m.end()) return g.et_sec;
    const size_t i = static_cast<size_t>(it - g.position_m.begin());
    const float span = std::max(1.0e-4f, g.position_m[i] - g.position_m[i - 1]);
    return (static_cast<float>(i - 1) + (position_m - g.position_m[i - 1]) / span) * kGhostStep;
}

}  // namespace

float PhotoFinishMargin(const DragRaceSession& session) {
    const VehicleSimState& p = session.Player();
    const VehicleSimState& o = session.Opponent();
    if (!session.HasOpponent() || session.Rules().Handicap() || !p.finished || !o.finished || p.telemetry.false_start_red_light || o.telemetry.false_start_red_light) return -1.0f;
    const float apart = std::abs(p.telemetry.finish_time_sec - o.telemetry.finish_time_sec);
    return apart < 0.05f ? apart : -1.0f;
}

// ---- The ghost -----------------------------------------------------------------------------------------------------

void UiScreens::LoadGhosts(const GameDatabase& db, const SaveManager& save_mgr) {
    if (ghosts_slot_ == save_mgr.Slot()) return;
    ghosts_slot_ = save_mgr.Slot();
    ghosts_ = save_mgr.LoadGhosts(db);
}

const GhostRun* UiScreens::FindGhost(int car_uid, float distance_m) const {
    for (const GhostRun& g : ghosts_) {
        if (g.car.uid == car_uid && std::abs(g.distance_m - distance_m) < 1.0f) return &g;
    }
    return nullptr;
}

void UiScreens::TraceRun(const DragRaceSession& session) {
    if (session.Phase() != RacePhase::RACING || !session.Player().telemetry.reaction_recorded || session.Player().finished) return;
    const float et = ElapsedSec(session);
    const float now = session.Player().position_m;
    // The positions are kept at even times, whatever the speed of the screen
    while (static_cast<float>(trace_.position_m.size()) * kGhostStep <= et) {
        const float at = static_cast<float>(trace_.position_m.size()) * kGhostStep;
        const float k = et > trace_last_sec_ ? std::clamp((at - trace_last_sec_) / (et - trace_last_sec_), 0.0f, 1.0f) : 1.0f;
        const float pos = trace_last_m_ + (now - trace_last_m_) * k;
        trace_.position_m.push_back(trace_.position_m.empty() ? pos : std::max(pos, trace_.position_m.back()));
        trace_.pitch_deg.push_back(session.Player().chassis_pitch_deg);
    }
    trace_last_sec_ = et;
    trace_last_m_ = now;
}

void UiScreens::ResetTrace() {
    trace_ = GhostRun{};
    trace_last_sec_ = trace_last_m_ = 0.0f;
    ghost_gap_ = 0.0f;
    ghost_beaten_ = false;
    recorder_.Clear();
    show_replay_ = false;
    new_run_ = true;
    heard_gear_ = 1;
    heard_tree_ = 0;
    heard_launch_ = heard_finish_ = false;
    run_changes_ = run_good_changes_ = 0;
    graph_ = RunGraph{};
    slip_page_ = 0;
}

void UiScreens::SettleGhost(const PlayerSaveData& save, const SaveManager& save_mgr, const DragRaceSession& session) {
    if (!GhostRace(session) || !session.Player().finished || trace_.position_m.size() < 10) return;
    const float et = ElapsedSec(session);
    const GhostRun* old = FindGhost(race_car_.uid, session.TargetDistanceM());
    ghost_gap_ = old != nullptr ? et - old->et_sec : 0.0f;
    if (old != nullptr && ghost_gap_ >= 0.0f) return;
    ghost_beaten_ = true;
    trace_.car = race_car_;
    trace_.distance_m = session.TargetDistanceM();
    trace_.et_sec = et;
    // One for each car and distance, and none of cars that are gone
    ghosts_.erase(std::remove_if(ghosts_.begin(), ghosts_.end(),
                                 [&](const GhostRun& g) {
                                     const bool same = g.car.uid == trace_.car.uid && std::abs(g.distance_m - trace_.distance_m) < 1.0f;
                                     return same || std::none_of(save.garage.begin(), save.garage.end(), [&](const OwnedCar& c) { return c.uid == g.car.uid; });
                                 }),
                  ghosts_.end());
    ghosts_.push_back(trace_);
    save_mgr.SaveGhosts(ghosts_);
}

GhostView UiScreens::GhostNow(const DragRaceSession& session) const {
    GhostView view;
    if (!race_ghost_on_ || session.Phase() == RacePhase::BURNOUT) return view;
    const float t = session.Phase() == RacePhase::RACING || session.Phase() == RacePhase::FINISHED ? ElapsedSec(session) : 0.0f;
    view.car = &race_ghost_.car;
    view.position_m = GhostPosition(race_ghost_, t);
    const size_t i = std::min(static_cast<size_t>(t / kGhostStep), race_ghost_.pitch_deg.size() - 1);
    view.pitch_deg = race_ghost_.pitch_deg[i];
    return view;
}

void UiScreens::DrawGhostGap(const DragRaceSession& session, int sw) const {
    if (!race_ghost_on_ || session.Phase() != RacePhase::RACING || !session.Player().telemetry.reaction_recorded) return;
    const float pos = std::min(session.Player().position_m, session.TargetDistanceM());
    const float gap = ElapsedSec(session) - GhostTimeAt(race_ghost_, pos);
    const Rectangle r{static_cast<float>(sw) - 296.0f, 14.0f, 280.0f, 34.0f};
    DrawRectangleRec(r, Color{12, 16, 24, 225});
    DrawRectangleRec(Rectangle{r.x, r.y, 4.0f, r.height}, gap <= 0.0f ? kAhead : kBehind);
    DrawText("FANTASMA", static_cast<int>(r.x + 16.0f), static_cast<int>(r.y + 9.0f), 16, Color{160, 206, 255, 255});
    const char* const s = TextFormat("%+.2f s", gap);
    DrawText(s, static_cast<int>(r.x + r.width - 14.0f) - MeasureText(s, 22), static_cast<int>(r.y + 6.0f), 22, gap <= 0.0f ? kAhead : kBehind);
}

// ---- The first race, with somebody telling what to do --------------------------------------------------------------

float UiScreens::RaceSpeed() const {
    if (show_replay_) return replay_speed_;
    return screen_ == AppScreen::RACE_ACTIVE && !race_paused_ ? coach_speed_ : 1.0f;
}

void UiScreens::StartGuidedRun(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles) {
    const OwnedCar* car = GetActiveCar(save);
    if (car == nullptr) return;
    RaceRules rules;
    rules.coached = true;          // dry, on a mild day
    race_ghost_on_ = false;
    StartRun(db, save, race_session, particles, *car, nullptr, kQuarterMileM, false, rules);
}

void UiScreens::DrawCoach(const DragRaceSession& session, const InputState& in, float dt, int sw) {
    const VehicleSimState& p = session.Player();
    const ComputedCarStats& stats = session.PlayerStats();
    if (!session.Rules().coached || session.Phase() == RacePhase::FINISHED) {
        coach_speed_ = 1.0f;
        return;
    }
    const bool pad = in.using_gamepad;
    const bool touch = in.using_touch && !pad;
    const std::string gas = pad ? "ZR" : (touch ? "ACELERADOR" : "W");
    const std::string brake = pad ? "ZL" : (touch ? "TRAVÃO" : "S");
    const std::string clutch = pad ? "L" : (touch ? "EMBRAIAGEM" : "SHIFT");
    const std::string up = pad ? "A" : (touch ? "CAIXA +" : "E");

    std::string title, text;
    Color accent = tile::kAmber;
    float bar = -1.0f;
    float want_speed = 1.0f;
    if (session.Phase() == RacePhase::BURNOUT || session.Phase() == RacePhase::STAGING) {
        const float target = stats.optimal_tire_temp_c * 0.88f;
        bar = std::clamp((p.tire_temp_c - 25.0f) / std::max(5.0f, target - 25.0f), 0.0f, 1.0f);
        if (session.Phase() == RacePhase::STAGING) {
            title = "O CARRO VAI ATÉ À LINHA";
            text = "Não faças nada: ele alinha sozinho.";
        } else if (bar < 1.0f) {
            title = "1 DE 4: AQUECE OS PNEUS";
            text = "Carrega em " + brake + " e " + gas + " ao mesmo tempo. As rodas patinam e a borracha aquece. Pneus quentes agarram muito mais.";
        } else {
            title = "1 DE 4: JÁ ESTÃO QUENTES";
            text = touch ? "Toca em ALINHAR para ires até à linha." : "Larga " + brake + " e o carro vai até à linha.";
            accent = kAhead;
        }
    } else if (p.telemetry.false_start_red_light) {
        title = "FALSA PARTIDA";
        text = "Largaste antes do verde. Não faz mal, é um treino: continua até à meta, ou recomeça no menu de pausa.";
        accent = kBehind;
    } else if (session.Phase() == RacePhase::TREE_COUNTDOWN) {
        if (session.TreeLightStep() <= 1) {
            title = "2 DE 4: PREPARA O ARRANQUE";
            text = "Segura " + clutch + " (a embraiagem) e carrega em " + gas + ". O semáforo só começa quando tiveres os dois.";
        } else {
            title = "2 DE 4: ESPERA PELO VERDE";
            text = "Três luzes amarelas e depois a verde. Se largares antes, é falsa partida.";
        }
    } else if (!p.telemetry.reaction_recorded) {
        title = "LARGA " + clutch + "!";
        text = "Verde! Larga a embraiagem e mantém o acelerador.";
        accent = kAhead;
        want_speed = 0.35f;
    } else if (p.gear <= 3 && p.gear < static_cast<int>(race_car_.tuning.gear_ratios.size())) {
        if (p.rpm >= p.lights.green && p.shift_timer <= 0.0f) {
            title = "MUDA AGORA: " + up;
            text = "A luz verde por cima do velocímetro diz quando é o melhor momento.";
            accent = kAhead;
            want_speed = 0.30f;
        } else if (p.wheel_slip_ratio > 0.25f) {
            title = "3 DE 4: AS RODAS PATINAM";
            text = "Alivia um pouco " + gas + " até o carro agarrar. A fazer fumo não ganhas tempo.";
            accent = kBehind;
        } else {
            title = "3 DE 4: A FUNDO";
            text = "Mantém " + gas + " e olha para as luzes por cima do velocímetro. Muda quando acender a verde.";
        }
    } else {
        title = "4 DE 4: SEMPRE ASSIM ATÉ À META";
        text = "Já sabes o que interessa. Continua a mudar na luz verde.";
    }
    coach_speed_ += (want_speed - coach_speed_) * std::min(1.0f, dt * 14.0f);

    const Rectangle r{static_cast<float>(sw) * 0.5f - 330.0f, 76.0f, 660.0f, bar >= 0.0f ? 116.0f : 98.0f};
    DrawRectangleRec(r, Color{12, 15, 23, 240});
    DrawRectangleLinesEx(r, 2.0f, accent);
    DrawRibbon(title, r.x + 14.0f, r.y + 12.0f, 32.0f, accent);
    DrawTextWrapped(text, Rectangle{r.x + 20.0f, r.y + 52.0f, r.width - 40.0f, 44.0f}, 17, Color{226, 234, 248, 255});
    if (bar >= 0.0f) {
        DrawRectangleRec(Rectangle{r.x + 20.0f, r.y + 98.0f, r.width - 40.0f, 7.0f}, Color{42, 50, 68, 255});
        DrawRectangleRec(Rectangle{r.x + 20.0f, r.y + 98.0f, (r.width - 40.0f) * bar, 7.0f}, bar >= 1.0f ? kAhead : tile::kAmber);
    }
}

void UiScreens::DrawStagingHelp(const DragRaceSession& session, const InputState& in, int sw) const {
    const bool rolling = session.Rules().roll_mps > 0.0f;
    const bool staging = session.Rules().manual_staging && (session.Phase() == RacePhase::STAGING || (session.Phase() == RacePhase::TREE_COUNTDOWN && session.TreeLightStep() <= 1));
    if (!staging && !(rolling && session.Phase() == RacePhase::TREE_COUNTDOWN)) return;
    const Rectangle r{static_cast<float>(sw) * 0.5f - 300.0f, 76.0f, 600.0f, 92.0f};
    DrawRectangleRec(r, Color{12, 15, 23, 236});
    DrawRectangleLinesEx(r, 2.0f, tile::kAmber);
    if (rolling) {
        const int horns = session.TreeLightStep() - 1;
        DrawRibbon(TextFormat("LADO A LADO A %.0f KM/H", session.Rules().roll_mps * 3.6f), r.x + 14.0f, r.y + 10.0f, 32.0f);
        DrawTextFit(TextFormat("Vais em %d.ª. Escolhe a mudança e carrega a fundo: à terceira buzina o carro arranca.", session.Player().gear), r.x + 20.0f, r.y + 58.0f, 16, 480.0f, Color{226, 234, 248, 255});
        for (int i = 0; i < 3; ++i) DrawCircleV(Vector2{r.x + r.width - 104.0f + static_cast<float>(i) * 36.0f, r.y + 27.0f}, 12.0f, i < horns ? tile::kAmber : Color{46, 54, 74, 255});
        return;
    }
    const std::string gas = in.using_gamepad ? "ZR" : (in.using_touch ? "ACELERADOR" : "W");
    const int step = session.TreeLightStep();
    const bool deep = session.DeepStaged();
    const char* const title = step < 0 ? "ALINHA O CARRO" : (step == 0 ? "PRÉ-STAGE" : (deep ? "DEEP STAGE" : "STAGE"));
    const std::string text = step < 0 ? "Toques curtos em " + gas + " até acender a primeira luz."
                             : step == 0 ? "Mais um toque em " + gas + ", até acender a segunda."
                             : deep ? std::string("No limite: reages melhor, mas arrancas com menos balanço. Larga.")
                                    : "Estás em posição. Larga " + gas + " para o semáforo começar, ou avança mais um pouco.";
    DrawRibbon(title, r.x + 14.0f, r.y + 10.0f, 32.0f, step < 1 ? tile::kAmber : kAhead);
    DrawTextFit(text, r.x + 20.0f, r.y + 58.0f, 16, 560.0f, Color{226, 234, 248, 255});
    // Where the front wheel is, between the beams
    const Rectangle scale{r.x + 330.0f, r.y + 20.0f, 250.0f, 10.0f};
    const auto at = [&](float m) { return scale.x + scale.width * std::clamp((m + 0.80f) / 0.95f, 0.0f, 1.0f); };
    DrawRectangleRec(scale, Color{46, 54, 74, 255});
    DrawRectangleRec(Rectangle{at(DragRaceSession::kPreStageM), scale.y, at(DragRaceSession::kStageM) - at(DragRaceSession::kPreStageM), scale.height}, Color{196, 146, 40, 255});
    DrawRectangleRec(Rectangle{at(DragRaceSession::kStageM), scale.y, at(DragRaceSession::kDeepM) - at(DragRaceSession::kStageM), scale.height}, Color{44, 160, 86, 255});
    DrawRectangleRec(Rectangle{at(DragRaceSession::kDeepM), scale.y, at(0.15f) - at(DragRaceSession::kDeepM), scale.height}, Color{196, 92, 36, 255});
    DrawCircleV(Vector2{at(session.Player().position_m), scale.y + 5.0f}, 9.0f, RAYWHITE);
}

void UiScreens::DrawGuidedOffer(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles, const InputState& in, EngineAudioSynth& audio, int sw, int sh) {
    DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 190});
    const Rectangle md{sw * 0.5f - 320.0f, 210.0f, 640.0f, 270.0f};
    DrawRectangleRec(md, Color{17, 21, 31, 253});
    DrawRectangleLinesEx(md, 2.0f, tile::kAmber);
    DrawRibbon("A TUA PRIMEIRA CORRIDA", md.x + 22.0f, md.y + 20.0f, 36.0f);
    DrawTextWrapped("Queres uma corrida guiada? Digo-te o que fazer em cada momento, do aquecimento dos pneus à meta. Demora um minuto e não custa nada.\nPodes repeti-la quando quiseres na Pista Livre.",
                    Rectangle{md.x + 28.0f, md.y + 76.0f, md.width - 56.0f, 110.0f}, 19, Color{210, 220, 238, 255});
    g_pad_menu.Begin(in, 12, 0);
    const bool yes = DrawInteractiveButton(Rectangle{md.x + 28.0f, md.y + 196.0f, 340.0f, 52.0f}, "Sim, ensina-me", true, Color{36, 168, 88, 255});
    const bool no = DrawInteractiveButton(Rectangle{md.x + 380.0f, md.y + 196.0f, 232.0f, 52.0f}, "Já sei", false, Color{62, 76, 102, 255});
    g_pad_menu.End();
    if (!yes && !no && !in.cancel) return;
    audio.TriggerUiClick();
    offer_guided_ = false;
    if (yes) StartGuidedRun(db, save, race_session, particles);
}

// ---- The replay ----------------------------------------------------------------------------------------------------

void UiScreens::OpenReplay(const DragRaceSession& session, ParticleSystem& particles) {
    replay_ = session;
    replay_time_ = 0.0f;
    replay_speed_ = 1.0f;
    replay_index_ = static_cast<size_t>(-1);
    show_replay_ = true;
    new_run_ = true;
    heard_gear_ = 1;
    heard_tree_ = 0;
    heard_launch_ = heard_finish_ = false;
    photo_finish_sec_ = 0.0f;
    photo_finish_shown_ = false;
    particles.Clear();
}

void UiScreens::HandleReplay(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, ParticleSystem& particles, float dt, int sw, int sh) {
    // Slow at the launch and over the line, where everything happens
    const float launch = recorder_.LaunchTime();
    const float finish = recorder_.FinishTime();
    const float distance = replay_.TargetDistanceM();
    if (new_run_) {
        track_renderer.NewRun();
        new_run_ = false;
    }
    float want = 1.0f;
    if (launch >= 0.0f && replay_time_ > launch - 0.30f && replay_time_ < launch + 1.1f) want = 0.35f;
    const float speed = std::max(5.0f, replay_.Player().speed_mps);
    const bool at_line = finish >= 0.0f && replay_time_ > finish - std::min(1.2f, 14.0f / speed);  // when the nose comes into the picture
    if (at_line && replay_time_ < finish + 0.12f) want = std::clamp(8.0f / speed, 0.10f, 0.40f);
    replay_speed_ += (want - replay_speed_) * std::min(1.0f, dt * 12.0f);
    // So close that only a photograph tells who won: the picture stops when the first one gets there
    const float margin = photo_margin_;
    const float first_there = recorder_.RivalFinishTime() >= 0.0f ? std::min(finish, recorder_.RivalFinishTime()) : finish;
    if (margin >= 0.0f && !photo_finish_shown_ && replay_time_ >= first_there) {
        photo_finish_shown_ = true;
        photo_finish_sec_ = kPhotoFinishSec;
    }
    photo_finish_sec_ = std::max(0.0f, photo_finish_sec_ - dt);
    const bool stopped = photo_finish_sec_ > 0.0f;
    const float step = stopped ? 0.0f : dt * replay_speed_;
    replay_time_ = std::min(replay_time_ + step, recorder_.Length());

    RaceFrame frame = recorder_.At(replay_time_);
    const size_t index = recorder_.IndexAt(replay_time_);
    if (index == replay_index_) {
        // The same picture for a while: its bangs are heard once
        for (VehicleSimState* st : {&frame.player, &frame.opponent}) st->just_backfired = st->just_blew_engine = st->just_blew_tire = false;
        frame.player.bov_event_strength = 0.0f;
    }
    replay_index_ = index;
    replay_.ShowFrame(frame);

    const bool over = replay_time_ >= recorder_.Length();
    PlayRaceAudio(db, replay_, audio, frame.player.last_throttle, over || stopped);
    particles.Update(step);
    // By itself: down at the wheel for the launch, the side of the track, and a tripod at the line
    const bool launching = launch >= 0.0f && replay_time_ > launch - 0.7f && replay_time_ < launch + 1.5f;
    if (at_line && replay_view_ != 2) track_renderer.HoldCamera(distance - 5.0f);
    else track_renderer.FollowCar();
    track_renderer.SetView(replay_view_ == 2 || (replay_view_ == 0 && launching) ? CamView::WHEEL : CamView::SIDE);
    if (race_ghost_on_) track_renderer.SetGhost(GhostNow(replay_));
    track_renderer.DrawDragStripScene(db, replay_, race_car_, replay_.HasOpponent() ? &active_rival_car_ : nullptr, car_renderer, particles, step, sw, sh);
    track_renderer.FollowCar();
    track_renderer.SetView(CamView::SIDE);
    track_renderer.SetGhost(GhostView{});
    if (stopped) {
        const float shown = kPhotoFinishSec - photo_finish_sec_;
        // The line itself, as the camera of the judges sees it
        const Rectangle box{sw * 0.5f - 300.0f, 92.0f, 600.0f, 86.0f};
        DrawRectangleRec(box, Color{10, 12, 18, 236});
        DrawRectangleLinesEx(box, 2.0f, tile::kAmber);
        DrawTextCentered("PHOTO-FINISH", box.x + 300.0f, box.y + 10.0f, 34, 560.0f, tile::kAmber);
        const bool mine = replay_.PlayerWon();
        const float apart = margin * std::max(5.0f, frame.player.speed_mps);
        DrawTextCentered(TextFormat("%s por %.3f s, uns %.0f cm", mine ? "Ganhaste" : "Perdeste", margin, apart * 100.0f), box.x + 300.0f, box.y + 52.0f, 21, 560.0f, mine ? kAhead : kBehind);
        if (shown < 0.18f) DrawRectangle(0, 0, sw, sh, Color{255, 255, 255, static_cast<unsigned char>((1.0f - shown / 0.18f) * 230.0f)});
    }

    // Cinema bars, with the time and the speed under the picture
    constexpr float kBar = 62.0f;
    DrawRectangleRec(Rectangle{0.0f, 0.0f, static_cast<float>(sw), kBar}, Color{6, 7, 11, 255});
    DrawRectangleRec(Rectangle{0.0f, sh - kBar, static_cast<float>(sw), kBar}, Color{6, 7, 11, 255});
    DrawRibbon("REPETIÇÃO", 24.0f, 14.0f, 34.0f);
    if (replay_speed_ < 0.8f && !stopped) DrawText("CÂMARA LENTA", 220, 21, 20, Color{160, 206, 255, 255});
    const VehicleSimState& p = replay_.Player();
    const char* const now = TextFormat("%.2f s   %.0f km/h   %d.ª", ElapsedSec(replay_), p.speed_mps * 3.6f, std::max(1, p.gear));
    DrawText(now, sw - 28 - MeasureText(now, 24), 19, 24, RAYWHITE);
    const Rectangle line{24.0f, sh - 12.0f, sw - 48.0f, 4.0f};
    DrawRectangleRec(line, Color{46, 54, 72, 255});
    DrawRectangleRec(Rectangle{line.x, line.y, line.width * replay_time_ / std::max(0.1f, recorder_.Length()), line.height}, tile::kAmber);
    const bool pad = in.using_gamepad;
    const bool again = DrawInteractiveButton(Rectangle{24.0f, sh - 54.0f, 230.0f, 36.0f}, pad ? "[X] Do início" : "Do início", false, Color{38, 138, 225, 255}) || in.x_pressed;
    const char* const views[3] = {"automática", "de lado", "na roda"};
    const std::string view = std::string(pad ? "[R] " : "") + "Câmara: " + views[replay_view_];
    int turn = in.tab_next || in.nav_right ? 1 : (in.tab_prev || in.nav_left ? 2 : 0);
    if (DrawInteractiveButton(Rectangle{272.0f, sh - 54.0f, 280.0f, 36.0f}, view.c_str(), false, tile::kSteel)) turn = 1;
    if (turn != 0) {
        replay_view_ = (replay_view_ + turn) % 3;
        audio.TriggerUiClick();
    }
    const bool shoot = DrawInteractiveButton(Rectangle{570.0f, sh - 54.0f, 240.0f, 36.0f}, pad ? "[Y] Fotografia" : "Fotografia", false, tile::kSteel) || in.y_pressed;
    const bool leave = DrawInteractiveButton(Rectangle{sw - 254.0f, sh - 54.0f, 230.0f, 36.0f}, pad ? "[B] Fechar" : "Fechar", false, Color{62, 76, 102, 255}) || in.cancel || in.confirm;
    if (shoot) {
        // The same moment, seen from the side and without the bars
        SavePhotoOf([&](int w, int h) {
            track_renderer.SetPhoto(1.16f, Vector2{0.0f, 40.0f}, 2.0f);
            if (at_line) track_renderer.HoldCamera(distance - 5.0f);
            track_renderer.DrawDragStripScene(db, replay_, race_car_, replay_.HasOpponent() ? &active_rival_car_ : nullptr, car_renderer, particles, 0.0f, w, h);
            track_renderer.FollowCar();
            track_renderer.SetView(CamView::SIDE);
        }, save, save_mgr);
    }
    if (again) OpenReplay(replay_, particles);
    if (again || leave) audio.TriggerUiClick();
    if (leave) {
        show_replay_ = false;
        particles.Clear();
    }
}

}  // namespace drag
