#pragma once

#include "game_db.h"
#include "types.h"
#include <string>

namespace drag {

class SaveManager {
public:
    static std::string GetSaveFilePath();

    bool LoadOrInitialize(const GameDatabase& db, PlayerSaveData& out_save);
    bool Save(const PlayerSaveData& save_data) const;
    void ResetToNewGame(PlayerSaveData& out_save) const;
    void StartNewGame(const GameDatabase& db, const StarterDef& starter, PlayerSaveData& out_save) const;
    void EnsurePlayableState(const GameDatabase& db, PlayerSaveData& save_data) const;
};

}  // namespace drag
