#pragma once

#include "game_db.h"
#include <string>

namespace drag {

// The parts and the tuning of a car as a short text, to give to somebody else. Letters and digits that are easy to
// confuse (I, L, O, U) are not used
std::string EncodeSetup(const GameDatabase& db, const OwnedCar& car);
// False if a character is wrong or missing. Capitals, spaces and dashes do not matter
bool DecodeSetup(const GameDatabase& db, const std::string& code, OwnedCar& out);

inline constexpr const char* kShareAlphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

}  // namespace drag
