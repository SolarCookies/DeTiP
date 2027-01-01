// live_systemlink, native: whether the console has a network link for system link play, and the nonce its sessions
// carry (stage 1 game/live/live_systemlink.cpp; IDA's NetLink_Init, NetLink_Update and NetLink_SetState).

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/live/live_support.h"
#include "game/obj/obj.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kModeNone = 0;
constexpr uint32_t kModeNoLink = 1;
constexpr uint32_t kModeLinked = 2;
constexpr uint32_t kMsgLiveLinkLost = 251;
constexpr float kLogonDelay = 2.0f;  // 820E6F80

struct liveSceneMsg_s {
  obj::objMsg_s header;
  uint32_t value;
};

}  // namespace

// liveSystemLinkInit(params): the state cleared, then no link until the first tick finds one. Returns 0.
int32_t liveSystemLinkInit(const liveMainParams_s* params) {
  meLiveSystemLinkInst_s* link = liveSystemLinkGetWorkspace();
  link->mode = kModeNone;
  link->unknown_0C = 0;
  meSetModeLiveSystemLink(kModeNoLink);
  return 0;
}
DETIP_NATIVE(sub_8223E4F8, liveSystemLinkInit);

// liveSystemLinkTick(): follows the ethernet link. A link found sets Linked (meSetModeLiveSystemLink inlined); a link
// lost sets NoLink. Returns 0.
int32_t liveSystemLinkTick() {
  meLiveSystemLinkInst_s* link = liveSystemLinkGetWorkspace();
  const uint32_t mode = link->mode;
  if (mode == kModeNoLink) {
    if (platform::online::GetEthernetLinkStatus() == 0) {
      return 0;
    }
    const uint32_t current = link->mode;
    if (current == kModeLinked) {
      return 0;
    }
    if (current == kModeNone) {
      xnet::XNetRandom(link->nonce, 8);
    }
    link->mode = kModeLinked;
  } else if (mode == kModeLinked) {
    if (platform::online::GetEthernetLinkStatus() == 0) {
      meSetModeLiveSystemLink(kModeNoLink);
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8223E558, liveSystemLinkTick);

// meSetModeLiveSystemLink(mode): the nonce drawn the first time. Losing the link restarts the live module's logon
// timer at 2 seconds, marks both session instances as having lost their connection and tells the scenes.
void meSetModeLiveSystemLink(uint32_t mode) {
  meLiveSystemLinkInst_s* link = liveSystemLinkGetWorkspace();
  const uint32_t current = link->mode;
  if (current == mode) {
    return;
  }
  if (current == kModeNone) {
    xnet::XNetRandom(link->nonce, 8);
  }
  link->mode = mode;
  if (mode != kModeNoLink) {
    return;
  }
  liveMainGetWorkspace()->logonTimer = kLogonDelay;
  for (uint32_t key = 0; key < kSessionKeys; ++key) {
    liveSessionInst_s* inst = SessionInst(key);
    if (inst != nullptr) {
      inst->lostConnection = 1;
    }
  }
  liveSceneMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgLiveLinkLost);
  msg.value = 0;
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
}
DETIP_NATIVE(sub_8223E5E8, meSetModeLiveSystemLink);

}  // namespace detip::native::live
