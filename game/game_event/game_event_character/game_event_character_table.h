#pragma once

// game_event_character_table, native: the table of the characters' lines, built from its asset in line id order (stage
// 1 game/game_event/game_event_character/game_event_character_table.cpp).

#include <cstdint>

namespace detip::native::game_event {

// gameEventCharacterTableInit(aid): a cleared table of game::kGameEventCharacterLines rows
// (game::gameEventCharacterLine_s, glMemAlloc) filled from the asset aid names.
void* gameEventCharacterTableInit(const uint8_t* aid);

}  // namespace detip::native::game_event
