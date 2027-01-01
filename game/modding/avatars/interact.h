#pragma once

// Interactable avatars (docs/native_fabric_worlds.md 13): the player's cursor on a mod's avatar whose class has
// `interactable` on. It targets the avatar as it does the game's own objects: it's drawn to it, its rings open round it, its
// buttons show the avatar's prompts, and pressing one is the avatar's.
//
// One of the game's own items is a target of the game's, which the game draws the cursor to and opens the rings round itself.
// An avatar that is an object of this module's own (mod_avatar.h) is nothing the game's tools, minds and messages know, so
// the game is never given it as a target: it's looked for here, while the game's cursor targets nothing and carries nothing.
//
// Only the box's own cursor does this, not a couch partner's.

#include <cstdint>

#include "fabric/content/content.h"
#include "game/avatar/avatar_types.h"

namespace detip::native::cursor {

struct cursorInst_s;

}  // namespace detip::native::cursor

namespace detip::native::support {

struct supportPinataActionExec_s;

}  // namespace detip::native::support

namespace detip::native::ui {

struct uiButtonMenu_s;

}  // namespace detip::native::ui

namespace detip::native::modding::avatars {

// What an avatar's values say of it, as it's made and whenever they're set: `handle` is its object's (game_objects.h), and
// `place` whether that is an object of mod_avatar.h's rather than the game's.
void SetInteraction(uint32_t avatar, uint64_t handle, bool place, const fabric::content::AvatarValues& values);

// A cursor's tick, once the game has found what it targets (cursor/cursor_inst_tick.cpp): the avatar it's on.
void TickCursor(cursor::cursorInst_s* cursor);
// The handle of the place the cursor is on, or 0.
uint64_t PlaceUnder(const cursor::cursorInst_s* cursor);
// The cursor's move with nothing of the game's to target (cursor/cursor_inst_move.cpp): sent to the place it's on when it
// moves towards it, and back to it as the stick rests, as the game does with its targets.
void DrawToPlace(const cursor::cursorInst_s* cursor, bool moved, float* x, float* z);

// The game's button prompts (ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.cpp). Each tick: the avatar's prompts on the
// buttons the game shows nothing on.
void TickPrompts(ui::uiButtonMenu_s* menu);
// Whether a button's action is a prompt of these, which goes to no object of the game's.
bool IsPrompt(const support::supportPinataActionExec_s* action);
bool IsPromptId(uint32_t action);
// Its text, as the button menu asks for it.
void PromptText(const support::supportPinataActionExec_s* action, char16_t* text, uint32_t size);
// Its button was pressed.
void PressPrompt(const support::supportPinataActionExec_s* action);

// One frame: the events of what happened since the last, fired where the scripts may do anything.
void FireInteractions();

}  // namespace detip::native::modding::avatars
