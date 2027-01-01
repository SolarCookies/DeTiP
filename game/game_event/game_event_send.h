#pragma once

// game_event_send, native: the game events (fights, mates, new residents, character lines and the like) built and
// handed to the pinata support's game event message, and the ones that arrive from the other machines (stage 1
// game/game_event/game_event_send.cpp). Callers name them in namespace game.

#include <cstdint>

#include "game/game_event/game_event_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::award {
struct awardId_s;
}  // namespace detip::native::award

namespace detip::native::live {
struct liveMsg_s;
}  // namespace detip::native::live

namespace detip::native::obj {
struct gameIdComplete_s;
}  // namespace detip::native::obj

namespace detip::native::player {
struct playerInst_s;
}  // namespace detip::native::player

namespace detip::native::ui {
struct uiLocTextArgList_s;
}  // namespace detip::native::ui

namespace detip::native::game {

// The answer of the alert an event makes, while the event is being sent: the word its caller's alert parameters point
// at (gameEventAlertParams_s.answer), where the alert writes its id. The original carries the pointer in the event's
// alert word 5; a native pointer does not fit an event word, so the sender keeps it beside the event for the length of
// the send, which reaches the alerts bar within the call. Null for an event sent without one.
uint32_t* gameEventGetSendingAnswer(const support::supportPinataGameEvent_s* event);

// Messages from the other machines.
void meHandleCharacterXuidEvent(live::liveMsg_s* msg, uint32_t size);
uint32_t gameEventNetSyncHandleMessage(uint32_t unused, live::liveMsg_s* msg, uint32_t size);
void gameEventSendMateRemote(live::liveMsg_s* msg, uint32_t size);
uint32_t meHandleCharacterSighting(live::liveMsg_s* msg, uint32_t size);

// The events.
void gameEventSendPinataScript(const award::awardId_s* award, uint32_t accepted, uint32_t unused);
uint32_t gameEventSendFight(avatar::avatarInst_s* first, avatar::avatarInst_s* second, uint32_t start, uint32_t winner, gameEventFightParams_s* params);
void gameEventSendMail(uint32_t unused, const void* subject, const void* body, const void* sentTime, const void* name, uint32_t sender, void* data, uint32_t flags);
void gameEventSendMate(avatar::avatarInst_s* a, avatar::avatarInst_s* b, avatar::avatarInst_s* baby, const obj::gameIdComplete_s* id, uint32_t send, const void* params);
void meGameEventSendMateLocal(avatar::avatarInst_s* a, avatar::avatarInst_s* b, avatar::avatarInst_s* baby, const obj::gameIdComplete_s* id, uint32_t counts, const void* params);
uint32_t gameEventSendNewResident(avatar::avatarInst_s* actor, uint32_t announce, gameEventCharacterParams_s* params, uint32_t send);
uint32_t gameEventSendEvolve(avatar::avatarInst_s* actor, uint32_t a, int32_t tag, gameEventAlert_s* alert);
uint32_t gameEventSendPlayerLevelChange(uint32_t level, player::playerInst_s* player, uint32_t announce, uint32_t show);
void gameEventSendEggDeliveryAlert(avatar::avatarInst_s* egg);

// The character lines.
const gameEventCharacterLine_s* gameEventCharacterTableGetLine(uint32_t line);
uint32_t gameEventSendCharacter(uint32_t character, const uint8_t* aid, avatar::avatarInst_s* avatar, gameEventCharacterParams_s* params, void* subject, ui::uiLocTextArgList_s* args, uint32_t c, int32_t d, uint32_t e, int32_t f, uint32_t g);
uint32_t gameEventSendCharacterFromTableEx(uint32_t character, uint32_t line, uint32_t index, avatar::avatarInst_s* avatar, void* ingame, void* subject, gameEventPipFunc callback, void* context, ui::uiLocTextArgList_s* args, uint32_t show, uint32_t c, uint32_t keepActions, uint32_t keepOpen, uint32_t d, uint32_t extraActions, uint32_t user);
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);
uint32_t gameEventSendCharacterFromTablePipCallback(uint32_t character, uint32_t line, uint32_t unused1, void* ingame, uint32_t unused2, gameEventPipFunc callback, void* context, uint32_t user);
// The switch a growing plant's and the water meter's character lines are sent by (dword_82BA4C74, 1 to start): the
// loading border turns it off while it shows. Native only: the original reads and writes the word inline.
int32_t gameGetMatureEventsOn();
void gameSetMatureEventsOn(int32_t on);
uint32_t gameEventSendCharacterFromTableArgList(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, void* ingame, void* subject, ui::uiLocTextArgList_s* args, uint32_t keepOpen);
uint32_t gameEventSendCharacterFromTableWithPlayerLevelOverlay(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t level);
uint32_t gameEventSendCharacterFromTableArgListAButton(uint32_t unused1, uint32_t line, uint32_t unused2, void* ingame, uint32_t unused3, gameEventPipFunc callback, void* context, uint32_t unused4);
uint32_t gameEventSendCharacterFromTableWithArgs(uint32_t character, uint32_t line, uint32_t unused1, avatar::avatarInst_s* ingame, uint32_t unused2, uint32_t unused3, gameEventPipFunc callback, void* context, uint32_t extraActions, uint32_t user);
// Native only: a pip said by the character without a row of the table, as a row that waits for an answer is.
uint32_t gameEventSendCharacterPip(uint32_t character, const uint8_t* aid, avatar::avatarInst_s* ingame, uint32_t user);

}  // namespace detip::native::game
