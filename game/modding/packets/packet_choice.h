#pragma once

// packet choice, native only: which mod's packet a cursor's packet tool pours (docs/native_fabric_packets.md 7). The tool
// itself is the game's, at the level of the packet's base; the choice is kept beside it. It is made as the tool is
// swapped in (cursor_meHotSwapTool) and holds until another is, so a packet made small or big stays the one it was, and
// every way to a packet tool that names no mod's packet gives the game's own.
//
// Game thread.

#include <cstdint>

#include "game/cursor/cursor_types.h"
#include "game/modding/packets/packets.h"

namespace detip::native::modding::packets {

// The packet tool's levels, one for each of the game's packets (22 to 25).
uint32_t ToolLevelOf(Base base);

// While one lives, a packet tool swapped in is this packet's: held by a menu around its swap.
class ChoiceScope {
 public:
  explicit ChoiceScope(const Packet& packet);
  ~ChoiceScope();
  ChoiceScope(const ChoiceScope&) = delete;
  ChoiceScope& operator=(const ChoiceScope&) = delete;

 private:
  const Packet* outer_;
};

// A cursor swaps in the packet tool at a level: the choice around it taken, or none for the game's own packet. Whether the
// cursor had another before, which its tool in hand must then be opened again for, its level the same or not.
bool TakeChoice(const cursor::cursorInst_s* cursor, uint32_t level);
// The mod's packet a cursor pours; null for the game's own.
const Packet* ChosenBy(const cursor::cursorInst_s* cursor);
// The garden is left, and its cursors are gone.
void ForgetChoices();

}  // namespace detip::native::modding::packets
