// The game goes from one device to another over the Wi-Fi of the house: a code on one screen, typed on the other, and
// both games side by side to choose which one stays
#include "ui_screens.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"
#include "../core/ota_updater.h"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace drag {

namespace {

#if defined(__SWITCH__)
constexpr const char* kThisDevice = "Switch";
#elif defined(__ANDROID__)
constexpr const char* kThisDevice = "Telemóvel";
#else
constexpr const char* kThisDevice = "PC";
#endif

constexpr Color kSoft{190, 204, 228, 255};

std::string WhenPlayed(int64_t at) {
    if (at <= 0) return std::string();
    const std::time_t moment = static_cast<std::time_t>(at);
    const std::tm* const local = std::localtime(&moment);
    char text[64];
    if (local == nullptr || std::strftime(text, sizeof(text), "%d/%m/%Y às %H:%M", local) == 0) return std::string();
    return std::string("Última corrida: ") + text;
}

bool HasGameToKeep(const PlayerSaveData& g) { return !g.choosing_starter && !g.garage.empty(); }

// "1234 5678", with a line for every number still to come
std::string Spaced(const std::string& digits) {
    std::string out;
    for (int i = 0; i < SaveSync::kCodeDigits; ++i) {
        if (i == SaveSync::kCodeDigits / 2) out += ' ';
        out += static_cast<size_t>(i) < digits.size() ? digits[static_cast<size_t>(i)] : '_';
    }
    return out;
}

}  // namespace

void UiScreens::OpenSync(const PlayerSaveData& save, SaveManager& save_mgr) {
    save_mgr.Save(save);
    sync_.Stop();
    sync_typing_ = false;
    sync_typed_.clear();
    sync_read_ = false;
    sync_settled_ = false;
    sync_keep_ = -1;
    sync_problem_.clear();
    show_sync_ = true;
}

void UiScreens::DrawSyncGame(const GameDatabase& db, const PlayerSaveData& game, const std::string& title, bool newest, Rectangle r, CarRenderer& car_renderer) const {
    DrawRectangleRec(r, Color{14, 18, 28, 248});
    DrawRectangleLinesEx(r, 1.6f, Color{66, 78, 106, 230});
    DrawTextFit(title, r.x + 22.0f, r.y + 16.0f, 24, r.width - 200.0f, Color{245, 205, 45, 255});
    if (newest) {
        const Rectangle tag{r.x + r.width - 164.0f, r.y + 14.0f, 146.0f, 28.0f};
        DrawRectangleRec(tag, Color{36, 150, 88, 255});
        DrawTextCentered("MAIS RECENTE", tag.x + tag.width * 0.5f, tag.y + 6.0f, 16, tag.width - 10.0f, RAYWHITE);
    }
    if (!HasGameToKeep(game)) {
        DrawTextCentered("Ainda não há jogo aqui.", r.x + r.width * 0.5f, r.y + r.height * 0.45f, 22, r.width - 40.0f, kSoft);
        return;
    }
    const OwnedCar* active = &game.garage.front();
    for (const OwnedCar& c : game.garage) {
        if (c.uid == game.active_car_uid) active = &c;
    }
    if (const CarDef* def = db.FindCar(active->car_id)) {
        CarRenderPose pose;
        pose.px_per_meter = std::min(78.0f, (r.width - 60.0f) / def->visual.length_m);
        pose.rear_bumper_screen_x = r.x + (r.width - def->visual.length_m * pose.px_per_meter) * 0.5f;
        pose.ground_screen_y = r.y + 186.0f;
        pose.headlights_on = false;
        car_renderer.DrawCar(db, *active, pose);
        DrawTextCentered(def->name, r.x + r.width * 0.5f, r.y + 200.0f, 20, r.width - 40.0f, RAYWHITE);
    }
    const std::string lines[4] = {"Dinheiro: " + FormatMoney(game.money), TextFormat("Carros: %zu   |   Vitórias: %d   |   Derrotas: %d", game.garage.size(), game.total_wins, game.total_losses), CareerProgress(db, game), WhenPlayed(game.played_at)};
    for (int i = 0; i < 4; ++i) DrawTextFit(lines[i], r.x + 22.0f, r.y + 240.0f + 29.0f * static_cast<float>(i), i == 0 ? 21 : 17, r.width - 44.0f, i == 0 ? Color{96, 240, 134, 255} : kSoft);
}

void UiScreens::DrawSync(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh) {
    const bool pad = in.using_gamepad;
    const float mid = static_cast<float>(sw) * 0.5f;
    sync_.Update();
    const SaveSync::Phase phase = sync_.Now();

    // What the news from the other side change here
    if (phase == SaveSync::Phase::CHOOSING && !sync_read_) {
        sync_read_ = true;
        if (!save_mgr.ReadPack(db, sync_.OtherGame(), sync_theirs_)) {
            sync_.Stop();
            sync_problem_ = "Não consegui ler o jogo do outro aparelho.";
        } else if (!HasGameToKeep(save) && !HasGameToKeep(sync_theirs_)) {
            sync_.Stop();
            sync_problem_ = "Nenhum dos dois aparelhos tem um jogo começado.";
        }
    }
    if (phase == SaveSync::Phase::DONE && !sync_settled_) {
        sync_settled_ = true;
        sync_keep_ = -1;
        if (!sync_.KeptMine() && !save_mgr.Replace(db, sync_.OtherGame(), save)) sync_problem_ = "Não consegui gravar o jogo que chegou. O teu ficou como estava.";
        else audio.TriggerBackfire(0.5f);
        ghosts_slot_ = -1;
        draft_car_uid_ = -1;
        career_rival_idx_ = -1;
        career_tier_idx_ = 0;
    }

    DrawRectangle(0, 0, sw, sh, Color{6, 9, 15, 170});
    DrawRectangle(0, 0, sw, 54, Color{10, 13, 20, 245});
    DrawRectangle(0, 54, sw, 2, tile::kRed);
    DrawRibbon("PASSAR O JOGO", 14.0f, 10.0f, 34.0f);
    DrawTextFit("Entre a Switch, o telemóvel e o PC, pela rede de casa", 330.0f, 19.0f, 17, static_cast<float>(sw) - 360.0f, kSoft);

    const auto leave = [&]() {
        sync_.Stop();
        show_sync_ = false;
        audio.TriggerUiClick();
    };
    const auto again = [&]() {
        OpenSync(save, save_mgr);
        audio.TriggerUiClick();
    };
    const Rectangle back_place{mid - 170.0f, static_cast<float>(sh) - 82.0f, 340.0f, 54.0f};
    const char* const back_text = pad ? "[B] Voltar" : "Voltar";

    const std::string problem = !sync_problem_.empty() ? sync_problem_ : (phase == SaveSync::Phase::FAILED ? sync_.Problem() : std::string());
    if (!problem.empty()) {
        DrawTextCentered("NÃO DEU", mid, 210.0f, 34, 900.0f, Color{255, 120, 104, 255});
        DrawTextWrapped(problem, Rectangle{mid - 420.0f, 280.0f, 840.0f, 120.0f}, 22, RAYWHITE);
        g_pad_menu.Begin(in, 71, 0);
        const bool retry = DrawInteractiveButton(Rectangle{mid - 350.0f, 470.0f, 340.0f, 62.0f}, "Tentar outra vez", true, Color{38, 155, 85, 255});
        const bool back = DrawInteractiveButton(Rectangle{mid + 10.0f, 470.0f, 340.0f, 62.0f}, back_text, false, Color{62, 76, 102, 255});
        g_pad_menu.End();
        if (retry) again();
        else if (back || in.cancel) leave();
        return;
    }

    if (phase == SaveSync::Phase::IDLE && !sync_typing_) {
        const std::string steps[3] = {"Abre o jogo nos dois aparelhos, na mesma rede Wi-Fi e com a mesma versão (este tem a " + std::string(OtaUpdater::kAppVersion) + ").",
                                      "Um mostra um código e no outro escreves esse código.", "Vês os dois jogos lado a lado e escolhes qual fica. O outro é guardado numa cópia."};
        for (int i = 0; i < 3; ++i) {
            DrawText(TextFormat("%d", i + 1), 172, 104 + i * 50, 32, Color{245, 205, 45, 255});
            DrawTextFit(steps[i], 214.0f, 110.0f + 50.0f * static_cast<float>(i), 20, static_cast<float>(sw) - 390.0f, RAYWHITE);
        }
        g_pad_menu.Begin(in, 72, 0);
        const bool show = DrawInteractiveButton(Rectangle{mid - 470.0f, 300.0f, 460.0f, 150.0f}, "Mostrar um código", true, Color{38, 155, 85, 255});
        const bool type = DrawInteractiveButton(Rectangle{mid + 10.0f, 300.0f, 460.0f, 150.0f}, "Escrever o código do outro", false, Color{44, 118, 226, 255});
        const bool back = DrawInteractiveButton(Rectangle{mid - 410.0f, back_place.y, back_place.width, back_place.height}, back_text, false, Color{62, 76, 102, 255});
        g_pad_menu.End();
        DrawTextCentered("Passa a gravação em que estás a jogar. Os botões do ecrã, o velocímetro e o som ficam como estão em cada aparelho.", mid, 484.0f, 17, 1000.0f, kSoft);
        if (show) {
            sync_.Host(save_mgr.Pack(save_mgr.Slot()), OtaUpdater::kAppVersion, kThisDevice);
            audio.TriggerUiClick();
        } else if (type) {
            sync_typing_ = true;
            audio.TriggerUiClick();
        } else if (back || in.cancel) {
            leave();
        }
        return;
    }

    if (phase == SaveSync::Phase::IDLE) {
        // Numbers on the screen, for the finger and the gamepad, or from a keyboard
        for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) {
            if (c >= '0' && c <= '9' && sync_typed_.size() < static_cast<size_t>(SaveSync::kCodeDigits)) sync_typed_ += static_cast<char>(c);
        }
        DrawTextCentered("Escreve o código que está no outro aparelho", mid, 86.0f, 22, 900.0f, RAYWHITE);
        DrawTextCentered(Spaced(sync_typed_), mid, 128.0f, 54, 700.0f, Color{245, 205, 45, 255});
        const bool full = sync_typed_.size() == static_cast<size_t>(SaveSync::kCodeDigits);
        const float w = 150.0f, h = 76.0f;
        g_pad_menu.Begin(in, 73, 0);
        int typed = -1;
        for (int d = 1; d <= 9; ++d) {
            if (DrawInteractiveButton(Rectangle{mid - w * 1.5f + static_cast<float>((d - 1) % 3) * w, 214.0f + static_cast<float>((d - 1) / 3) * h, w - 8.0f, h - 8.0f}, TextFormat("%d", d), false)) typed = d;
        }
        const bool erase = DrawInteractiveButton(Rectangle{mid - w * 1.5f, 214.0f + 3.0f * h, w - 8.0f, h - 8.0f}, "Apagar", false, Color{176, 46, 50, 255});
        if (DrawInteractiveButton(Rectangle{mid - w * 0.5f, 214.0f + 3.0f * h, w - 8.0f, h - 8.0f}, "0", false)) typed = 0;
        const bool go = DrawInteractiveButton(Rectangle{mid + w * 0.5f, 214.0f + 3.0f * h, w - 8.0f, h - 8.0f}, "Ligar", full, full ? Color{38, 155, 85, 255} : Color{60, 64, 74, 255});
        const bool back = DrawInteractiveButton(back_place, back_text, false, Color{62, 76, 102, 255});
        g_pad_menu.End();
        if (typed >= 0 && !full) {
            sync_typed_ += static_cast<char>('0' + typed);
            if (sync_typed_.size() == static_cast<size_t>(SaveSync::kCodeDigits)) g_pad_menu.SetFocus(11);  // straight to the button that connects
            audio.TriggerUiClick();
        } else if ((erase || IsKeyPressed(KEY_BACKSPACE)) && !sync_typed_.empty()) {
            sync_typed_.pop_back();
            audio.TriggerUiClick();
        } else if (go && full) {
            sync_.Join(sync_typed_, save_mgr.Pack(save_mgr.Slot()), OtaUpdater::kAppVersion, kThisDevice);
            audio.TriggerUiClick();
        } else if (back || (in.cancel && !IsKeyPressed(KEY_BACKSPACE))) {
            again();
        }
        return;
    }

    if (phase == SaveSync::Phase::WAITING || phase == SaveSync::Phase::CONNECTING || phase == SaveSync::Phase::TRADING) {
        const std::string dots(static_cast<size_t>(1 + static_cast<int>(GetTime() * 2.0) % 3), '.');
        if (phase == SaveSync::Phase::WAITING) {
            DrawTextCentered("O teu código", mid, 150.0f, 24, 600.0f, kSoft);
            const Rectangle box{mid - 330.0f, 192.0f, 660.0f, 134.0f};
            DrawRectangleRec(box, Color{14, 18, 28, 250});
            DrawRectangleLinesEx(box, 2.4f, Color{245, 205, 45, 255});
            DrawTextCentered(Spaced(sync_.Code()), mid, box.y + 26.0f, 82, 620.0f, RAYWHITE);
            DrawTextCentered("No outro aparelho: Opções (ou Jogos guardados, se ainda não tiver jogo), Passar o jogo, Escrever o código do outro", mid, 356.0f, 21, 1000.0f, RAYWHITE);
            DrawTextCentered("À espera" + dots, mid, 410.0f, 22, 400.0f, Color{120, 226, 236, 255});
#ifdef _WIN32
            DrawTextCentered("Se o Windows perguntar, deixa o jogo usar a rede privada.", mid, 452.0f, 17, 900.0f, kSoft);
#endif
        } else {
            DrawTextCentered(phase == SaveSync::Phase::CONNECTING ? "A procurar o outro aparelho" + dots : "A trocar os jogos com: " + sync_.OtherDevice() + dots, mid, 300.0f, 26, 900.0f, Color{120, 226, 236, 255});
        }
        g_pad_menu.Begin(in, 74, 0);
        const bool stop = DrawInteractiveButton(back_place, pad ? "[B] Cancelar" : "Cancelar", false, Color{176, 46, 50, 255});
        g_pad_menu.End();
        if (stop || in.cancel) again();
        return;
    }

    if (phase == SaveSync::Phase::DONE) {
        DrawTextCentered("FEITO!", mid, 190.0f, 46, 600.0f, Color{104, 240, 140, 255});
        DrawTextCentered("Os dois aparelhos têm agora o mesmo jogo.", mid, 262.0f, 24, 900.0f, RAYWHITE);
        DrawTextCentered(sync_.KeptMine() ? "Ficou o que estava neste aparelho." : "Ficou o que veio do outro aparelho: " + sync_.OtherDevice() + ".", mid, 302.0f, 20, 900.0f, kSoft);
        DrawTextCentered(sync_.KeptMine() ? "O outro guardou uma cópia do que lá tinha." : "Se te enganaste: Opções, Jogos Guardados, Recuperar o anterior.", mid, 334.0f, 18, 900.0f, kSoft);
        g_pad_menu.Begin(in, 75, 0);
        const bool play = DrawInteractiveButton(Rectangle{mid - 210.0f, 420.0f, 420.0f, 66.0f}, "Continuar", true, Color{38, 155, 85, 255});
        g_pad_menu.End();
        if (play || in.cancel) {
            leave();
            show_saves_ = false;
            home_tab_ = 1;
            screen_ = save.choosing_starter ? AppScreen::STARTER_SELECT : (save.garage.empty() ? AppScreen::DEALERSHIP : AppScreen::GARAGE_HUB);
        }
        return;
    }

    // Both games, and which one stays
    const bool asking = sync_keep_ >= 0;
    const bool mine_newer = save.played_at > sync_theirs_.played_at, theirs_newer = sync_theirs_.played_at > save.played_at;
    const Rectangle left{70.0f, 116.0f, 560.0f, 372.0f}, right{650.0f, 116.0f, 560.0f, 372.0f};
    DrawTextCentered("Qual é que fica nos dois aparelhos?", mid, 74.0f, 24, 900.0f, RAYWHITE);
    DrawSyncGame(db, save, std::string("NESTE: ") + kThisDevice, mine_newer, left, car_renderer);
    DrawSyncGame(db, sync_theirs_, "NO OUTRO: " + sync_.OtherDevice(), theirs_newer, right, car_renderer);
    const bool can_mine = HasGameToKeep(save), can_theirs = HasGameToKeep(sync_theirs_);
    g_pointer_blocked = asking;
    if (!asking) g_pad_menu.Begin(in, 76, theirs_newer ? 1 : 0);
    const bool mine = DrawInteractiveButton(Rectangle{left.x, 500.0f, left.width, 62.0f}, "Ficar com este", mine_newer, can_mine ? Color{38, 155, 85, 255} : Color{60, 64, 74, 255}) && can_mine;
    const bool theirs = DrawInteractiveButton(Rectangle{right.x, 500.0f, right.width, 62.0f}, "Ficar com este", theirs_newer, can_theirs ? Color{38, 155, 85, 255} : Color{60, 64, 74, 255}) && can_theirs;
    // Under the first one, so that the gamepad goes straight from one game to the other
    const bool stop = DrawInteractiveButton(Rectangle{left.x + (left.width - back_place.width) * 0.5f, back_place.y, back_place.width, back_place.height}, pad ? "[B] Cancelar" : "Cancelar", false, Color{176, 46, 50, 255});
    if (!asking) g_pad_menu.End();
    DrawTextCentered("Podes escolher em qualquer um dos dois.", mid, 582.0f, 17, 700.0f, kSoft);
    g_pointer_blocked = false;
    if (!asking) {
        if (mine || theirs) {
            sync_keep_ = mine ? 1 : 0;
            audio.TriggerUiClick();
        } else if (stop || in.cancel) {
            again();
        }
        return;
    }

    DrawRectangle(0, 0, sw, sh, Color{4, 8, 14, 196});
    const Rectangle md{mid - 350.0f, 226.0f, 700.0f, 250.0f};
    DrawRectangleRec(md, Color{15, 20, 30, 252});
    DrawRectangleLinesEx(md, 2.0f, Color{245, 205, 45, 245});
    const std::string loser = sync_keep_ == 1 ? "do outro aparelho (" + sync_.OtherDevice() + ")" : std::string("deste aparelho (") + kThisDevice + ")";
    DrawTextCentered("TROCAR O JOGO?", mid, md.y + 24.0f, 28, 640.0f, RAYWHITE);
    DrawTextCentered("O jogo " + loser + " vai ser substituído.", mid, md.y + 74.0f, 20, 660.0f, Color{255, 206, 110, 255});
    DrawTextCentered("Fica lá uma cópia dele, para o caso de te enganares.", mid, md.y + 106.0f, 18, 660.0f, kSoft);
    g_pad_menu.Begin(in, 77, 1);
    const bool no = DrawInteractiveButton(Rectangle{md.x + 30.0f, md.y + 164.0f, 310.0f, 56.0f}, "Voltar atrás", false, Color{62, 76, 102, 255});
    const bool yes = DrawInteractiveButton(Rectangle{md.x + 360.0f, md.y + 164.0f, 310.0f, 56.0f}, "Sim, trocar", true, Color{38, 155, 85, 255});
    g_pad_menu.End();
    if (yes) {
        sync_.Choose(sync_keep_ == 1);
        sync_keep_ = -1;
        audio.TriggerUiClick();
    } else if (no || in.cancel) {
        sync_keep_ = -1;
        audio.TriggerUiClick();
    }
}

}  // namespace drag
