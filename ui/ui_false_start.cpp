// A false start stops the race a moment later: whoever made it goes back to the line, up to DragRaceSession::kRetries times, or gives up
#include "ui_screens.h"
#include "../core/video.h"
#include "ui_style.h"
#include "ui_text.h"
#include "ui_widgets.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr float kAwakeSec = 0.55f;   // the finger may still be on the button of the last gear
constexpr Color kFoul{255, 74, 62, 255};
constexpr Color kSoftInk{190, 202, 224, 255};

}  // namespace

// True while the page of the false start is over the race
bool UiScreens::FoulStands(const DragRaceSession& race_session) {
    if (!foul_called_ && race_session.FalseStartStands()) {
        foul_called_ = true;
        foul_shown_ = 0.0f;
        race_paused_ = online_menu_ = false;
    }
    return foul_called_;
}

UiScreens::FoulAnswer UiScreens::DrawFoul(const DragRaceSession& race_session, const InputState& in, const std::array<std::string, 2>& names, bool ask, bool practice, const char* give_up, float dt, int sw, int sh) {
    foul_shown_ += dt;
    const bool awake = foul_shown_ > kAwakeSec;
    const float mid = static_cast<float>(sw) * 0.5f;
    const float rows = !ask ? 1.0f : practice ? 3.0f : 2.0f;
    const Rectangle box{mid - 290.0f, static_cast<float>(sh) * 0.5f - 110.0f - rows * 29.0f, 580.0f, 220.0f + rows * 58.0f};
    DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{0, 0, 0, 165});
    look::Box(box, Color{14, 16, 24, 248}, kFoul, 2.4f, 10.0f);
    look::CornerBrackets(box, kFoul, 15.0f, 2.6f);
    // The lamp that came on
    const Vector2 lamp{box.x + 52.0f, box.y + 45.0f};
    DrawCircleGradient(static_cast<int>(lamp.x), static_cast<int>(lamp.y), 40.0f, Color{255, 40, 30, 150}, Color{255, 40, 30, 0});
    DrawCircleV(lamp, 17.0f, kFoul);
    DrawTextCentered("FALSA PARTIDA!", mid, box.y + 28.0f, 34, box.width - 150.0f, RAYWHITE);

    float y = box.y + 84.0f;
    int left = DragRaceSession::kRetries;
    const bool both = race_session.JumpedStart(0) && race_session.JumpedStart(1);
    for (size_t lane = 0; lane < 2; ++lane) {
        if (!race_session.JumpedStart(lane) || (lane == 1 && !race_session.Rules().versus)) continue;
        const float early = std::max(0.001f, -(lane == 0 ? race_session.Player() : race_session.Opponent()).telemetry.reaction_time_sec);
        const std::string when = TextFormat(" %.3f s antes do tempo", early);
        DrawTextCentered((names[lane].empty() ? "Arrancaste" : names[lane] + " arrancou") + when, mid, y, both ? 20 : 25, box.width - 50.0f, Color{255, 214, 120, 255});
        y += both ? 25.0f : 0.0f;
        left = std::min(left, DragRaceSession::kRetries + 1 - race_session.FalseStarts(lane));
    }
    y = box.y + 138.0f;
    if (!ask) {
        DrawTextCentered("À espera que decida se quer repetir" + std::string(static_cast<size_t>(std::fmod(GetTime() * 2.0, 4.0)), '.'), mid, y + 6.0f, 18, box.width - 50.0f, kSoftInk);
    } else if (practice) {
        DrawTextCentered("É um treino: podes repetir as vezes que quiseres.", mid, y + 6.0f, 18, box.width - 50.0f, kSoftInk);
    } else {
        // One lamp for each time there still is
        for (int i = 0; i < DragRaceSession::kRetries; ++i) {
            const Vector2 at{mid + 26.0f * (static_cast<float>(i) - 1.0f), y - 4.0f};
            DrawCircleV(at, 8.0f, i < left ? Color{72, 236, 124, 255} : Color{70, 40, 44, 255});
        }
        DrawTextCentered(left > 1 ? TextFormat("%s repetir mais %d vezes antes da desqualificação", names[0].empty() ? "Podes" : "Podem", left) : "Última repetição: à próxima há desqualificação", mid, y + 14.0f, 18, box.width - 50.0f, left > 1 ? kSoftInk : Color{255, 170, 110, 255});
    }

    FoulAnswer answer = FoulAnswer::NONE;
    float by = box.y + 188.0f;
    const auto button = [&](const char* text, bool main, Color c) {
        const bool pressed = DrawInteractiveButton(Rectangle{box.x + 60.0f, by, box.width - 120.0f, 48.0f}, text, main, c);
        by += 58.0f;
        return pressed;
    };
    g_pointer_blocked = !awake;
    g_pad_menu.Begin(awake ? in : in.WithoutMenu(), 98, 0);
    if (ask && button("Repetir", true, Color{38, 155, 85, 255})) answer = FoulAnswer::AGAIN;
    if (practice && button("Continuar na mesma", false, Color{58, 92, 165, 255})) answer = FoulAnswer::PLAY_ON;
    if (button(give_up, false, Color{165, 45, 48, 255})) answer = FoulAnswer::GIVE_UP;
    g_pad_menu.End();
    g_pointer_blocked = false;
    return answer;
}

void UiScreens::BackToTheLine(PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles) {
    if (!test_drive_ && race_session.JumpedStart(0)) ++save.counters["red_lights"];
    race_session.Restage();
    ResetTrace();
    particles.Clear();
}

// While both cars stand at the line again, before the lights
void UiScreens::DrawBackAtLine(const DragRaceSession& race_session, int sw) const {
    if (!race_session.Restaging()) return;
    const float mid = static_cast<float>(sw) * 0.5f;
    const Rectangle r{mid - 250.0f, 84.0f, 500.0f, 62.0f};
    look::Box(r, Color{12, 16, 24, 232}, look::kGold, 1.8f, 8.0f);
    DrawTextCentered("OUTRA VEZ NA LINHA", mid, r.y + 9.0f, 22, r.width - 30.0f, look::kGold);
    DrawTextCentered("Prepara a embraiagem e o acelerador", mid, r.y + 36.0f, 16, r.width - 30.0f, kSoftInk);
}

const char* UiScreens::GiveUpLabel() const {
    const bool car_at_stake = (active_race_is_career_ && career_pink_slips_) || (race_event_ == RaceEvent::STREET && street_bet_ == 0);
    if (car_at_stake) return "Desistir (perdes o carro!)";
    if (active_race_is_career_) return "Desistir (perdes a aposta)";
    if (active_race_is_bracket_) return "Desistir (perdes a inscrição)";
    if (active_race_is_challenge_) return "Desistir do desafio";
    switch (race_event_) {
        case RaceEvent::CUP: return "Desistir do torneio";
        case RaceEvent::KING_NIGHT: return "Desistir (perdes o pote)";
        case RaceEvent::STREET: return "Desistir (pagas a aposta)";
        case RaceEvent::ROLL:
        case RaceEvent::NONE: break;
    }
    return "Desistir";
}

}  // namespace drag
