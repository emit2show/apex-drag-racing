#pragma once

#include "../core/game_db.h"
#include <array>
#include <string>

namespace drag {

// Classes by performance index, from the slowest to the quickest
enum class CarClass : int { D = 0, C, B, A, S1, S2, X, XX, XXX, APX };
constexpr int kCarClasses = 10;
constexpr int kRacedClasses = 7;   // the career and its rivals stop at X; the ones above are for what the player builds
constexpr int kMinIndex = 100;
constexpr int kMaxIndex = 1999;

const char* ClassName(CarClass c);
RGBAColor ClassColor(CarClass c);
int ClassFloor(CarClass c);   // lowest index of the class
int ClassLimit(CarClass c);   // highest index of the class
CarClass ClassOf(int index);
CarClass ClassFromName(const std::string& name);

// Whether a car may enter the races of a class. The ones of X are open to everything above it
bool InClass(int index, CarClass c);

// One number, 100 to 1999, for how quick a car can be: a run down an ideal strip with a perfect driver. It counts what
// is fitted (engine, boost, map, fuel, weight, tyres, driven wheels, gearbox, nitrous) and not how the car is set up
// (gearing, suspension, pressures, launch)
int PerformanceIndex(const GameDatabase& db, const OwnedCar& car);

}  // namespace drag
