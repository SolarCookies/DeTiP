#pragma once

// player, native (stage 2): the player module's structures (stage 1 game/player/player_types.h and the offsets its
// files read): the player instances and the workspace that tracks them, a player's history, alerts, conversations,
// confiscated tools, wildcard cards, most valuable pinata lists and profile, the award script state and the messages a
// player is sent. Same field order as the guest, little endian, every guest address a Ptr, so in 32 bit pointer mode
// the sizes and offsets are the guest's (checked at the end).

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/native_ptr.h"
#include "game/award/award_types.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_label_types.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::app {

struct appScene_s;  // a scene (game/scene/scene_types.h)

}  // namespace detip::native::app

namespace detip::native::challenge {

struct challengeRequirementInst_s;  // a player's challenge requirements (stage 1 game/challenge_requirement_inst.cpp)

}  // namespace detip::native::challenge

namespace detip::native::desc {

struct descList_s;  // a save's description, the list its components are added to (stage 1 game/desc)

}  // namespace detip::native::desc

namespace detip::native::pinatascript {

struct pinatascriptPlayerStatInst_s;      // a player's script stats (stage 1 game/pinatascript)
struct pinatascriptPlayerActivityInst_s;  // a player's activities (stage 1 game/pinatascript)

}  // namespace detip::native::pinatascript

namespace detip::native::ui {

struct uiGameAlertSaved_s;                  // a saved alert (stage 1 game/ui)
struct uiGameShopUnlockablesManagerInst_s;  // a profile's shop unlockables (stage 1 game/ui)

}  // namespace detip::native::ui

namespace detip::native::player {

struct playerInst_s;

// ---------------------------------------------------------------------------------------------------------------------
// The workspace (player_main.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// playerInstWorkspace_s: the players (the guest's at 0x83DBED4C). The retail build adds justForFunFlag after the beta's
// tutorialFlag (playerInstIsLocal).
inline constexpr int kPlayerKeys = 4;
struct playerInstWorkspace_s {
  uint32_t initialised;                       // +0x00
  Ptr<playerInst_s> localPlayer;              // +0x04
  Ptr<playerInst_s> players[kPlayerKeys];     // +0x08 by key
  Ptr<playerInst_s> tutorialPlayer;           // +0x18
  uint32_t highestLevel;                      // +0x1C
  uint32_t highestScore;                      // +0x20
  uint32_t highestCredits;                    // +0x24
  uint32_t lowestCredits;                     // +0x28
  float highestTime;                          // +0x2C
  uint32_t tutorialFlag;                      // +0x30
  uint32_t justForFunFlag;                    // +0x34
};

// playerParams_s: the player params asset (aid_misc_pinata_player_assetparams, tag "playerparams"), the data
// assetManOpen gives for it (docs/native_install.md 10.4, Misc as native records): the aids of the player assets as
// text, the json's fields of the same names (128 bytes each on the console; the asset's fifth text, an award
// requirements pattern, is read by no native reader yet).
struct playerParams_s {
  std::string levelTitles;    // the level titles' texts
  std::string levelPoints;    // the level points table
  std::string awardPoints;    // the award points
  std::string experienceBar;  // the experience bar's wedges a level (+384 on the console)
};

// playerLevelRow_s: a row of the level points table (the json's levels[i]): the points that reach the level and its
// category.
inline constexpr int32_t kPlayerTableLevels = 191;
struct playerLevelRow_s {
  uint32_t points;
  uint32_t category;
};

// playerLevelTable_s: the level points table (aid_misc_pinata_player_levelpoints, the asset playerparams names second,
// Me_282.pointsTable at 0x83DBED48), the data assetManOpen gives for it: a row a level from 0, row 191
// (kPlayerTableLevels) holding the points of the last level the table describes.
struct playerLevelTable_s {
  std::vector<playerLevelRow_s> levels;
};

// playerAwardPoints_s: the award points asset (aid_misc_pinata_player_awardspoints, the third asset playerparams names,
// Me_280.awardInfoData), the data assetManOpen gives for it: the points an award of each kind gives, then those of a
// played hour and of a played day (the json's byKind, hour and day).
inline constexpr uint32_t kAwardKinds = 7;
struct playerAwardPoints_s {
  uint32_t byKind[kAwardKinds];  // +0x00
  uint32_t hour;                 // +0x1C
  uint32_t day;                  // +0x20
};

// playerAwardScript_s: the award script state (Me_280.pendingAward at 0x83DBECC0, 136 bytes): set while an award's
// script runs, the player it runs for, the award, and the points an accepted award gives.
struct playerAwardScript_s {
  int32_t running;              // +0x00
  Ptr<playerInst_s> player;     // +0x04
  award::awardId_s award;       // +0x08
  uint32_t points;              // +0x80
  uint8_t unknown_84[4];        // +0x84
};

// playerAwardsWorkspace_s: Me_280 (0x83DBECB8): the award points asset and the award script state.
struct playerAwardsWorkspace_s {
  Ptr<const playerAwardPoints_s> awardInfoData;  // +0x00
  uint8_t unknown_04[4];                         // +0x04
  playerAwardScript_s pendingAward;              // +0x08
};

// ---------------------------------------------------------------------------------------------------------------------
// A player's parts
// ---------------------------------------------------------------------------------------------------------------------

// playerInstTime_s: the seven play time counters (28 bytes, playerInstTime_Serialise; playerTick runs them).
struct playerInstTime_s {
  float playedPinataSecs;                    // +0x00 the clock's seconds played
  float playedRealSecs;                      // +0x04 garden seconds at the scene's speed, stopped while it pauses
  float playedRealSecsCouchSocial;           // +0x08 garden seconds while the cursors have a world
  float playedRealSecsOnline;                // +0x0C garden seconds in a live session
  float playedRealSecsOnlineFullGarden;      // +0x10 garden seconds in a live session of four players
  float playedRealSecsLongestSessionOnline;  // +0x14 the longest current session reached
  float playedRealSecsCurrentSessionOnline;  // +0x18 garden seconds in the current live session
};

// playerHistory_Unit_s: one event's count (playerHistory_Unit_Serialise), the units kept sorted by id, then tag.
struct playerHistory_Unit_s {
  int32_t id;      // +0x00 playerHistoryId_e
  uint32_t count;  // +0x04
  int32_t tag;     // +0x08 supportPinataTag_e
};

// playerHistory_Search_s: what the binary search looks for; a tag of 1 matches any tag.
struct playerHistory_Search_s {
  int32_t eventId;  // +0x00
  int32_t tag;      // +0x04
};

// playerHistory_s: a player's history (4 bytes, owned through the player's +64): the event list.
struct playerHistory_s {
  Ptr<ds::dsList_s> events;  // playerHistory_Unit_s blocks
};

// playerSaveEvents_s: what playerInstSaveToProfile gives meSaveEvents for each history unit: the description, and a
// mask whose bit 0x20 leaves the history out.
struct playerSaveEvents_s {
  Ptr<desc::descList_s> desc;  // +0x00
  uint32_t mask;               // +0x04
  uint32_t unknown_08;         // +0x08
};

// playerAlertEntry_s: an entry of a player's alerts (8 bytes): the saved alert's size and the alert, owned.
struct playerAlertEntry_s {
  uint32_t size;                         // +0x00
  Ptr<ui::uiGameAlertSaved_s> savedAlert;  // +0x04
};

// playerAlerts_s: a player's alerts (8 bytes, the profile's +32): the entries and how many of the counted kind (5, the
// mail) it holds.
struct playerAlerts_s {
  Ptr<ds::dsList_s> items;  // +0x00 playerAlertEntry_s blocks
  uint32_t mailCount;       // +0x04
};

// playerConversationsItem_s: one line heard (132 byte blocks of the lists).
struct playerConversationsItem_s {
  char loctextId[128];  // +0x00 assetId_s text
  int32_t talkerTag;    // +0x80 supportPinataTag_e
};

// playerConversations_s: the lines a player heard (the profile's +28); retail keeps both lists inline
// (playerConversations_Serialise gives 40 bytes).
struct playerConversations_s {
  ds::dsList2_s speechbubbleItems;  // +0x00
  ds::dsList2_s pipItems;           // +0x14
};

// playerToolConfiscated_s: one tool's state (12 bytes, eight from the player's +7800).
inline constexpr uint32_t kPlayerTools = 8;
struct playerToolConfiscated_s {
  uint32_t confiscated;     // +0x00
  uint32_t downGraded;      // +0x04
  float timeUntilReturned;  // +0x08 seconds left
};

// playerWildcardCard_s: a wildcard card (76 bytes): the player time its pinata's name is kept until, the name (64
// characters as a hex string), and set when an earlier card holds the same name.
inline constexpr uint32_t kWildcardHexBytes = 65;
struct playerWildcardCard_s {
  float expirePinataTimeInSecs;          // +0x00
  char hexString[kWildcardHexBytes];     // +0x04
  uint8_t unknown_45[3];                 // +0x45
  uint32_t counted;                      // +0x48
};

// playerWildcards_s: a player's wildcard cards (7684 bytes at the player's +68, saved as "vision"): 100 cards, how many
// distinct names they hold, and set when a card was added since they were counted. No code names the first 76 bytes;
// they are a card's size, and the card add's slot -1 (every card's time NaN or the float maximum) lands there.
inline constexpr uint32_t kWildcardCards = 100;
struct playerWildcards_s {
  playerWildcardCard_s unknown_00;                  // +0x0000
  playerWildcardCard_s cards[kWildcardCards];       // +0x004C
  uint32_t uniqueCount;                             // +0x1DFC
  uint32_t dirty;                                   // +0x1E00
};

// playerMVPFloatEntry_s: an entry's scores (8 bytes): a float one and an int one.
struct playerMVPFloatEntry_s {
  float floatTime;    // +0x00
  int32_t intValue;   // +0x04
};

// playerMVPEntry_s: an animal on a most valuable list (120 bytes): its global id, its complete game id, its scores, its
// name, its tag and its label.
inline constexpr uint32_t kMVPNameCharacters = 36;
struct playerMVPEntry_s {
  uint8_t globalId[16];                         // +0x00 gameGlobalId_s
  obj::gameIdComplete_s gameId;                 // +0x10
  uint8_t unknown_16[2];                        // +0x16
  playerMVPFloatEntry_s data;                   // +0x18 the float score and the score
  char16_t name[kMVPNameCharacters];            // +0x20 (72 bytes, saved as a block)
  int32_t tag;                                  // +0x68
  support::supportPinataLabelRawData_s label;   // +0x6C
  uint8_t unknown_76[2];                        // +0x76
};

// playerMVPList_s: one leaderboard's list (24 bytes): the best ten animals, and set once the list was first filled or
// its best was beaten.
inline constexpr uint32_t kMVPListLength = 10;
struct playerMVPList_s {
  ds::dsList2_s entries;               // +0x00 playerMVPEntry_s blocks
  uint32_t requiresLeaderboardUpdate;  // +0x14
};

// playerMVPInst_s: the lists of the 197 leaderboards (the profile's +48, 4728 bytes).
inline constexpr uint32_t kLeaderboards = 197;  // supportPinataLeaderboards_e count, also "none"
struct playerMVPInst_s {
  playerMVPList_s lists[kLeaderboards];
};

// playerMVPSavedList_s: a list as playerMVPSave writes it into a save's description (1204 bytes): its ten entries (the
// unused ones cleared) and its flag.
struct playerMVPSavedList_s {
  playerMVPEntry_s entries[kMVPListLength];  // +0x000
  uint32_t requiresLeaderboardUpdate;        // +0x4B0
};

// playerProfileWildcards_s: a profile's fixed wildcard flags (664 bytes at the profile's +52): a word per tag from the
// first usable tag (3), set when that species may come as a wildcard. The mate game also reads them as the romances of
// a species and the leaderboard stats entered.
inline constexpr uint32_t kProfileWildcardFlags = 166;
struct playerProfileWildcards_s {
  uint32_t flags[kProfileWildcardFlags];
};

// profileInst_s: a player's profile (playerProfileInst_s in the guest's serialiser, 732 bytes at the player's +7792):
// its random id, four words a load takes from the local player's profile, its script stats, the lines and alerts it
// has, its label, its most valuable pinatas, its wildcard flags, its save slot and garden width, its shop unlockables
// and its challenge requirements.
struct profileInst_s {
  uint8_t id[8];                                                 // +0x000 random bytes (XNetRandom), high word first
  uint32_t unknown_08;                                           // +0x008 1 when made
  uint32_t unknown_0C;                                           // +0x00C 1 when made
  uint32_t unknown_10;                                           // +0x010
  uint32_t unknown_14;                                           // +0x014
  Ptr<pinatascript::pinatascriptPlayerStatInst_s> stats;         // +0x018
  Ptr<playerConversations_s> conversations;                      // +0x01C
  Ptr<playerAlerts_s> alerts;                                    // +0x020
  support::supportPinataLabelRawData_s label;                    // +0x024 the player's label ("labeldata")
  uint8_t unknown_2E[2];                                         // +0x02E
  Ptr<playerMVPInst_s> mvp;                                      // +0x030
  playerProfileWildcards_s wildcards;                            // +0x034
  int32_t saveSlot;                                              // +0x2CC -1 for none
  int32_t gardenWidth;                                           // +0x2D0 -1 for none
  Ptr<ui::uiGameShopUnlockablesManagerInst_s> unlockables;       // +0x2D4
  Ptr<challenge::challengeRequirementInst_s> challengeReqs;      // +0x2D8 (1904 bytes on the guest)
};

// ---------------------------------------------------------------------------------------------------------------------
// The player
// ---------------------------------------------------------------------------------------------------------------------

// playerInst_s: a player (7828 bytes in retail, playerInstAlloc). Named by its serialiser's names where it saves them.
struct playerInst_s {
  uint8_t key;                                                    // +0x0000 the session key, signed (-1 for none)
  uint8_t unknown_0001[3];                                        // +0x0001
  uint32_t credits;                                               // +0x0004 chocolate coins
  uint32_t pointsValid;                                           // +0x0008
  uint32_t pendingPoints;                                         // +0x000C kept until the points are valid
  uint32_t points;                                                // +0x0010
  uint32_t level;                                                 // +0x0014
  uint32_t category;                                              // +0x0018 the level's category
  uint32_t permissions;                                           // +0x001C 0 none, 1 the starter stage, 2 full
  uint32_t updateTime;                                            // +0x0020 set while the player's time counts
  playerInstTime_s time;                                          // +0x0024
  Ptr<playerHistory_s> history;                                   // +0x0040
  playerWildcards_s vision;                                       // +0x0044
  ds::dsList2_s awardsGained;                                     // +0x1E48 award::awardId_s blocks ("awards" from here, 40 bytes)
  Ptr<award::awardManager_s> awMan;                               // +0x1E5C the awards it waits for; a local player's only
  uint32_t playedHours;                                           // +0x1E60
  uint32_t playedDays;                                            // +0x1E64
  uint32_t unknown_1E68;                                          // +0x1E68 cleared with a new game
  uint32_t update;                                                // +0x1E6C set while the played hours and days count
  Ptr<profileInst_s> profile;                                     // +0x1E70
  uint32_t gardenValue;                                           // +0x1E74 never below 0
  Ptr<playerToolConfiscated_s> toolConfiscated;                   // +0x1E78 kPlayerTools of them
  Ptr<pinatascript::pinatascriptPlayerActivityInst_s> activity;   // +0x1E7C
  uint32_t presenceMode;                                          // +0x1E80 the rich presence ("richPresenceState", 12 bytes)
  uint32_t presenceValue;                                         // +0x1E84 its level, 9999 for the just for fun player
  float presenceTimer;                                            // +0x1E88 seconds to the next presence update
  uint32_t flags;                                                 // +0x1E8C kPlayerFlagPartyMap
  uint32_t syncedFlag;                                            // +0x1E90 sent with the player's details
};

// playerInst_s.flags: the party map was opened by this player's box.
inline constexpr uint32_t kPlayerFlagPartyMap = 4;

// ---------------------------------------------------------------------------------------------------------------------
// The messages a player is sent (playerInstSendMessage)
// ---------------------------------------------------------------------------------------------------------------------

// An animal's records changed (160 stats reset, 290 value changed, 291 renamed, 325 the profile's value, with changed).
struct playerMsgAnimal_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> animal;
  int32_t changed;
};

// A script stat (645 increment or decrement, 646 query, 647 set or clear, 648 set): the stat and its value (or the
// increment's direction, or the query's answer).
struct playerMsgStat_s {
  obj::objMsg_s header;
  uint32_t stat;
  uint32_t value;
};

// An auto stat by tag (649 set, 652 increment or decrement, 653 query): the stat, the tag, and its value (or the
// direction, or the answer).
struct playerMsgAutoStat_s {
  obj::objMsg_s header;
  uint32_t stat;
  int32_t tag;
  uint32_t value;
};

// The activity list (650 add or remove: the activity, then nonzero to add; 651 query: the last activity answered).
struct playerMsgActivity_s {
  obj::objMsg_s header;
  uint32_t activity;
  int32_t add;
};

// A scene left (672).
struct playerMsgScene_s {
  obj::objMsg_s header;
  Ptr<app::appScene_s> scene;
};

// The permissions changed (702), sent to the scenes.
struct playerMsgPermissions_s {
  obj::objMsg_s header;
  Ptr<playerInst_s> player;
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes and offsets (stage 1 game/player).
static_assert(sizeof(playerInstWorkspace_s) == 0x38 && offsetof(playerInstWorkspace_s, tutorialPlayer) == 0x18 && offsetof(playerInstWorkspace_s, tutorialFlag) == 0x30);
static_assert(sizeof(playerAwardScript_s) == 136 && offsetof(playerAwardScript_s, points) == 128 && sizeof(playerAwardsWorkspace_s) == 0x90);
static_assert(sizeof(playerLevelRow_s) == 8 && sizeof(playerAwardPoints_s) == 36);
static_assert(sizeof(playerInstTime_s) == 28 && sizeof(playerHistory_Unit_s) == 12 && sizeof(playerHistory_Search_s) == 8 && sizeof(playerHistory_s) == 4);
static_assert(sizeof(playerAlertEntry_s) == 8 && sizeof(playerAlerts_s) == 8 && sizeof(playerConversationsItem_s) == 0x84 && sizeof(playerConversations_s) == 0x28);
static_assert(sizeof(playerToolConfiscated_s) == 12 && sizeof(playerWildcardCard_s) == 76 && offsetof(playerWildcardCard_s, counted) == 72);
static_assert(sizeof(playerWildcards_s) == 7684 && offsetof(playerWildcards_s, cards) == 76 && offsetof(playerWildcards_s, uniqueCount) == 7676 && offsetof(playerWildcards_s, dirty) == 7680);
static_assert(sizeof(playerMVPEntry_s) == 120 && offsetof(playerMVPEntry_s, data) == 24 && offsetof(playerMVPEntry_s, name) == 32 && offsetof(playerMVPEntry_s, tag) == 104 && offsetof(playerMVPEntry_s, label) == 108);
static_assert(sizeof(playerMVPList_s) == 24 && sizeof(playerMVPInst_s) == 4728 && sizeof(playerMVPSavedList_s) == 1204);
static_assert(sizeof(playerProfileWildcards_s) == 664 && sizeof(profileInst_s) == 732 && offsetof(profileInst_s, stats) == 24 && offsetof(profileInst_s, label) == 36);
static_assert(offsetof(profileInst_s, mvp) == 48 && offsetof(profileInst_s, wildcards) == 52 && offsetof(profileInst_s, saveSlot) == 716 && offsetof(profileInst_s, challengeReqs) == 728);
static_assert(sizeof(playerInst_s) == 7828 && offsetof(playerInst_s, time) == 36 && offsetof(playerInst_s, history) == 64 && offsetof(playerInst_s, vision) == 68);
static_assert(offsetof(playerInst_s, awardsGained) == 7752 && offsetof(playerInst_s, awMan) == 7772 && offsetof(playerInst_s, update) == 7788 && offsetof(playerInst_s, profile) == 7792);
static_assert(offsetof(playerInst_s, toolConfiscated) == 7800 && offsetof(playerInst_s, presenceMode) == 7808 && offsetof(playerInst_s, syncedFlag) == 7824);
static_assert(sizeof(playerMsgAnimal_s) == 12 && sizeof(playerMsgAutoStat_s) == 16 && sizeof(playerMsgScene_s) == 8);
#endif

}  // namespace detip::native::player
