#pragma once

// pinatascript_inst, native: a running pinata script: its reference lists (avatars by name, alerts, labels,
// subroutines and checkpoints), its task stack and the cutscene it may be playing (stage 1
// game/pinatascript/pinatascript_inst.cpp).

#include <cstdint>

#include "game/pinatascript/pinatascript_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::pinatascript {

uint32_t pinatascriptInstExecuteConditional(pinatascriptInst_s* inst, pinatascriptOp_s* op, pinatascriptOp_s* end);
uint32_t pinatascriptInstOpcodeNone(pinatascriptOp_s* op, pinatascriptInst_s* inst);
void pinatascriptInstAddAvatarById(pinatascriptInst_s* inst, avatar::avatarInst_s* avatar, const pinatascriptLabel_s* name, uint32_t value);
void meAddSubroutine(pinatascriptReflistInst_s* subroutines, const uint8_t* aid);
void pinatascriptInstRemoveAlert(pinatascriptInst_s* inst, uint32_t alert);
int32_t mePopCurrentTask(pinatascriptInst_s* inst);
avatar::avatarInst_s* pinatascriptInstGetAvatar(pinatascriptInst_s* inst, const pinatascriptLabel_s* name);
void meCleanUpCutscene(pinatascriptInst_s* inst, uint32_t setupCam);
void mePreProcessScript(pinatascriptOp_s* script, pinatascriptReflistInst_s* labels, pinatascriptReflistInst_s* subroutines, pinatascriptReflistInst_s* checkpoints);
pinatascriptInst_s* pinatascriptInstInitEx(const uint8_t* aid, app::appScene_s* scene, void* owner, pinatascriptReflistInst_s* avatars, uint32_t value, pinatascriptEndFunc endCallback, void* endCallbackData);
void pinatascriptInstRelease(pinatascriptInst_s* inst);
uint32_t meExecuteCurrentTask(pinatascriptInst_s* inst);
int32_t pinatascriptInstTick(pinatascriptInst_s* inst);
void pinatascriptInstCallSubroutine(pinatascriptInst_s* inst, const uint8_t* aid);
void meSetupCursorCamPostCutscene(cam::camVirt_s* camera, app::appScene_s* scene);

// The fields the script controller reads and writes inline (native only; the controller's pending header declares
// them): whether the script is finished (also its pause, +12), the command running (+20), the checkpoints (+44) and
// the cutscene playing (+68).
uint32_t* pinatascriptInstPaused(pinatascriptInst_s* inst);
Ptr<pinatascriptOp_s>* pinatascriptInstPosition(pinatascriptInst_s* inst);
pinatascriptReflistInst_s* pinatascriptInstGetLabels(pinatascriptInst_s* inst);
cutscene::cutsceneStackNode_s* pinatascriptInstGetCutscene(pinatascriptInst_s* inst);

// Not part of the original game: a trace of what the running scripts do, for following a tutorial script through a test
// run (--script-trace, docs/native_missions.md). Each label reached (once while a loop keeps passing it), subroutine
// called and command that is not flow control is logged as "script <name>: <command>". Off by default.
void pinatascriptInstSetTrace(bool on);

}  // namespace detip::native::pinatascript
