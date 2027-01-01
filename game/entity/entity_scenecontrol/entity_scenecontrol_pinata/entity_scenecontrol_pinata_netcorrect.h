#pragma once

// entity_scenecontrol_pinata_netcorrect, native: the pinata net correct scene controller's functions (each marked with
// its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netcorrect_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::live {

struct liveMsg_s;  // a received live message (stage 1 game/live)

}  // namespace detip::native::live

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataNetCorrectClassFuncGet();
void entitySceneControlPinataNetCorrectAddObject(avatar::avatarInst_s* avatar, int32_t state, uint32_t key);
void entitySceneControlPinataNetCorrectHandleAvatarMsg(avatar::avatarInst_s* avatar, live::liveMsg_s* msg, uint32_t size);
void entitySceneControlPinataNetCorrectHandleActorMsg(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t size);

// The net correct controller in play (the guest's at 0x83DBDC28) and the flag set while a corrected target is
// selected (0x83DBDC2C), this module's globals (native only, unmarked).
entitySceneControlPinataNetCorrectInst_s*& entitySceneControlPinataNetCorrectGetController();
int32_t* entitySceneControlPinataNetCorrectGetSelectingTarget();

// The class's getter handed to the class table (native only, unmarked). The class has no serialiser of its own.
void entitySceneControlPinataNetCorrectInstall();

}  // namespace detip::native::entity::scenecontrol
