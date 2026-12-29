// The graph of a run: speed of both cars, who is ahead at each metre, where the tyres let go and where the gears changed
#include "ui_screens.h"
#include "ui_text.h"
#include "ui_tiles.h"

#include <algorithm>
#include <cmath>

namespace drag {

namespace {

constexpr Color kMine{104, 240, 140, 255};
constexpr Color kRival{255, 112, 100, 255};
constexpr Color kGhost{160, 206, 255, 255};
constexpr float kGhostHz = 20.0f;

// Time and speed at every point of the strip, from positions that come at any moment
struct Trace {
    std::array<float, RunGraph::kPoints> time{};
    std::array<float, RunGraph::kPoints> kmh{};
    int filled = 0;
    float last_m = 0.0f, last_t = 0.0f, last_v = 0.0f;

    void Add(float target_m, float t, float m, float speed_kmh) {
        while (filled < RunGraph::kPoints) {
            const float at = target_m * static_cast<float>(filled) / static_cast<float>(RunGraph::kPoints - 1);
            if (m < at) break;
            const float k = m > last_m + 1.0e-4f ? std::clamp((at - last_m) / (m - last_m), 0.0f, 1.0f) : 1.0f;
            time[static_cast<size_t>(filled)] = last_t + (t - last_t) * k;
            kmh[static_cast<size_t>(filled)] = last_v + (speed_kmh - last_v) * k;
            ++filled;
        }
        last_m = m;
        last_t = t;
        last_v = speed_kmh;
    }
};

}  // namespace

void UiScreens::BuildRunGraph(const DragRaceSession& session) {
    graph_ = RunGraph{};
    if (recorder_.Empty()) return;
    const float target = session.TargetDistanceM();
    // Against a ghost what counts is the time since the car left; against a rival, the time since the green
    const bool ghost = race_ghost_on_ && !session.HasOpponent();
    const float left_at = ghost ? session.Player().telemetry.reaction_time_sec : 0.0f;
    Trace mine, other;
    int gear = 0;
    for (size_t i = 0; i < recorder_.Count(); ++i) {
        const RaceFrame& f = recorder_.Frame(i);
        if (f.phase != RacePhase::RACING) continue;
        const VehicleSimState& p = f.player;
        const float share = std::clamp(p.position_m / target, 0.0f, 1.0f);
        const size_t cell = static_cast<size_t>(share * static_cast<float>(RunGraph::kPoints - 1));
        if (p.position_m >= 0.0f && p.position_m < target) {
            graph_.slip[cell] = std::max(graph_.slip[cell], p.wheel_slip_ratio);
            if (gear > 0 && p.gear > gear && graph_.changes.size() < 12) graph_.changes.push_back({share, p.gear, p.shift_grade});
            gear = p.gear;
        }
        mine.Add(target, f.clock_sec - left_at, p.position_m, p.speed_mps * 3.6f);
        if (session.HasOpponent()) other.Add(target, f.clock_sec, f.opponent.position_m, f.opponent.speed_mps * 3.6f);
    }
    if (ghost) {
        const std::vector<float>& pos = race_ghost_.position_m;
        for (size_t i = 1; i < pos.size(); ++i) other.Add(target, static_cast<float>(i) / kGhostHz, pos[i], (pos[i] - pos[i - 1]) * kGhostHz * 3.6f);
        // The last position is short of the line by less than one step
        const float v = pos.size() > 1 ? (pos.back() - pos[pos.size() - 2]) * kGhostHz * 3.6f : 0.0f;
        other.Add(target, race_ghost_.et_sec, target, v);
    }
    if (mine.filled < 4) return;
    for (size_t i = 0; i < static_cast<size_t>(mine.filled); ++i) graph_.top_kmh = std::max(graph_.top_kmh, mine.kmh[i]);
    // A car that broke down stops at the last point it reached
    for (size_t i = static_cast<size_t>(mine.filled); i < mine.kmh.size(); ++i) mine.kmh[i] = -1.0f;
    graph_.mine = mine.kmh;
    graph_.has_other = other.filled > 4;
    graph_.other_is_ghost = ghost;
    if (graph_.has_other) {
        for (size_t i = 0; i < graph_.other.size(); ++i) {
            const bool there = i < static_cast<size_t>(other.filled);
            graph_.other[i] = there ? other.kmh[i] : -1.0f;
            if (there) graph_.top_kmh = std::max(graph_.top_kmh, other.kmh[i]);
            graph_.gap[i] = there && i < static_cast<size_t>(mine.filled) ? other.time[i] - mine.time[i] : 0.0f;
        }
    }
    graph_.top_kmh = std::ceil(graph_.top_kmh / 50.0f) * 50.0f;
    graph_.ready = true;
}

void UiScreens::DrawSpeedPage(Rectangle box, const DragRaceSession& session) const {
    const TelemetryData& mine = session.Player().telemetry;
    const TelemetryData& theirs = session.Opponent().telemetry;
    const bool two = session.HasOpponent();
    const float x1 = box.x + (two ? 250.0f : 330.0f), x2 = box.x + 440.0f;
    DrawText(two ? "TU" : "TEMPO", static_cast<int>(x1), static_cast<int>(box.y), 17, Color{95, 245, 135, 255});
    if (two) DrawText("RIVAL", static_cast<int>(x2), static_cast<int>(box.y), 17, Color{255, 105, 105, 255});
    float y = box.y + 30.0f;
    const auto row = [&](const std::string& what, const std::string& a, const std::string& b) {
        DrawRectangleRec(Rectangle{box.x, y - 6.0f, box.width, 1.0f}, Color{36, 44, 60, 255});
        DrawText(what.c_str(), static_cast<int>(box.x + 4.0f), static_cast<int>(y), 18, Color{205, 216, 235, 255});
        DrawText(a.c_str(), static_cast<int>(x1), static_cast<int>(y), 18, RAYWHITE);
        if (two) DrawText(b.c_str(), static_cast<int>(x2), static_cast<int>(y), 18, Color{215, 195, 195, 255});
        y += 34.0f;
    };
    const auto at = [](float sec) { return sec > 0.0f ? std::string(TextFormat("%.2f s", sec)) : std::string("--"); };
    for (size_t i = 0; i < kSpeedMarksKmh.size(); ++i) row(TextFormat("0 a %.0f km/h", kSpeedMarksKmh[i]), at(mine.mark_sec[i]), at(theirs.mark_sec[i]));
    const auto leap = [&](const TelemetryData& t) { return t.mark_sec[2] > 0.0f && t.mark_sec[1] > 0.0f ? at(t.mark_sec[2] - t.mark_sec[1]) : std::string("--"); };
    row("100 a 200 km/h", leap(mine), leap(theirs));
    row("Velocidade máxima", TextFormat("%.1f km/h", mine.peak_speed_kmh), TextFormat("%.1f km/h", theirs.peak_speed_kmh));
    row("Chegou lá aos", TextFormat("%.0f m", mine.peak_at_m), TextFormat("%.0f m", theirs.peak_at_m));
}

// Beside the strip while the car runs: each speed as it is reached
void UiScreens::DrawSpeedBoard(const DragRaceSession& session) const {
    const TelemetryData& t = session.Player().telemetry;
    const Rectangle box{16.0f, 98.0f, 212.0f, 226.0f};
    look::Box(box, Color{9, 12, 19, 214}, Color{70, 82, 108, 210}, 1.4f, 8.0f);
    float y = box.y + 12.0f;
    for (size_t i = 0; i < kSpeedMarksKmh.size(); ++i) {
        const bool done = t.mark_sec[i] > 0.0f;
        DrawText(TextFormat("%.0f km/h", kSpeedMarksKmh[i]), static_cast<int>(box.x + 14.0f), static_cast<int>(y), 17, done ? RAYWHITE : Color{120, 132, 158, 255});
        const char* const v = done ? TextFormat("%.2f s", t.mark_sec[i]) : "--";
        DrawText(v, static_cast<int>(box.x + box.width - 14.0f) - MeasureText(v, 17), static_cast<int>(y), 17, done ? Color{72, 244, 132, 255} : Color{120, 132, 158, 255});
        y += 24.0f;
    }
    DrawText("Máxima", static_cast<int>(box.x + 14.0f), static_cast<int>(y + 6.0f), 17, tile::kAmber);
    const char* const top = TextFormat("%.0f km/h", t.peak_speed_kmh);
    DrawText(top, static_cast<int>(box.x + box.width - 14.0f) - MeasureText(top, 21), static_cast<int>(y + 3.0f), 21, tile::kAmber);
}

void UiScreens::DrawRunGraph(Rectangle box, const DragRaceSession& session) const {
    if (!graph_.ready) {
        DrawTextCentered("Não há gráfico: o carro não chegou a andar.", box.x + box.width * 0.5f, box.y + 120.0f, 19, box.width, Color{190, 204, 228, 255});
        return;
    }
    const Color other_col = graph_.other_is_ghost ? kGhost : kRival;
    const Rectangle speed{box.x + 44.0f, box.y + 26.0f, box.width - 52.0f, 196.0f};
    const Rectangle gap{speed.x, speed.y + speed.height + 58.0f, speed.width, 104.0f};
    const float target = session.TargetDistanceM();
    auto x_at = [&](float share) { return speed.x + speed.width * share; };
    auto point = [](int i) { return static_cast<float>(i) / static_cast<float>(RunGraph::kPoints - 1); };

    // ---- Speed -----------------------------------------------------------------------------------------------------
    DrawRectangleRec(speed, Color{20, 25, 37, 255});
    const float step = graph_.top_kmh > 260.0f ? 100.0f : 50.0f;
    for (float k = 0.0f; k <= graph_.top_kmh + 1.0f; k += step) {
        const float y = speed.y + speed.height * (1.0f - k / graph_.top_kmh);
        DrawRectangleRec(Rectangle{speed.x, y, speed.width, 1.0f}, Color{58, 68, 92, 255});
        const char* const s = TextFormat("%.0f", k);
        DrawText(s, static_cast<int>(speed.x - 8.0f) - MeasureText(s, 14), static_cast<int>(y - 7.0f), 14, Color{160, 176, 206, 255});
    }
    struct Mark {
        float m;
        const char* name;
    };
    constexpr Mark kMarks[] = {{100.0f, "100 m"}, {201.168f, "1/8"}, {402.336f, "1/4"}, {804.672f, "1/2"}, {1207.0f, "3/4"}, {1609.344f, "1 milha"}};
    for (const Mark& m : kMarks) {
        if (m.m > target + 1.0f || m.m < target * 0.09f || (target > 900.0f && m.m < 150.0f)) continue;
        const float x = x_at(m.m / target);
        DrawRectangleRec(Rectangle{x, speed.y, 1.0f, gap.y + gap.height - speed.y}, Color{46, 55, 76, 255});
        DrawText(m.name, static_cast<int>(std::min(x, box.x + box.width - 4.0f) - static_cast<float>(MeasureText(m.name, 14)) - 3.0f), static_cast<int>(speed.y + speed.height + 4.0f), 14, Color{160, 176, 206, 255});
    }
    auto curve = [&](const std::array<float, RunGraph::kPoints>& v, Color col) {
        for (int i = 1; i < RunGraph::kPoints; ++i) {
            const float a = v[static_cast<size_t>(i - 1)];
            const float b = v[static_cast<size_t>(i)];
            if (a < 0.0f || b < 0.0f) break;
            DrawLineEx(Vector2{x_at(point(i - 1)), speed.y + speed.height * (1.0f - a / graph_.top_kmh)}, Vector2{x_at(point(i)), speed.y + speed.height * (1.0f - b / graph_.top_kmh)}, 2.6f, col);
        }
    };
    if (graph_.has_other) curve(graph_.other, other_col);
    curve(graph_.mine, kMine);
    for (const RunGraph::Change& c : graph_.changes) {
        const float v = graph_.mine[static_cast<size_t>(c.at * static_cast<float>(RunGraph::kPoints - 1))];
        const Vector2 at{x_at(c.at), speed.y + speed.height * (1.0f - std::max(0.0f, v) / graph_.top_kmh)};
        const Color col = c.grade >= 2 ? kMine : (c.grade == 1 ? Color{255, 206, 74, 255} : kRival);
        DrawCircleV(at, 9.0f, Color{12, 15, 23, 255});
        DrawCircleV(at, 7.5f, col);
        const char* const n = TextFormat("%d", c.gear);
        DrawText(n, static_cast<int>(at.x - static_cast<float>(MeasureText(n, 13)) * 0.5f), static_cast<int>(at.y - 6.0f), 13, tile::kInk);
    }

    // ---- Where the tyres were spinning -------------------------------------------------------------------------------
    const Rectangle strip{speed.x, speed.y + speed.height + 22.0f, speed.width, 9.0f};
    DrawRectangleRec(strip, Color{30, 37, 52, 255});
    for (int i = 0; i < RunGraph::kPoints; ++i) {
        const float s = graph_.slip[static_cast<size_t>(i)];
        if (s < 0.12f) continue;
        DrawRectangleRec(Rectangle{x_at(point(i)), strip.y, speed.width / RunGraph::kPoints + 1.0f, strip.height}, Color{255, 120, 60, static_cast<unsigned char>(std::clamp(0.4f + s * 0.5f, 0.0f, 1.0f) * 255.0f)});
    }

    // ---- Who is ahead ------------------------------------------------------------------------------------------------
    DrawRectangleRec(gap, Color{20, 25, 37, 255});
    const float middle = gap.y + gap.height * 0.5f;
    if (graph_.has_other) {
        float most = 0.05f;
        int turn = 0;
        float worst = 0.0f;
        for (int i = 0; i < RunGraph::kPoints; ++i) {
            const float g = graph_.gap[static_cast<size_t>(i)];
            most = std::max(most, std::abs(g));
            // The stretch where the player lost the most
            const float lost = i >= 16 ? graph_.gap[static_cast<size_t>(i - 16)] - g : 0.0f;
            if (lost > worst) {
                worst = lost;
                turn = i;
            }
        }
        for (int i = 0; i < RunGraph::kPoints; ++i) {
            const float g = graph_.gap[static_cast<size_t>(i)] / most * (gap.height * 0.5f - 6.0f);
            const float h = std::max(1.0f, std::abs(g));
            Color col = g >= 0.0f ? kMine : kRival;
            col = Color{static_cast<unsigned char>(col.r * 0.78f), static_cast<unsigned char>(col.g * 0.78f), static_cast<unsigned char>(col.b * 0.78f), 255};
            DrawRectangleRec(Rectangle{x_at(point(i)), g >= 0.0f ? middle - h : middle, speed.width / RunGraph::kPoints + 1.5f, h}, col);
        }
        DrawText(TextFormat("+%.2f", most), static_cast<int>(box.x), static_cast<int>(gap.y), 13, Color{160, 176, 206, 255});
        DrawText(TextFormat("-%.2f", most), static_cast<int>(box.x), static_cast<int>(gap.y + gap.height - 14.0f), 13, Color{160, 176, 206, 255});
        if (worst > 0.02f) {
            const float from = target * point(std::max(0, turn - 16));
            DrawTextFit(TextFormat("Onde perdeste mais: %.2f s entre os %.0f e os %.0f m", worst, from, target * point(turn)), box.x, gap.y + gap.height + 9.0f, 16, box.width, Color{255, 206, 120, 255});
        } else {
            DrawTextFit("Não perdeste tempo em nenhum ponto da pista.", box.x, gap.y + gap.height + 9.0f, 16, box.width, kMine);
        }
    } else {
        DrawTextCentered("Corre contra um rival ou contra o teu fantasma para veres aqui a diferença.", gap.x + gap.width * 0.5f, middle - 9.0f, 16, gap.width - 20.0f, Color{160, 176, 206, 255});
    }
    DrawRectangleRec(Rectangle{gap.x, middle, gap.width, 1.0f}, Color{200, 210, 230, 160});

    // ---- Legend --------------------------------------------------------------------------------------------------------
    float x = speed.x;
    auto legend = [&](Color c, const char* name) {
        DrawRectangleRec(Rectangle{x, box.y + 7.0f, 16.0f, 5.0f}, c);
        DrawText(name, static_cast<int>(x + 22.0f), static_cast<int>(box.y), 16, Color{214, 226, 246, 255});
        x += 44.0f + static_cast<float>(MeasureText(name, 16));
    };
    legend(kMine, "Tu, em km/h");
    if (graph_.has_other) legend(other_col, graph_.other_is_ghost ? "Fantasma" : "Rival");
    legend(Color{255, 120, 60, 255}, "A patinar");
    DrawText("Os números são as mudanças", static_cast<int>(x), static_cast<int>(box.y), 16, Color{160, 176, 206, 255});
}

}  // namespace drag
