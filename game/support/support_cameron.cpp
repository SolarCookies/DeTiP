// support_cameron, native: the camera director (cameron) driven by messages: watch an avatar, a bounded camera, a
// camera between two points; and the camera assets the pinata scene holds released.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "game/support/support_core_support.h"

namespace detip::native::support {

namespace {

constexpr uint32_t kMsgWatchAvatar = 231;
constexpr uint32_t kMsgBoundedCam = 235;
constexpr uint32_t kMsgTwoPointCam = 240;

// The messages (names proposed).
struct MsgWatchAvatar_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t mode;
  float time;
};

struct MsgBoundedCam_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> avatar;
  float minX;
  float minY;
  float maxX;
  float maxY;
};

struct MsgTwoPointCam_s {
  obj::objMsg_s msg;
  ml::mlVec from;
  ml::mlVec to;
  uint32_t mode;
};

}  // namespace

// supportCameronReleaseAssets() (IDA's guessed name; it releases the stats manager's assets): every loaded stats unit
// (the manager's container at 0x83D1B958, 0x83D1B954 + 4) with a tag has its asset closed and its tag cleared, before
// the last pinata scene frees the container. The units are walked as the original walks the container: from the first
// unit's first block, a unit record at a time, on to the next unit's first block once past the end of a unit's used
// bytes.
void supportCameronReleaseAssets() {
  ds::dsMemoryContainerUnit_s* page = &stats::statsManagerGetWorkspace()->list.firstUnit;
  uint8_t* block = page->base;
  if (block == page->top) {
    block = nullptr;
  }
  while (block != nullptr) {
    stats::statsManagerUnit_s* unit = reinterpret_cast<stats::statsManagerUnit_s*>(block);
    if (unit->tag > 0) {
      asset::assetManCloseUnitX(asset::meFindUnitByData(unit->common));
      unit->tag = 0;
    }
    block += sizeof(stats::statsManagerUnit_s);
    if (!(block < page->top.get())) {
      page = reinterpret_cast<ds::dsMemoryContainerUnit_s*>(page->node.nextPtr.get());
      block = page != nullptr ? page->base.get() : nullptr;
    }
  }
}
DETIP_NATIVE(sub_8254C840, supportCameronReleaseAssets);

// supportCameronWatchAvatar(cameron, avatar, mode, time): message 231 (avatar, mode, time) sent to the camera director.
uint32_t supportCameronWatchAvatar(obj::objInst_s* cameron, avatar::avatarInst_s* avatar, uint32_t mode, float time) {
  core::MsgStorage_s storage;
  MsgWatchAvatar_s* msg = core::MsgInit<MsgWatchAvatar_s>(storage, kMsgWatchAvatar);
  msg->time = time;
  msg->avatar = avatar;
  msg->mode = mode;
  return core::SendMsg(cameron, &msg->msg);
}
DETIP_NATIVE(sub_8254C8E0, supportCameronWatchAvatar);

// supportCameronBoundedCam(cameron, avatar, min, max): message 235 with the avatar to frame and two bounds (the first two
// floats of each) sent to the camera director, laid out as the pincam strategy reads it (entityStrategyPincamMsgFrame_s).
uint32_t supportCameronBoundedCam(obj::objInst_s* cameron, avatar::avatarInst_s* avatar, const float* min, const float* max) {
  core::MsgStorage_s storage;
  MsgBoundedCam_s* msg = core::MsgInit<MsgBoundedCam_s>(storage, kMsgBoundedCam);
  msg->avatar = avatar;
  msg->minX = min[0];
  msg->minY = min[1];
  msg->maxX = max[0];
  msg->maxY = max[1];
  return core::SendMsg(cameron, &msg->msg);
}
DETIP_NATIVE(sub_8254C940, supportCameronBoundedCam);

// supportCameronTwoPointCam(cameron, from, to, mode): message 240 with two points and a mode sent to the camera
// director.
uint32_t supportCameronTwoPointCam(obj::objInst_s* cameron, const ml::mlVec* from, const ml::mlVec* to, uint32_t mode) {
  core::MsgStorage_s storage;
  MsgTwoPointCam_s* msg = core::MsgInit<MsgTwoPointCam_s>(storage, kMsgTwoPointCam);
  msg->mode = mode;
  msg->from = *from;
  msg->to = *to;
  return core::SendMsg(cameron, &msg->msg);
}
DETIP_NATIVE(sub_8254C9B0, supportCameronTwoPointCam);

}  // namespace detip::native::support
