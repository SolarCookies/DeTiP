#pragma once

// game_event, native: the records the game events are built from (stage 1 game/game_event): the alert parameters a
// caller hands a sender, the character line table's rows and the record of its asset, and the mail event, whose two
// texts run past the 76 bytes of supportPinataGameEvent_s.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::game {

// gameEventId_e, the event types the senders store (supportPinataGameEvent_s.type).
inline constexpr uint32_t kGameEventPinataScript = 1;
inline constexpr uint32_t kGameEventCharacter = 2;
inline constexpr uint32_t kGameEventEvolve = 3;
inline constexpr uint32_t kGameEventFight = 4;
inline constexpr uint32_t kGameEventMail = 6;
inline constexpr uint32_t kGameEventMate = 8;
inline constexpr uint32_t kGameEventNewResident = 11;
inline constexpr uint32_t kGameEventPlayerLevelChange = 12;
inline constexpr uint32_t kGameEventFollowUp = 17;

// gameEventAlertParams_s (32 bytes on the guest): how an event's alert shows, as callers hand it to a sender, which
// copies it into the event's alert words. The answer is the word the alert the event makes writes its id to;
// supportPinataGameEvent_s's alert words can not carry a native pointer, so natively the sender keeps it beside the
// event while it is sent (gameEventGetSendingAnswer, game_event_send.h). The senders' callers name it after what they
// send (the aliases below).
struct gameEventAlertParams_s {
  uint32_t automatic;        // +0x00 shown at once, not queued
  uint32_t keepOpen;         // +0x04
  uint32_t timed;            // +0x08
  uint32_t dismissable;      // +0x0C
  uint32_t viewedCancelled;  // +0x10
  Ptr<uint32_t> answer;      // +0x14
  uint32_t returnMode;       // +0x18
  uint32_t unknown_1C;       // +0x1C
};

// The record under the names the senders' callers give it: a character's line (gameEventSendCharacter and the new
// resident event), a fight's alert (gameEventSendFight) and an evolution's (gameEventSendEvolve).
using gameEventCharacterParams_s = gameEventAlertParams_s;
using gameEventFightParams_s = gameEventAlertParams_s;
using gameEventAlert_s = gameEventAlertParams_s;

// The pip finished callback a character line passes on: the context, the result and its value (as the pip calls it,
// ui_xui_ingame_pip_types.h uiPipFinishedFunc3).
using gameEventPipFunc = void (*)(void* context, uint32_t result, uint32_t value);

// gameEventCharacterLine_s (56 bytes): a row of the character line table (gameEventCharacterTableInit). No pointers,
// the same in both pointer modes.
struct gameEventCharacterLine_s {
  uint32_t pip;               // +0x00 the line shows as a pip, not as a character event
  uint32_t alwaysShow;        // +0x04 shown at once
  uint32_t eventArg;          // +0x08 the character event's last word
  uint32_t unknown_0C;        // +0x0C left clear by the table
  uint8_t aid[8];             // +0x10 assetId_s of the line's text; zero to pick one from aidList
  uint8_t aidList[8];         // +0x18 assetId_s of a list of texts
  int32_t doneStat;           // +0x20 a player stat that, once set, stops the line (9194: the host's)
  int32_t firstTimeStat;      // +0x24 the line shows at once while this player stat is clear
  int32_t setStat;            // +0x28 set once the line is sent (9194: sent to the host as message 647)
  int32_t clearStat;          // +0x2C cleared once the line is sent
  uint32_t disabled;          // +0x30
  uint32_t unknown_34;        // +0x34
};

static_assert(sizeof(gameEventCharacterLine_s) == 56 && offsetof(gameEventCharacterLine_s, aid) == 16 && offsetof(gameEventCharacterLine_s, disabled) == 48);

// gameEventCharacterTableRow_s: a row of the character line table's asset (aid_xlsdata_pinata_events_character,
// installed as content/xlsdata/<name>.csv, a column of the same name per field; docs/native_install.md 10.4). The
// xlsdata loader fills these; gameEventCharacterTableInit takes a row while its line id counts up from 0.
struct gameEventCharacterTableRow_s {
  uint32_t lineId;        // column lineId
  uint32_t pip;           // pip
  uint32_t alwaysShow;    // alwaysShow
  uint32_t eventArg;      // eventArg
  uint8_t aid[8];         // lineAsset: the line's text, zero for none (then one of aidList's)
  uint8_t aidList[8];     // lineAssetList: an aidlist of texts, zero for none
  int32_t doneStat;       // doneStat
  int32_t firstTimeStat;  // firstTimeStat
  int32_t setStat;        // setStat
  int32_t clearStat;      // clearStat
  uint32_t disabled;      // disabled
};

// gameEventCharacterTable_s: the open character line table asset, the data assetManOpen gives for it.
struct gameEventCharacterTable_s {
  std::vector<gameEventCharacterTableRow_s> rows;
};

// The character line table: 270 rows.
inline constexpr uint32_t kGameEventCharacterLines = 270;

// gameEventMail_s: the mail event (type 6): five fields, then the sent time and the sender's name, 16 bytes each (the
// guest's event at +56 and +72, past the end of supportPinataGameEvent_s).
inline constexpr uint32_t kGameEventMailTextSize = 16;
struct gameEventMail_s {
  uint32_t type;                                  // +0x00 kGameEventMail
  uint32_t alert[support::kGameEventAlertWords];  // +0x04
  support::supportPinataGameEventField_u fields[5];  // +0x24 subject, body, sender, data, flags
  uint8_t sentTime[kGameEventMailTextSize];       // +0x38
  uint8_t name[kGameEventMailTextSize];           // +0x48
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(gameEventAlertParams_s) == 32 && offsetof(gameEventAlertParams_s, answer) == 0x14);
static_assert(sizeof(gameEventMail_s) == 88 && offsetof(gameEventMail_s, sentTime) == 56 && offsetof(gameEventMail_s, name) == 72);
#endif

}  // namespace detip::native::game
