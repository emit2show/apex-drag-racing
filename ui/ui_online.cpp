// Races between friends on two devices: the name of the player, a code to meet, a lobby with both cars side by side, the
// race and its result. The connection is in core/net_race
#include "ui_screens.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"
#include "../core/haptics.h"
#include "../core/ota_updater.h"
#include "../core/video.h"
#include "../physics/auto_tune.h"
#include "../physics/car_class.h"
#include "../physics/car_news.h"

#include <algorithm>
#include <cmath>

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
constexpr Color kMine{70, 226, 128, 255};
constexpr Color kTheirs{255, 104, 92, 255};
constexpr size_t kLongestName = 12;
constexpr float kNewsSec = 1.0f / 30.0f;
constexpr float kRevealSec = 2.8f;       // the door comes down and the lamps go on
constexpr float kLookSec = 2.4f;         // to see the cars before the race

std::string Spaced(const std::string& digits) {
    std::string out;
    for (int i = 0; i < NetRace::kCodeDigits; ++i) {
        if (i == NetRace::kCodeDigits / 2) out += ' ';
        out += static_cast<size_t>(i) < digits.size() ? digits[static_cast<size_t>(i)] : '_';
    }
    return out;
}

// A name that came from outside: only what the letters of the game can write
std::string CleanName(const std::string& name) {
    std::string out;
    for (const char c : name) {
        const char up = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
        if ((up >= 'A' && up <= 'Z') || (up >= '0' && up <= '9') || (up == ' ' && !out.empty())) out += up;
        if (out.size() == kLongestName) break;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

const char* Dots() {
    static constexpr const char* kDots[3] = {".", "..", "..."};
    return kDots[static_cast<int>(GetTime() * 2.0) % 3];
}

}  // namespace

NetRace::Person UiScreens::Me(const PlayerSaveData& save) const { return NetRace::Person{save.settings.pilot, kThisDevice}; }

void UiScreens::LeaveOnline() {
    net_.Stop();
    around_.Stop();
    face_off_.Unload();
    RelayLink::WaitForAll();
}

std::string UiScreens::WhoIsAround() const {
    if (!around_.Known()) return std::string();
    const size_t open = around_.Races().size();
    std::string out = std::to_string(around_.Online()) + (around_.Online() == 1 ? " jogador online, " : " jogadores online, ") + std::to_string(around_.Racing()) + " a correr";
    if (open > 0) out += ", " + std::to_string(open) + (open == 1 ? " corrida aberta" : " corridas abertas");
    return out;
}

void UiScreens::OpenOnline(const PlayerSaveData& save) {
    net_.Stop();
    online_page_ = save.settings.pilot.empty() ? OnlinePage::NAME : OnlinePage::HOME;
    online_typed_.clear();
    online_score_ = {};
    online_series_ = {};
    online_racing_ = online_menu_ = false;
    online_away_ = false;
    FindOnlineCar(save);
    screen_ = AppScreen::ONLINE;
}

void UiScreens::FindOnlineCar(const PlayerSaveData& save) {
    online_index_ = 0;
    for (size_t i = 0; i < save.garage.size(); ++i) {
        if (save.garage[i].uid == save.active_car_uid) online_index_ = static_cast<int>(i);
    }
}

// Out of the lobby for a moment, with the line open: another car, other parts or another setup
void UiScreens::PrepareOnlineCar(MenuAction where, const PlayerSaveData& save) {
    net_.SetReady(false);
    online_away_ = true;
    online_told_ = net_.OtherReady();
    parent_ = AppScreen::GARAGE_HUB;
    header_back_clicked_ = false;
    if (where == MenuAction::MY_CARS) {
        garage_cursor_ = online_index_;
        garage_class_.clear();
        screen_ = AppScreen::MY_CARS;
    } else if (where == MenuAction::TUNING) {
        tune_tab_ = 0;
        tune_row_idx_ = 0;
        screen_ = AppScreen::TUNING_MENU;
    } else {
        OpenShop(save.garage[static_cast<size_t>(online_index_)], -1, -1, AppScreen::GARAGE_HUB);
    }
}

// ---- What the connection brings, whatever the page ---------------------------------------------------------------------

void UiScreens::UpdateOnline(const GameDatabase& db, PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles, float dt) {
    around_.Update(db.OnlineServer(), screen_ == AppScreen::ONLINE && online_page_ == OnlinePage::HOME);
    if (online_away_ && (screen_ == AppScreen::GARAGE_HUB || screen_ == AppScreen::UPGRADES_HUB || screen_ == AppScreen::ONLINE)) {
        online_away_ = false;
        screen_ = AppScreen::ONLINE;
    }
    if (net_.Now() == NetRace::Phase::IDLE) return;
    const bool alone_before = net_.Now() == NetRace::Phase::FAILED;
    const bool talking = net_.Now() == NetRace::Phase::LOBBY;
    // His first car may come together with the greeting, and it has to be seen as a new one
    const int cars_before = net_.OtherCarNumber(), races_before = net_.RaceNumber();
    net_.Update();
    const bool racing = screen_ == AppScreen::RACE_ACTIVE && online_racing_;
    if (net_.Now() == NetRace::Phase::FAILED) {
        if (racing && !alone_before) {
            race_session.RivalIsGone();
            ShowToast(net_.Problem() + (race_session.Phase() == RacePhase::FINISHED ? "" : " Podes acabar a corrida."), Color{255, 190, 90, 255});
        } else if (online_away_ && !alone_before) {
            ShowToast(net_.Problem(), Color{255, 190, 90, 255});
        }
        return;
    }
    if (net_.Now() != NetRace::Phase::LOBBY) return;
    if (online_my_react_sec_ > 0.0f) online_my_react_sec_ = std::max(0.0f, online_my_react_sec_ - dt);
    if (online_other_react_sec_ > 0.0f) online_other_react_sec_ = std::max(0.0f, online_other_react_sec_ - dt);
    if (int r = -1; net_.HearReaction(r)) {
        online_other_react_ = r;
        online_other_react_sec_ = 3.2f;
    }
    if (!talking) {
        // Somebody has just arrived
        online_score_ = {};
        online_series_ = {};
        online_seen_car_ = cars_before;
        online_seen_race_ = races_before;
        online_theirs_ok_ = false;
        online_known_ = -1;
        online_respected_car_ = -1;
        online_my_react_sec_ = online_other_react_sec_ = 0.0f;
        online_both_ = 0.0f;
        online_name_ = CleanName(net_.Other().name);
        if (online_name_.empty()) online_name_ = "AMIGO";
        if (net_.Hosting()) net_.ShowRules({versus_distance_, versus_day_});
    }
    if (net_.OtherCarNumber() != online_seen_car_) {
        online_seen_car_ = net_.OtherCarNumber();
        online_theirs_ok_ = SaveManager::ReadCarText(db, net_.OtherCar(), online_theirs_);
    }
    if (online_away_ && net_.OtherReady() && !online_told_) ShowToast(online_name_ + " está pronto. Volta atrás quando acabares.", Color{104, 240, 140, 255});
    online_told_ = net_.OtherReady();
    if (!save.garage.empty()) {
        if (!racing) FindOnlineCar(save);
        if (!racing) net_.ShowCar(SaveManager::CarText(save.garage[static_cast<size_t>(online_index_)]));
    }
    // Both ready: a moment to see it, and off they go
    online_both_ = net_.Ready() && net_.OtherReady() ? online_both_ + dt : 0.0f;
    const float wait = online_known_ == online_seen_car_ ? 1.2f : kRevealSec + kLookSec;
    if (net_.Hosting() && online_both_ > wait && online_theirs_ok_) net_.Start();
    if (net_.RaceNumber() != online_seen_race_) {
        online_seen_race_ = net_.RaceNumber();
        if (online_theirs_ok_ && !save.garage.empty()) StartOnlineRace(db, save, race_session, particles);
        else net_.LeaveRace();
        return;
    }
    if (!racing) return;

    // After a false start the race begins again on both sides, or whoever made it gave it up
    if (net_.HearRetry() && race_session.Phase() != RacePhase::FINISHED) BackToTheLine(save, race_session, particles);
    if (net_.OtherIsOut() && race_session.Phase() != RacePhase::FINISHED) race_session.Disqualify(false, true);
    std::string news;
    if (net_.HearWhere(news)) {
        VehicleSimState theirs;
        float clock = 0.0f;
        if (ReadCar(news, theirs, clock)) race_session.HearRival(theirs, clock);
    }
    if (net_.OtherLeftRace() && !online_counted_ && race_session.Phase() != RacePhase::FINISHED) race_session.RivalIsGone();
    if (race_session.Player().staged && !race_session.Restaging()) net_.SayStaged();
    float seconds = 0.0f;
    if (race_session.Phase() < RacePhase::TREE_COUNTDOWN && net_.TreeIn(seconds)) race_session.CallTree(seconds);
    online_say_in_ -= dt;
    if (online_say_in_ <= 0.0f) {
        online_say_in_ = std::max(online_say_in_ + kNewsSec, 0.0f);
        net_.SayWhere(PackCar(race_session.Player(), race_session.SinceGreen()));
    }
}

// ---- Meeting -----------------------------------------------------------------------------------------------------------

void UiScreens::HandleOnline(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer, int sw, int sh) {
    const NetRace::Phase phase = net_.Now();
    if (!PageHeader(db, save, phase == NetRace::Phase::LOBBY ? "LOBBY" : "CORRIDA ONLINE", in, audio, track_renderer, sw, sh)) {
        // One step back at a time
        if (screen_ != AppScreen::GARAGE_HUB) return;
        const bool home = phase == NetRace::Phase::IDLE && (online_page_ == OnlinePage::HOME || save.settings.pilot.empty());
        net_.Stop();
        if (home) return;
        online_page_ = OnlinePage::HOME;
        screen_ = AppScreen::ONLINE;
        return;
    }
    const float mid = static_cast<float>(sw) * 0.5f;
    if (phase == NetRace::Phase::LOBBY) {
        if (net_.HearRespect()) {
            ++save.online_respect;
            save_mgr.Save(save);
            audio.TriggerBackfire(0.6f);
            ShowToast(online_name_ + " deu * RESPEITO DE GARAGEM ao teu carro!", look::kGold);
        }
        return DrawOnlineLobby(db, save, in, audio, car_renderer, sw, sh);
    }

    if (phase == NetRace::Phase::FAILED) {
        const Rectangle box{mid - 420.0f, 230.0f, 840.0f, 180.0f};
        look::Box(box, Color{14, 18, 28, 250}, Color{255, 120, 104, 255}, 1.8f);
        DrawRibbon("CORRIDA ONLINE", box.x + 14.0f, box.y + 14.0f, 32.0f, Color{255, 120, 104, 255});
        DrawTextWrapped(net_.Problem(), Rectangle{box.x + 24.0f, box.y + 66.0f, box.width - 48.0f, 100.0f}, 22, RAYWHITE);
        g_pad_menu.Begin(in, 90, 0);
        const bool again = DrawInteractiveButton(Rectangle{mid - 210.0f, 450.0f, 420.0f, 64.0f}, "Continuar", true, Color{38, 155, 85, 255});
        g_pad_menu.End();
        if (again) {
            net_.Stop();
            online_page_ = OnlinePage::HOME;
            audio.TriggerUiClick();
        }
        return;
    }
    if (phase == NetRace::Phase::WAITING) {
        DrawTextCentered(net_.Announced() && net_.ServerReady() ? "A tua corrida está na lista. Também podes mandar o código:" : "Manda este código ao teu amigo", mid, 118.0f, 26, 800.0f, RAYWHITE);
        const Rectangle box{mid - 330.0f, 166.0f, 660.0f, 134.0f};
        look::Box(box, Color{14, 18, 28, 250}, tile::kAmber, 2.4f);
        DrawTextCentered(Spaced(net_.Code()), mid, box.y + 26.0f, 82, 620.0f, RAYWHITE);
        DrawTextCentered("No jogo dele: Let's Race, Online, Entrar com um código", mid, 326.0f, 21, 1000.0f, RAYWHITE);
        DrawTextCentered(std::string("À espera") + Dots(), mid, 372.0f, 24, 400.0f, Color{120, 226, 236, 255});
        const bool far = net_.ServerReady();
        DrawTextCentered(far ? "Pode entrar de qualquer lado, desde que tenha internet." : "A ligar ao servidor. Para já, só entra quem estiver no mesmo Wi-Fi.", mid, 416.0f, 18, 900.0f, far ? Color{104, 240, 140, 255} : Color{255, 206, 110, 255});
#ifdef _WIN32
        DrawTextCentered("Se o Windows perguntar, deixa o jogo usar a rede privada.", mid, 446.0f, 17, 900.0f, kSoft);
#endif
    } else if (phase == NetRace::Phase::CONNECTING) {
        DrawTextCentered(std::string("À procura do teu amigo") + Dots(), mid, 300.0f, 28, 900.0f, Color{120, 226, 236, 255});
    }
    if (phase == NetRace::Phase::WAITING || phase == NetRace::Phase::CONNECTING) {
        g_pad_menu.Begin(in, 91, 0);
        const bool stop = DrawInteractiveButton(Rectangle{mid - 170.0f, 500.0f, 340.0f, 58.0f}, in.using_gamepad ? "[B] Cancelar" : "Cancelar", false, Color{176, 46, 50, 255});
        g_pad_menu.End();
        if (stop) {
            net_.Stop();
            online_page_ = OnlinePage::HOME;
            audio.TriggerUiClick();
        }
        return;
    }
    if (online_page_ == OnlinePage::NAME) return DrawOnlineName(save, save_mgr, in, audio, sw);
    if (online_page_ == OnlinePage::CODE) return DrawOnlineCode(db, save, in, audio, sw);

    const std::string who = WhoIsAround();
    DrawTextFit(who.empty() ? std::string("A ligar ao servidor") + Dots() : who, 40.0f, 80.0f, 24, 540.0f, who.empty() ? Color{255, 206, 110, 255} : Color{104, 240, 140, 255});
    g_pad_menu.Begin(in, 92, 0);
    const bool host = DrawInteractiveButton(Rectangle{40.0f, 124.0f, 540.0f, 84.0f}, "CRIAR CORRIDA ABERTA", true, Color{38, 155, 85, 255});
    DrawText("Aparece na lista e qualquer jogador pode entrar.", 46, 212, 17, kSoft);
    const bool closed = DrawInteractiveButton(Rectangle{40.0f, 246.0f, 540.0f, 84.0f}, "CRIAR CORRIDA PRIVADA", false, Color{214, 120, 20, 255});
    DrawText("Só entra quem tiver o código que te vou dar.", 46, 334, 17, kSoft);
    const bool join = DrawInteractiveButton(Rectangle{40.0f, 368.0f, 540.0f, 84.0f}, "ENTRAR COM UM CÓDIGO", false, Color{44, 118, 226, 255});
    DrawText("O teu amigo cria a corrida e diz-te os oito números.", 46, 456, 17, kSoft);
    const bool rename = DrawInteractiveButton(Rectangle{40.0f, 490.0f, 540.0f, 62.0f}, ("O teu nome: " + save.settings.pilot + "   (mudar)").c_str(), false, tile::kSteel);
    DrawOpenRaces(db, save, in, audio, Rectangle{610.0f, 76.0f, 630.0f, 476.0f});
    g_pad_menu.End();
    if (net_.Now() != NetRace::Phase::IDLE) return;
    DrawTextCentered("Os dois têm de ter a mesma versão do jogo (esta é a " + std::string(OtaUpdater::kAppVersion) + "). Não se ganha nem se perde dinheiro.", mid, 580.0f, 18, 1100.0f, kSoft);
    if (host || closed) {
        NetRace::Card card;
        if (!save.garage.empty()) {
            FindOnlineCar(save);
            const OwnedCar& mine = save.garage[static_cast<size_t>(online_index_)];
            const CarDef* const def = db.FindCar(mine.car_id);
            const int index = IndexOf(db, mine);
            // Which car it is stays a secret until both are ready
            const ComputedCarStats stats = db.ComputeCarStats(mine);
            card = {TextFormat("%.0f CV, %s", stats.peak_hp, def != nullptr ? mine.Drive(*def).c_str() : ""), std::string(ClassName(ClassOf(index))) + " " + std::to_string(index)};
        }
        net_.Host(db.OnlineServer(), OtaUpdater::kAppVersion, Me(save), host ? &card : nullptr);
        audio.TriggerUiClick();
    } else if (join) {
        online_page_ = OnlinePage::CODE;
        online_typed_.clear();
        audio.TriggerUiClick();
    } else if (rename) {
        online_page_ = OnlinePage::NAME;
        online_typed_ = save.settings.pilot;
        audio.TriggerUiClick();
    }
}

// The races that anybody may enter, one row each
void UiScreens::DrawOpenRaces(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, const Rectangle& box) {
    constexpr int kRows = 6;
    const std::vector<RaceList::Race>& races = around_.Races();
    const int count = static_cast<int>(races.size());
    const int pages = std::max(1, (count + kRows - 1) / kRows);
    around_page_ %= pages;
    look::Box(box, Color{14, 18, 28, 246}, Color{70, 84, 112, 255}, 1.6f);
    DrawRibbon("CORRIDAS ABERTAS", box.x + 12.0f, box.y + 12.0f, 32.0f, tile::kAmber);
    const std::string again = around_.Asking() ? "A procurar" + std::string(Dots()) : std::string(in.using_gamepad ? "[X] " : "") + "Atualizar";
    if (DrawInteractiveButton(Rectangle{box.x + box.width - 172.0f, box.y + 8.0f, 160.0f, 42.0f}, again.c_str(), false, Color{44, 118, 226, 255}) || in.x_pressed) {
        around_.Refresh();
        audio.TriggerUiClick();
    }
    if (count == 0) {
        DrawTextCentered(around_.Known() ? "Ninguém está à espera de adversário." : "A lista aparece quando houver ligação ao servidor.", box.x + box.width * 0.5f, box.y + 200.0f, 20, box.width - 60.0f, RAYWHITE);
        if (around_.Known()) DrawTextCentered("Cria tu uma corrida aberta: fica aqui para os outros a verem.", box.x + box.width * 0.5f, box.y + 234.0f, 17, box.width - 60.0f, kSoft);
        return;
    }
    if (pages > 1 && DrawInteractiveButton(Rectangle{box.x + box.width - 328.0f, box.y + 8.0f, 148.0f, 42.0f}, TextFormat("Mais  (%d de %d)", around_page_ + 1, pages), false, tile::kSteel)) {
        ++around_page_;
        audio.TriggerUiClick();
        return;
    }
    const RaceList::Race* chosen = nullptr;
    for (int i = 0; i < kRows && around_page_ * kRows + i < count; ++i) {
        const RaceList::Race& race = races[static_cast<size_t>(around_page_ * kRows + i)];
        const Rectangle r{box.x + 12.0f, box.y + 58.0f + 69.0f * static_cast<float>(i), box.width - 24.0f, 63.0f};
        const bool same = race.version == OtaUpdater::kAppVersion;
        if (DrawInteractiveButton(r, "", false, same ? Color{34, 58, 92, 255} : Color{40, 44, 54, 255}) && same) chosen = &race;
        const Color ink = same ? RAYWHITE : Color{150, 156, 170, 255};
        std::string name = CleanName(race.name);
        if (name.empty()) name = "SEM NOME";
        DrawTextFit(name, r.x + 16.0f, r.y + 8.0f, 23, 230.0f, ink);
        DrawTextFit(race.device, r.x + 16.0f, r.y + 37.0f, 16, 230.0f, kSoft);
        DrawTextFit(race.car, r.x + 256.0f, r.y + 9.0f, 20, r.width - 272.0f, ink);
        DrawTextFit(same ? "Classe " + race.grade : "Tem outra versão do jogo: " + race.version, r.x + 256.0f, r.y + 37.0f, 16, r.width - 272.0f, same ? tile::kAmber : Color{255, 150, 120, 255});
    }
    if (chosen == nullptr) return;
    net_.Join(chosen->code, db.OnlineServer(), OtaUpdater::kAppVersion, Me(save));
    audio.TriggerUiClick();
}

void UiScreens::DrawOnlineName(PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, int sw) {
    const float mid = static_cast<float>(sw) * 0.5f;
    for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) {
        if (c < 128) online_typed_ = CleanName(online_typed_ + static_cast<char>(c)) + (c == ' ' && !online_typed_.empty() && online_typed_.size() < kLongestName ? " " : "");
    }
    DrawTextCentered("Como te chamas na pista?", mid, 78.0f, 24, 900.0f, RAYWHITE);
    const bool blink = std::fmod(GetTime(), 1.0) < 0.55 && online_typed_.size() < kLongestName;
    DrawTextCentered(online_typed_ + (blink ? "_" : " "), mid, 116.0f, 52, 800.0f, tile::kAmber);

    static constexpr const char* kKeys = "1234567890QWERTYUIOPASDFGHJKL ZXCVBNM";
    const float w = 96.0f, h = 74.0f, x0 = mid - w * 5.0f, y0 = 196.0f;
    g_pad_menu.Begin(in, 93, 10);
    char typed = 0;
    for (int i = 0; kKeys[i] != 0; ++i) {
        const char label[2] = {kKeys[i], 0};
        const Rectangle r{x0 + w * static_cast<float>(i % 10), y0 + h * static_cast<float>(i / 10), w - 6.0f, h - 6.0f};
        if (DrawInteractiveButton(r, kKeys[i] == ' ' ? "espaço" : label, false)) typed = kKeys[i];
    }
    const bool erase = DrawInteractiveButton(Rectangle{x0 + w * 7.0f, y0 + h * 3.0f, w * 3.0f - 6.0f, h - 6.0f}, "Apagar", false, Color{176, 46, 50, 255});
    const std::string name = CleanName(online_typed_);
    const bool good = name.size() >= 2;
    const bool done = DrawInteractiveButton(Rectangle{mid - 210.0f, y0 + h * 4.0f + 16.0f, 420.0f, 62.0f}, in.using_gamepad ? "[+] Guardar" : "Guardar", good, good ? Color{38, 155, 85, 255} : Color{60, 64, 74, 255}) || in.plus_pressed || EnterPressed();
    g_pad_menu.End();
    if (typed != 0 && online_typed_.size() < kLongestName && (typed != ' ' || !online_typed_.empty())) {
        online_typed_ += typed;
        audio.TriggerUiClick();
    } else if ((erase || IsKeyPressed(KEY_BACKSPACE)) && !online_typed_.empty()) {
        online_typed_.pop_back();
        audio.TriggerUiClick();
    } else if (done && good) {
        save.settings.pilot = name;
        save_mgr.Save(save);
        online_page_ = OnlinePage::HOME;
        audio.TriggerUiClick();
    }
}

void UiScreens::DrawOnlineCode(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, int sw) {
    const float mid = static_cast<float>(sw) * 0.5f;
    for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) {
        if (c >= '0' && c <= '9' && online_typed_.size() < static_cast<size_t>(NetRace::kCodeDigits)) online_typed_ += static_cast<char>(c);
    }
    DrawTextCentered("Escreve o código que o teu amigo te deu", mid, 86.0f, 22, 900.0f, RAYWHITE);
    DrawTextCentered(Spaced(online_typed_), mid, 128.0f, 54, 700.0f, tile::kAmber);
    const bool full = online_typed_.size() == static_cast<size_t>(NetRace::kCodeDigits);
    const float w = 150.0f, h = 76.0f;
    g_pad_menu.Begin(in, 94, 0);
    int typed = -1;
    for (int d = 1; d <= 9; ++d) {
        if (DrawInteractiveButton(Rectangle{mid - w * 1.5f + static_cast<float>((d - 1) % 3) * w, 214.0f + static_cast<float>((d - 1) / 3) * h, w - 8.0f, h - 8.0f}, TextFormat("%d", d), false)) typed = d;
    }
    const bool erase = DrawInteractiveButton(Rectangle{mid - w * 1.5f, 214.0f + 3.0f * h, w - 8.0f, h - 8.0f}, "Apagar", false, Color{176, 46, 50, 255});
    if (DrawInteractiveButton(Rectangle{mid - w * 0.5f, 214.0f + 3.0f * h, w - 8.0f, h - 8.0f}, "0", false)) typed = 0;
    const bool go = DrawInteractiveButton(Rectangle{mid + w * 0.5f, 214.0f + 3.0f * h, w - 8.0f, h - 8.0f}, "Entrar", full, full ? Color{38, 155, 85, 255} : Color{60, 64, 74, 255}) || EnterPressed();
    g_pad_menu.End();
    if (typed >= 0 && !full) {
        online_typed_ += static_cast<char>('0' + typed);
        if (online_typed_.size() == static_cast<size_t>(NetRace::kCodeDigits)) g_pad_menu.SetFocus(11);  // straight to the button that enters
        audio.TriggerUiClick();
    } else if ((erase || IsKeyPressed(KEY_BACKSPACE)) && !online_typed_.empty()) {
        online_typed_.pop_back();
        audio.TriggerUiClick();
    } else if (go && full) {
        net_.Join(online_typed_, db.OnlineServer(), OtaUpdater::kAppVersion, Me(save));
        audio.TriggerUiClick();
    }
}

// ---- The lobby ---------------------------------------------------------------------------------------------------------

void UiScreens::DrawOnlineLobby(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, int sw, int sh) {
    const float mid = static_cast<float>(sw) * 0.5f;
    if (save.garage.empty()) {
        DrawTextCentered("Ainda não tens nenhum carro.", mid, static_cast<float>(sh) * 0.45f, 26, 800.0f, RAYWHITE);
        return;
    }
    const OwnedCar& mine = save.garage[static_cast<size_t>(online_index_)];
    const NetRace::Rules& chosen = net_.Chosen();
    const RaceConditions day = db.RollConditions(chosen.day);

    // How long each one should take: worked out again when anything changes and stands still for a moment
    const std::string about = "online " + std::to_string(online_seen_car_) + " " + std::to_string(chosen.distance);
    const float stamp = CarStamp(mine, db.ComputeCarStats(mine)) + (save.traction_help ? 0.5f : 0.0f);
    if (forecast_.rival_id != about || forecast_.day != chosen.day || forecast_.stamp != stamp) {
        forecast_ = Forecast{};
        forecast_.rival_id = about;
        forecast_.day = chosen.day;
        forecast_.stamp = stamp;
        forecast_.wait = 0.30f;
    } else if (forecast_.wait > 0.0f && online_theirs_ok_) {
        forecast_.wait -= GetFrameTime();
        if (forecast_.wait <= 0.0f) {
            const float meters = kDistances[chosen.distance].meters;
            forecast_.mine = SimulateRun(db, mine, day, meters, save.traction_help).et_sec;
            forecast_.theirs = SimulateRun(db, online_theirs_, day, meters, false).et_sec;
            if (forecast_.theirs <= 0.0f) forecast_.theirs = 999.0f;
        }
    }

    // ---- Both cars nose to nose, only shapes against the light until both are ready ----
    const bool known = online_known_ == online_seen_car_;
    const bool leaving = net_.Ready() && net_.OtherReady() && online_theirs_ok_;
    if (leaving && !known) {
        DrawOnlineReveal(db, save, mine, car_renderer, sw, sh);
        return;
    }
    const Rectangle view{20.0f, 62.0f, 1240.0f, 268.0f};
    face_off_.Draw(db, car_renderer, mine, online_theirs_ok_ ? &online_theirs_ : nullptr, view, known ? 1.0f : 0.0f, static_cast<float>(GetTime()));
    DrawRectangle(static_cast<int>(view.x), static_cast<int>(view.y), static_cast<int>(view.width), 80, Color{8, 11, 18, 226});
    DrawRectangleGradientV(static_cast<int>(view.x), static_cast<int>(view.y) + 80, static_cast<int>(view.width), 16, Color{8, 11, 18, 226}, Color{8, 11, 18, 0});
    look::Box(view, BLANK, look::kEdge, 1.6f);
    const std::string names[2] = {save.settings.pilot, online_name_};
    const std::string devices[2] = {kThisDevice, net_.Other().device};
    const bool ready[2] = {net_.Ready(), net_.OtherReady()};
    const Color inks[2] = {kMine, kTheirs};
    for (size_t i = 0; i < 2; ++i) {
        const float x = view.x + (i == 0 ? 0.0f : view.width * 0.5f);
        DrawRibbon(names[i], x + 14.0f, view.y + 10.0f, 32.0f, inks[i]);
        const Rectangle tag{x + view.width * 0.5f - (i == 0 ? 264.0f : 158.0f), view.y + 10.0f, 144.0f, 32.0f};   // clear of the score in the middle
        DrawRectangleRec(tag, ready[i] ? Color{36, 150, 88, 255} : Color{44, 50, 66, 235});
        DrawTextCentered(ready[i] ? "PRONTO" : "a escolher", tag.x + tag.width * 0.5f, tag.y + 7.0f, 18, tag.width - 8.0f, RAYWHITE);
        DrawTextCentered(devices[i], tag.x - 70.0f, tag.y + 9.0f, 16, 120.0f, kSoft);
        if (i == 1 && !online_theirs_ok_) {
            DrawTextCentered(std::string("À espera do carro") + Dots(), x + view.width * 0.25f, view.y + 120.0f, 22, 500.0f, RAYWHITE);
            continue;
        }
        const OwnedCar& car = i == 0 ? mine : online_theirs_;
        const CarDef* const def = db.FindCar(car.car_id);
        DrawClassBadge(IndexOf(db, car), x + 16.0f, view.y + 50.0f, 26.0f);
        DrawTextFit(i == 1 && !known ? std::string("???  Adivinha pela silhueta") : def != nullptr ? def->name : std::string(), x + 92.0f, view.y + 54.0f, 19, 360.0f, i == 1 && !known ? look::kGold : RAYWHITE);
        // Garage Respect star button on opponent's revealed car
        if (i == 1 && known && online_theirs_ok_) {
            const bool given = online_respected_car_ == online_seen_car_;
            const Rectangle resp_btn{x + view.width * 0.5f - 158.0f, view.y + 48.0f, 144.0f, 28.0f};
            const bool hov = CheckCollisionPointRec(GetMousePosition(), resp_btn);
            look::Box(resp_btn, given ? Color{56, 44, 16, 236} : (hov ? Color{40, 48, 68, 236} : Color{16, 20, 32, 220}),
                      given ? look::kGold : look::kEdge, 1.3f, 6.0f);
            DrawTextCentered(given ? "* RESPEITO!" : in.using_gamepad ? "[ZL] * Respeito" : "* Respeito", resp_btn.x + resp_btn.width * 0.5f, resp_btn.y + 6.0f, 14, resp_btn.width - 8.0f,
                             given ? look::kGold : look::kSoft);
            if (!given && ((hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || (in.using_gamepad && in.subtab_prev))) {
                online_respected_car_ = online_seen_car_;
                net_.SendRespect();
                audio.TriggerUiClick();
                ShowToast("Enviaste * Respeito de Garagem a " + online_name_ + "!", look::kGold);
            }
        }
    }

    // ---- Best of three, in the middle: the next race after a finished series starts another one ----
    {
        const bool done = online_series_[0] >= 2 || online_series_[1] >= 2;
        const Rectangle box{mid - 110.0f, view.y + 8.0f, 220.0f, 34.0f};
        look::Box(box, Color{10, 14, 24, 236}, done ? look::kGold : look::kEdge, 1.3f, 7.0f);
        DrawTextCentered(!done ? "MELHOR DE 3" : online_series_[0] >= 2 ? "SÉRIE GANHA!" : "SÉRIE PERDIDA", mid, box.y + 4.0f, 11, 180.0f, done ? look::kGold : look::kSoft);
        for (int p = 0; p < 2; ++p) {
            DrawCircleV(Vector2{mid - 26.0f - static_cast<float>(p) * 16.0f, box.y + 23.0f}, 5.0f, p < online_series_[0] ? kMine : Color{54, 62, 82, 255});
            DrawCircleV(Vector2{mid + 26.0f + static_cast<float>(p) * 16.0f, box.y + 23.0f}, 5.0f, p < online_series_[1] ? kTheirs : Color{54, 62, 82, 255});
        }
        DrawTextCentered(TextFormat("%d-%d", online_series_[0], online_series_[1]), mid, box.y + 16.0f, 14, 48.0f, look::kGold);
    }

    // ---- Online 2.0: Quick Reaction speech bubbles over the cars ----
    static constexpr const char* kReacts[6] = {"BOA BUILD!", "VAMOS!", "QUE ARRANQUE!", "REV MATCH!", "MAIS UMA!", "RESPEITO!"};
    auto draw_bubble = [&](float cx, float cy, int idx, float sec, Color col) {
        if (sec <= 0.0f || idx < 0 || idx >= 6) return;
        const float a = std::clamp(sec / 0.45f, 0.0f, 1.0f);
        const char* txt = kReacts[idx];
        const float bw = static_cast<float>(MeasureText(txt, 16)) + 28.0f;
        const Rectangle b{cx - bw * 0.5f, cy, bw, 30.0f};
        look::Box(b, look::Faint(Color{12, 16, 26, 240}, a), look::Faint(col, a), 1.6f, 8.0f);
        DrawTextCentered(txt, cx, cy + 7.0f, 16, bw - 12.0f, look::Faint(col, a));
    };
    draw_bubble(view.x + view.width * 0.25f, view.y + 92.0f, online_my_react_, online_my_react_sec_, kMine);
    draw_bubble(view.x + view.width * 0.75f, view.y + 92.0f, online_other_react_, online_other_react_sec_, look::kGold);

    // Quick Reactions compact pill bar along the bottom edge of the car view (mouse/touch or keys 1-6)
    {
        const float pill_w = 136.0f;
        const float start_x = mid - (pill_w * 6.0f + 5.0f * 6.0f) * 0.5f;
        const float py = view.y + view.height - 32.0f;
        // With the controller, L and R choose one and ZR says it
        const bool pad_talk = in.using_gamepad;
        if (in.tab_next || in.tab_prev) {
            online_react_cursor_ = (online_react_cursor_ + (in.tab_next ? 1 : 5)) % 6;
            audio.TriggerUiClick();
        }
        if (pad_talk) {
            const char* const keys = "[L] [R] escolher   [ZR] dizer";
            look::Box(Rectangle{mid - look::TextWidth(keys, 14) * 0.5f - 12.0f, py - 28.0f, look::TextWidth(keys, 14) + 24.0f, 25.0f}, Color{8, 11, 18, 226}, BLANK, 0.0f, 6.0f);
            look::Text(keys, mid - look::TextWidth(keys, 14) * 0.5f, py - 22.0f, 14, Color{222, 230, 246, 255});
        }
        for (int r = 0; r < 6; ++r) {
            const Rectangle pr{start_x + static_cast<float>(r) * (pill_w + 6.0f), py, pill_w, 24.0f};
            const bool over = CheckCollisionPointRec(GetMousePosition(), pr);
            const bool hov = over || (pad_talk && online_react_cursor_ == r);
            look::Box(pr, hov ? Color{44, 58, 86, 232} : Color{10, 14, 22, 196}, hov ? look::kGold : Color{72, 86, 114, 180}, 1.1f, 6.0f);
            DrawTextCentered(kReacts[r], pr.x + pr.width * 0.5f, pr.y + 5.0f, 12, pr.width - 8.0f, hov ? look::kGold : Color{210, 220, 240, 255});
            if ((over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_ONE + r) || (pad_talk && in.subtab_next && online_react_cursor_ == r)) {
                online_my_react_ = r;
                online_my_react_sec_ = 3.2f;
                net_.SendReaction(r);
                audio.TriggerBackfire(0.45f);
            }
        }
    }

    const Rectangle table{view.x, 335.0f, view.width, 198.0f};
    if (online_theirs_ok_) DrawCarsTable(db, table, day, mine, online_theirs_);
    else DrawRectangleRec(table, Color{14, 18, 26, 242});
    DrawConditions(day, Rectangle{view.x, 538.0f, view.width, 50.0f});

    // ---- The car of each one, and the race, that is chosen by whoever opened it ----
    g_pad_menu.Begin(in, 95, 0);
    MenuAction prepare = MenuAction::NONE;
    const bool pad = in.using_gamepad;
    if (DrawInteractiveButton(Rectangle{20.0f, 593.0f, 160.0f, 42.0f}, pad ? "[Y] Garagem" : "Garagem", false, Color{44, 118, 226, 255}) || in.y_pressed) prepare = MenuAction::MY_CARS;
    if (DrawInteractiveButton(Rectangle{186.0f, 593.0f, 160.0f, 42.0f}, pad ? "[X] Mecânica" : "Mecânica", false, Color{196, 44, 52, 255}) || in.x_pressed) prepare = MenuAction::MECH;
    if (DrawInteractiveButton(Rectangle{352.0f, 593.0f, 160.0f, 42.0f}, pad ? "[-] Afinação" : "Afinação", false, Color{38, 155, 85, 255}) || in.minus_pressed) prepare = MenuAction::TUNING;
    static constexpr const char* kLengths[3] = {"1/4 de milha", "1/2 milha", "1 milha"};
    if (net_.Hosting()) {
        bool changed = false;
        for (int d = 0; d < 3; ++d) {
            if (DrawInteractiveButton(Rectangle{532.0f + 144.0f * static_cast<float>(d), 593.0f, 138.0f, 42.0f}, kLengths[d], versus_distance_ == d, Color{38, 138, 235, 255}) && versus_distance_ != d) {
                versus_distance_ = d;
                changed = true;
            }
        }
        if (DrawInteractiveButton(Rectangle{970.0f, 593.0f, 290.0f, 42.0f}, "Mudar de pista", false, tile::kSteel)) {
            ++versus_day_;
            changed = true;
        }
        if (changed) {
            // It is another race: both have to agree again
            net_.ShowRules({versus_distance_, versus_day_});
            net_.SetReady(false);
            audio.TriggerUiClick();
        }
    } else {
        DrawPanel(Rectangle{532.0f, 593.0f, 728.0f, 42.0f});
        DrawTextCentered(online_name_ + " escolheu esta pista e " + kLengths[chosen.distance], 896.0f, 605.0f, 19, 700.0f, RAYWHITE);
    }
    const std::string big = net_.Ready() ? (net_.OtherReady() ? std::string("PARA A PISTA!") : "PRONTO! À espera de " + online_name_ + Dots()) : std::string(in.using_gamepad ? "[+] ESTOU PRONTO" : "ESTOU PRONTO");
    const bool press = DrawInteractiveButton(Rectangle{20.0f, 641.0f, 1240.0f, 50.0f}, big.c_str(), true, net_.Ready() ? Color{36, 150, 88, 255} : Color{214, 120, 20, 255}) || in.plus_pressed;
    g_pad_menu.End();
    DrawTextCentered(std::string(TextFormat("Vitórias: %s %d, %s %d   |   * Respeito: %d", names[0].c_str(), online_score_[0], names[1].c_str(), online_score_[1], save.online_respect)) + (net_.FarAway() ? "   |   Pela internet" : "   |   No mesmo Wi-Fi") + TextFormat(", %.0f ms", net_.PingMs()), mid, 698.0f, 15, 1200.0f, kSoft);

    if (press && online_theirs_ok_ && !(net_.Ready() && net_.OtherReady())) {
        net_.SetReady(!net_.Ready());
        audio.TriggerUiClick();
    } else if (prepare != MenuAction::NONE && !(net_.Ready() && net_.OtherReady())) {
        PrepareOnlineCar(prepare, save);
        audio.TriggerUiClick();
    }
}

// Both are ready: the page gives way to the workshop, the door comes down and the cars are seen
void UiScreens::DrawOnlineReveal(const GameDatabase& db, const PlayerSaveData& save, const OwnedCar& mine, CarRenderer& car_renderer, int sw, int sh) {
    const PageFrame whole(true);
    sw = static_cast<int>(Video::Width());
    const float t = online_both_;
    const float open = std::clamp(t / 0.55f, 0.0f, 1.0f), k = open * open * (3.0f - 2.0f * open);
    const float w = static_cast<float>(sw), h = static_cast<float>(sh);
    const auto mix = [k](float a, float b) { return a + (b - a) * k; };
    const Rectangle view{mix(w * 0.5f - 620.0f, 0.0f), mix(62.0f, 0.0f), mix(1240.0f, w), mix(268.0f, h)};
    DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{5, 7, 11, static_cast<unsigned char>(255.0f * k)});
    const float reveal = std::clamp((t - 0.45f) / (kRevealSec - 0.45f), 0.0f, 1.0f);
    face_off_.Draw(db, car_renderer, mine, &online_theirs_, view, reveal, static_cast<float>(GetTime()));
    if (reveal > 0.02f && reveal < 0.62f) Haptics::Instance().Feel(0.18f, 60.0f, 0.12f, 210.0f);   // the motor of the door
    const float shown = std::clamp((t - kRevealSec + 0.35f) / 0.4f, 0.0f, 1.0f);
    if (shown > 0.0f) {
        const OwnedCar* const cars[2] = {&mine, &online_theirs_};
        const std::string names[2] = {save.settings.pilot, online_name_};
        for (int i = 0; i < 2; ++i) {
            const CarDef* const def = db.FindCar(cars[i]->car_id);
            const float slide = (1.0f - shown) * (i == 0 ? -80.0f : 80.0f);
            const Rectangle plate{(i == 0 ? 36.0f : w * 0.5f + 24.0f) + slide, h - 132.0f, w * 0.5f - 60.0f, 96.0f};
            const Color ink = i == 0 ? kMine : kTheirs;
            look::Box(plate, look::Faint(Color{12, 16, 26, 236}, shown), look::Faint(ink, shown), 1.8f);
            DrawTextFit(names[i], plate.x + 20.0f, plate.y + 12.0f, 22, plate.width - 130.0f, look::Faint(look::Readable(ink), shown));
            DrawTextFit(def != nullptr ? def->name : std::string(), plate.x + 20.0f, plate.y + 46.0f, 30, plate.width - 40.0f, look::Faint(RAYWHITE, shown));
            if (shown > 0.9f) DrawClassBadge(IndexOf(db, *cars[i]), plate.x + plate.width - 96.0f, plate.y + 11.0f, 28.0f);
        }
        look::Chevrons(w * 0.5f - 22.0f, h - 106.0f, 44.0f, 2, look::Faint(look::kGold, shown));
    }
}

// ---- The race ----------------------------------------------------------------------------------------------------------

void UiScreens::StartOnlineRace(const GameDatabase& db, const PlayerSaveData& save, DragRaceSession& race_session, ParticleSystem& particles) {
    race_car_ = save.garage[static_cast<size_t>(online_index_)];
    active_rival_car_ = online_theirs_;
    RaceRules rules;
    rules.versus = rules.remote_rival = true;
    rules.conditions = db.RollConditions(net_.Chosen().day);
    rules.traction_help = save.traction_help;
    rules.player_chute = save.settings.chutes && ClassOf(IndexOf(db, race_car_)) >= CarClass::S2;
    // Nothing of what happens here counts for the game
    race_event_ = RaceEvent::NONE;
    test_drive_ = true;
    active_race_is_career_ = active_race_is_bracket_ = active_race_is_challenge_ = false;
    race_ghost_on_ = false;
    reward_summary_ = RaceRewardSummary{};
    race_paused_ = false;
    show_hud_picker_ = show_replay_ = versus_racing_ = false;
    online_racing_ = true;
    online_menu_ = online_counted_ = false;
    online_shown_ = online_say_in_ = 0.0f;
    online_known_ = online_seen_car_;
    ResetTrace();
    particles.Clear();
    race_session.Initialize(db, race_car_, &active_rival_car_, 0.99f, kDistances[net_.Chosen().distance].meters, rules);
    screen_ = AppScreen::RACE_ACTIVE;
}

void UiScreens::HandleOnlineRace(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, CarRenderer& car_renderer, TrackRenderer& track_renderer,
                                 ParticleSystem& particles, const HudRenderer& hud_renderer, DragRaceSession& race_session, float dt, int sw, int sh) {
    if (FoulStands(race_session)) {
        if (race_session.JumpedStart(0) && race_session.OutOfRetries(0)) {
            net_.SayOut();
            race_session.Disqualify(true, false);
        }
        // Gone in the middle of it: there is nobody to start again with
        if (!race_session.FalseStartStands()) {
            race_session.Disqualify(false, true);
            foul_called_ = false;
        }
    }
    const bool over = race_session.Phase() == RacePhase::FINISHED;
    const float mid = static_cast<float>(sw) * 0.5f;
    if (in.hud_cycle_pressed) {
        save.hud_style = static_cast<HudStyle>((static_cast<int>(save.hud_style) + 1) % kHudStyles);
        save_mgr.Save(save);
        ShowToast(std::string("Velocímetro: ") + GaugeName(save.hud_style));
    }
    if (race_session.Phase() == RacePhase::BURNOUT && (EnterPressed() || in.stage_pressed)) race_session.ForceStagePlayer();
    if (in.pause_pressed && !over && !foul_called_) online_menu_ = !online_menu_;
    if (over) online_menu_ = false;
    if (race_session.CoolingDown() && !online_menu_ && (in.confirm || in.cancel)) race_session.EndCoolDown();
    if (new_run_) {
        track_renderer.NewRun();
        new_run_ = false;
    }
    if (in.slide_shift && in.shift_up_pressed) ++save.counters["thumb_slides"];
    PlayRaceAudio(db, race_session, audio, in.throttle, foul_called_, race_session.Opponent().last_throttle);
    if (!foul_called_) particles.Update(dt);
    track_renderer.DrawDragStripScene(db, race_session, race_car_, &active_rival_car_, car_renderer, particles, dt, sw, sh);
    race_session.ClearEvents();

    const CarDef* const theirs = db.FindCar(active_rival_car_.car_id);
    hud_renderer.DrawRaceHud(race_session, race_car_, online_name_ + (theirs != nullptr ? " (" + theirs->name + ")" : ""), save.hud_style, save.settings.hud, in.using_gamepad, in.using_touch && !in.using_gamepad, false, 0, sw, sh);
    DrawBackAtLine(race_session, sw);
    if (race_session.Phase() <= RacePhase::STAGING && race_session.Player().staged && !race_session.Restaging()) {
        const std::string wait = "Na linha. À espera de " + online_name_ + Dots();
        const Rectangle r{mid - 250.0f, 150.0f, 500.0f, 44.0f};
        DrawRectangleRounded(r, 0.4f, 6, Color{12, 16, 24, 226});
        DrawTextCentered(wait, mid, r.y + 12.0f, 20, r.width - 30.0f, RAYWHITE);
    }
    if (in.using_touch && !online_menu_ && !foul_called_ && !over) DrawRacePads(save, in, race_session.Phase() == RacePhase::BURNOUT);

    // To the lobby, or home if there is nobody there anymore
    const auto leave = [&](bool home) {
        online_racing_ = online_menu_ = false;
        if (home) net_.Stop();
        online_page_ = OnlinePage::HOME;
        screen_ = home ? AppScreen::GARAGE_HUB : AppScreen::ONLINE;
        audio.TriggerUiClick();
    };
    if (foul_called_) {
        const bool mine = race_session.JumpedStart(0);
        const FoulAnswer answer = DrawFoul(race_session, in, {"", online_name_}, mine, false, mine ? "Desistir" : "Sair e voltar ao lobby", dt, sw, sh);
        if (answer == FoulAnswer::AGAIN) {
            audio.TriggerUiClick();
            net_.Retry();
            BackToTheLine(save, race_session, particles);
        } else if (answer == FoulAnswer::GIVE_UP && mine) {
            audio.TriggerUiClick();
            net_.SayOut();
            race_session.Disqualify(true, false);
            foul_called_ = false;
        } else if (answer == FoulAnswer::GIVE_UP) {
            foul_called_ = false;
            net_.LeaveRace();
            leave(false);
        }
        return;
    }
    if (online_menu_) {
        DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{0, 0, 0, 120});
        const Rectangle pm{mid - 230.0f, static_cast<float>(sh) * 0.5f - 130.0f, 460.0f, 260.0f};
        DrawRectangleRec(pm, Color{16, 20, 30, 250});
        DrawTextCentered("A CORRIDA NÃO PARA!", mid, pm.y + 20.0f, 23, pm.width - 40.0f, RAYWHITE);
        g_pad_menu.Begin(in, 96, 0);
        auto row = [&](int i, const char* text, Color c) { return DrawInteractiveButton(Rectangle{pm.x + 40.0f, pm.y + 64.0f + 60.0f * static_cast<float>(i), pm.width - 80.0f, 50.0f}, text, false, c); };
        const bool resume = row(0, "Continuar", Color{42, 138, 245, 255});
        const bool give_up = row(1, "Desistir e voltar ao lobby", Color{58, 92, 165, 255});
        const bool quit = row(2, "Sair do online", Color{165, 45, 48, 255});
        g_pad_menu.End();
        if (resume || (in.cancel && !in.pause_pressed)) {
            online_menu_ = false;
        } else if (give_up || quit) {
            net_.LeaveRace();
            leave(quit);
        }
        return;
    }
    if (!over) return;

    const PageFrame middle(false);
    sw = Video::kPointsW;
    const bool nobody = race_session.NobodyWon();
    const size_t winner = race_session.PlayerWon() ? 0 : 1;
    if (!online_counted_) {
        online_counted_ = true;
        if (!nobody) {
            ++online_score_[winner];
            if (online_series_[0] >= 2 || online_series_[1] >= 2) online_series_ = {};
            ++online_series_[winner];
        }
        if (winner == 0 && !nobody) {
            audio.TriggerCheer(1.0f);
            ++save.counters["online_wins"];
            save_mgr.Save(save);
        }
    }
    online_shown_ += dt;
    const bool awake = online_shown_ > 1.4f;    // whoever was still on the throttle does not close it without seeing it
    DrawDuelResult(db, race_session, {save.settings.pilot, online_name_}, online_score_, nobody ? "NINGUÉM CHEGOU À META" : (winner == 0 ? "GANHASTE!" : "GANHOU " + online_name_ + "!"), sw, sh);
    const InputState calm = awake ? in : in.WithoutMenu();
    const bool company = net_.Now() == NetRace::Phase::LOBBY;
    g_pointer_blocked = !awake;
    g_pad_menu.Begin(calm, 97, 0);
    const bool lobby = DrawInteractiveButton(Rectangle{kDuelBox.x + 24.0f, kDuelBox.y + 384.0f, 712.0f, 62.0f}, company ? "VOLTAR AO LOBBY" : "CONTINUAR", true, Color{38, 155, 85, 255});
    const bool quit = DrawInteractiveButton(Rectangle{kDuelBox.x + 24.0f, kDuelBox.y + 456.0f, 712.0f, 52.0f}, in.using_gamepad ? "[B] Sair do online" : "Sair do online", false, Color{120, 48, 52, 255});
    g_pad_menu.End();
    g_pointer_blocked = false;
    if (lobby) leave(false);
    else if (quit || calm.cancel) leave(true);
}

}  // namespace drag
