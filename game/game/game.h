#pragma once

// game, native (stage 2): the functions of the game module's core services (stage 1 game/game): game ids and their
// patch up tasks, system notifications, profile settings, asset reference tables and global ids, by the file they
// mirror, and the accessors of the module's globals other modules reach.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/game/game_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::game {

// The id workspace (0x83D28F20), its patch up tasks (0x83D28F18), the notification listeners (0x83D2F5DC) and the
// first asset reference table (0x82C3AF0C), each made cleared on first use.
gameIdWorkspace_s* gameIdGetWorkspace();
gameIdPatchup_s* gameIdGetPatchup();
gameNotifyWorkspace_s* gameNotifyGetWorkspace();
Ptr<gameAssetRef_s>* gameAssetRefGetFirst();

// The id net pack (the workspace's +4) and this box's and a remote box's storage of a session index.
net::netPackInst_s* gameIdGetPack();
gameIdStorage_s* gameIdWorkspaceGetLocalStorage(uint32_t save);
gameIdStorage_s* gameIdWorkspaceGetRemoteStorage(uint32_t save, int32_t key);

// game_id.cpp
void gameIdMasterTick();
void gameIdMasterInit();
void gameIdSetup(obj::gameIdInst_s* inst, const obj::gameIdParams_s* params, obj::objInst_s* owner);
int32_t meGameIdSessionIsRunning(const obj::gameIdComplete_s* id);
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t requestIfMissing, uint32_t skipDestroyed);
void gameIdWorkspaceStorageRemove(gameIdStorage_s* storage, obj::gameIdInst_s* inst);
avatar::avatarInst_s* meFindOwnerInAnySession(const obj::gameIdComplete_s* id);
void gameIdGenerate(obj::gameIdComplete_s* id);
int32_t gameIdInst_Serialise(serialise::serialiseStream_s* stream, obj::gameIdInst_s* inst);
int32_t gameIdComplete_Serialise(serialise::serialiseStream_s* stream, obj::gameIdComplete_s* id);
void gameIdCompleteMarkForSave(obj::gameIdComplete_s* id);
void meGameIdWorkspaceStorageAdd(gameIdStorage_s* storage, obj::gameIdInst_s* inst);

// game_id/game_id_patchup.cpp
gameIdPatchupTask_s* gameIdPatchupAddTask(const obj::gameIdComplete_s* id, Ptr<avatar::avatarInst_s>* slot, gameIdPatchupCallback callback, void* userData);
void gameIdPatchupCancelTask(gameIdPatchupTask_s* task);
int32_t meGameIdPatchupRemoveTaskThorough(avatar::avatarInst_s* avatar);

// game_globalid.cpp
int32_t gameGlobalIdAreEqual(const uint8_t* a, const uint8_t* b);
int32_t gameGlobalId_Serialise(serialise::serialiseStream_s* stream, uint8_t* id);

// game_notify.cpp
void gameNotifyTick();
void gameThreadMsgPinataCheckPostbox();
void gameNotifyCallbackInit(Ptr<gameNotifyNode_s>* node, uint32_t type, uint32_t msgFilter, gameNotifyDataFunc callback, void* userData);

// game_defaults.cpp
int32_t meGetSetting(uint32_t userIndex, uint32_t setting, uint32_t* output);

// game_asset/game_asset_ref.cpp
void gameAssetRefInit();
int32_t gameAssetRefGetAidString(const char* label, char* aidText);
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);
void gameAssetRefRegisterNewAssetRef(const char* aid);

}  // namespace detip::native::game
