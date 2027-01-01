#pragma once

// entity_scenecontrol_pinata_mateminigame_mouse, native only: the romance maze played with the mouse
// (docs/native_mouse.md). Holding the left button walks the player's pinata toward the pointer: it stands with the
// pointer on it, walks to a near pointer and runs to a far one. Holding the right button is the maze's A (the hidden
// Loathers shown), as the left button, A's own by default, walks here. The mouse only gives a stick and a button, so the
// maze's own rules for them hold, and the pad and the keys play it as before.

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_types.h"

namespace detip::native::entity::scenecontrol::mateminigame {

// Asked every tick the maze is the player's to move in: the two buttons' next presses are the maze's.
void mateMiniGameMouseClaim(const entitySceneControlPinataMateMiniGamePlay_s* game);

// The stick the player moves by this tick (x right, y up): the mouse's while its left button is held, else the pad's.
void mateMiniGameStick(const entitySceneControlPinataMateMiniGamePlay_s* game, float (&stick)[2]);

// The maze's A, on the pad or the mouse's right button: gone down this frame, and held.
bool mateMiniGameLookPressed(const entitySceneControlPinataMateMiniGamePlay_s* game);
bool mateMiniGameLookHeld(const entitySceneControlPinataMateMiniGamePlay_s* game);

}  // namespace detip::native::entity::scenecontrol::mateminigame
