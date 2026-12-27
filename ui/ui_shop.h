#pragma once

#include "../audio/engine_synth.h"
#include "../core/game_db.h"
#include "../core/input_manager.h"
#include "../core/save_manager.h"
#include "../core/types.h"
#include <raylib.h>
#include <string>

namespace drag {

// Bill of the parts and paint that are only being tried: the bar at the foot of the page and the list to remove items
void RenderDraftCheckoutUi(const GameDatabase& db, PlayerSaveData& save, SaveManager& save_mgr, OwnedCar& saved_car, OwnedCar& draft_car, bool& show_cart_modal, bool& exit_to_garage,
                           EngineAudioSynth& audio, std::string& out_toast, Color& out_toast_col, const InputState& in, int sw, int sh);

// Picks parts one by one, always the one that gives more for the money, up to the limit of a class. One step per frame
struct AutoBuild {
    OwnedCar saved;
    OwnedCar draft;
    int limit_index = 0;
    long long money = 0;
    int steps = 0;
    bool working = false;
    bool done = false;
    bool short_of_money = false;

    void Start(const OwnedCar& car, int limit, long long budget);
    void Step(const GameDatabase& db);
};

}  // namespace drag
