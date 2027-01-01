#pragma once

// entity_scenecontrol_pinata_script, native: the pinata script scene controller's functions (each marked with its
// guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_script_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataScriptClassFuncGet();
int32_t entitySceneControlPinataScriptRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataScriptRuntime_s* runtime);
int32_t entitySceneControlPinataScriptInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataScriptInst_s* inst);
void entitySceneControlPinataScript_meEntitySceneControlPinataScriptYoinkAvatar(entitySceneControlPinataScriptInst_s* inst, avatar::avatarInst_s* avatar);
void entitySceneControlPinataScript_meProcessAvatarListOnSerialise(entitySceneControlPinataScriptInst_s* inst);
void entitySceneControlPinataScript_meOnSceneBegin(entitySceneControlPinataScriptInst_s* inst);
void entitySceneControlPinataScript_meInstMessage(entitySceneControlPinataScriptInst_s* inst, obj::objMsg_s* msg);

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataScriptInstall();

// What the script commands read and write inline in the controller that started a script (pinatascriptInst_s.owner):
// the checkpoint the controller resumes at (runtime.scriptPosition, +0xA0) and whether it has ticked (+0xE0), which an
// autosave waits for. The guest uses the offsets whatever the owner is; only the script controller's scripts use these
// commands. Native only.
pinatascript::pinatascriptLabel_s* entitySceneControlPinataScriptOwnerGetCheckpoint(void* owner);
uint32_t entitySceneControlPinataScriptOwnerGetTicked(const void* owner);

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::entity {

// The pinata scripts queued for the next scene (entitySceneControlPinataScriptAddPendingScript's list at 0x83DBDC38):
// ten aids of 8 bytes, their count at +80; and the flag that runs the tutorial's script as the scene begins
// (0x83DBDC34). The level script's commands fill them (scene_pinata_script2), the script controller empties them as
// the scene begins.
uint8_t* entitySceneControlPinataScriptGetQueuedScriptAid(uint32_t index);
uint32_t* entitySceneControlPinataScriptGetQueuedScriptCount();
int32_t* entitySceneControlPinataScriptGetStartTutorial();

}  // namespace detip::native::entity
