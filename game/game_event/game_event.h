#pragma once

// game_event, native: the popup scene and button bar the game events open around a character's lines (stage 1
// game/game_event.cpp).

#include <cstdint>

namespace detip::native::game {

// The callback the popup's button bar calls with its context when it finishes. (As in support_pinata_msg.h.)
using gameEventPopupFunc = void (*)(void* context);

uint32_t gameEventCreateButtonsAndPopup(uint32_t* scene, uint32_t* buttons, void* owner, uint32_t textId, gameEventPopupFunc callback, void* context);
void gameEventDestroyButtonsAndPopup(uint32_t* scene, uint32_t* buttons, uint32_t unused);

}  // namespace detip::native::game
