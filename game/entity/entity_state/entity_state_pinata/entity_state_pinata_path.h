#pragma once

// entity state pinata path, native: the functions of the path state (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_path.cpp and entity_state_pinata_path_netsync.cpp)
// that other files call: its class table, which the walk path, fly path and climb states start from, its mode change,
// its step, its transition code and its serialisers.

#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_path_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_state_pinata_path.cpp
void entityStatePinataPath_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityStatePinataPathClassFuncGet();
void entityStatePinataPathClassFuncInit(actor::actorStateFunc_s* funcs);
uint32_t entityStatePinataPathMessageHandler(obj::objInst_s* inst, obj::objMsg_s* msg);
void entityStatePinataPath_meProcessTransitionMsg(entityStatePinataPathInst_s* state, entityMsgStateTransition_s* msg);
void entityStatePinataPath_meSetModeX(entityStatePinataPathInst_s* state, entityBodyPinataInst_s* body, int32_t mode);
uint32_t entityStatePinataPathPreAnim(entityStatePinataPathInst_s* state, pad::padInfo_s* pad);
int32_t entityStatePinataPathAnimData_Serialise(serialise::serialiseStream_s* stream, entityStatePinataPathAnimData_s* animData);
int32_t entityStatePinataPathInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataPathInst_s* state);
void entityStatePinataPathSerialiseInstall();  // native only: the path state's serialiser handed to the serialise module

// entity_state_pinata_path_netsync.cpp
uint32_t entityStatePinataPathNetSyncGetUpdateSize(const obj::objInst_s* inst);
void entityStatePinataPathNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* bitOffset);
void entityStatePinataPathNetSyncUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* bitOffset);
obj::objInst_s* entityStatePinataPathNetSyncExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::entity
