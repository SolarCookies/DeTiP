#pragma once

// garden, native: what the garden's files share: the scene stack walks the original inlines, the scene's diggable
// surface, word to float conversions as the original makes them, and the live message buffers and sends the net sync
// code inlines.

#include <cstdint>

#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_types.h"

namespace detip::native::garden::support {

// The object class of a pinata background (objDefId_e 23), the avatar that holds the scene's diggable surface.
inline constexpr uint32_t kDefIdPinataBackground = 23;

// The app scene stack's units.
inline app::appSceneUnit_s* AppScenes() {
  return app::appSceneGetWorkspace()->scenes;
}

// The unit on the stack holding scene, null for none.
inline app::appSceneUnit_s* AppSceneHolding(const app::appScene_s* scene) {
  for (app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.scene.get() == scene) {
      return &unit;
    }
  }
  return nullptr;
}

// The first unit on the stack of an id, null for none.
inline app::appSceneUnit_s* AppSceneOfId(int32_t id) {
  for (app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.id == id) {
      return &unit;
    }
  }
  return nullptr;
}

// The garden of a scene (its pinata workspace's +0x8E4).
inline gardenMain_s* GardenOfScene(const app::appScene_s* scene) {
  return scene->game->garden;
}

// The scene's diggable surface: its first background's, when that is a pinata background; null otherwise.
inline diggablesurface::diggablesurfaceInst_s* SceneSurface(const app::appScene_s* scene) {
  const avatar::avatarInst_s* background = app::appSceneGetFirstBackground(scene);
  if (background == nullptr || background->objectInstance.defId != kDefIdPinataBackground) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// A word turned into a float as the original does it (extsw, std, lfd, fcfid, frsp).
inline float IntToFloat(int32_t value) {
  return static_cast<float>(value);
}

// An unsigned word turned into a float as the original does it (clrldi, std, lfd, fcfid, frsp).
inline float WordToFloat(uint32_t value) {
  return static_cast<float>(value);
}

// The running session of group 0 is not idle and this box is not its host: a client of a running session.
inline bool IsClientOfRunningSession() {
  const live::liveSessionInst_s* session = live::liveSessionsGetGroupZero();
  return session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetIsHost(session) == 0;
}

// Whether this box sends to everyone: no session of group 0, an idle one, or the host of a running one.
inline bool SendsToAll() {
  const live::liveSessionInst_s* session = live::liveSessionsGetGroupZero();
  if (session == nullptr || live::liveSessionInstGetState(session) == 0) {
    return true;
  }
  return live::liveSessionInstGetIsHost(session) != 0;
}

// The pinata net packs the garden's messages use.
inline constexpr uint32_t kBoolPack = 80;
inline constexpr uint32_t kTagPack = 272;
inline constexpr uint32_t kEffectPack = 464;
inline constexpr uint32_t kEffectPackBits = 472;
inline constexpr uint32_t kCountPack = 528;
inline constexpr uint32_t kCountPackBits = 536;

inline live::netPackInst_s* Pack(uint32_t offset) {
  return net::netPackPinataGetLivePack(offset);
}

inline uint32_t FirstEntryBits(uint32_t pack) {
  return net::netPackInstGetFirstEntryBits(Pack(pack));
}

// The message sent to each connected member of the current session, one by one, while it is starting, running or
// ending (states 2, 3 and 4): liveMsgsOutboxSendEx to each member's address.
inline void SendToConnectedMembers(uint32_t msgId, const void* buffer, uint32_t bits) {
  live::liveSessionInst_s* session = live::liveSessionsGetCurrentGroup();
  if (session == nullptr) {
    return;
  }
  const int32_t state = live::liveSessionInstGetState(session);
  if (state != 2 && state != 4 && state != 3) {
    return;
  }
  const int32_t count = live::liveSessionInstGetMemberCount(session);
  live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(session);
  for (int32_t index = 0; index < count; ++index) {
    const uint8_t member = live::liveSessionInstGetMemberKey(session, index);
    if (live::liveSessionInstIsMemberConnected(session, member) == 0) {
      continue;
    }
    void* address = live::liveSessionGroupGetAddress(members, member);
    if (address == nullptr) {
      continue;
    }
    live::liveMsgsOutboxSendEx(0u, 101u, 1u, msgId, 6u, nullptr, buffer, bits, address, 0u, 1u, 0u, 0u);
  }
}

// The message handler of an object's class (objFunc_s.message) called with msg.
inline void SendMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  inst->func->message(inst, msg);
}

}  // namespace detip::native::garden::support
