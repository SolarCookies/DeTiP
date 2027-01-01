#pragma once

// cursor_netsync, native: the cursor's net sync (stage 1 game/cursor/cursor_netsync.cpp) and the projected texture's
// set up with the two senders the retail build keeps beside it (cursor_projectedtexture.cpp). The class's net sync
// sets (cursorClassFuncInit) take the obj typedef signatures of game/obj/obj_types.h.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::platform::online {

struct liveSessionUser_s;
struct liveMsg_s;

}  // namespace detip::native::platform::online

namespace detip::native::cursor {

struct cursorProjectedTexture_s;

// cursor_netsync.cpp: the packs and the message handler set up
void cursorNetSyncInit();

// The create set
void cursorNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* pos);
void cursorNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* pos);
uint32_t cursorNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t cursorNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
obj::objInst_s* cursorNetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// The update set (its params size is cursorNetSyncGetToolActionParamsSize, the stage 1 name)
void cursorNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* pos);
void cursorNetSyncUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* pos);
uint32_t cursorNetSyncGetUpdateSize(const obj::objInst_s* inst);
uint32_t cursorNetSyncGetToolActionParamsSize(const obj::objNetSyncCreateParams_s* params);
obj::objInst_s* cursorNetSyncExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// The cursor's tick and its session key in a message
void cursorNetSyncInstTick(cursorInst_s* cursor);
uint32_t cursorNetSyncCompressCursorAndSceneTo(uint8_t* buffer, cursorInst_s* cursor, uint32_t bit);
uint32_t cursorNetSyncCompressCursorAndSceneFrom(const uint8_t* buffer, uint32_t bit, cursorInst_s** cursor);

// The cursor's live messages
void cursorNetSyncSendIgnoreListRemove(cursorInst_s* cursor, const obj::gameIdComplete_s* gameId);
void cursorNetSyncSendCycleTool(cursorInst_s* cursor, uint32_t forward);
void cursorNetSyncSendCursorLocks(cursorInst_s* cursor, uint32_t locked, avatar::avatarInst_s* avatar);
void cursorNetSync_meHandleCursorLocks(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorNetSyncSendToolAction(cursorInst_s* cursor, int32_t action, avatar::avatarInst_s* target, const ml::mlVec* pos, const void* data, uint32_t a, uint32_t b);
void cursorNetSyncSendBagCallout(cursorInst_s* cursor, int32_t callout, int32_t tag);
void cursorNetSyncHandleBagCallout(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
void cursorNetSyncSendSpadePos(cursorInst_s* cursor);
void cursorNetSyncSendSpadeEvent(cursorInst_s* cursor);
void cursorNetSync_meHandleCursorToolAction(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset);
uint32_t cursorNetSync_meMsgHandler(platform::online::liveSessionUser_s* sender, platform::online::liveMsg_s* msg, uint32_t msgOffset);

// cursor_projectedtexture.cpp
void cursorProjectedTextureInit(cursorInst_s* cursor, Ptr<cursorProjectedTexture_s>* texture, const uint8_t* aid);
void cursorNetSyncSendSparkleOrCloseTool(cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t mode);
void cursorNetSyncSendAreaAction(cursorInst_s* cursor, uint32_t action);

}  // namespace detip::native::cursor
