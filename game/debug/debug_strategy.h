#pragma once

// debug strategy, native only: the --strategy test option (app/main.cpp). From a second of the run the animal of a
// species nearest the shown cursor starts a strategy by name, a mod's by its key ("flowerlover:Behaviour/VisitFlowers",
// docs/native_fabric_strategies.md) or one of the game's own ("actorStrategyId_PinataGroom"), as if it had been drawn.
// The option also logs every step of a custom strategy and, for the animals it started, every strategy they take after
// it, and adds demo:Faulty, a program for the watchdog to stop (strategy_demo.h). Not part of the original game.
//
// A name that begins with a plus sign is a body flag instead (pinataactor_body_flag_names.h), which is set once: that is
// how the game asks things of an animal, so "+IsLandNowRequested" raises the interrupt LandNow.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --romance's. A program has to be there before the
// first animal is made, so for demo:Faulty the first --strategy step of a route comes before the garden loads.

#include <string_view>

namespace detip::native::debug {

// The strategies to start, from a list such as "12.5:65:flowerlover:Behaviour/VisitFlowers": the second (fractions allowed), the tag of
// the species and the strategy's name, commas between. False when the list does not read; then none is started.
bool debugStrategyConfigure(std::string_view list);

// Called each frame beside debugCrateTick (meAppTickCallback): each strategy whose second has come is tried until an
// animal of the species takes it.
void debugStrategyTick();

}  // namespace detip::native::debug
