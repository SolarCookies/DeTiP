#pragma once

// pinatajuice, native: what the juice's message handler (pinatajuice_message_handler.cpp) and its ability query
// (pinatajuice_ability_query.cpp) share: the avatar's class, tag and juice, and the cursors of a scene.

#include <cstdint>

#include "game/app/app_scene.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cutscene/cutscene_cursormain.h"
#include "game/entity/entity_body_types.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_support.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_system.h"

// The live module's functions these files call, as game/live/live.h declares them (its types clash with the pinata
// actor's stand ins in pinataactor_types_pending.h).
namespace detip::native::live {

int32_t liveSessionInstIsActive(uint32_t sessionKey);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);
int32_t liveUserGroupGetDefaultUsersState();
int32_t liveUserGroupIsUserSet(uint32_t user);
uint64_t liveUserGroupGetUserId(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::pinatajuice {

// pinatajuice_ability_query.cpp: message 292, whether an ability of the juice is allowed to a player.
void pinatajuiceHandleAbilityQuery(pinatajuiceInst_s* juice, avatar::avatarInst_s* avatar, support::supportPinataMsgAbilityQuery_s* msg);

namespace message_support {

using avatar::avatarInst_s;

// The tag class of an animal (supportPinataTagClass_e), and the rotate tool's action, which is also the marker's mode.
inline constexpr uint32_t kClassAnimal = 0;
inline constexpr int32_t kToolRotate = 14;

inline uint32_t ClassOf(const avatarInst_s* avatar) {
  return avatar->_pinata.tagClass;
}

inline int32_t TagOf(const avatarInst_s* avatar) {
  return avatar->_pinata.tag;
}

using pinatajuice::JuiceOf;

// A flag of an actor's body (pinataactorBodyInst_s.flags).
inline bool BodyFlag(const avatarInst_s* actor, uint32_t flag) {
  return avatar::avatarInstGetBody(actor)->pinataBody.flags[flag] != 0;
}

// The cursors of a scene, null without a scene.
inline cursor::cursorMain_s* CursorsOf(app::appScene_s* scene) {
  return scene != nullptr ? cursor::cursorMainGetWorkspace(scene) : nullptr;
}

// Whether the cursor is one of this box's.
inline bool IsLocalCursor(const cursor::cursorInst_s* cursor) {
  const obj::gameIdComplete_s& id = cursor->base.objInstance._id.complete;
  return static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1;
}

}  // namespace message_support

}  // namespace detip::native::pinatajuice
