// Options of the game, and the editor of the buttons of the touch screen
#include "ui_screens.h"
#include "../audio/engine_state.h"
#include "../core/haptics.h"
#include "../core/localization.h"
#include "../core/video.h"
#include "ui_text.h"
#include "ui_tiles.h"
#include "ui_widgets.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace drag {

namespace {

#if defined(__SWITCH__)
constexpr const char* kVideoText = "Imagens por segundo, efeitos e contador de FPS.";
#elif defined(__ANDROID__)
constexpr const char* kVideoText = "Resolução, imagens por segundo, efeitos e contador de FPS.";
#else
constexpr const char* kVideoText = "Ecrã inteiro ou janela, resolução, imagens por segundo, suavização, efeitos e contador de FPS.";
#endif

constexpr const char* kButtonNames[kTouchButtons] = {"CAIXA -", "ALINHAR", "TRAVÃO", "EMBRAIAGEM", "NITRO", "CAIXA +", "ACELERADOR"};

using Spots = std::array<TouchSpot, kTouchButtons>;

// Everything within reach of the thumbs
Spots TwoThumbs() {
    Spots s{};
    s[RaceTouchLayout::BRAKE] = {-4.0f, 146.0f, 1.22f};
    s[RaceTouchLayout::CLUTCH] = {30.0f, 146.0f, 1.22f};
    s[RaceTouchLayout::SHIFT_DOWN] = {-4.0f, 128.0f, 1.0f};
    s[RaceTouchLayout::STAGE] = {30.0f, 128.0f, 1.0f};
    s[RaceTouchLayout::THROTTLE] = {-14.0f, 62.0f, 1.30f};
    s[RaceTouchLayout::SHIFT_UP] = {-46.0f, 62.0f, 1.20f};
    s[RaceTouchLayout::NITRO] = {-14.0f, 34.0f, 1.0f};
    return s;
}

// Gears under the index fingers, at the top corners
Spots TopPaddles() {
    Spots s{};
    s[RaceTouchLayout::SHIFT_DOWN] = {8.0f, -222.0f, 1.18f};
    s[RaceTouchLayout::SHIFT_UP] = {146.0f, -236.0f, 1.08f};
    s[RaceTouchLayout::STAGE] = {0.0f, 30.0f, 1.0f};
    s[RaceTouchLayout::BRAKE] = {0.0f, 60.0f, 1.15f};
    s[RaceTouchLayout::CLUTCH] = {22.0f, 60.0f, 1.15f};
    s[RaceTouchLayout::THROTTLE] = {-20.0f, 40.0f, 1.35f};
    s[RaceTouchLayout::NITRO] = {-200.0f, 126.0f, 1.0f};
    return s;
}

}  // namespace

void UiScreens::HandleSettings(GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, float dt, int sw, int sh) {
    if (edit_touch_) {
        DrawTouchEditor(save, save_mgr, in, audio, dt, sh);
        return;
    }
    if (show_video_) {
        DrawVideoSettings(db, save, in, audio, track_renderer, sw, sh);
        return;
    }
    if (show_audio_) {
        DrawAudioLevels(db, save, save_mgr, in, audio, track_renderer, dt, sw, sh);
        return;
    }
    if (!PageHeader(db, save, "DEFINIÇÕES", in, audio, track_renderer, sw, sh)) return;

    GameSettings& s = save.settings;
    struct Row {
        const char* name;
        const char* text;
        bool* value;
    };
    const Row rows[] = {
        {"Vídeo", kVideoText, nullptr},
        {"Áudio", "Música, motor, rateres, assobio da caixa, turbo, pneus e o resto: cada som com o seu volume.", nullptr},
        {"Vibração", "Mudanças, arranque, patinagem e corte. Nos comandos da Switch e no telemóvel.", &s.vibration},
        {"Controlo de tração", "Alivia o acelerador quando as rodas patinam. Desligado, só ajuda a eletrónica dos carros que já a trazem.", &save.traction_help},
        {"Alinhar à mão", "Levas tu o carro até às luzes da partida. Mais fundo reages melhor, mas arrancas com menos balanço.", &s.manual_staging},
        {"Paraquedas", "Nas classes S1, S2 e X, abre depois da meta quando passas a mais de 260 km/h.", &s.chutes},
    };
    g_pad_menu.Begin(in, 14, 0);
    float y = 66.0f;
    // Language selector row with mini animated waving flag
    {
        const Rectangle box{140.0f, y, 1000.0f, 68.0f};
        DrawPanel(box);
        Loc::DrawAnimatedFlag(Loc::CurrentIndex(), Rectangle{box.x + 22.0f, box.y + 15.0f, 54.0f, 36.0f}, static_cast<float>(GetTime()), false);
        DrawTextFit("Idioma", box.x + 92.0f, box.y + 10.0f, 22, 320.0f, RAYWHITE);
        DrawTextFit(TextFormat("%s  //  Escolhe o idioma do jogo", Loc::CurrentName()), box.x + 92.0f, box.y + 39.0f, 15, 680.0f, look::kVolt);
        const Rectangle at{box.x + box.width - 186.0f, box.y + 12.0f, 164.0f, 44.0f};
        if (DrawInteractiveButton(at, "ESCOLHER", false, Color{48, 122, 210, 255})) {
            lang_cursor_ = Loc::CurrentIndex();
            show_lang_picker_ = true;
            audio.TriggerUiClick();
        }
        y += 75.0f;
    }
    for (const Row& r : rows) {
        const Rectangle box{140.0f, y, 1000.0f, 68.0f};
        DrawPanel(box);
        DrawTextFit(r.name, box.x + 24.0f, box.y + 10.0f, 22, 640.0f, RAYWHITE);
        DrawTextFit(r.text, box.x + 24.0f, box.y + 39.0f, 15, 760.0f, Color{186, 200, 226, 255});
        const Rectangle at{box.x + box.width - 186.0f, box.y + 12.0f, 164.0f, 44.0f};
        if (r.value == nullptr) {
            if (DrawInteractiveButton(at, "AJUSTAR", false, Color{38, 138, 235, 255})) {
                show_video_ = &r == rows;
                show_audio_ = !show_video_;
                video_row_ = audio_row_ = 0;
                audio_demo_ = -1.0f;
                audio.TriggerUiClick();
            }
        } else if (DrawInteractiveButton(at, *r.value ? "LIGADO" : "DESLIGADO", *r.value, Color{36, 150, 88, 255})) {
            *r.value = !*r.value;
            audio.TriggerUiClick();
            Haptics::Instance().SetEnabled(s.vibration);
            if (r.value == &s.vibration) Haptics::Instance().Pulse(0.8f, 0.25f);
            save_mgr.Save(save);
        }
        y += 75.0f;
    }
    if (DrawInteractiveButton(Rectangle{140.0f, y + 6.0f, 326.0f, 52.0f}, "Botões do ecrã tátil", false, tile::kSteel)) {
        edit_touch_ = true;
        touch_sel_ = RaceTouchLayout::THROTTLE;
        audio.TriggerUiClick();
    }
    const bool gauge = DrawInteractiveButton(Rectangle{477.0f, y + 6.0f, 326.0f, 52.0f}, "Velocímetro e cores", false, tile::kSteel);
    const bool lights = DrawInteractiveButton(Rectangle{814.0f, y + 6.0f, 326.0f, 52.0f}, "Luzes, VTEC e posições", false, tile::kSteel);
    if (gauge || lights) {
        show_hud_picker_ = true;
        edit_hud_ = lights;
        hud_piece_ = 1;
        home_tab_ = 3;
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
    }
    g_pad_menu.End();
}

void UiScreens::DrawLanguagePicker(PlayerSaveData& save, SaveManager& save_mgr, const InputState& in,
                                   EngineAudioSynth& audio, TrackRenderer& track_renderer, int sw, int sh, bool allow_cancel) {
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawRectangleRec(Video::Across(0.0f, static_cast<float>(sh)), Color{6, 8, 14, 212});

    const float t = static_cast<float>(GetTime());
    look::DisplayCentered("APEX DRAG RACING", sw * 0.5f, 44.0f, 36, static_cast<float>(sw) - 80.0f, look::kVolt, true);
    DrawTextCentered("ESCOLHE O IDIOMA  //  CHOOSE LANGUAGE  //  IDIOMA  //  LANGUE  //  SPRACHE",
                     sw * 0.5f, 92.0f, 16, static_cast<float>(sw) - 80.0f, Color{200, 212, 232, 255});

    constexpr int kCols = 3;
    const int before = lang_cursor_;
    lang_cursor_ = std::clamp(lang_cursor_, 0, kLanguageCount - 1);
    if (in.nav_left) lang_cursor_ = (lang_cursor_ + kLanguageCount - 1) % kLanguageCount;
    if (in.nav_right) lang_cursor_ = (lang_cursor_ + 1) % kLanguageCount;
    if (in.nav_up && lang_cursor_ >= kCols) lang_cursor_ -= kCols;
    if (in.nav_down && lang_cursor_ + kCols < kLanguageCount) lang_cursor_ += kCols;
    if (lang_cursor_ != before) audio.TriggerUiClick();

    const float card_w = 320.0f;
    const float card_h = 216.0f;
    const float gap_x = 28.0f;
    const float gap_y = 26.0f;
    const float start_x = sw * 0.5f - (card_w * 3.0f + gap_x * 2.0f) * 0.5f;
    const float start_y = 148.0f;

    int chosen = -1;
    const Vector2 mp = GetMousePosition();
    for (int i = 0; i < kLanguageCount; ++i) {
        const int col = i % kCols;
        const int row = i / kCols;
        const Rectangle r{start_x + static_cast<float>(col) * (card_w + gap_x),
                          start_y + static_cast<float>(row) * (card_h + gap_y), card_w, card_h};
        const bool hover = CheckCollisionPointRec(mp, r);
        if (hover) lang_cursor_ = i;
        const bool sel = (lang_cursor_ == i);
        const bool active = (!save.settings.language.empty() && save.settings.language == kLanguages[i].code);

        const float lift = sel ? -4.0f : 0.0f;
        const Rectangle card{r.x, r.y + lift, r.width, r.height};
        look::Box(card, sel ? Color{22, 28, 42, 248} : Color{12, 15, 22, 238}, sel ? look::kVolt : (active ? look::kIce : Color{68, 76, 98, 220}), sel ? 2.4f : 1.4f);
        if (sel) DrawRectangleRec(Rectangle{card.x, card.y, card.width, 4.0f}, look::kVolt);

        // Large animated waving cloth flag centered in upper card
        const Rectangle flag_r{card.x + 62.0f, card.y + 24.0f, card.width - 124.0f, 110.0f};
        Loc::DrawAnimatedFlag(i, flag_r, t, sel);

        look::DisplayCentered(kLanguages[i].native_name, card.x + card.width * 0.5f, card.y + 150.0f, 21, card.width - 24.0f, sel ? look::kVolt : RAYWHITE, true);
        DrawTextCentered(kLanguages[i].subtitle, card.x + card.width * 0.5f, card.y + 180.0f, 14, card.width - 24.0f, active ? look::kIce : Color{168, 180, 204, 255});

        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) chosen = i;
    }

    if (in.confirm) chosen = lang_cursor_;
    if (chosen >= 0 && chosen < kLanguageCount) {
        save.settings.language = kLanguages[chosen].code;
        Loc::Load(save.settings.language);
        save_mgr.Save(save);
        show_lang_picker_ = false;
        audio.TriggerBackfire(0.55f);
        return;
    }

    if (allow_cancel) {
        if (DrawInteractiveButton(Rectangle{sw * 0.5f - 110.0f, 624.0f, 220.0f, 44.0f}, in.using_gamepad ? "[B] VOLTAR" : "VOLTAR", false, Color{72, 82, 108, 255}) || in.cancel) {
            show_lang_picker_ = false;
            audio.TriggerUiClick();
        }
    } else {
        DrawTextCentered(in.using_gamepad ? "[A] CONFIRMAR  //  Podes mudar depois nas Definições" : "Clica numa bandeira  //  Podes mudar depois nas Definições",
                         sw * 0.5f, 636.0f, 15, static_cast<float>(sw) - 80.0f, Color{176, 188, 212, 255});
    }
}

namespace {

// One line of the page of the picture: what it is, what it says now and what happens when it moves one step
struct VideoRow {
    const char* name;
    std::string text;
    std::string value;
    std::function<void(int)> move;      // empty = nothing to choose
};

// The next one of a list, and round again
template <typename T>
T Next(const std::vector<T>& list, const T& now, int way) {
    const auto at = std::find(list.begin(), list.end(), now);
    const int count = static_cast<int>(list.size());
    const int i = at == list.end() ? 0 : static_cast<int>(at - list.begin()) + way;
    return list[static_cast<size_t>((i % count + count) % count)];
}

std::string SizeName(int w, int h) { return std::to_string(w) + " x " + std::to_string(h); }

std::vector<VideoRow> VideoRows(Video& video) {
    VideoSettings& s = video.settings;
    std::vector<VideoRow> rows;
#if defined(__ANDROID__)
    rows.push_back({"Resolução", "Menos linhas aquecem menos o telemóvel e gastam menos bateria.", s.lines == 0 ? std::string("A do ecrã") : std::to_string(s.lines) + "p",
                    [&s](int way) { s.lines = Next<int>({720, 1080, 0}, s.lines, way); }});
#elif !defined(__SWITCH__)
    const int rate = video.MonitorRate();
    rows.push_back({"Ecrã", "Alt + Enter ou F11 trocam entre a janela e o ecrã inteiro. O exclusivo muda a resolução do próprio monitor.",
                    s.mode == WindowMode::WINDOW ? "Janela" : s.mode == WindowMode::BORDERLESS ? "Ecrã inteiro" : "Ecrã inteiro exclusivo",
                    [&s](int way) { s.mode = static_cast<WindowMode>((static_cast<int>(s.mode) + way + 3) % 3); }});
    const std::vector<Vector2> known = video.Resolutions();
    if (s.mode == WindowMode::BORDERLESS || known.empty()) {
        rows.push_back({"Resolução", "Em ecrã inteiro o jogo usa sempre todos os pontos do monitor.", "A do monitor", {}});
    } else {
        using Size = std::pair<int, int>;
        std::vector<Size> sizes;
        const bool window = s.mode == WindowMode::WINDOW;
        if (window) {
            for (const Size& z : {Size{1280, 720}, Size{1600, 900}, Size{1920, 1080}, Size{2560, 1440}, Size{3200, 1800}, Size{3840, 2160}}) {
                if (z.first <= static_cast<int>(known.front().x) && z.second <= static_cast<int>(known.front().y)) sizes.push_back(z);
            }
            if (sizes.empty()) sizes.emplace_back(1280, 720);
        } else {
            for (auto it = known.rbegin(); it != known.rend(); ++it) sizes.emplace_back(static_cast<int>(it->x), static_cast<int>(it->y));
        }
        Size now = window ? Size{s.window_w, s.window_h} : Size{s.screen_w, s.screen_h};
        if (!window && std::find(sizes.begin(), sizes.end(), now) == sizes.end()) now = sizes.back();
        rows.push_back({"Resolução", window ? "Tamanho da janela. Também a podes esticar com o rato." : "O texto e os carros ficam mais nítidos com a resolução do monitor.", SizeName(now.first, now.second),
                        [&s, sizes, now, window](int way) {
                            const Size next = Next(sizes, now, way);
                            (window ? s.window_w : s.screen_w) = next.first;
                            (window ? s.window_h : s.screen_h) = next.second;
                        }});
    }
#endif

    VideoRow fps{"Limite de FPS", "Mais imagens por segundo, movimento mais suave. A física da corrida é sempre a mesma.", s.fps == 0 ? std::string("Sem limite") : std::to_string(s.fps) + " FPS", {}};
#if defined(__SWITCH__)
    fps.text = "30 gasta menos bateria. A física da corrida é sempre a mesma.";
    fps.value = s.fps == 30 ? "30 FPS" : "60 FPS";
    fps.move = [&s](int) { s.fps = s.fps == 30 ? 60 : 30; };
#elif defined(__ANDROID__)
    fps.text = "Acima de 60 só se o ecrã do telemóvel deixar. A física da corrida é sempre a mesma.";
    fps.move = [&s](int way) { s.fps = Next<int>({30, 60, 120, 144, 0}, s.fps, way); };
#else
    // More than the monitor shows is only possible without waiting for it
    fps.move = [&s, rate](int way) {
        s.fps = Next<int>({30, 60, 120, 144, 0}, s.fps, way);
        if (s.fps == 0 || s.fps > rate + 1) s.vsync = false;
    };
    rows.push_back(fps);
    rows.push_back({"Sincronização vertical", TextFormat("Espera pelo monitor (%d Hz), para a imagem não aparecer cortada. Os FPS não passam daí.", rate), s.vsync ? "Ligada" : "Desligada",
                    [&s, rate](int) {
                        s.vsync = !s.vsync;
                        if (s.vsync && s.fps > rate + 1) s.fps = rate >= 144 ? 144 : rate >= 120 ? 120 : 60;
                    }});
    rows.push_back({"Suavização das arestas", video.SamplesWait() ? "Muda quando abrires o jogo outra vez." : "Tira os degraus das linhas inclinadas. Baixa-a se a placa gráfica for fraca.",
                    s.samples == 0 ? std::string("Desligada") : std::to_string(s.samples) + "x", [&s](int way) { s.samples = Next<int>({0, 2, 4, 8}, s.samples, way); }});
#endif
#if defined(__SWITCH__) || defined(__ANDROID__)
    rows.push_back(fps);
#endif
    rows.push_back({"Efeitos", "Fumo, faíscas, água e o reflexo dos carros no asfalto.", s.effects == EffectLevel::ALL ? "Todos" : s.effects == EffectLevel::SOME ? "Alguns" : "Poucos",
                    [&s](int way) { s.effects = static_cast<EffectLevel>((static_cast<int>(s.effects) + way + 3) % 3); }});
    rows.push_back({"Contador de FPS", "Num canto do ecrã, com o tempo de cada imagem. No teclado, F3 liga-o e desliga-o.", s.show_fps ? "Ligado" : "Desligado", [&s](int) { s.show_fps = !s.show_fps; }});
    return rows;
}

}  // namespace

void UiScreens::DrawVideoSettings(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, int sw, int sh) {
    Video& video = Video::Instance();
    if (!PageHeader(db, save, "VÍDEO", in, audio, track_renderer, sw, sh)) {
        screen_ = AppScreen::SETTINGS;  // back to the page it came from
        show_video_ = false;
        return;
    }
    const std::vector<VideoRow> rows = VideoRows(video);
    const int count = static_cast<int>(rows.size());
    video_row_ = std::clamp(video_row_, 0, count - 1);
    if (in.nav_up) video_row_ = (video_row_ + count - 1) % count;
    if (in.nav_down) video_row_ = (video_row_ + 1) % count;
    if (in.nav_up || in.nav_down) audio.TriggerUiClick();

    int moved = -1, way = 0;
    if (in.nav_left || in.nav_right || in.confirm) {
        moved = video_row_;
        way = in.nav_left ? -1 : 1;
    }
    float y = 76.0f;
    for (int i = 0; i < count; ++i, y += 74.0f) {
        const VideoRow& r = rows[static_cast<size_t>(i)];
        const Rectangle box{140.0f, y, 1000.0f, 66.0f};
        DrawPanel(box);
        if (i == video_row_) DrawFocusRow(box);
        DrawTextFit(r.name, box.x + 22.0f, box.y + 10.0f, 21, 560.0f, RAYWHITE);
        DrawTextFit(r.text, box.x + 22.0f, box.y + 40.0f, 15, 610.0f, Color{186, 200, 226, 255});
        const Rectangle value{box.x + 710.0f, box.y + 10.0f, 214.0f, 46.0f};
        const bool can = static_cast<bool>(r.move);
        DrawRectangleRec(value, Color{16, 21, 32, 236});
        DrawTextCentered(r.value, value.x + value.width * 0.5f, value.y + 13.0f, 20, value.width - 12.0f, can ? tile::kAmber : Color{170, 182, 206, 255});
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), box)) video_row_ = i;
        if (!can) continue;
        const bool less = DrawInteractiveButton(Rectangle{value.x - 58.0f, value.y, 52.0f, 46.0f}, "<", false, tile::kSteel);
        const bool more = DrawInteractiveButton(Rectangle{value.x + value.width + 6.0f, value.y, 52.0f, 46.0f}, ">", false, tile::kSteel);
        if (less || more) {
            moved = i;
            way = less ? -1 : 1;
        }
    }
    const bool again = DrawInteractiveButton(Rectangle{140.0f, 612.0f, 300.0f, 50.0f}, in.using_gamepad ? "[Y] Repor tudo" : "Repor tudo", false, tile::kSteel) || in.y_pressed;
    if (again) video.settings = VideoSettings{};
    const bool change = moved >= 0 && rows[static_cast<size_t>(moved)].move;
    if (change) rows[static_cast<size_t>(moved)].move(way);
    if (again || change) {
        audio.TriggerUiClick();
        video.Apply();
        video.Save();
    }
    const Vector2 drawn = Video::PixelsDrawn();
    DrawTextFit("A desenhar a " + SizeName(static_cast<int>(drawn.x), static_cast<int>(drawn.y)) + ". Isto fica só neste aparelho.", 464.0f, 629.0f, 17, 676.0f, Color{186, 200, 226, 255});
}

void UiScreens::DrawAudioLevels(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, float dt, int sw, int sh) {
    struct Row {
        const char* name;
        const char* text;
        float SoundLevels::*level;
    };
    static constexpr Row kRows[] = {
        {"Volume geral", "Tudo ao mesmo tempo.", &SoundLevels::master},
        {"Música", "Só toca nos menus, e baixa quando aceleras o carro.", &SoundLevels::music},
        {"Motor e escape", "O teu carro e o do rival, com o motor de arranque e o nitro.", &SoundLevels::engine},
        {"Rateres", "Os tiros do escape, ao tirar o pé, nas mudanças e no corte.", &SoundLevels::pops},
        {"Caixa de velocidades", "O assobio dos carretos direitos e a pancada de cada mudança.", &SoundLevels::gears},
        {"Turbo e compressor", "Assobio e válvula de descarga.", &SoundLevels::turbo},
        {"Pneus", "A chiar e a raspar no asfalto.", &SoundLevels::tires},
        {"Vento, chuva e público", "O que está à volta da pista.", &SoundLevels::world},
        {"Efeitos", "Luzes da partida, buzinas e botões.", &SoundLevels::effects},
    };
    constexpr int kLevels = static_cast<int>(std::size(kRows));
    constexpr int kWhine = kLevels, kCount = kLevels + 1;
    SoundLevels& levels = save.settings.sound;

    if (!PageHeader(db, save, "ÁUDIO", in, audio, track_renderer, sw, sh)) {
        screen_ = AppScreen::SETTINGS;  // back to the page it came from
        show_audio_ = false;
        audio_demo_ = -1.0f;
        save_mgr.Save(save);
        return;
    }
    if (in.nav_up) audio_row_ = (audio_row_ + kCount - 1) % kCount;
    if (in.nav_down) audio_row_ = (audio_row_ + 1) % kCount;
    if (in.nav_up || in.nav_down) audio.TriggerUiClick();
    const float move = in.nav_right ? 0.05f : (in.nav_left ? -0.05f : 0.0f);

    const float x = 140.0f, w = 1000.0f, h = 46.0f;
    float y = 70.0f;
    for (int i = 0; i < kLevels; ++i, y += h + 5.0f) {
        const Rectangle r{x, y, w, h};
        const bool selected = audio_row_ == i;
        float& level = levels.*kRows[i].level;
        const float before = level;
        DrawRectangleRec(r, selected ? Color{34, 42, 58, 246} : Color{16, 21, 32, 236});
        if (selected) DrawRectangleLinesEx(r, 2.0f, tile::kAmber);
        DrawTextFit(kRows[i].name, r.x + 16.0f, r.y + 6.0f, 19, 330.0f, RAYWHITE);
        DrawTextFit(kRows[i].text, r.x + 16.0f, r.y + 28.0f, 13, 420.0f, Color{170, 186, 214, 255});
        const Rectangle bar{r.x + 510.0f, r.y + 17.0f, 330.0f, 12.0f};
        const float norm = level / SoundLevels::kMost;
        DrawMeter(bar, norm, tile::kAmber);
        DrawRectangleRec(Rectangle{bar.x + bar.width / SoundLevels::kMost - 1.0f, bar.y + bar.height + 3.0f, 2.0f, 6.0f}, Color{150, 166, 196, 255});  // as it was made
        DrawMeterKnob(bar, norm, selected);
        DrawText(level > 0.0f ? TextFormat("%.0f%%", level * 100.0f) : "sem som", static_cast<int>(bar.x + bar.width + 26.0f), static_cast<int>(r.y + 14.0f), 19, level > 0.0f ? tile::kAmber : Color{255, 120, 104, 255});
        const Vector2 finger = GetMousePosition();
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(finger, r)) audio_row_ = i;
        if (audio_row_ == i && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(finger, Rectangle{bar.x - 24.0f, r.y, bar.width + 48.0f, r.height}))
            level = std::round(std::clamp((finger.x - bar.x) / bar.width, 0.0f, 1.0f) * SoundLevels::kMost * 20.0f) / 20.0f;
        else if (selected && move != 0.0f) level = std::clamp(std::round((level + move) * 20.0f) / 20.0f, 0.0f, SoundLevels::kMost);
        if (level != before && kRows[i].level == &SoundLevels::effects) audio.TriggerUiClick();
    }

    const Rectangle whine{x, y, w, h};
    const bool turn = DrawInteractiveButton(whine, levels.gear_whine ? "Assobio dos carretos direitos: LIGADO" : "Assobio dos carretos direitos: DESLIGADO", levels.gear_whine, Color{36, 150, 88, 255});
    if (audio_row_ == kWhine) DrawFocusRow(whine);
    if (turn || (audio_row_ == kWhine && (in.confirm || move != 0.0f))) {
        levels.gear_whine = !levels.gear_whine;
        audio_row_ = kWhine;
        audio.TriggerUiClick();
    }
    y += h + 16.0f;
    const bool pad = in.using_gamepad;
    const bool playing = audio_demo_ >= 0.0f;
    if (DrawInteractiveButton(Rectangle{x, y, 490.0f, 56.0f}, pad ? (playing ? "[X] Parar" : "[X] Ouvir uma corrida") : (playing ? "Parar" : "Ouvir uma corrida"), true, playing ? Color{176, 46, 50, 255} : Color{38, 138, 235, 255}) || in.x_pressed) {
        audio_demo_ = playing ? -1.0f : 0.0f;
        audio.TriggerUiClick();
    }
    if (DrawInteractiveButton(Rectangle{x + 510.0f, y, 490.0f, 56.0f}, pad ? "[Y] Repor tudo" : "Repor tudo", false, tile::kSteel) || in.y_pressed) {
        levels = SoundLevels{};
        audio.TriggerUiClick();
    }
    PlayAudioDemo(db, save, audio, dt);
}

// A short run with a bit of everything, so that a level can be set by ear: a launch, five gears, a lift and the limiter
void UiScreens::PlayAudioDemo(const GameDatabase& db, const PlayerSaveData& save, EngineAudioSynth& audio, float dt) {
    SynthControlParams sp;
    if (audio_demo_ >= 0.0f && !save.garage.empty()) {
        const OwnedCar* car = &save.garage.front();
        for (const OwnedCar& c : save.garage) {
            if (c.uid == save.active_car_uid) car = &c;
        }
        ComputedCarStats stats = db.ComputeCarStats(*car);
        const std::vector<float>& ratio = car->tuning.gear_ratios;
        constexpr float kGearSec = 1.7f, kGapSec = 0.14f, kLiftSec = 2.4f, kLimitSec = 1.6f;
        const int gears = std::min(4, static_cast<int>(ratio.size()));
        const float pulling = kGearSec * static_cast<float>(gears);
        const float before = audio_demo_;
        audio_demo_ += dt;
        const float t = audio_demo_;
        const int g = std::clamp(static_cast<int>(t / kGearSec), 0, std::max(0, gears - 1));
        const float in_gear = t - kGearSec * static_cast<float>(g);
        float rpm = stats.idle_rpm, throttle = 1.0f;
        const bool lifted = t >= pulling && t < pulling + kLiftSec, limit = t >= pulling + kLiftSec;
        if (!lifted && !limit && gears > 0) {
            const float from = g == 0 ? stats.idle_rpm * 2.0f : stats.redline_rpm * ratio[static_cast<size_t>(g)] / ratio[static_cast<size_t>(g - 1)];
            rpm = from + (stats.redline_rpm - from) * std::min(1.0f, in_gear / kGearSec);
            if (g > 0 && in_gear < kGapSec) throttle = 0.0f;
            if (g > 0 && before - kGearSec * static_cast<float>(g) < 0.0f) audio.TriggerShift(0.8f);
        } else if (lifted) {
            throttle = 0.0f;
            rpm = std::max(stats.redline_rpm * 0.45f, stats.redline_rpm * (1.0f - 0.24f * (t - pulling)));
            if (before < pulling && stats.has_turbo) audio.TriggerBOV(0.9f);
        } else {
            rpm = stats.redline_rpm;
        }
        stats.crackle = std::max(stats.crackle, 0.7f);  // the level has to be heard in any car
        sp.engine = MakeEngineSound(db, *car, stats, rpm, throttle, throttle > 0.5f && stats.max_boost_bar > 0.0f ? car->tuning.boost_target_bar : 0.0f);
        if (limit) sp.engine.cut = 1.0f;
        sp.engine.gear_whine = std::max(sp.engine.gear_whine, 0.8f);
        if (gears > 0 && throttle > 0.0f && !limit) {
            sp.engine.gear_ratio = ratio[static_cast<size_t>(g)];
            sp.engine.final_drive = car->tuning.final_drive;
            sp.engine.wheel_hz = rpm / 60.0f / std::max(0.1f, ratio[static_cast<size_t>(g)] * car->tuning.final_drive);
        }
        sp.tire_slip = t < 1.1f ? 0.8f : 0.0f;
        sp.tire_slide_mps = t < 1.1f ? 9.0f : 0.0f;
        sp.speed_mps = std::min(70.0f, t * 10.0f);
        sp.crowd = t < 2.5f ? 0.9f : 0.2f;
        if (t >= pulling + kLiftSec + kLimitSec) audio_demo_ = -1.0f;
    }
    audio.SetParams(sp);
}

void UiScreens::DrawTouchEditor(PlayerSaveData& save, SaveManager& save_mgr, const InputState& in, EngineAudioSynth& audio, float dt, int sh) {
    Spots& spots = save.settings.touch;
    DrawRectangleGradientV(static_cast<int>(Video::Left()), 0, static_cast<int>(Video::Width()), sh / 2, Color{26, 32, 48, 255}, Color{40, 46, 62, 255});
    DrawRectangleGradientV(static_cast<int>(Video::Left()), sh / 2, static_cast<int>(Video::Width()), sh / 2, Color{44, 46, 54, 255}, Color{22, 23, 29, 255});
    DrawRectangleRec(Video::Across(480.0f, 5.0f), Color{238, 196, 62, 160});
    DrawPageTitle("BOTÕES DO ECRÃ");
    const bool pad = in.using_gamepad;
    DrawTextFit(pad ? "[L] [R] escolhem o botão, as setas mudam-no de sítio, [X] e [Y] o tamanho, [-] outra disposição" : "Arrasta os botões para onde te dá jeito. Toca num para lhe mudares o tamanho", 330.0f, 18.0f, 18, 930.0f, Color{206, 218, 240, 255});

    // The buttons are where the race has them, the rest stays in the middle
    const float across = Video::Width(), middle = Video::Left();

    // ---- Moving them -------------------------------------------------------------------------------------------------
    const Vector2 mouse{GetMousePosition().x - middle, GetMousePosition().y};
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        for (int b = 0; b < kTouchButtons; ++b) {
            if (!CheckCollisionPointRec(mouse, RaceTouchLayout::Of(b, spots))) continue;
            touch_sel_ = b;
            touch_drag_ = true;
        }
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) touch_drag_ = false;
    if (in.tab_prev) touch_sel_ = (touch_sel_ + kTouchButtons - 1) % kTouchButtons;
    if (in.tab_next) touch_sel_ = (touch_sel_ + 1) % kTouchButtons;
    TouchSpot& s = spots[static_cast<size_t>(touch_sel_)];
    if (touch_drag_) {
        const Vector2 d = GetMouseDelta();
        const Rectangle at = RaceTouchLayout::Of(touch_sel_, spots);
        const float x = at.x + at.width * 0.5f;
        s.dx += Gather(x + d.x, across) - Gather(x, across);
        s.dy += d.y;
    }
    s.dx += in.left_stick.x * 420.0f * dt + (in.nav_right ? 8.0f : 0.0f) - (in.nav_left ? 8.0f : 0.0f);
    s.dy += in.left_stick.y * 420.0f * dt + (in.nav_down ? 8.0f : 0.0f) - (in.nav_up ? 8.0f : 0.0f);
    float grow = in.x_pressed ? 0.1f : (in.y_pressed ? -0.1f : 0.0f);

    const float by = 128.0f;
    if (DrawInteractiveButton(Rectangle{340.0f, by, 60.0f, 50.0f}, "-", false, tile::kSteel)) grow = -0.1f;
    if (DrawInteractiveButton(Rectangle{588.0f, by, 60.0f, 50.0f}, "+", false, tile::kSteel)) grow = 0.1f;
    DrawPanel(Rectangle{406.0f, by, 176.0f, 50.0f});
    if (grow != 0.0f) {
        s.scale = std::clamp(s.scale + grow, 0.7f, 1.6f);
        audio.TriggerUiClick();
    }
    DrawTextCentered(TextFormat("%s  %.0f%%", kButtonNames[touch_sel_], s.scale * 100.0f), 494.0f, by + 16.0f, 18, 166.0f, RAYWHITE);
    int preset = -1;
    const char* const names[3] = {"Normal", "Dois polegares", "Mudanças em cima"};
    for (int i = 0; i < 3; ++i) {
        if (DrawInteractiveButton(Rectangle{340.0f + 200.0f * static_cast<float>(i), 72.0f, 190.0f, 44.0f}, names[i], false, tile::kCoal)) preset = i;
    }
    if (in.minus_pressed) preset = (touch_preset_ + 1) % 3;
    if (preset >= 0) {
        touch_preset_ = preset;
        spots = preset == 0 ? Spots{} : (preset == 1 ? TwoThumbs() : TopPaddles());
        audio.TriggerUiClick();
    }

    // The place that is kept is the one on the screen, not beyond its edge
    for (int b = 0; b < kTouchButtons; ++b) {
        const Rectangle at = RaceTouchLayout::Kept(b, spots);
        TouchSpot& t = spots[static_cast<size_t>(b)];
        const Rectangle home = RaceTouchLayout::Kept(b, Spots{});
        t.dx = at.x + at.width * 0.5f - (home.x + home.width * 0.5f);
        t.dy = at.y + at.height * 0.5f - (home.y + home.height * 0.5f);
        const bool sel = b == touch_sel_;
        const PageFrame whole(true);
        look::TouchPad(RaceTouchLayout::Of(b, spots), kButtonNames[b], sel ? look::kGold : Color{150, 170, 210, 255}, sel);
    }

    const bool done = DrawInteractiveButton(Rectangle{664.0f, by, 266.0f, 50.0f}, pad ? "[A] Guardar" : "Guardar", true, Color{36, 150, 88, 255}) || in.confirm || in.cancel;
    if (done) {
        edit_touch_ = false;
        save_mgr.Save(save);
        audio.TriggerUiClick();
    }
}

// ---- The change of page ----------------------------------------------------------------------------------------------

void UiScreens::DrawCurtain(float dt, int sw, int sh) {
    const int page = static_cast<int>(screen_) * 10 + (screen_ == AppScreen::GARAGE_HUB ? home_tab_ : 0);
    if (curtain_page_ >= 0 && page != curtain_page_) {
        curtain_ = 1.0f;
        // Going back to the menus it opens to the other side
        curtain_back_ = page / 10 == static_cast<int>(AppScreen::GARAGE_HUB) && (curtain_page_ / 10 != page / 10 || page < curtain_page_);
    }
    curtain_page_ = page;
    if (curtain_ <= 0.0f) return;
    const PageFrame whole(true);
    sw = static_cast<int>(Video::Width());
    const bool race = screen_ == AppScreen::RACE_ACTIVE;
    const float t = 1.0f - curtain_;
    const float ease = t * t * (3.0f - 2.0f * t);
    curtain_ = std::max(0.0f, curtain_ - std::min(dt, 0.034f) / (race ? 0.55f : 0.30f));

    // A sheet with a slanted edge, and two bands of colour running ahead of it
    const float w = static_cast<float>(sw) + 420.0f;
    const float h = static_cast<float>(sh);
    const float travel = ease * (w + 260.0f);
    auto sheet = [&](float offset, float width, Color c) {
        const float x = curtain_back_ ? static_cast<float>(sw) + 210.0f - w - travel + offset * -1.0f + (w - width) : -210.0f + travel + offset;
        DrawSlanted(Rectangle{x, 0.0f, width, h}, 190.0f, c);
    };
    sheet(0.0f, w, Color{13, 16, 24, 255});
    sheet(-46.0f, 34.0f, tile::kAmber);
    sheet(-74.0f, 16.0f, tile::kRed);
}

}  // namespace drag
