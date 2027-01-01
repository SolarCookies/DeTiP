#pragma once

// action net sync, native: the actions of an actor across the network (stage 1 game/action/action_netsync.cpp).

#include <cstdint>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::platform::online {

struct liveMsg_s;
struct liveSessionUser_s;

}  // namespace detip::native::platform::online

namespace detip::native::support {

struct supportPinataActionExec_s;

}  // namespace detip::native::support

namespace detip::native::action {

void actionNetSyncSendAbility(avatar::avatarInst_s* inst, uint32_t command, uint32_t ability);
void meHandleActionCommandAbility(const platform::online::liveMsg_s* msg, uint32_t msgOffset);
void actionNetSyncSendOverrideInterfaceAction(avatar::avatarInst_s* inst, uint32_t unused1, uint32_t unused2, uint32_t ability);
void meHandleOverrideInterfaceAction(const platform::online::liveMsg_s* msg, uint32_t msgOffset);
uint32_t meActionMsgHandler(platform::online::liveSessionUser_s* unused, const platform::online::liveMsg_s* msg, uint32_t msgOffset);
void meHandleActionMsg(const platform::online::liveMsg_s* msg, uint32_t msgOffset);
void meHandleToolActionMsg(const platform::online::liveMsg_s* msg, uint32_t msgOffset);
void meDoAction(avatar::avatarInst_s* inst, uint32_t msgId, support::supportPinataActionExec_s* action);

}  // namespace detip::native::action
