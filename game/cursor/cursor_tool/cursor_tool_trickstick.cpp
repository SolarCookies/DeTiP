// cursor_tool_trickstick, native: the trick stick tool: pointed at a resident animal it takes it as the stick's animal,
// and the cursor's new target is sent with the tool's skin (stage 1
// game/cursor/cursor_tool/cursor_tool_trickstick.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_tool/cursor_tool_cursor.h"
#include "game/cursor/cursor_tool/cursor_tool_trickstick.h"
#include "game/cursor/cursor_tool/cursor_tool_trickstick_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trickstick/entity_avatar_pinata_trickstick.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trickstick/entity_avatar_pinata_trickstick_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;

// A button released over the tool (supportPinataMsgAction_s; handled in its answer) and the buttons that put the tool
// away.
constexpr uint32_t kMsgButtonUp = 295;
constexpr uint32_t kButtonPutAway = 16;
constexpr uint32_t kButtonPutAwayToo = 82;

// The tag class of the animals the stick takes.
constexpr uint32_t kTagClassAnimal = 0;

}  // namespace

// _cursorToolTrickStickSetFunctionTable(tool): the trick stick's tool functions (the bag's open and close state, the
// cursor tool's appearance).
void _cursorToolTrickStickSetFunctionTable(cursorTool_s* tool) {
  cursorToolFunc_s& funcs = tool->funcs;
  funcs.init = cursorToolTrickStickInit;
  funcs.kill = cursorToolNullKill;
  funcs.draw = cursorToolNullDraw;
  funcs.preCursorTick = cursorToolNullTick;
  funcs.tick = cursorToolNullTick;
  funcs.postTick = cursorToolNullTick;
  funcs.setPosRot = cursorToolTrickStickSetPosRot;
  funcs.setOpenClose = cursorToolBagSetOpenCloseState;
  funcs.message = cursorToolTrickStickMessage;
  funcs.targetChange = cursorToolTrickStickTargetChange;
  funcs.setAppearance = cursorToolCursorSetAppearance;
  funcs.getIsBusy = cursorToolTrickStickGetIsBusy;
  funcs.setEnabled = cursorToolNullSetEnabled;
}
DETIP_NATIVE(sub_822ED268, _cursorToolTrickStickSetFunctionTable);

// _cursorToolTrickStickGetSize(): the trick stick's size.
uint32_t _cursorToolTrickStickGetSize() {
  return static_cast<uint32_t>(sizeof(cursorToolTrickStick_s));
}
DETIP_NATIVE(sub_822ED310, _cursorToolTrickStickGetSize);

// cursorToolTrickStickInit(tool, classParams, instParams, data): one more kind in the cursor's target, kind 0. The
// original does not check the kinds' room.
void cursorToolTrickStickInit(cursorTool_s* tool, [[maybe_unused]] const void* classParams, [[maybe_unused]] const void* instParams, [[maybe_unused]] const void* data) {
  cursorTarget_s* target = tool->cursor->target;
  target->kinds[target->kindCount] = 0;
  ++target->kindCount;
}
DETIP_NATIVE(sub_822ED318, cursorToolTrickStickInit);

// cursorToolTrickStickSetPosRot(tool, pos, rot, offset, offsetRot): the stick avatar moved to the offset.
void cursorToolTrickStickSetPosRot(cursorTool_s* tool, [[maybe_unused]] const ml::mlVec* pos, [[maybe_unused]] const ml::mlRot_s* rot, const ml::mlVec* offset, const ml::mlRot_s* offsetRot) {
  // The native message still takes the rotation's address as a word (consolidation retypes it).
  support::supportPinataMsg_Send_SetXZ(tool->avatar, offset, offsetRot);
}
DETIP_NATIVE(sub_822ED348, cursorToolTrickStickSetPosRot);

// cursorToolTrickStickMessage(tool, msg): a button released over the tool, not yet handled: 16 and 82 put it away (the
// plain cursor opened again, the message handled).
void cursorToolTrickStickMessage(cursorTool_s* tool, obj::objMsg_s* msg) {
  if (msg->id != kMsgButtonUp) {
    return;
  }
  auto* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  if (action->answer != 0) {
    return;
  }
  const support::supportPinataActionExec_s* button = action->action;
  if (button == nullptr) {
    return;
  }
  if (button->action != kButtonPutAway && button->action != kButtonPutAwayToo) {
    return;
  }
  cursorInstOpenToolEx(tool->cursor, 0, 1, 1, nullptr, 0);
  action->answer = 1;
}
DETIP_NATIVE(sub_822ED358, cursorToolTrickStickMessage);

// cursorToolTrickStickTargetChange(tool, info, current, suck, removing): a resident animal targeted becomes the stick's
// animal (*suck set), anything else leaves it none (*suck cleared), the stick's abilities following either way. The
// target takes no interface, and the cursor's new target is sent with the tool's skin and the cursor's scene type.
// Returns 1.
uint32_t cursorToolTrickStickTargetChange(cursorTool_s* tool, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* suck, [[maybe_unused]] uint32_t removing) {
  avatarInst_s* avatar = info->avatar;
  if (avatar != nullptr && avatar->_pinata.tagClass == kTagClassAnimal && support::supportPinataObjGetResidency(avatar) != 0) {
    avatarInst_s* stick = tool->avatar;
    entity::TrickStickOf(stick)->animal = avatar;
    entity::meSetAbilitiesDueToNewTargetOrModeChangeOrWhatever(stick);
    *suck = 1;
  } else {
    avatarInst_s* stick = tool->avatar;
    entity::TrickStickOf(stick)->animal = nullptr;
    entity::meSetAbilitiesDueToNewTargetOrModeChangeOrWhatever(stick);
    *suck = 0;
  }
  info->interfaceId = kCursorInterfaceNone;
  cursorInst_s* cursor = tool->cursor;
  const int32_t sceneType = util::AppSceneType(cursor->base.scene);
  support::supportPinataMsg_Send_CursorHasNewTargetEx(cursor, tool->avatar.get(), current->avatar.get(), static_cast<uint32_t>(tool->avatarSkin), static_cast<uint32_t>(sceneType));
  return 1;
}
DETIP_NATIVE(sub_822ED3E0, cursorToolTrickStickTargetChange);

// cursorToolTrickStickGetIsBusy(tool): 1 while the stick shows a trick.
int32_t cursorToolTrickStickGetIsBusy(cursorTool_s* tool) {
  return entity::TrickStickOf(tool->avatar)->trick != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_822ED4E8, cursorToolTrickStickGetIsBusy);

}  // namespace detip::native::cursor
