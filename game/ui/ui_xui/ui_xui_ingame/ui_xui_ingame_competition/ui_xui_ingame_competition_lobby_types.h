#pragma once

// ui_xui_ingame_competition_lobby, native: the competition lobby (CompetitionLobby, 1372 bytes on the guest), its four
// player slots (XuiCompetitionLobbySlot, 560 bytes), the slot cursors, the avatar data a slot races with, the scrolly
// list entries the slots open, the competition scrolly list and the accessories list, and the live messages the lobby
// sends and reads. Each struct keeps the guest's fields in the guest's order; the sizes are asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/pinataactor/pinataactor_types_pending.h"
#include "game/scene/scene_misc_types.h"
#include "game/support/support_pinata_label_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_params_types.h"

namespace detip::native::live {
struct liveFriendsListInst_s;                  // a friends list (game/live/live_types.h, 19852 bytes on the guest)
using liveFriendsList_s = liveFriendsListInst_s;
struct liveMsgsInboxHandler_s;  // a registered live inbox handler
}  // namespace detip::native::live

namespace detip::native::pad {
struct padInfo_s;  // a virtual pad (stage 1 game/pad)
}  // namespace detip::native::pad

namespace detip::native::support {
struct supportPinataLabel_s;            // a label and its texture (support_pinata_label_types.h)
struct supportPinataTagGroup_Unit_s;    // an opened tag group (support_pinata_msg_types.h)
}  // namespace detip::native::support

namespace detip::native::ui {

struct uiCompetitionLobby_s;
struct JournalCursor_s;            // a journal cursor (JournalCursor, 72 bytes on the guest; the journal's conversion)

// The 200 bytes of avatar data a slot races with (XuiCompetitionLobbySlot::MakeRandomAvatarData fills them for an ai
// pinata, CompetitionLobby::SetPinataForSlot from a garden pinata).
inline constexpr uint32_t kCompetitionDragonParts = 9;
inline constexpr uint32_t kCompetitionDinosaurColours = 3;

struct uiCompetitionAvatarData_s {
  int32_t value;                                       // +0
  int32_t accessories[kCompetitionAccessorySlots];     // +4 the accessory tags (0 or 1904 for none)
  uint32_t accessoryColours[kCompetitionAccessorySlots];  // +28
  int32_t accessoryCount;                              // +52
  uint32_t colourA;                                    // +56 two bits of the model's colour block each
  uint32_t colourB;                                    // +60
  uint32_t colourC;                                    // +64
  int32_t variant;                                     // +68 -1 for none
  float scale[4];                                      // +72 x, y, z and the model's scale
  uint32_t reply497;                                   // +88 what the pinata answers to message 497 (a stats byte for an ai one)
  uint32_t homeFlags;                                  // +92
  uint32_t eventCount4;                                // +96
  uint32_t ageMs;                                      // +100
  uint32_t timeMs;                                     // +104
  uint32_t happiness;                                  // +108
  uint32_t eventCount23;                               // +112
  uint32_t statsWord;                                  // +116 the stats' +668, low half
  uint32_t statsFlag2300;                              // +120
  uint32_t canFly;                                     // +124
  uint32_t canSwimFast;                                // +128
  uint32_t statsFlag2296;                              // +132
  uint32_t statsFlag2304;                              // +136
  uint32_t statsFlag2308;                              // +140
  uint32_t statsFlag2312;                              // +144
  uint32_t dragonParts[kCompetitionDragonParts];       // +148 two bits each
  uint32_t dinosaurColours[kCompetitionDinosaurColours];  // +184
  uint32_t colourIndex;                                // +196 the dragon's or dinosaur's colour number
};

// The part of a slot sent whole as message 410 (its +192 to +480): its pinata's name, whether it has one, its tag,
// its ai judge, its avatar index and its avatar data.
inline constexpr uint32_t kCompetitionNameChars = 36;

struct uiCompetitionLobbySlotRecord_s {
  char16_t name[kCompetitionNameChars];  // +0 (slot +192)
  int32_t hasName;                       // +72
  int32_t tag;                           // +76 1 for none
  int32_t judge;                         // +80 the ai judge's tag (1 for every other state)
  uint32_t avatarIndex;                  // +84
  uiCompetitionAvatarData_s avatarData;  // +88
};

// A slot's cursor (84 bytes, four of them in the lobby from +548): the element it shows, the journal cursor moving it,
// hidden until its first move, the element it is on and was on, and that element's full transform.
struct uiCompetitionLobbyCursor_s {
  uiXuiHandle element;             // +0
  Ptr<JournalCursor_s> mover;      // +4
  int32_t hidden;                  // +8
  uiXuiHandle on;                  // +12
  uiXuiHandle wasOn;               // +16
  ml::mlMtx44 transform;           // +20
};

// XuiCompetitionLobbySlot (560 bytes): one player's slot of the lobby.
struct uiCompetitionLobbySlot_s {
  Ptr<uiCompetitionLobby_s> lobby;          // +0
  uint32_t index;                           // +4
  uiXuiHandle control;                      // +8 "playerSlot%u", whose visual holds the rest
  uiXuiHandle speakerPic;                   // +12
  uiXuiHandle itemPic;                      // +16 also the label image
  uiXuiHandle typePic;                      // +20
  uiXuiHandle pinataPic;                    // +24
  uiXuiHandle checkImage;                   // +28 the ready image
  uiXuiHandle figures[4];                   // +32 item picture, pinata picture and check backgrounds, the background
  Ptr<uiXuiHtmlText_s> html[7];          // +48 the slot's html texts
  uiXuiHandle playerItem;                   // +76 the player button
  uiXuiHandle playerPinata;                 // +80 the pinata button
  uiXuiHandle playerCheck;                  // +84 the ready button
  uiXuiHandle scrollyList;                  // +88 the element a scrolly list opens under
  Ptr<uiXuiScrollyList_s> list;             // +92 the open scrolly list, null for none
  uiXuiHandle numPlayersText;               // +96
  int32_t state;                            // +100 kCompetitionSlot*
  Ptr<const void> itemPicTexture;           // +104
  Ptr<const void> typePicTexture;           // +108
  Ptr<const void> pinataPicTexture;         // +112
  Ptr<const void> backgroundTexture;        // +116
  Ptr<const void> tickIcon;                 // +120
  Ptr<const void> crossIcon;                // +124
  Ptr<const void> inCompetitionIcon;        // +128
  int32_t ready;                            // +132 0 not ready, 1 ready, 2 launched
  uint32_t value;                           // +136 the value message 432 carries
  int32_t quitAsked;                        // +140
  int32_t bootAsked;                        // +144
  uint32_t unknown_94;                      // +148
  uint64_t xuid;                            // +152 the player's gamer id
  uint8_t user;                             // +160 the session member key, 255 for none
  uint8_t pad;                              // +161 the local pad, 255 for none
  uint8_t unknown_A2[2];
  Ptr<avatar::avatarInst_s> pinata;         // +164 the garden pinata the slot has picked
  Ptr<uiCompetitionLobbyCursor_s> cursor;   // +168 the cursor of a local user
  Ptr<ds::dsList2_s> pinataList;            // +172 the open pinata list's entries
  Ptr<ds::dsList2_s> playerList;            // +176 the open player list's entries
  uint32_t unknown_B4;                      // +180
  int32_t searchIndex;                      // +184 the search result shown, -1 whenever the slot changes state
  Ptr<support::supportPinataTagGroup_Unit_s> tagGroup;  // +188 the ai judge's tag group
  uiCompetitionLobbySlotRecord_s record;    // +192
  int32_t memberLeft;                       // +480 the slot's member was removed
  uint32_t sessionValue;                    // +484 a search result's kind or session
  uint32_t inviteSlot;                      // +488
  Ptr<support::supportPinataLabel_s> label; // +492
  live::liveSupportStringVerify_s verify;   // +496 the name sent for the live service to check (flags at its +56)
  uint8_t unknown_22C[4];
};

// XuiCompetitionLobbySlot states (its +100).
inline constexpr int32_t kCompetitionSlotEmpty = 1;
inline constexpr int32_t kCompetitionSlotHost = 2;
inline constexpr int32_t kCompetitionSlotAi = 3;
inline constexpr int32_t kCompetitionSlotFriend = 4;
inline constexpr int32_t kCompetitionSlotOpen = 5;
inline constexpr int32_t kCompetitionSlotOffline = 6;
inline constexpr int32_t kCompetitionSlotSendingInvite = 7;
inline constexpr int32_t kCompetitionSlotSearchResult = 8;
inline constexpr int32_t kCompetitionSlotInvitedFriend = 9;
inline constexpr int32_t kCompetitionSlotNew = 10;

// An entry of a slot's open scrolly list (36 bytes for a player list, 32 for a pinata list): the lobby, the slot and
// the user it belongs to, its three images (a taken marker, the picture, the owner's picture), whether the slot that
// took it comes first, the picked pinata (a pinata list) or the entry's kind (a player list: 1 empty, 3 ai, 4 a
// friend, 5 open), and the friend's index.
struct uiCompetitionLobbyListEntry_s {
  Ptr<uiCompetitionLobby_s> lobby;      // +0
  Ptr<uiCompetitionLobbySlot_s> slot;   // +4
  uint8_t user;                         // +8
  uint8_t unknown_09[3];
  Ptr<const void> images[3];            // +12
  uint32_t later;                       // +24
  union {
    Ptr<avatar::avatarInst_s> pinata;   // +28
    uint32_t kind;
  };
  uint32_t index;                       // +32
};

// The callbacks block a scrolly list is opened with: its selection changed, finished and third callback, whether it
// belongs to this box's user, three cleared words and the slot's search texture.
using uiCompetitionListSelChangedFunc = uint32_t (*)(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uiCompetitionLobbyListEntry_s* entry, uint32_t* out);
using uiCompetitionListFinishedFunc = uint32_t (*)(uint32_t reason, uint32_t a, uiCompetitionLobbyListEntry_s* entry);
using uiCompetitionListThirdFunc = uint32_t (*)(uint32_t a, uiCompetitionLobbyListEntry_s* entry);

struct uiCompetitionListCallbacks_s {
  Fn<uiCompetitionListSelChangedFunc> selChanged;  // +0
  Fn<uiCompetitionListFinishedFunc> finished;      // +4
  Fn<uiCompetitionListThirdFunc> third;            // +8 the gamer card, or none
  uint32_t mine;                                   // +12
  uint32_t unknown_10[3];                          // +16
  Ptr<const void> texture;                         // +28 the slot's holder of the lobby's data
};

// The wheel the lobby spins at the launch (the "Time" scene of the handle manager's +544 list): its picture (+472),
// the element it turns (+476), its timeline's element (+480), another element (+484) and whether the lobby uses it
// (+500).
struct uiCompetitionWheel_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle picture;    // +472
  uiXuiHandle rotating;   // +476
  uiXuiHandle timeline;   // +480
  uiXuiHandle other;      // +484
  uint8_t unknown_1E8[12];
  int32_t inUse;          // +500
};

// The session request the lobby queues on the competition session's requests (+612 of the session, a page list): its
// callback (CompetitionLobby_meShowAgain), the lobby and whether it is active. A freed block's queue node sits on its
// +4.
using uiCompetitionSessionRequestFunc = void (*)(uiCompetitionLobby_s* lobby);

struct uiCompetitionSessionRequest_s {
  Fn<uiCompetitionSessionRequestFunc> callback;  // +0, nonzero while the request is in use
  Ptr<uiCompetitionLobby_s> lobby;               // +4
  uint32_t active;                               // +8
};

// CompetitionLobby (1372 bytes, scene 92).
inline constexpr uint32_t kCompetitionSlots = 4;

struct uiCompetitionLobby_s {
  uiXuiScenePinata_s scene;
  int32_t offlineAllowed;                         // +472 offline players may join
  uint32_t type;                                  // +476 the competition type: 0 race, 1 show, 2 any
  int32_t live;                                   // +480 the lobby is online
  uint32_t joinSession;                           // +484 a session the lobby was opened to join
  uint8_t user;                                   // +488 this box's pad, 255 for none
  uint8_t unknown_1E9[3];
  int32_t selectedCursor;                         // +492 the slot whose cursor follows this box's focus
  int32_t holdMode;                               // +496 the lobby searches for competitions
  int32_t searchMode;                             // +500
  int32_t mode;                                   // +504
  Ptr<uiCompetitionLobbySlot_s> slots[kCompetitionSlots];  // +508
  int32_t selectedSlot;                           // +524 -1 for none
  uint8_t unknown_210[20];                        // +528
  uiCompetitionLobbyCursor_s cursors[kCompetitionSlots];   // +548
  Ptr<uiCompetitionLobbyCursor_s> padCursors[kCompetitionSlots];  // +884 the cursor of each pad
  uiXuiHandle statusBar;                          // +900 the waiting text
  uiXuiHandle typeUpArrow;                        // +904
  uiXuiHandle typeDownArrow;                      // +908
  uiXuiHandle tweakUpArrow;                       // +912
  uiXuiHandle tweakDownArrow;                     // +916
  uiXuiHandle refreshButton;                      // +920 asks whether to quit; the lobby's focus while holding
  uiXuiHandle topTweakUpArrow;                    // +924
  uiXuiHandle topTweakDownArrow;                  // +928
  uiXuiHandle topTypeUpArrow;                     // +932
  uiXuiHandle topTypeDownArrow;                   // +936
  uiXuiHandle tweakNumberBackground;              // +940
  uiXuiHandle raceBackground;                     // +944
  uiXuiHandle showBackground;                     // +948
  uiXuiHandle searchResultsUpArrow;               // +952
  uiXuiHandle searchResultsDownArrow;             // +956
  uiXuiHandle holdTargets[kCompetitionSlots];     // +960 the offline player buttons
  uiXuiHandle typeTitle;                          // +976
  uiXuiHandle typeDescription;                    // +980
  uiXuiHandle typePic;                            // +984
  uiXuiHandle refreshIcon;                        // +988 the search spinner
  uiXuiHandle howToIcon;                          // +992
  uiXuiHandle tweakTitle;                         // +996
  uiXuiHandle tweakNumber;                        // +1000
  uiXuiHandle tweakDescription;                   // +1004
  int32_t quitting;                               // +1008
  ds::dsList2_s changedSlots;                     // +1012 the slots changed while live, a word each
  uint32_t tweak;                                 // +1032
  Ptr<const void> typeImage;                      // +1036 the competition type's image
  Ptr<const uiCompetitionLobbyData_s> data;       // +1040 the ui params asset
  Ptr<uiCompetitionWheel_s> wheel;                // +1044
  float countdown;                                // +1048 the wheel's seconds left
  int32_t allReady;                               // +1052
  Ptr<uiXuiScenePinata_s> wheelPicture;           // +1056
  Ptr<live::liveFriendsList_s> friends;           // +1060
  uint32_t handlerSession;      // +1064 the inbox handle of messages 406 to 419 (0 for none)
  uint32_t handlerLobby;        // +1068 messages 420 to 422
  uint32_t handlerSystem;       // +1072 messages 11 to 26
  uint32_t handlerCompetition;  // +1076 messages 423 to 456
  uint32_t unknown_438;                           // +1080
  uint32_t savedAccept;                           // +1084 the accept ability while a scene covers the lobby
  uint32_t savedExit;                             // +1088
  int32_t showAgain;                              // +1092
  Ptr<uiCompetitionSessionRequest_s> search;      // +1096
  uint8_t unknown_44C[48];                        // +1100
  int32_t popupButtons;                           // +1148 -1 for none
  int32_t popup;                                  // +1152 -1 for none
  uint8_t unknown_484[64];                        // +1156
  scene::sceneMultiplayerWorkspace_s pads;        // +1220 the competition's pads (a racer's pad joins them)
  int32_t pendingInvite;                          // +1364 an invite scene waiting to be shown, -1 for none
  float keepAlive;                                // +1368 seconds to the next keep alive
};

// The lobby's modes (its +504).
inline constexpr int32_t kCompetitionLobbyModeAddingUsers = 3;
inline constexpr int32_t kCompetitionLobbyModeOffline = 4;
inline constexpr int32_t kCompetitionLobbyModeRunning = 5;
inline constexpr int32_t kCompetitionLobbyModeKickedAsked = 6;
inline constexpr int32_t kCompetitionLobbyModeQuitting = 6;
inline constexpr int32_t kCompetitionLobbyModeLaunching = 8;
inline constexpr int32_t kCompetitionLobbyModeKicked = 9;
inline constexpr int32_t kCompetitionLobbyModeLeaving = 10;

// The block the lobby is opened with: online, a session to join and its key, this box's pad and the hold mode.
struct uiCompetitionLobbyInit_s {
  int32_t live;          // +0
  uint32_t joinSession;  // +4
  uint32_t session;      // +8
  uint8_t user;          // +12
  uint8_t unknown_0D[3];
  int32_t holdMode;      // +16
};

// CompetitionScrollyList (628 bytes, scene 93): a scrolly list with its selection box after it.
struct uiCompetitionScrollyList_s {
  uiXuiScrollyList_s list;
  uiXuiHandle selectionBox;  // +624
};

// The live messages the lobby sends and reads (their data blocks as the original lays them out; a word the original
// stores byte by byte at an odd offset is a byte array holding it big endian).

// 409: a slot's ready state.
struct uiCompetitionMsgSlotReady_s {
  uint32_t slot;   // +0
  uint32_t state;  // +4
  uint8_t key;     // +8 the sender's session key
};

// 410: a slot's state (CompetitionLobby::_MeSyncSlot).
struct uiCompetitionMsgSlot_s {
  uint32_t slot;                          // +0
  int32_t state;                          // +4
  uint64_t xuid;                          // +8
  int32_t ready;                          // +16
  uiCompetitionLobbySlotRecord_s record;  // +20
  uint8_t user;                           // +308
  uint8_t sessionValue[4];                // +309 big endian
  uint8_t name[40];                       // +313 the gamer's name, 19 characters at most (at an odd offset)
  uint8_t word488[4];                     // +353 big endian
};

// 413: a slot's avatar data and its player's label (CompetitionLobby::_MeSyncAvatarData).
struct uiCompetitionMsgAvatarData_s {
  uiCompetitionLobbySlotRecord_s record;  // +0
  support::supportPinataLabelRawData_s label;  // +288 the player's label
  uint8_t key;                            // +298 the sender's session key
};

// 58: the host asked to add an offline player (CompetitionLobby::_MeAskHostToAddPlayer).
struct uiCompetitionMsgAddPlayer_s {
  uint8_t bytes[128];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiCompetitionAvatarData_s) == 200 && offsetof(uiCompetitionAvatarData_s, reply497) == 88 && offsetof(uiCompetitionAvatarData_s, colourIndex) == 196);
static_assert(sizeof(uiCompetitionLobbySlotRecord_s) == 288 && offsetof(uiCompetitionLobbySlotRecord_s, avatarData) == 88);
static_assert(sizeof(uiCompetitionLobbyCursor_s) == 84);
static_assert(sizeof(uiCompetitionLobbySlot_s) == 560 && offsetof(uiCompetitionLobbySlot_s, state) == 100 && offsetof(uiCompetitionLobbySlot_s, xuid) == 152);
static_assert(offsetof(uiCompetitionLobbySlot_s, pinata) == 164 && offsetof(uiCompetitionLobbySlot_s, record) == 192 && offsetof(uiCompetitionLobbySlot_s, label) == 492);
static_assert(offsetof(uiCompetitionLobbySlot_s, verify) == 496);
static_assert(sizeof(uiCompetitionLobbyListEntry_s) == 36 && offsetof(uiCompetitionLobbyListEntry_s, pinata) == 28);
static_assert(sizeof(uiCompetitionListCallbacks_s) == 32);
static_assert(offsetof(uiCompetitionWheel_s, inUse) == 500);
static_assert(sizeof(uiCompetitionSessionRequest_s) == 12 && sizeof(uiCompetitionScrollyList_s) == 628);
static_assert(sizeof(uiCompetitionLobby_s) == 1372 && offsetof(uiCompetitionLobby_s, slots) == 508 && offsetof(uiCompetitionLobby_s, cursors) == 548);
static_assert(offsetof(uiCompetitionLobby_s, padCursors) == 884 && offsetof(uiCompetitionLobby_s, holdTargets) == 960 && offsetof(uiCompetitionLobby_s, quitting) == 1008);
static_assert(offsetof(uiCompetitionLobby_s, tweak) == 1032 && offsetof(uiCompetitionLobby_s, friends) == 1060 && offsetof(uiCompetitionLobby_s, search) == 1096);
static_assert(offsetof(uiCompetitionLobby_s, popup) == 1152 && offsetof(uiCompetitionLobby_s, pads) == 1220 && offsetof(uiCompetitionLobby_s, pendingInvite) == 1364);
static_assert(sizeof(uiCompetitionMsgSlot_s) == 360 && offsetof(uiCompetitionMsgSlot_s, user) == 308);
static_assert(sizeof(uiCompetitionMsgAvatarData_s) == 300);
#endif

}  // namespace detip::native::ui
