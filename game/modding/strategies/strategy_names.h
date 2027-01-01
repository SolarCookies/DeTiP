#pragma once

// What the names in a strategy asset stand for in the game (docs/native_fabric_strategies.md 4): its strategies, the
// interrupts and what a strategy can do with one, and the tag classes. Names are found whatever their case, and each list
// is there for the "did you mean" of a misspelt one (things/thing_names.h).

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::modding::strategies {

// The place of a name in a list, -1 when it is not there.
int32_t PlaceOf(std::string_view name, std::span<const std::string> names);

// The game's strategies, in the order of their ids ("Groom", "Nap"), and the id of one, 0 for none.
std::span<const std::string> StrategyNames();
int32_t StrategyNamed(std::string_view name);

// The interrupts, in the order of their indices ("LoudNoise").
std::span<const std::string> InterruptNames();

// The interrupts a strategy of the game leaves to its own code: a custom strategy that is like it has no such code.
std::vector<std::string> InterruptsLeftTo(int32_t strategy);

// What a strategy can do with an interrupt, and the number of one of them (kInterruptHandlerMethodNames), -1 for none.
std::span<const std::string> MethodNames();
int32_t MethodNamed(std::string_view name);

// The tag classes, in the order of their numbers ("BifPlant"), without the ZZ some start with.
std::span<const std::string> TagClassNames();

}  // namespace detip::native::modding::strategies
