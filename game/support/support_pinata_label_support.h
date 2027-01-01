#pragma once

// support_pinata_label, native: what the pinata label files share: the live message buffers and sends the pinata code
// inlines everywhere (stage 1 pinataactor_support.h), the label packing both label net sync files inline with their own
// pack workspaces (stage 1 support_pinata_support1e.h), and the scene and player lookups the original inlines.

#include <cstdint>

#include "game/app/app_access.h"
#include "game/avatar/avatar_types.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/support/support_pinata_label_pending.h"
#include "game/support/support_pinata_label_types.h"

namespace detip::native::support::pinata_label {

// The bits a game id takes at the start of a pinata message.
inline constexpr uint32_t kGameIdBits = 21;

// The channel most pinata messages go on.
inline constexpr uint32_t kChannelGame = 6;

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;

// An object's game id (its +20).
inline const obj::gameIdComplete_s* GameIdOf(const avatar::avatarInst_s* inst) {
  return &inst->objectInstance._id.complete;
}

// The game id of an instance packed at bit 0 of a send buffer.
inline void PackGameId(uint8_t* buffer, const avatar::avatarInst_s* inst) {
  net::netPackCommonAvatarTo(buffer, GameIdOf(inst), 0u, 1u);
}

// The running session, when it is in a state that sends (2, 3 or 4).
inline live::liveSessionInst_s* SendingSession() {
  live::liveSessionInst_s* session = live::liveSessionsGetCurrent();
  if (session == nullptr) {
    return nullptr;
  }
  const int32_t state = live::liveSessionInstGetState(session);
  if (state != 2 && state != 4 && state != 3) {
    return nullptr;
  }
  return session;
}

using live::SendToSessionMembers;
using live::SendToHost;

using live::IsHosting;
using live::IsClient;

// The scene of the first of the scene workspace's units in a state, null when none is; the active scene is in state 1.
inline constexpr uint32_t kSceneUnits = 5;

using app::appSceneGetSceneInState;

inline app::appScene_s* ActiveScene() {
  return appSceneGetSceneInState(1);
}

// The cursors of a scene (its pinata workspace's +2280).
inline cursor::cursorMain_s* SceneCursors(const app::appScene_s* scene) {
  return scene::scenePinataGetCursors(app::appSceneGetPinata(scene));
}

// The garden's label workspace.
inline supportPinataLabelWorkspace_s* GardenLabels() {
  return garden::gardenMainGetLabelWorkspace(garden::gardenMainGetGarden());
}

// The pack element a label's elements go through: their three bytes as three words.
struct PackedElement {
  uint32_t texture;
  uint32_t primaryColour;
  uint32_t secondaryColour;
};

// The label packed at the bit offset *offset (advanced past it): a valid flag, and for a label its flags and the three
// bytes of each element.
inline void PackLabel(live::netPackInst_s* pack, live::netPackInst_s* elementPack, const supportPinataLabelRawData_s* label, uint8_t* buffer, uint32_t* offset) {
  uint32_t data = label != nullptr ? 1u : 0u;
  net::netPackInstCompressTo(pack, buffer, &data, 0u, *offset);
  const uint32_t packed = data;
  if (packed != 0) {
    data = label->flags;
    net::netPackInstCompressTo(pack, buffer, &data, 1u, *offset);
  }
  *offset += net::netPackInstGetBits(pack);
  if (packed == 0) {
    return;
  }
  for (const supportPinataLabelElementData_s& element : label->elements) {
    const PackedElement words{element.texture, element.primaryColour, element.secondaryColour};
    net::netPackInstCompressTo(elementPack, buffer, &words.texture, 0u, *offset);
    net::netPackInstCompressTo(elementPack, buffer, &words.primaryColour, 1u, *offset);
    net::netPackInstCompressTo(elementPack, buffer, &words.secondaryColour, 2u, *offset);
    *offset += net::netPackInstGetBits(elementPack);
  }
}

// The label unpacked from the bit offset *offset (advanced past it) into its received form: the valid word straight
// into it, then for a valid label the flags and each element's three bytes.
inline void UnpackLabel(live::netPackInst_s* pack, live::netPackInst_s* elementPack, supportPinataLabelReceived_s* label, const uint8_t* buffer, uint32_t* offset) {
  uint32_t data = 0;
  net::netPackInstCompressFrom(pack, buffer, &label->valid, 0u, *offset);
  if (label->valid != 0) {
    net::netPackInstCompressFrom(pack, buffer, &data, 1u, *offset);
    label->flags = static_cast<uint8_t>(data);
  }
  *offset += net::netPackInstGetBits(pack);
  if (label->valid == 0) {
    return;
  }
  for (supportPinataLabelElementData_s& element : label->elements) {
    PackedElement words{};
    net::netPackInstCompressFrom(elementPack, buffer, &words.texture, 0u, *offset);
    net::netPackInstCompressFrom(elementPack, buffer, &words.primaryColour, 1u, *offset);
    net::netPackInstCompressFrom(elementPack, buffer, &words.secondaryColour, 2u, *offset);
    element.texture = static_cast<uint8_t>(words.texture);
    element.primaryColour = static_cast<uint8_t>(words.primaryColour);
    element.secondaryColour = static_cast<uint8_t>(words.secondaryColour);
    *offset += net::netPackInstGetBits(elementPack);
  }
}

}  // namespace detip::native::support::pinata_label
