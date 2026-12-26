// Help: what this car needs, how to tune it and what to do when something goes wrong
#include "ui_screens.h"
#include "ui_text.h"
#include "ui_widgets.h"
#include "../physics/auto_tune.h"

#include <algorithm>

namespace drag {

void UiScreens::HandleHelp(const GameDatabase& db, const PlayerSaveData& save, const InputState& in, EngineAudioSynth& audio, TrackRenderer& track_renderer, int sw, int sh) {
    track_renderer.DrawGarageShowroom(sw, sh, false, 0.0f);
    DrawRectangle(0, 0, sw, sh, Color{6, 9, 15, 120});
    DrawTopHeader(db, save, "AJUDA", in.using_gamepad, sw);
    if (in.cancel) {
        screen_ = AppScreen::GARAGE_HUB;
        audio.TriggerUiClick();
        return;
    }

    // The first tab looks at the player's own car, the others come from data/help.json
    const auto& sections = db.Help();
    const int tabs = static_cast<int>(sections.size()) + 1;
    help_tab_ = std::clamp(help_tab_, 0, tabs - 1);
    int want = help_tab_;
    if (in.tab_prev || in.nav_left) want = (help_tab_ + tabs - 1) % tabs;
    if (in.tab_next || in.nav_right) want = (help_tab_ + 1) % tabs;
    const float tw = 1240.0f / static_cast<float>(tabs);
    for (int t = 0; t < tabs; ++t) {
        const std::string name = t == 0 ? std::string("O teu carro") : sections[static_cast<size_t>(t - 1)].title;
        if (DrawInteractiveButton(Rectangle{20.0f + tw * static_cast<float>(t), 64.0f, tw - 6.0f, 38.0f}, name.c_str(), help_tab_ == t, Color{44, 128, 225, 255})) want = t;
    }
    if (want != help_tab_) {
        help_tab_ = want;
        help_topic_ = 0;
        audio.TriggerUiClick();
        return;
    }

    if (help_tab_ == 0) {
        const OwnedCar* car = GetActiveCar(const_cast<PlayerSaveData&>(save));
        const Rectangle page{20.0f, 114.0f, 1240.0f, 590.0f};
        DrawRectangleRounded(page, 0.03f, 6, Color{14, 18, 27, 242});
        if (car == nullptr) return;
        const CarDef* def = db.FindCar(car->car_id);
        DrawTextFit("O que mais ajudava: " + (def != nullptr ? def->name : std::string()), page.x + 24.0f, page.y + 18.0f, 24, page.width - 48.0f, Color{250, 210, 60, 255});
        float y = page.y + 62.0f;
        const std::vector<Advice> list = AdviseCar(db, *car);
        for (size_t i = 0; i < list.size() && i < 6; ++i) {
            const Advice& a = list[i];
            const Color c = a.level == Advice::Level::DANGER ? Color{255, 92, 76, 255} : (a.level == Advice::Level::IMPROVE ? Color{255, 200, 72, 255} : Color{92, 240, 134, 255});
            const char* const tag = a.level == Advice::Level::DANGER ? "Resolver já" : (a.level == Advice::Level::IMPROVE ? "Podes melhorar" : "Tudo bem");
            const Rectangle r{page.x + 20.0f, y, page.width - 40.0f, 78.0f};
            DrawRectangleRounded(r, 0.12f, 6, Color{24, 31, 46, 250});
            DrawRectangleRounded(Rectangle{r.x, r.y, 8.0f, r.height}, 0.8f, 4, c);
            DrawText(tag, static_cast<int>(r.x + 24.0f), static_cast<int>(r.y + 10.0f), 16, c);
            DrawTextWrapped(a.text, Rectangle{r.x + 24.0f, r.y + 31.0f, r.width - 48.0f, 44.0f}, 18, Color{226, 234, 248, 255}, 14);
            y += 86.0f;
        }
        return;
    }

    const HelpSection& section = sections[static_cast<size_t>(help_tab_ - 1)];
    const int topics = static_cast<int>(section.topics.size());
    help_topic_ = std::clamp(help_topic_, 0, topics - 1);
    if (in.nav_up) { help_topic_ = (help_topic_ + topics - 1) % topics; audio.TriggerUiClick(); }
    if (in.nav_down) { help_topic_ = (help_topic_ + 1) % topics; audio.TriggerUiClick(); }
    for (int i = 0; i < topics; ++i) {
        if (DrawInteractiveButton(Rectangle{20.0f, 116.0f + 58.0f * static_cast<float>(i), 400.0f, 50.0f}, section.topics[static_cast<size_t>(i)].title.c_str(), help_topic_ == i, Color{38, 132, 108, 255})) {
            help_topic_ = i;
            audio.TriggerUiClick();
        }
    }
    const HelpTopic& topic = section.topics[static_cast<size_t>(help_topic_)];
    const Rectangle page{436.0f, 114.0f, 824.0f, 590.0f};
    DrawRectangleRounded(page, 0.04f, 6, Color{14, 18, 27, 244});
    DrawRectangleRoundedLinesEx(page, 0.04f, 6, 1.5f, Color{70, 100, 150, 220});
    DrawTextFit(topic.title, page.x + 28.0f, page.y + 24.0f, 27, page.width - 56.0f, Color{250, 210, 60, 255});
    DrawTextWrapped(topic.text, Rectangle{page.x + 28.0f, page.y + 74.0f, page.width - 56.0f, page.height - 96.0f}, 21, Color{226, 234, 248, 255}, 15);
}

}  // namespace drag
