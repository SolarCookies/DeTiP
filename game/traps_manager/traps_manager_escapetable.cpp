// traps_manager_escapetable, native: the escape table (stage 1 game/traps_manager_escapetable.cpp), how likely a pinata
// caught in a trap gets away. Each entry names a pinata tag and its chance in percent for each of the three trap kinds;
// a pinata with no entry always may. The source file also holds the traps' network messages: their senders, and the
// handlers of the place request (377), the reply (378) and the unpacking of the trap list (382).

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync.h"
#include "game/cursor/cursor_marker/cursor_marker_shop.h"
#include "game/cursor/cursor_types.h"
#include "game/cutscene/cutscene_cursormain.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/tags/tags.h"
#include "game/traps_manager/traps_manager.h"
#include "game/traps_manager/traps_manager_net.h"

namespace detip::native::traps {

namespace {

constexpr int32_t kTrapKindA = 2189;
constexpr int32_t kTrapKindB = 2190;
constexpr int32_t kTrapKindC = 2191;
constexpr int32_t kChanceDefault = 100;  // the chance of a trap of another kind

constexpr uint32_t kSessionKeyCurrent = 101;  // the current session
constexpr float kTrapScale = 1.0f;            // 0x8215C734: the search radius of a trap
constexpr float kBaitScale = 5.0f;            // 0x820E6E90: and of a bait

// The search the trap list's avatars are found again by (0x820DA0A4).
constexpr scene::scenePinataSearchFlags_s kFindPlaced = {0x800, 0, 0};

// The shop's basket of bought items (the gift service's list, the shop lists' ninth).
constexpr uint32_t kBasketList = 8;
constexpr int32_t kTypeTrapItem = 43;  // an object's tag class that is a bought trap
constexpr uint32_t kNoLocalSlot = 12;
constexpr int32_t kNoBait = 1;

// The trap list's scene id, kept by the message as a flag: 33 when set, else 34.
int32_t SceneIdOfFlag(uint32_t flag) {
  return flag != 0 ? net::kSceneIdNeighbour : net::kSceneIdMainGarden;
}

// The service slot a scene id belongs to: 36 to 44 the sub gardens (0 to 8), 33 slot 10, others 11 (or 12 for one that
// is neither 34 nor in range: the original computes 11 plus whether it is not 34).
int32_t SlotOfScene(int32_t sceneId) {
  if (sceneId >= 36 && sceneId < 45) {
    return sceneId - 36;
  }
  if (sceneId == net::kSceneIdNeighbour) {
    return 10;
  }
  return (sceneId != net::kSceneIdMainGarden ? 1 : 0) + 11;
}

// The shop marker of the top garden scene's main cursor, null without a scene.
cursor::cursorInst_s* TopSceneCursor() {
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (scene == nullptr) {
    return nullptr;
  }
  cursor::cursorMain_s* const cursors = cursor::cursorMainGetWorkspace(scene);
  return cursors != nullptr ? cursors->main.get() : nullptr;
}

}  // namespace

// trapsManagerEscapeTableInit(aid, table): the table filled with every entry of the asset (a trapsManagerEscapeTable_s).
void trapsManagerEscapeTableInit(const char* aid, ds::dsList2_s* table) {
  const auto* const data = static_cast<const trapsManagerEscapeTable_s*>(asset::assetManOpen(aid));
  const uint32_t count = data != nullptr ? static_cast<uint32_t>(data->rows.size()) : 0u;
  ds::dsList2ConstructX(table, static_cast<int32_t>(sizeof(trapsManagerEscapeEntry_s)), static_cast<int32_t>(count), 0);
  for (uint32_t index = 0; index < count; ++index) {
    void* const entry = ds::dsList2Insert(table);
    std::memcpy(entry, &data->rows[index], sizeof(trapsManagerEscapeEntry_s));
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
}
DETIP_NATIVE(sub_825A9858, trapsManagerEscapeTableInit);

// trapsManagerEscapeTableCanThisAnimalEscapeFromTrap(table, animal, trap): whether the animal gets away: always when the
// table has no entry for it, else when a roll of 1 to 100 is within its chance for the trap's kind (100 for another
// kind). A mod species without an entry has the chances of the species it is modelled on.
int32_t trapsManagerEscapeTableCanThisAnimalEscapeFromTrap(ds::dsList2_s* table, avatar::avatarInst_s* animal, avatar::avatarInst_s* trap) {
  const auto* const end = reinterpret_cast<const trapsManagerEscapeEntry_s*>(table->top.get());
  const int32_t tag = animal->_pinata.tag;
  const int32_t kind = trap->_pinata.tag;
  const auto* const entry = tags::FindOwnOrBase(tag, [table, end](int32_t key) {
    const auto* row = reinterpret_cast<const trapsManagerEscapeEntry_s*>(table->base.get());
    while (row < end && row->tag != key) {
      ++row;
    }
    return row < end ? row : nullptr;
  });
  if (entry == nullptr) {
    return 1;
  }
  int32_t chance = kChanceDefault;
  if (kind == kTrapKindA) {
    chance = entry->chance[0];
  } else if (kind == kTrapKindB) {
    chance = entry->chance[1];
  } else if (kind == kTrapKindC) {
    chance = entry->chance[2];
  }
  uint32_t* const seed = ml::mlRndGetGlobalPtr();
  const float random = ml::mlRndInstStepOneToTwo(seed);
  const int32_t roll = static_cast<int32_t>((random - 1.0f) * 100.0f + 1.0f);
  return roll <= chance ? 1 : 0;
}
DETIP_NATIVE(sub_825A99A8, trapsManagerEscapeTableCanThisAnimalEscapeFromTrap);

// trapsManagerNetPackTraps(buffer, bits, workspace) (name proposed): the trap list packed for message 382 after the room
// for its count: per trap whether its scene id is 33, its tag, its bait tag, its x and z and its rotation; *bits is
// advanced past them, and the count is packed last at the start.
void trapsManagerNetPackTraps(uint8_t* buffer, uint32_t* bits, const trapsManagerWorkspace_s* workspace) {
  uint32_t value = 0;
  const auto* const first = reinterpret_cast<const trapData_s*>(workspace->trapList.base.get());
  const auto* const end = reinterpret_cast<const trapData_s*>(workspace->trapList.top.get());
  const uint32_t start = *bits;
  *bits = start + net::CountBits();
  uint32_t count = 0;
  if (first < end) {
    count = static_cast<uint32_t>(end - first);
    for (const trapData_s* trap = first; trap < end; ++trap) {
      value = trap->sceneId == net::kSceneIdNeighbour ? 1u : 0u;
      net::CompressTo(net::Pack(net::kPackFlag), buffer, &value, 0, *bits);
      value = static_cast<uint32_t>(trap->trapTag);
      *bits += net::PackBits(net::kPackFlag);
      net::CompressTo(net::Pack(net::kPackTag), buffer, &value, 0, *bits);
      value = static_cast<uint32_t>(trap->baitTag);
      *bits += net::PackBits(net::kPackTag);
      net::CompressTo(net::Pack(net::kPackTag), buffer, &value, 0, *bits);
      const uint32_t at = net::PackBits(net::kPackTag) + *bits;
      *bits = at;
      net::CompressTo(net::PositionPack(), buffer, &trap->pos.x, 0, at);
      net::CompressTo(net::PositionPack(), buffer, &trap->pos.z, 1, at);
      *bits += net::kPositionBits;
      const uint32_t rotation = ml::mlNetRotCompressTo(buffer, &trap->rot, *bits);
      *bits += rotation;
    }
  }
  value = count;
  net::CompressTo(net::Pack(net::kPackCount), buffer, &value, 0, start);
}
DETIP_NATIVE(sub_825A9AC0, trapsManagerNetPackTraps);

// trapsManagerNetSendPlaceTraps() (name proposed): the shop's basket of traps sent to the host to be placed (message
// 377).
void trapsManagerNetSendPlaceTraps() {
  uint8_t* const buffer = net::OutgoingBuffer();
  const uint32_t bits = support::supportPinataShop_mePackShopState(buffer);
  net::SendToHost(buffer, bits, net::kMsgPlaceTraps);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825A9F10, trapsManagerNetSendPlaceTraps);

// trapsManagerNetSendReply(address, accepted, placed) (name proposed): the host's answer to a trap request (message
// 378), two flags, sent to the machine at address.
void trapsManagerNetSendReply(const live::liveNetworkAddress_s* address, uint32_t accepted, uint32_t placed) {
  uint32_t value = 0;
  uint8_t* const buffer = net::OutgoingBuffer();
  value = accepted != 0 ? 1u : 0u;
  net::CompressTo(net::Pack(net::kPackFlag), buffer, &value, 0, 0);
  value = placed != 0 ? 1u : 0u;
  const uint32_t bits = net::PackBits(net::kPackFlag);
  net::CompressTo(net::Pack(net::kPackFlag), buffer, &value, 0, bits);
  live::liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, 1, net::kMsgReply, net::kMsgChannel, nullptr, buffer, net::PackBits(net::kPackFlag) + bits, address, 0, 1, 0, 0);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825AA1C0, trapsManagerNetSendReply);

// trapsManagerNetSendBaitTraps() (name proposed): the shop's basket of bait sent to the host to bait traps with
// (message 379).
void trapsManagerNetSendBaitTraps() {
  uint8_t* const buffer = net::OutgoingBuffer();
  const uint32_t bits = support::supportPinataShop_mePackShopState(buffer);
  net::SendToHost(buffer, bits, net::kMsgBaitTraps);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825AA438, trapsManagerNetSendBaitTraps);

// trapsManagerNetUnpackTraps(buffer, bits, slot) (name proposed): the host's trap list (message 382) read into the
// traps manager: the list emptied, then per trap its scene flag, tag, bait tag, x and z and rotation, made into trap
// data; a trap of the given service slot's scene in a sub garden also finds its avatar and its bait's (1 is no bait)
// again near its place. *bits is advanced past what was read.
void trapsManagerNetUnpackTraps(const uint8_t* buffer, uint32_t* bits, int32_t slot) {
  uint32_t count = 0;
  uint32_t flag = 0;
  uint32_t baitTag = 0;
  uint32_t trapTag = 0;
  ml::mlVec pos = {};
  ml::mlRot_s rot = {};
  float distance = 0.0f;
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  trapsManagerWorkspace_s* const workspace = trapsManagerGetWorkspace();
  workspace->trapList.listSize = 0;
  workspace->trapList.top = workspace->trapList.base;
  net::CompressFrom(net::Pack(net::kPackCount), buffer, &count, 0, *bits);
  *bits += net::CountBits();
  uint32_t left = count;
  if (left == 0) {
    return;
  }
  do {
    net::CompressFrom(net::Pack(net::kPackFlag), buffer, &flag, 0, *bits);
    *bits += net::PackBits(net::kPackFlag);
    net::CompressFrom(net::Pack(net::kPackTag), buffer, &trapTag, 0, *bits);
    *bits += net::PackBits(net::kPackTag);
    net::CompressFrom(net::Pack(net::kPackTag), buffer, &baitTag, 0, *bits);
    pos.y = 0.0f;
    const uint32_t at = net::PackBits(net::kPackTag) + *bits;
    *bits = at;
    net::CompressFrom(net::PositionPack(), buffer, &pos.x, 0, at);
    net::CompressFrom(net::PositionPack(), buffer, &pos.z, 1, at);
    const uint32_t rotationAt = *bits + net::kPositionBits;
    *bits = rotationAt;
    net::CompressFrom(net::RotationPack(), buffer, &rot.p, 0, rotationAt);
    net::CompressFrom(net::RotationPack(), buffer, &rot.y, 1, rotationAt);
    net::CompressFrom(net::RotationPack(), buffer, &rot.r, 2, rotationAt);
    const int32_t sceneId = SceneIdOfFlag(flag);
    const int32_t bait = static_cast<int32_t>(baitTag);
    const int32_t tag = static_cast<int32_t>(trapTag);
    *bits += native::net::netPackInstGetSizeInBits(net::RotationPack());
    trapData_s* const trap = trapsManagerCreateTrapData(tag, bait, &pos, &rot, sceneId);
    if (slot == SlotOfScene(sceneId) && scene != nullptr && support::supportSceneIsThisASubGardenScene(scene) != 0) {
      // The original hands the search the count's word as the distance out.
      avatar::avatarInst_s* const trapAvatar = scene::scenePinataSearchFindClosestPinataTag(scene, nullptr, &pos, tag, 0, &distance, &kFindPlaced, 0, kTrapScale);
      avatar::avatarInst_s* baitAvatar = nullptr;
      if (bait != kNoBait) {
        baitAvatar = scene::scenePinataSearchFindClosestPinataTag(scene, nullptr, &pos, bait, 0, &distance, &kFindPlaced, 0, kBaitScale);
      }
      trap->avatar = trapAvatar;
      trap->bait = baitAvatar;
    }
  } while (--left != 0);
}
DETIP_NATIVE(sub_825A9C40, trapsManagerNetUnpackTraps);

// trapsManagerNetHandlePlaceTraps(msg, size, from) (name proposed): a client's trap request (message 377) on the host:
// the count, the scene flag (33, or 34 when clear) and the limit (read into the flag's word); unless the traps in use
// and those asked exceed the limit, each trap (its tag, x and z at y 0, its rotation) is created as an unbaited trap.
// The client is answered whether it was accepted.
void trapsManagerNetHandlePlaceTraps(const uint8_t* msg, uint32_t size, const live::liveNetworkAddress_s* from) {
  uint32_t limit = 0;
  uint32_t value = 0;
  ml::mlVec pos = {};
  ml::mlRot_s rot = {};
  const uint32_t inUse = trapsManagerGetWorkspace()->trapList.listSize;
  uint8_t* const buffer = net::IncomingBuffer(msg, size);
  net::CompressFrom(net::Pack(net::kPackCount), buffer, &value, 0, 0);
  uint32_t bits = net::CountBits();
  bits += native::net::netPackPinataCompressBoolFrom(buffer, &limit, bits);
  const int32_t sceneId = (limit == 0 ? 1 : 0) + net::kSceneIdNeighbour;
  net::CompressFrom(net::Pack(net::kPackCount), buffer, &limit, 0, bits);
  const uint32_t count = value;
  bits += net::CountBits();
  uint32_t accepted = 0;
  if (!(count + inUse > limit)) {
    for (uint32_t left = count; left != 0; --left) {
      net::CompressFrom(net::Pack(net::kPackTag), buffer, &value, 0, bits);
      pos.y = 0.0f;
      bits += net::PackBits(net::kPackTag);
      net::CompressFrom(net::PositionPack(), buffer, &pos.x, 0, bits);
      net::CompressFrom(net::PositionPack(), buffer, &pos.z, 1, bits);
      bits += net::kPositionBits;
      bits += ml::mlNetRotCompressFrom(buffer, &rot, bits);
      trapsManagerCreateTrapData(static_cast<int32_t>(value), kNoBait, &pos, &rot, sceneId);
    }
    accepted = 1;
  }
  net::ReleaseDataBuffer(buffer);
  trapsManagerNetSendReply(from, accepted, 1);
}
DETIP_NATIVE(sub_825A9FE8, trapsManagerNetHandlePlaceTraps);

// trapsManagerNetHandleReply(msg, size) (name proposed): the host's answer to this machine's trap request (message
// 378), while it holds a service slot: accepted, the basket's objects are given away (a bought trap reported) and the
// basket emptied, and the shop marker goes back to buying; refused, the marker says so and stops waiting.
void trapsManagerNetHandleReply(const uint8_t* msg, uint32_t size) {
  uint32_t accepted = 0;
  uint32_t placed = 0;
  if (support::supportPinataService_meGetLocalSlot() == kNoLocalSlot) {
    return;
  }
  cursor::cursorInst_s* const cursor = TopSceneCursor();
  uint8_t* const buffer = net::IncomingBuffer(msg, size);
  const uint32_t read = native::net::netPackPinataCompressBoolFrom(buffer, &accepted, 0);
  native::net::netPackPinataCompressBoolFrom(buffer, &placed, read);
  net::ReleaseDataBuffer(buffer);
  if (accepted == 0) {
    cursor::cursorMarkerShopShowMarkSpeech(cursor->marker);
    cursor::cursorMarkerSetWaitingForLiveReply(cursor->marker, 0, 0);
    return;
  }
  ds::dsList2_s& basket = support::supportPinataServiceGetWorkspace()->lists[kBasketList];
  const auto* const top = reinterpret_cast<const support::supportPinataShopItem_s*>(basket.top.get());
  for (const auto* entry = reinterpret_cast<const support::supportPinataShopItem_s*>(basket.base.get()); entry < top; ++entry) {
    support::supportPinataMsg_Send_SetOwner(entry->avatar, 0);
    if (static_cast<int32_t>(entry->avatar->_pinata.tagClass) == kTypeTrapItem) {
      support::supportPinataMsg_Send_TrapBought(entry->avatar);
    }
  }
  basket.top = basket.base;
  basket.listSize = 0;
  cursor::cursorMarkerShopReturnToBuying(cursor->marker);
  cursor::cursorMarkerNetSyncHandleShopReply(cursor->marker);
}
DETIP_NATIVE(sub_825AA2D0, trapsManagerNetHandleReply);

}  // namespace detip::native::traps
