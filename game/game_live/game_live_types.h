#pragma once

// game_live, native: the game's side of the live module (stage 1 game/game_live): its types. The guest keeps them in
// one block from 0x83A58FCC (the inbox handler of messages 457 to 460 first) to the game session at 0x83A5A880;
// natively each part is its own allocation behind an accessor (game_live.h).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/game_live/game_live_search_types.h"
#include "game/live/live_types.h"
#include "game/net/net_types.h"

namespace detip::native::game {

// gameLiveSearch_s: the contexts and properties a session search goes out with (the guest's at 0x83A58FD0), and the
// search values asset held open.
inline constexpr uint32_t kGameLiveSearchContexts = 4;
inline constexpr uint32_t kGameLiveSearchProperties = 2;
struct gameLiveSearch_s {
  platform::online::UserContext_s contexts[kGameLiveSearchContexts];        // +0x00
  platform::online::UserProperty_s properties[kGameLiveSearchProperties];   // +0x20
  Ptr<const gameLiveSearchValues_s> values;                                 // +0x50 the search values asset
  // The properties' 64 bit values align the struct to 8 bytes: 88 natively in 32 bit, the guest's next static is at
  // +0x58 too.
};

// gameLiveAnnouncement_s: one announcement of the wait for joining players (8 bytes): the announcing user's member
// key, the value it is about and its number.
struct gameLiveAnnouncement_s {
  int8_t key;              // +0x00
  uint8_t value;           // +0x01
  uint8_t unknown_02[2];   // +0x02
  uint32_t number;         // +0x04
};

// gameLiveMainWait_s: the wait for joining players (the guest's at 0x83A59028): its mode (0 idle, 1 waiting, 2
// closing), the announcements still awaited, the next number, the resend and closing timers, the announcements awaited
// and our own, and the waiting screen's handle (-1 for none).
inline constexpr int32_t kWaitIdle = 0;
inline constexpr int32_t kWaitWaiting = 1;
inline constexpr int32_t kWaitClosing = 2;
struct gameLiveMainWait_s {
  int32_t mode;            // +0x00
  int32_t count;           // +0x04
  uint32_t number;         // +0x08
  float resend;            // +0x0C
  float closing;           // +0x10
  ds::dsList2_s awaited;   // +0x14 gameLiveAnnouncement_s
  ds::dsList2_s own;       // +0x28 gameLiveAnnouncement_s
  uint32_t screen;         // +0x3C
};

// gameLiveSessionPropertiesState_s: the session properties' state machine (the guest's at 0x83A59068): its mode, the
// game mode context state 8 sets, the user it runs for, the QoS probe of the invite it joins, the session key it is
// about, the flag the inviting session's host argument is taken from (set while stopped), its UI scene, two timers
// (the resend and end timer, the state and leave timer), the end request (resending the end while set) and whether the
// session is hosted (set by the start, read as the end being allowed).
struct gameLiveSessionPropertiesState_s {
  int32_t mode;                               // +0x000
  platform::online::UserContext_s gameMode;   // +0x004
  uint32_t owner;                             // +0x00C
  live::liveQosInst_s qos;                    // +0x010
  uint8_t sessionKey;                         // +0xE3C
  uint8_t unknown_E3D[3];                     // +0xE3D
  uint32_t hostArgument;                      // +0xE40
  uint32_t uiScene;                           // +0xE44 -1 for none
  float resendTimer;                          // +0xE48
  float stateTimer;                           // +0xE4C
  uint32_t endRequested;                      // +0xE50
  uint32_t hosted;                            // +0xE54
};

// gameLiveSessionMode_e: a game live session's modes.
inline constexpr int32_t kGameLiveSessionIdle = 0;
inline constexpr int32_t kGameLiveSessionJoining = 1;
inline constexpr int32_t kGameLiveSessionStarting = 2;
inline constexpr int32_t kGameLiveSessionLobby = 3;
inline constexpr int32_t kGameLiveSessionActive = 4;
inline constexpr int32_t kGameLiveSessionShutdown = 5;

// gameLiveSession_s: the game's side of one live session (56 bytes, two by session key from the guest's 0x83A5A7A8):
// its key (100 for none), its instance, its mode, the leave and resend timers, the join kind packed for system link
// searches, the setup's kind, network (its host argument) and user, whether the member check is pending, whether this
// box was booted from the game, the setup's value and how it was invited (or the stat mode of an invite's join).
// Laid out as entity_scenecontrol_pinata_competition_pending.h's stand-in of session 1 has it.
inline constexpr uint32_t kGameLiveSessions = 2;
struct gameLiveSession_s {
  uint8_t key;                            // +0x00
  uint8_t unknown_01[3];                  // +0x01
  Ptr<live::liveSessionInst_s> session;   // +0x04
  int32_t mode;                           // +0x08 gameLiveSessionMode_e
  float timerA;                           // +0x0C the leave timer
  float timerB;                           // +0x10 the resend timer
  uint32_t unknown_14;                    // +0x14
  uint32_t joinKind;                      // +0x18
  uint32_t kind;                          // +0x1C the setup's kind
  uint32_t network;                       // +0x20 the setup's host argument
  uint32_t user;                          // +0x24
  uint32_t checkPending;                  // +0x28
  uint32_t booted;                        // +0x2C
  uint32_t value;                         // +0x30
  uint32_t invite;                        // +0x34
};

// gameLiveSessionSync_s: the co-op session sync (the guest's at 0x83A5A770): its state (1 begun), the join timer, the
// ids of its inbox handlers and the garden width's net pack.
struct gameLiveSessionSync_s {
  int32_t state;                    // +0x00
  float timer;                      // +0x04
  uint32_t gardenHandler;           // +0x08
  uint32_t joinHandler;             // +0x0C
  uint32_t avatarHandlerA;          // +0x10
  uint32_t avatarHandlerB;          // +0x14
  uint32_t sceneControllerHandler;  // +0x18
  net::netPackInst_s widthPack;     // +0x1C
};

// gameLiveSessionNet_s: what the game live session keeps beside the net packs (the guest's at 0x83DBE280): the system
// link session data's pack, the refresh timer of the dynamic properties (60 seconds) and the bytes the session may send
// each update.
struct gameLiveSessionNet_s {
  net::netPackInst_s sessionPack;   // +0x00
  float refreshTimer;               // +0x10
  uint8_t unknown_14[36];           // +0x14
  uint32_t sendBudget;              // +0x38
};

// gameLiveHandlers_s: the inbox handlers the game live session registers (the guest's words at 0x83A58FCC, 0x83A5A818
// and 0x83A5A81C), and the handlers gameLiveMainInit registers for the players, the audio and the game events, whose
// ids the guest keeps in those modules' statics (0x83DBED84, 0x83DBF954 and 0x83DBE27C).
struct gameLiveHandlers_s {
  uint32_t gameMode;    // messages 457 to 460
  uint32_t settings;    // messages 52 to 56 (the wait's announcements)
  uint32_t properties;  // messages 57 to 64
  uint32_t player;      // messages 314 to 329
  uint32_t audio;       // messages 392 to 394
  uint32_t gameEvent;   // messages 395 to 405
};

// gameLiveSessionInfo_s: a found session's data as the system link and Live unpacks leave it (the search's parse
// data): the host's gamertag, its XUID, the open slots, the game type and mode, the join kind, the garden value, the
// value band and the level.
inline constexpr uint32_t kGameLiveTagLength = 16;
struct gameLiveSessionInfo_s {
  char16_t tag[kGameLiveTagLength];  // +0x00
  uint64_t xuid;                     // +0x20
  uint32_t openSlots;                // +0x28
  uint32_t gameType;                 // +0x2C
  uint32_t gameMode;                 // +0x30
  uint32_t joinKind;                 // +0x34
  uint32_t level;                    // +0x38 the host's player level
  uint32_t valueBand;                // +0x3C its title category
  uint32_t gardenValue;              // +0x40 its garden value
};

// gameSession_s: the game session (the guest's at 0x83A5A880): its mode (gameSessionMode_e: 0 inactive, 1 preparing,
// 2 active, 3 deleting), its property flags (bit 0 keeps no host argument, bit 1 waits for live, bit 2 deletes when
// live ends), and the live session setup it keeps: the user, the kind (2 while a live game is joined), the value (the
// search list's choice), the private slots and the host argument. Field names as app_scene_pending.h's stand-in.
inline constexpr int32_t kGameSessionInactive = 0;
inline constexpr int32_t kGameSessionPreparing = 1;
inline constexpr int32_t kGameSessionActive = 2;
inline constexpr int32_t kGameSessionDeleting = 3;
struct gameSession_s {
  int32_t mode;           // +0x00
  uint32_t flags;         // +0x04
  uint32_t user;          // +0x08
  int32_t joinMode;       // +0x0C
  uint32_t choice;        // +0x10
  uint32_t privateSlots;  // +0x14
  uint32_t kind;          // +0x18 the host argument
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(gameLiveSearch_s, values) == 0x50 && sizeof(gameLiveAnnouncement_s) == 8 && sizeof(gameLiveMainWait_s) == 0x40);
static_assert(offsetof(gameLiveSessionPropertiesState_s, sessionKey) == 0xE3C && sizeof(gameLiveSessionPropertiesState_s) == 0xE58);
static_assert(sizeof(gameLiveSession_s) == 56 && sizeof(gameLiveSessionSync_s) == 0x2C && offsetof(gameLiveSessionNet_s, sendBudget) == 0x38);
static_assert(offsetof(gameLiveSessionInfo_s, level) == 0x38 && offsetof(gameLiveSessionInfo_s, gardenValue) == 0x40 && sizeof(gameLiveSessionInfo_s) == 72 && sizeof(gameSession_s) == 0x1C);
#endif

}  // namespace detip::native::game
