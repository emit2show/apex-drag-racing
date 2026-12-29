#pragma once

#include "game_db.h"
#include "types.h"
#include <string>
#include <vector>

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
    void SetPaused(bool paused) { paused_ = paused; }   // while on, nothing is written: what is being played is only a trial

    // One car in a piece of text, for the other player of an online race
    static std::string CarText(const OwnedCar& car);
    static bool ReadCarText(const GameDatabase& db, const std::string& text, OwnedCar& out);

    // The whole game of a place in one piece of text, to take it to another device
    std::string Pack(int slot) const;
    bool ReadPack(const GameDatabase& db, const std::string& pack, PlayerSaveData& out_save) const;
    // Puts a game that came from outside in the place of the one being played, and keeps a copy of what was there. The
    // buttons, the gauge and the sound of this device stay as they were
    bool Replace(const GameDatabase& db, const std::string& pack, PlayerSaveData& current) const;
    bool HasCopy(int slot) const;
    // The game that was replaced comes back, and this one becomes the copy
    bool SwapWithCopy(const GameDatabase& db, PlayerSaveData& current) const;
    // Best runs of this game, in a file of their own: they are large and seldom change
    std::vector<GhostRun> LoadGhosts(const GameDatabase& db) const;
    bool SaveGhosts(const std::vector<GhostRun>& ghosts) const;
    void ResetToNewGame(PlayerSaveData& out_save) const;
    void StartNewGame(const GameDatabase& db, const StarterDef& starter, PlayerSaveData& out_save) const;
    void EnsurePlayableState(const GameDatabase& db, PlayerSaveData& save_data) const;

private:
    static std::string SlotPath(int slot);
    static std::string GhostPath(int slot);
    static std::string CopyPath(int slot);
    bool ReadGame(const GameDatabase& db, const std::string& text, PlayerSaveData& out_save) const;

    int slot_ = 0;
    bool paused_ = false;
};

}  // namespace drag
