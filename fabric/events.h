#pragma once

// Listeners for named events: the game's own, and the fabric's "frame". An event's listener list is immutable once
// published, so firing never takes a lock and never sees a list change underfoot.

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/game_api.h"

namespace detip::native::fabric::events {

using Listener = std::function<void(std::span<const Value> args)>;

// Calls `fn` each time the event fires, for `owner`, a mod's folder or a name of the program's own. Gives an id to stop
// it with; 0 when `fn` is empty.
uint64_t Listen(std::string_view name, std::string_view owner, Listener fn);
bool Unlisten(uint64_t id);
void UnlistenAll(std::string_view owner);

// Every event name the game declared or a mod listened for, sorted.
std::vector<std::string> Names();

}  // namespace detip::native::fabric::events
