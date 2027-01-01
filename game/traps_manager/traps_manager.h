#pragma once

// traps_manager, native: the traps manager (stage 1 game/traps_manager.cpp, traps_manager_autotraptable.cpp and
// traps_manager_escapetable.cpp). Each function is marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/traps_manager/traps_manager_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::live {

struct liveNetworkAddress_s;

}  // namespace detip::native::live

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::traps {

// The workspace (0x83D1DFB0 on the guest) and its traps list (trapData_s, its +96). Native only.
trapsManagerWorkspace_s* trapsManagerGetWorkspace();
ds::dsList2_s* trapsManagerGetTraps();

// traps_manager.cpp
trapData_s* trapsManagerFindTrapAt(const ml::mlVec* pos, int32_t sceneId);
uint32_t trapsManagerCanTrapBeBaited(avatar::avatarInst_s* avatar);
void trapsManagerSceneEnded(app::appScene_s* scene);
void trapsManager_meLeavingSubGarden(int32_t sceneId);
uint32_t trapsManagerGetMaxTraps();
uint32_t trapsManagerGetNumberOfTrapsThatCanBeCreated(uint32_t sceneId);
float trapsManagerIsTrapHere(int32_t sceneId, const ml::mlVec* pos);
void meRemoveTrapData(trapData_s* trap);
void trapsManagerBaitRemovedFromScene(trapData_s* trap);
int32_t trapsManagerIsTrapOverlapping(const trapData_s* trap, const ml::mlVec* pos, float radius);
void trapsManagerInit();
void trapsManagerTick();
void trapsManagerAddTrap(avatar::avatarInst_s* avatar);
trapData_s* trapsManagerCreateTrapData(int32_t trapTag, int32_t baitTag, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t sceneId);
void trapsManagerBaitTrap(avatar::avatarInst_s* avatar, avatar::avatarInst_s* bait);
uint32_t trapsManagerAnimalWalksIn(avatar::avatarInst_s* avatar, avatar::avatarInst_s* animal);
int32_t trapsManagerTrapClosing(avatar::avatarInst_s* avatar);
int32_t trapsManagerTrapReadyToBeSent(avatar::avatarInst_s* avatar, uint32_t waiting, uint32_t force);
void trapsManagerReCreateTrapsInScene(app::appScene_s* scene);
int32_t trapsManager_Serialise(serialise::serialiseStream_s* stream, trapsManagerWorkspace_s* workspace);
void meTrapTick(trapData_s* trap, uint32_t unused);
void meProcessExpiredTrap(trapData_s* trap);
int32_t trapsManagerWillAnimalBeTrapped(avatar::avatarInst_s* animal);
int32_t trapsManagerCanAnimalEscape(avatar::avatarInst_s* trapAvatar, avatar::avatarInst_s* animal);
int32_t meSendBackACrate(trapData_s* trap);
int32_t meSendBackAutoTrapCrate(trapData_s* trap);
float meIsTrapAvatarInList();
void meMarkDiggableUnderTrap(const trapData_s* trap);
int32_t trapData_Serialise(serialise::serialiseStream_s* stream, trapData_s* trap);
void trapsManagerNetSendTrapCatch(int32_t trapTag, int32_t animalTag, int32_t sceneId, const ml::mlVec* pos, uint32_t ready);
uint32_t trapsManagerNetSendBaitRemoved(avatar::avatarInst_s* trapAvatar, avatar::avatarInst_s* bait);
void trapsManagerNetHandleBaitRemoved(const uint8_t* msg, uint32_t size);
void trapsManagerNetHandleBaitTraps(const uint8_t* msg, uint32_t size, const live::liveNetworkAddress_s* from);
void trapsManagerNetHandleTrapCatch(const uint8_t* msg, uint32_t size);
int32_t trapsManagerNetHandleMessage(uint32_t unused, const uint8_t* msg, uint32_t size, const live::liveNetworkAddress_s* from);

// traps_manager_autotraptable.cpp
void trapsManagerAutoTrapTableInit(const char* aid, ds::dsList2_s* table);
int32_t trapsManagerAutoTrapTableCatchMeAnAnimal(ds::dsList2_s* table, int32_t sceneId, int32_t trapTag, int32_t bait);
void meFindAnimalsToChooseFrom(ds::dsList2_s* table, int32_t sceneId, int32_t trapTag, int32_t bait, ds::dsList2_s* choices, uint32_t* skipped, int32_t* liking);
int32_t meAdjustWeights(ds::dsList2_s* choices);

// traps_manager_escapetable.cpp
void trapsManagerEscapeTableInit(const char* aid, ds::dsList2_s* table);
int32_t trapsManagerEscapeTableCanThisAnimalEscapeFromTrap(ds::dsList2_s* table, avatar::avatarInst_s* animal, avatar::avatarInst_s* trap);
void trapsManagerNetPackTraps(uint8_t* buffer, uint32_t* bits, const trapsManagerWorkspace_s* workspace);
void trapsManagerNetSendPlaceTraps();
void trapsManagerNetSendReply(const live::liveNetworkAddress_s* address, uint32_t accepted, uint32_t placed);
void trapsManagerNetSendBaitTraps();
void trapsManagerNetUnpackTraps(const uint8_t* buffer, uint32_t* bits, int32_t slot);
void trapsManagerNetHandlePlaceTraps(const uint8_t* msg, uint32_t size, const live::liveNetworkAddress_s* from);
void trapsManagerNetHandleReply(const uint8_t* msg, uint32_t size);

}  // namespace detip::native::traps
