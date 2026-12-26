#pragma once

#include "../core/game_db.h"
#include <array>
#include <string>

namespace drag {

// Classes by performance index, from the slowest to the quickest
enum class CarClass : int { D = 0, C, B, A, S1, S2, X };
constexpr int kCarClasses = 7;
constexpr int kMinIndex = 100;
constexpr int kMaxIndex = 999;

const char* ClassName(CarClass c);
RGBAColor ClassColor(CarClass c);
int ClassFloor(CarClass c);   // lowest index of the class
int ClassLimit(CarClass c);   // highest index of the class
CarClass ClassOf(int index);
CarClass ClassFromName(const std::string& name);

// One number, 100 to 999, for how quick a car can be: a run down an ideal strip with a perfect driver. It counts what
// is fitted (engine, boost, map, fuel, weight, tyres, driven wheels, gearbox, nitrous) and not how the car is set up
// (gearing, suspension, pressures, launch), nor how worn it is
int PerformanceIndex(const GameDatabase& db, const OwnedCar& car);

}  // namespace drag
