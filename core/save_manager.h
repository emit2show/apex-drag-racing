#pragma once

#include "game_db.h"
#include "types.h"
#include <string>

namespace drag {

class SaveManager {
public:
    static constexpr int kSlots = 5;

    // Opens the game played last, or starts a new one
    bool LoadOrInitialize(const GameDatabase& db, PlayerSaveData& out_save);
    bool LoadSlot(const GameDatabase& db, int slot, PlayerSaveData& out_save) const;  // false if empty or unreadable
    void SelectSlot(int slot);
    int Slot() const { return slot_; }
    bool HasGame(int slot) const;
    void DeleteSlot(int slot) const;

    bool Save(const PlayerSaveData& save_data) const;
    void ResetToNewGame(PlayerSaveData& out_save) const;
    void StartNewGame(const GameDatabase& db, const StarterDef& starter, PlayerSaveData& out_save) const;
    void EnsurePlayableState(const GameDatabase& db, PlayerSaveData& save_data) const;

private:
    static std::string SlotPath(int slot);

    int slot_ = 0;
};

}  // namespace drag
