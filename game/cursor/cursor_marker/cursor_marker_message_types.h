#pragma once

// cursor_marker_message, native: what the marker's message files share (cursor_marker_message.cpp, _pre.cpp and
// _exec.cpp): the messages and actions the marker handles, the action message's fields as the original reads them,
// and the small helpers the original inlines everywhere (the shop service slot of the cursor's session key, the session
// tests, the first token's carried avatar).

#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor_marker/cursor_marker_crate_pending.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::cursor::message_util {

// The marker's messages.
inline constexpr uint32_t kMsgShopService = 135;        // a byte at +4: 1 when a shop service ended on this box
inline constexpr uint32_t kMsgAvatarRemoved = 160;      // +4 the avatar
inline constexpr uint32_t kMsgActionPreExecute = 294;   // supportPinataMsgAction_s
inline constexpr uint32_t kMsgActionExecute = 295;      // supportPinataMsgAction_s
inline constexpr uint32_t kMsgNewTarget = 301;          // supportPinataMsgCursorHasNewTarget_s: +8 the new target, +12 the one before
inline constexpr uint32_t kMsgDetach = 308;
inline constexpr uint32_t kMsgAvatarDestroyed = 316;    // +4 the avatar
inline constexpr uint32_t kMsgStartTalking = 522;       // +4 the avatar
inline constexpr uint32_t kMsgStopTalking = 523;        // +4 the avatar
inline constexpr uint32_t kMsgReplyLost = 698;          // +4 the avatar the marker waits for

// Message 135 as the marker reads it: the byte at +4.
struct cursorMarkerMsgShopService_s {
  obj::objMsg_s head;
  uint8_t ended;
  uint8_t unknown_05[3];
};

// The action an action message carries without data, and the actions the handlers have a case for (1 to 186 before an
// action executes).
inline constexpr uint32_t kNoAction = 220;
inline constexpr uint32_t kPreActionCount = 186;

// The shop service slots (one per session key, the player keys) and the slot answered when none holds the key.
inline constexpr int32_t kGiftSlotCount = 9;
inline constexpr int32_t kNoSlot = 12;

// The app scene type the cursor's new target is sent with when there is none.
inline constexpr uint32_t kSceneTypeNone = 29;

// An avatar's juice (its _teamData), null for none.
inline pinatajuice::pinatajuiceInst_s* Juice(avatar::avatarInst_s* avatar) {
  return static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
}

// The avatar the marker's first token has picked up (its juice's).
inline avatar::avatarInst_s* TokenPickedUp(cursorMarker_s* marker) {
  return pinatajuice::pinatajuiceGetPickedUp(Juice(marker->tokens[kMarkerTokenFirst]));
}

using live::IsClient;
using live::IsHosting;

// The shop service slot of the cursor's session key (the first of the nine player keys that matches), or 12.
inline int32_t GiftSlot(const cursorInst_s* cursor) {
  const int8_t* keys = player::playerMainGetKeys();
  for (int32_t slot = 0; slot < kGiftSlotCount; ++slot) {
    if (keys[slot] == cursor->sessionKey) {
      return slot;
    }
  }
  return kNoSlot;
}

// An action message (294 and 295) as the handlers read it.
inline support::supportPinataMsgAction_s* ActionMsg(obj::objMsg_s* msg) {
  return reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
}

// The message marked handled (its answer at +12 set), or not.
inline void Handled(obj::objMsg_s* msg) {
  ActionMsg(msg)->answer = 1;
}

inline void Unhandled(obj::objMsg_s* msg) {
  ActionMsg(msg)->answer = 0;
}

// The action's data (+4) and the action it names, 220 without data.
inline const support::supportPinataActionExec_s* ActionData(obj::objMsg_s* msg) {
  return ActionMsg(msg)->action;
}

inline uint32_t ActionOf(obj::objMsg_s* msg) {
  const support::supportPinataActionExec_s* data = ActionData(msg);
  return data != nullptr ? data->action : kNoAction;
}

// The word at +8 of an executed action's message, the mode some actions read (undo one or all, the feeding step). The
// native message types it as the trigger avatar; the senders of those actions put a word there, so the low half is read
// (in 64 bit mode exactly what a sender that stores a word in it leaves).
inline uint32_t ActionMode(obj::objMsg_s* msg) {
  return util::AddressWord(ActionMsg(msg)->trigger.get());
}

// The byte at +16 of an action message, the user of a house view.
inline uint32_t ActionUser(obj::objMsg_s* msg) {
  return ActionMsg(msg)->flag;
}

// The avatar a support message's word field holds. The native support messages keep the guest's word fields; in 64
// bit mode only the low half of the address is there until those messages are retyped.
inline avatar::avatarInst_s* AvatarOfWord(uint32_t word) {
  return reinterpret_cast<avatar::avatarInst_s*>(static_cast<uintptr_t>(word));
}

// The garden of a scene (its game workspace's), as the original reads it without checking the scene.
inline garden::gardenMain_s* SceneGarden(app::appScene_s* scene) {
  return scene->game->garden;
}

// The garden of the marker's cursor's scene.
inline garden::gardenMain_s* CursorGarden(const cursorMarker_s* marker) {
  return SceneGarden(marker->cursor->base.scene);
}

}  // namespace detip::native::cursor::message_util
