// pinataavatar_tick, native: the pinata avatar's tick (its time scale through cutscenes, its targets, juice, hit timer,
// the avatar tick and the extent update), and the juice batch owner changes handled from a live message.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/net/net_pack.h"
#include "game/pinataavatar/pinataavatar.h"
#include "game/pinataavatar/pinataavatar_pending.h"
#include "game/pinataavatar/pinataavatar_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_world.h"

namespace detip::native::pinataavatar {

namespace {

// The cutscene flag that keeps the avatars running through the cutscene.
constexpr uint32_t kCutsceneKeepRunning = 0x80;

// The hit points shown again once the succession timer runs out.
constexpr uint32_t kHitShowTime = 60;

// The live message kinds of the juice batch owner changes.
constexpr int32_t kMsgOwnerChangeToGarden = 250;
constexpr int32_t kMsgOwnerChangeOther = 251;

// Whether the avatar's animated extent is updated this tick: always while it animates, or while its matrix is not
// valid or was not built before this tick; else only when it was built on the tick before the scene's count.
bool ShouldUpdateExtent(const avatar::avatarInst_s* avatar) {
  if (avatar->_anim.mixer != nullptr) {
    return true;
  }
  const app::appScene_s* scene = avatar->scene;
  const uint32_t ticks = scene != nullptr ? scene->timer.elapsedTicks : 0u;
  if (avatar->_mtx.isValid == 0 || !(avatar->_mtx.lastTickBuilt < ticks)) {
    return true;
  }
  return !(avatar->_mtx.lastTickBuilt + 1u < scene->timer.elapsedTicks);
}

}  // namespace

// pinataavatarInstTick(avatar): the avatar paused (step and time scale 0) while a cutscene without the keep running
// flag plays, else a time scale of 0 brought back to 1; the targets and juice ticked, the succession timer run down by
// the step (the hit points back to 60 when it reaches 0), the avatar ticked and its animated extent updated while it
// is visible.
void pinataavatarInstTick(avatar::avatarInst_s* avatar) {
  pinataavatarInst_s* part = PartOf(avatar);
  if (app::appGetAllocatedCutscenes() != 0 && (app::appGetCutsceneFlags() & kCutsceneKeepRunning) == 0) {
    avatar->_timer.secs = 0.0f;
    avatar->_timer.scalar = 0.0f;
  } else if (avatar->_timer.scalar == 0.0f) {
    avatar->_timer.scalar = 1.0f;
  }
  support::supportPinataTargetUpdateGroup(&avatar->scene->game->targets, TargetGroupOf(avatar), 0);
  pinatajuice::pinatajuiceInstTick(&part->juice);
  // The timer is tested as a word (a negative zero runs it down too).
  uint32_t timerBits = 0;
  std::memcpy(&timerBits, &part->impact.successionTimer, sizeof(timerBits));
  if (timerBits != 0) {
    const float left = part->impact.successionTimer - avatar->_timer.secs;
    const float timer = -left >= 0.0f ? 0.0f : left;  // fsel
    part->impact.successionTimer = timer;
    if (timer == 0.0f) {
      part->impact.hitPoints = kHitShowTime;
    }
  }
  avatar::_avatarTickInst(avatar);
  if (part->visible != 0 && ShouldUpdateExtent(avatar)) {
    avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(avatar, part->lastCallout);
  }
}
DETIP_NATIVE(sub_82516080, pinataavatarInstTick);

// pinataavatarHandleOwnerChangeMessage(unused, msg, offset) (name proposed): the message kind unpacked from the message
// at the bit offset and the matching juice batch owner change handled; always 0.
uint32_t pinataavatarHandleOwnerChangeMessage([[maybe_unused]] void* unused, const live::liveMsg_s* msg, uint32_t offset) {
  uint32_t kind = 0;
  net::netPackInstCompressFrom(platform::online::liveMsgsInstGetHeaderPack(), reinterpret_cast<const uint8_t*>(msg), &kind, 0, offset);
  const int32_t id = static_cast<int32_t>(kind & 0xFFFF);
  if (id == kMsgOwnerChangeToGarden) {
    pinatajuice::pinatajuiceNetSyncHandleBatchOwnerChangeToGarden(msg, offset);
  } else if (id == kMsgOwnerChangeOther) {
    pinatajuice::pinatajuiceNetSyncHandleBatchGardenB(msg, offset);
  }
  return 0;
}
DETIP_NATIVE(sub_82515FF8, pinataavatarHandleOwnerChangeMessage);

}  // namespace detip::native::pinataavatar
