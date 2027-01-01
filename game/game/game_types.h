#pragma once

// game, native (stage 2): the structures of the game module's core services (stage 1 game/game/game_types.h): the game
// ids objects share across boxes and saves (kept in per session storages of 50 ids a unit) and the patch up tasks that
// wait for an id's owner, the system notification listeners, the asset reference tables and the global ids. The game
// id itself (gameIdComplete_s), an object's id instance and its parameters are obj's (game/obj/obj_types.h); obj names
// the complete id's +3 unknown_03 (stage 1's save count) and its +4 save (stage 1's session index).

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/net/net_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::game {

// The box key of an id made on this box.
inline constexpr uint8_t kGameIdKeyLocal = 0xFF;

// gameIdStorageUnit_s: the ids of a storage whose number falls below upperLimit, 50 numbers a unit (gameIdMasterInit,
// meGameIdWorkspaceStorageAdd), linked after the sentinel.
struct gameIdStorageUnit_s {
  uint32_t numOfItemsInUnit;      // +0x00
  int32_t upperLimit;             // +0x04 50, 100, ... 8200
  ds::dsLinkedListNode_s sentinel;  // +0x08 obj::gameIdInst_s nodes
};

inline constexpr uint32_t kGameIdStorageUnits = 164;
inline constexpr uint32_t kGameIdsPerUnit = 50;

// gameIdStorage_s: the ids of one box in one session (the name obj_pending.h gives stage 1's gameIdWorkspaceStorage_s).
struct gameIdStorage_s {
  uint32_t numOfItems;                             // +0x00
  gameIdStorageUnit_s units[kGameIdStorageUnits];  // +0x04
};

inline constexpr uint32_t kGameIdRemoteBoxes = 4;
inline constexpr uint32_t kGameIdSessions = 2;

// gameIdSessionStorage_s: this box's storage and each remote box's, once per session index.
struct gameIdSessionStorage_s {
  gameIdStorage_s localStorage;                       // +0x0000
  gameIdStorage_s remoteStorage[kGameIdRemoteBoxes];  // +0x0A44 by key
};

// gameIdWorkspace_s: the next id number, the id net pack and the storages (the guest's at 0x83D28F20).
struct gameIdWorkspace_s {
  uint16_t nextId;                                 // +0x0000
  uint8_t unknown_02[2];                           // +0x0002
  net::netPackInst_s netpack;                      // +0x0004
  gameIdSessionStorage_s sessions[kGameIdSessions];  // +0x0014 by the id's session index
};

// A patch up task's callback, told the owner once it is found, with the id and the task's context.
using gameIdPatchupCallback = void (*)(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* userData);

// gameIdPatchupTask_s: a wait for the object that owns an id (36 bytes on the guest).
struct gameIdPatchupTask_s {
  ds::dsLinkedListNode_s listNode;                    // +0x00
  obj::gameIdComplete_s idToMatch;                    // +0x08
  uint8_t unknown_0E[2];                              // +0x0E
  Ptr<Ptr<avatar::avatarInst_s>> matchedObj;          // +0x10 set to the owner once found
  Fn<gameIdPatchupCallback> onPatchupCallback;        // +0x14 (owner, id, context)
  Ptr<void> onPatchupCallbackContext;                 // +0x18
  float timeout;                                      // +0x1C seconds left before the task gives up
  float requestTimer;                                 // +0x20 seconds left before the owner is asked for again
};

// gameIdPatchup_s: the task list, linked after the sentinel (the guest's at 0x83D28F18).
struct gameIdPatchup_s {
  ds::dsLinkedListNode_s taskList;
};

// What a notification callback receives (built on gameNotifyTick's stack). (Laid out as app_pending.h has it.)
struct gameNotifyData_s {
  uint32_t data;        // +0x00 the notification's parameter
  uint32_t identifier;  // +0x04 the message id
  Ptr<void> userData;   // +0x08 the callback's context
};

using gameNotifyDataFunc = void (*)(const gameNotifyData_s* data);

// gameNotifyNode_s: one registered callback (stage 1's gameNotifyInst_s, 20 bytes on the guest; the name app and live
// give it).
struct gameNotifyNode_s {
  ds::dsLinkedListNode_s node;      // +0x00
  uint32_t msgFilter;               // +0x08 the message id it wants
  Fn<gameNotifyDataFunc> callback;  // +0x0C
  Ptr<void> userData;               // +0x10
};

// gameNotifyWorkUnit_s: the callbacks of one notification listener and its handle. (Laid out as app_pending.h has it.)
struct gameNotifyWorkUnit_s {
  ds::dsLinkedListNode_s requestListSentinel;  // +0x00 the callbacks, linked after the sentinel
  uint32_t handle;                             // +0x08 the listener, or 0
};

inline constexpr uint32_t kGameNotifyTypes = 4;  // gameNotifyType_MAX

// gameNotifyWorkspace_s: the listeners (the guest's at 0x83D2F5DC).
struct gameNotifyWorkspace_s {
  gameNotifyWorkUnit_s units[kGameNotifyTypes];
};

inline constexpr uint32_t kAssetRefLabelSize = 64;
inline constexpr uint32_t kAssetRefAidSize = 128;  // the room for an aid's text, its NUL included

// gameAssetRef_Link_Structure_s: one link of an asset reference table (aid_misc_*_gameassetref_*), a label and the aid
// it stands for (docs/native_install.md 10.4, Misc as native records): the json's links[i].label and links[i].aid.
struct gameAssetRef_Link_Structure_s {
  std::string aidLabel;  // at most 63 characters on the console
  std::string assetId;   // the aid's text, at most 127 characters
};

// gameAssetRefTable_s: an open asset reference table, the data assetManOpen gives for it: its links, which
// gameAssetRefRegisterNewAssetRef sorts by label.
struct gameAssetRefTable_s {
  std::vector<gameAssetRef_Link_Structure_s> links;
};

// gameAssetRef_s: one loaded asset reference table.
struct gameAssetRef_s {
  ds::dsLinkedListNode_s listData;  // +0x00
  int32_t numEntries;               // +0x08
  Ptr<gameAssetRefTable_s> table;   // +0x0C the asset's data
};

// A global id: 16 bytes unique across consoles (gameGlobalId_s), handled as bytes.
inline constexpr uint32_t kGlobalIdSize = 16;


#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(gameIdStorage_s) == 0xA44 && sizeof(gameIdSessionStorage_s) == 0x3354 && sizeof(gameIdWorkspace_s) == 0x66BC);
static_assert(sizeof(gameIdPatchupTask_s) == 0x24 && sizeof(gameNotifyNode_s) == 0x14 && sizeof(gameNotifyWorkUnit_s) == 0xC);
static_assert(sizeof(gameAssetRef_s) == 0x10 && offsetof(gameIdPatchupTask_s, timeout) == 0x1C);
#endif

}  // namespace detip::native::game
