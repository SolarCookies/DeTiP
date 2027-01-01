// support_pinata_actor_avoid, native: the pinatas an actor steers around, found by their logical size relative to its
// own.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/obj/obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_region_types.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr float kRangeScale = 2.0f;  // 0x820E6F80
constexpr float kMaxRange = 50.0f;   // 0x820E74EC
constexpr float kAvoidScale = 3.0f;  // 0x8212B3DC
constexpr int32_t kSizeSpan = 10;    // how many logical sizes on the other side of the actor's the search reaches

constexpr uint32_t kMsgAvoid = 571;
constexpr uint32_t kPathObjectAvoidable = 0x1;  // a path object that takes part in avoiding

}  // namespace

// supportPinataActorAvoidSendAvoidMsg(actor, other): the avoid message (571) sent to the actor with the avatar it reacts
// to, which the animal strategy takes as its rival target; its body marked as avoiding (name proposed). The proximity
// table's avoid reaction calls it with the other avatar in r4. Returns what the actor's message handler does.
uint32_t supportPinataActorAvoidSendAvoidMsg(avatar::avatarInst_s* actor, avatar::avatarInst_s* other) {
  Flag(PinataBody(actor), kFlagAvoiding) = 1;
  supportPinataActorMsgAvoid_s msg;
  obj::objMsgInit(&msg.msg, kMsgAvoid);
  msg.other = other;
  return SendMsg(actor, &msg.msg);
}
DETIP_NATIVE(sub_8254E3F0, supportPinataActorAvoidSendAvoidMsg);

// supportPinataActorAvoidLogicalSizeUpdate(actor, sizes): the actors within reach (twice the actor's stats radius, at
// most 50) whose logical size is up to `sizes` larger (or, for a negative `sizes`, up to that many smaller) than the
// actor's added to its avoid list. Retail quirk: an actor without stats reads its radius from address 1296; natively
// the accessor is handed the null stats.
void supportPinataActorAvoidLogicalSizeUpdate(avatar::avatarInst_s* actor, int32_t sizes) {
  scene::scenePathObject_s* avoid = actor->_pathObject.pathObject;
  const float avoidRadius = avoid->cylinder.radius;
  const float statsRadius = stats::statsActorGetEyesightRange(AvatarStats(actor));
  const float reach = statsRadius * kRangeScale;
  const float range = std::min(reach, kMaxRange);
  int32_t smaller = kSizeSpan;
  int32_t larger = sizes;
  if (sizes < 0) {
    smaller = -sizes;
    larger = kSizeSpan;
  }
  ds::dsList2_s found{};
  scene::scenePinataSearchGroupFindActorsInRangeWithRelativeLogicalSize(actor->scene, actor, 0, 0, 0, 0, smaller, larger, range, 0, &found);
  supportPinataActorAvoid_meAddToAvoidList(&found, avoid, avoidRadius, statsRadius);
  ds::dsList2Destruct(&found);
}
DETIP_NATIVE(sub_8254E458, supportPinataActorAvoidLogicalSizeUpdate);

// supportPinataActorAvoid_meAddToAvoidList(actors, avoid, radius, range): every actor of the list with a path object
// that takes part in avoiding and is not on the avoid list yet added to it, with no hot spot nodes yet and the space
// left between them (range less both radii, at least 0, at most three times the other's radius). The list's blocks are
// the scene's avoid units (scenePathObjectAvoidUnit_s, which the path object's walk reads: 12 bytes on the guest, where
// the hot spot list's word is the 0 written here).
void supportPinataActorAvoid_meAddToAvoidList(const ds::dsList2_s* actors, scene::scenePathObject_s* avoid, float radius, float range) {
  if (actors == nullptr) {
    return;
  }
  const auto* end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(static_cast<uint8_t*>(actors->top));
  for (const auto* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(static_cast<uint8_t*>(actors->base)); entry < end; ++entry) {
    scene::scenePathObject_s* other = static_cast<avatar::avatarInst_s*>(*entry)->_pathObject.pathObject;
    if (other == nullptr) {
      continue;
    }
    bool listed = false;
    const auto* top = reinterpret_cast<const scene::scenePathObjectAvoidUnit_s*>(static_cast<uint8_t*>(avoid->avoidList.top));
    for (const auto* avoided = reinterpret_cast<const scene::scenePathObjectAvoidUnit_s*>(static_cast<uint8_t*>(avoid->avoidList.base)); avoided < top; ++avoided) {
      if (avoided->pathObject == other) {
        listed = true;
        break;
      }
    }
    if (listed || (other->flags & kPathObjectAvoidable) == 0) {
      continue;
    }
    const float otherRadius = other->cylinder.radius;
    auto* block = static_cast<scene::scenePathObjectAvoidUnit_s*>(ds::dsList2Insert(&avoid->avoidList));
    block->pathObject = other;
    block->hotSpotNodeList = nullptr;
    const float most = otherRadius * kAvoidScale;
    const float gap = range - otherRadius;
    const float left = gap - radius;
    block->distance = std::min(std::max(0.0f, left), most);
  }
}
DETIP_NATIVE(sub_8254E540, supportPinataActorAvoid_meAddToAvoidList);

}  // namespace detip::native::support
