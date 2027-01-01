// entity_avatar_pinata_home_netsync, native: a pinata home over the network: its create message (mode, desired mode,
// the five residents and the A* parts of its vertex path), the residents moving in and out, the residents asked of the
// host, and its mode changes.

#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_net.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_support.h"
#include "game/obj/obj.h"

namespace detip::native::entity {

using namespace home;

namespace {

// A home made in this mode (open) comes back opening.
constexpr int32_t kModeSentOpen = kHomeModeOpen;
constexpr int32_t kModeMadeOpening = kHomeModeOpening;

constexpr int32_t kObjClassActor = 5;  // objInstIsDerivedFrom: an actor

// The live messages.
constexpr uint32_t kMsgAnimalEntered = 194;
constexpr uint32_t kMsgAnimalLeft = 195;
constexpr uint32_t kMsgResidentsRequest = 196;
constexpr uint32_t kMsgResidents = 197;
constexpr uint32_t kMsgMode = 198;

// The pack of a mode or a small count.
const netPackInst_s* SmallPack() {
  return platform::online::netPackPinataGetSmallPack();
}

// The local user's session key as a sign extended byte, -1 without a live user.
uint32_t LocalSessionKey() {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  uint32_t key = 0xFFFFFFFFu;
  if (live::liveUserGroupGetMember(user) != 0) {
    key = live::liveUserGroupGetSessionKey(user, 0u);
  }
  return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
}

// The five resident ids, each from its resident (an empty id for a free bed).
void PackResidentIds(const entityAvatarPinataHomeInst_s* part, uint8_t* buffer, uint32_t* offset) {
  obj::gameIdComplete_s id{};
  for (uint32_t i = 0; i < kHomeBeds; ++i) {
    const avatarInst_s* resident = part->reservedBeds[i];
    if (resident != nullptr) {
      CopyGameId(&id, GameId(resident));
    } else {
      ClearGameId(&id);
    }
    PackId(buffer, &id, *offset);
    *offset += kGameIdBits;
  }
}

}  // namespace

// _entityAvatarPinataHomeNetSyncGetCreateSize(inst): the mode and desired mode packs, the part count, a pack per part,
// and the 105 bits every create message starts with. Retail quirk: the five game ids the pack writes are not counted.
uint32_t _entityAvatarPinataHomeNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const entityAvatarPinataHomeInst_s* part = HomeOf(avatar_support::AsAvatar(inst));
  const uint32_t parts = part->vertexPathAStarNumIndices * PackBits(platform::online::netPackPinataGetPack(kPackPart));
  return parts + (PackBits(SmallPack()) << 1) + PackBits(platform::online::netPackPinataGetPack(kPackPartCount)) + kCreateHeaderBits;
}
DETIP_NATIVE(sub_82344B38, _entityAvatarPinataHomeNetSyncGetCreateSize);

// _entityAvatarPinataHomeNetSyncGetCreateParamsSize(params): the create params' size (388 bytes on the guest).
uint32_t _entityAvatarPinataHomeNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(entityAvatarPinataHomeCreateParams_s));
}
DETIP_NATIVE(sub_82344B68, _entityAvatarPinataHomeNetSyncGetCreateParamsSize);

// _entityAvatarPinataHomeNetSyncPackCreate(inst, buffer, offset): the mode, the desired mode, the resident ids, then the
// part count and each part.
void _entityAvatarPinataHomeNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  const entityAvatarPinataHomeInst_s* part = HomeOf(avatar_support::AsAvatar(inst));
  PackAt(SmallPack(), buffer, &part->mode, offset);
  PackAt(SmallPack(), buffer, &part->desiredMode, offset);
  PackResidentIds(part, buffer, offset);
  uint32_t value = part->vertexPathAStarNumIndices;
  PackAt(platform::online::netPackPinataGetPack(kPackPartCount), buffer, &value, offset);
  if (part->vertexPathAStarNumIndices == 0) {
    return;
  }
  uint32_t i = 0;
  do {
    value = static_cast<uint32_t>(part->vertexPathAStarIndices[i]);
    PackAt(platform::online::netPackPinataGetPack(kPackPart), buffer, &value, offset);
    ++i;
  } while (i < part->vertexPathAStarNumIndices);
}
DETIP_NATIVE(sub_82344B70, _entityAvatarPinataHomeNetSyncPackCreate);

// _entityAvatarPinataHomeNetSyncUnpackCreate(inst, params, buffer, offset): the mode, desired mode, resident ids, part
// count and parts read into the create params.
void _entityAvatarPinataHomeNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  auto* create = reinterpret_cast<entityAvatarPinataHomeCreateParams_s*>(params);
  UnpackAt(SmallPack(), buffer, &create->mode, offset);
  UnpackAt(SmallPack(), buffer, &create->desiredMode, offset);
  obj::gameIdComplete_s id{};
  for (uint32_t i = 0; i < kHomeBeds; ++i) {
    UnpackId(buffer, &id, *offset);
    CopyGameId(&create->residentIds[i], &id);
    *offset += kGameIdBits;
  }
  UnpackAt(platform::online::netPackPinataGetPack(kPackPartCount), buffer, &create->partCount, offset);
  if (create->partCount == 0) {
    return;
  }
  uint32_t i = 0;
  do {
    UnpackAt(platform::online::netPackPinataGetPack(kPackPart), buffer, &create->parts[i], offset);
    ++i;
  } while (i < create->partCount);
}
DETIP_NATIVE(sub_82344D18, _entityAvatarPinataHomeNetSyncUnpackCreate);

// _entityAvatarPinataHomeNetSyncCreateExecute(inst, params): the pinata avatar made from the params, given its desired
// mode and its mode (a home sent open comes back opening, the params changed too), each resident moved in when it
// exists here or waited for, and its parts. Returns it, or null.
obj::objInst_s* _entityAvatarPinataHomeNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  obj::objInst_s* made = pinataavatar::_pinataavatarNetSyncCreateExecute(inst, params);
  if (made == nullptr) {
    return nullptr;
  }
  auto* create = reinterpret_cast<entityAvatarPinataHomeCreateParams_s*>(params);
  avatarInst_s* home = avatar_support::AsAvatar(made);
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  part->desiredMode = create->desiredMode;
  if (create->mode == kModeSentOpen) {
    create->mode = kModeMadeOpening;
  }
  entityAvatarPinataHomeSetMode(home, create->mode);
  for (uint32_t i = 0; i < kHomeBeds; ++i) {
    const obj::gameIdComplete_s* id = &create->residentIds[i];
    avatarInst_s* resident = FindOwner(id);
    if (resident != nullptr) {
      entityAvatarPinataHomeReserveBed(home, resident);
      continue;
    }
    if (id->id == 0) {
      continue;
    }
    part->bedPatchups[i] = game::gameIdPatchupAddTask(id, &part->reservedBeds[i], entityAvatarPinataHomeNetSyncPatchupCallback, home);
    CopyGameId(&part->bedPatchupIds[i], id);
  }
  part->vertexPathAStarNumIndices = create->partCount;
  for (uint32_t i = 0; i < create->partCount; ++i) {
    part->vertexPathAStarIndices[i] = create->parts[i];
  }
  return made;
}
DETIP_NATIVE(sub_82344E90, _entityAvatarPinataHomeNetSyncCreateExecute);

// entityAvatarPinataHomeNetSyncPatchupCallback(resident, id, home): a resident the home waited for has arrived: it moves
// in, and the id and task it was waited for by are cleared.
void entityAvatarPinataHomeNetSyncPatchupCallback(avatarInst_s* resident, const obj::gameIdComplete_s* id, void* home) {
  auto* avatar = static_cast<avatarInst_s*>(home);
  entityAvatarPinataHomeReserveBed(avatar, resident);
  entityAvatarPinataHomeInst_s* part = HomeOf(avatar);
  for (uint32_t i = 0; i < kHomeBeds; ++i) {
    obj::gameIdComplete_s* waited = &part->bedPatchupIds[i];
    if (SameGameId(waited, id)) {
      ClearGameId(waited);
      part->bedPatchups[i] = nullptr;
      return;
    }
  }
}
DETIP_NATIVE(sub_82344FE8, entityAvatarPinataHomeNetSyncPatchupCallback);

// entityAvatarPinataHomeNetSyncSendAnimalEntered(home, animal): every session member told the animal moved in.
void entityAvatarPinataHomeNetSyncSendAnimalEntered(avatarInst_s* home, avatarInst_s* animal) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, home);
  PackId(buffer, GameId(animal), kGameIdBits);
  SendToSessionMembers(kMsgAnimalEntered, buffer, kGameIdBits * 2);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823450C8, entityAvatarPinataHomeNetSyncSendAnimalEntered);

// entityAvatarPinataHomeNetSyncHandleAnimalEntered(home, msg, offset): the animal named moves in, unless it already
// lives here.
void entityAvatarPinataHomeNetSyncHandleAnimalEntered(avatarInst_s* home, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  obj::gameIdComplete_s id{};
  UnpackId(buffer, &id, kGameIdBits);
  avatarInst_s* animal = FindOwner(&id);
  if (animal != nullptr) {
    const entityAvatarPinataHomeInst_s* part = HomeOf(home);
    bool resident = false;
    for (uint32_t i = 0; i < kHomeBeds; ++i) {
      if (part->reservedBeds[i].get() == animal) {
        resident = true;
        break;
      }
    }
    if (!resident) {
      entityAvatarPinataHomeReserveBed(home, animal);
    }
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82345228, entityAvatarPinataHomeNetSyncHandleAnimalEntered);

// entityAvatarPinataHomeNetSyncSendAnimalLeft(home, animal): every session member told the animal left the home. The
// message goes to the animal (its game id first), then whether a home follows and the home's id. (Stage 1 names the
// two parameters the other way round.)
void entityAvatarPinataHomeNetSyncSendAnimalLeft(avatarInst_s* home, avatarInst_s* animal) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, animal);
  PackFlag(buffer, home != nullptr ? 1u : 0u, kGameIdBits);
  uint32_t bits = FirstEntryBits(platform::online::netPackGetFlagPack()) + kGameIdBits;
  if (home != nullptr) {
    PackId(buffer, GameId(home), bits);
    bits += kGameIdBits;
  }
  SendToSessionMembers(kMsgAnimalLeft, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82345318, entityAvatarPinataHomeNetSyncSendAnimalLeft);

// entityAvatarPinataHomeNetSyncHandleAnimalLeft(animal, msg, offset): the message the animal gets: the home named checks
// it out, when both are in the garden. (Stage 1 names the animal home.)
void entityAvatarPinataHomeNetSyncHandleAnimalLeft(avatarInst_s* animal, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  uint32_t hasHome = 0;
  const uint32_t bits = UnpackBool(buffer, &hasHome, kGameIdBits) + kGameIdBits;
  if (hasHome != 0) {
    obj::gameIdComplete_s id{};
    UnpackId(buffer, &id, bits);
    avatarInst_s* home = FindOwner(&id);
    if (home != nullptr && home->scene.get() != nullptr && animal->scene.get() != nullptr) {
      entityAvatarPinataHomeCheckOut(home, animal, 1u);
    }
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823454C0, entityAvatarPinataHomeNetSyncHandleAnimalLeft);

// entityAvatarPinataHomeNetSyncSendResidentsRequest(home): the host asked for the home's residents, with this box's
// session key to answer to.
void entityAvatarPinataHomeNetSyncSendResidentsRequest(avatarInst_s* home) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, home);
  const uint32_t key = LocalSessionKey();
  const netPackInst_s* keyPack = platform::online::liveMsgsGetSessionKeyPack();
  platform::online::netPackInstCompressTo(keyPack, buffer, &key, 0u, kGameIdBits);
  SendToHost(kMsgResidentsRequest, buffer, FirstEntryBits(keyPack) + kGameIdBits, 2u);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_823455F8, entityAvatarPinataHomeNetSyncSendResidentsRequest);

// entityAvatarPinataHomeNetSyncHandleResidentsRequest(home, msg, offset): the box that asked is sent the home's
// residents: their ids, then their count.
void entityAvatarPinataHomeNetSyncHandleResidentsRequest(avatarInst_s* home, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* received = UnpackLiveMsg(msg, offset);
  uint8_t key = 0;
  net::netPackCommonCompressSessionKeyFrom(received, &key, kGameIdBits);
  ReleaseDataBuffer(received);
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, home);
  const netPackInst_s* countPack = platform::online::netPackPinataGetPack(kPackResidentCount);
  uint32_t bits = PackBits(countPack) + kGameIdBits;
  uint32_t residents = 0;
  const entityAvatarPinataHomeInst_s* part = HomeOf(home);
  for (uint32_t i = 0; i < kHomeBeds; ++i) {
    const avatarInst_s* resident = part->reservedBeds[i];
    if (resident != nullptr) {
      PackId(buffer, GameId(resident), bits);
      bits += kGameIdBits;
      ++residents;
    }
  }
  platform::online::netPackInstCompressTo(countPack, buffer, &residents, 0u, kGameIdBits);
  SendToMember(key, kMsgResidents, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82345750, entityAvatarPinataHomeNetSyncHandleResidentsRequest);

// entityAvatarPinataHomeNetSyncHandleResidents(home, msg, offset): the host's residents replace the home's own: each
// resident let go (the juice's resident call told), then each actor named moves in.
void entityAvatarPinataHomeNetSyncHandleResidents(avatarInst_s* home, platform::online::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  for (uint32_t i = 0; i < kHomeBeds; ++i) {
    avatarInst_s* resident = part->reservedBeds[i];
    if (resident != nullptr) {
      pinatajuice::pinatajuiceInst_s* juice = JuiceOf(home);
      const pinatajuice::pinatajuiceResidentFunc callback = pinatajuice::pinatajuiceInstGetOnResident(juice);
      if (callback != nullptr) {
        callback(juice->avatar, resident, 0u);
      }
    }
    part->reservedBeds[i] = nullptr;
  }
  const netPackInst_s* countPack = platform::online::netPackPinataGetPack(kPackResidentCount);
  uint32_t count = 0;
  platform::online::netPackInstCompressFrom(countPack, buffer, &count, 0u, kGameIdBits);
  uint32_t bits = PackBits(countPack) + kGameIdBits;
  uint32_t left = count;
  for (; left != 0; --left) {
    obj::gameIdComplete_s id{};
    UnpackId(buffer, &id, bits);
    avatarInst_s* animal = FindOwner(&id);
    bits += kGameIdBits;
    if (animal != nullptr && obj::objInstIsDerivedFrom(avatar_support::AsObj(animal), kObjClassActor) != 0) {
      entityAvatarPinataHomeReserveBed(home, animal);
    }
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82345958, entityAvatarPinataHomeNetSyncHandleResidents);

// entityAvatarPinataHomeNetSyncSendMode(home, mode, produce): every session member told the home's new mode, whether it
// opens inwards, and the produce made (null for none).
void entityAvatarPinataHomeNetSyncSendMode(avatarInst_s* home, int32_t mode, avatarInst_s* produce) {
  uint8_t* buffer = GetDataBuffer(1u);
  PackGameId(buffer, home);
  platform::online::netPackInstCompressTo(SmallPack(), buffer, &mode, 0u, kGameIdBits);
  uint32_t bits = PackBits(SmallPack()) + kGameIdBits;
  const netPackInst_s* flagPack = platform::online::netPackGetFlagPack();
  PackFlag(buffer, HomeOf(home)->openInwards != 0 ? 1u : 0u, bits);
  bits += FirstEntryBits(flagPack);
  PackFlag(buffer, produce != nullptr ? 1u : 0u, bits);
  bits += FirstEntryBits(flagPack);
  if (produce != nullptr) {
    PackId(buffer, GameId(produce), bits);
    bits += kGameIdBits;
  }
  SendToSessionMembers(kMsgMode, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82345AB8, entityAvatarPinataHomeNetSyncSendMode);

// entityAvatarPinataHomeNetSyncHandleMode(home, msg, offset): the home's inwards flag and mode from the message, the
// produce made waited for, when the home is in the garden.
void entityAvatarPinataHomeNetSyncHandleMode(avatarInst_s* home, platform::online::liveMsg_s* msg, uint32_t offset) {
  if (home->scene.get() == nullptr) {
    return;
  }
  entityAvatarPinataHomeInst_s* part = HomeOf(home);
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  int32_t mode = 0;
  platform::online::netPackInstCompressFrom(SmallPack(), buffer, &mode, 0u, kGameIdBits);
  uint32_t bits = PackBits(SmallPack()) + kGameIdBits;
  bits += UnpackBool(buffer, &part->openInwards, bits);
  uint32_t hasProduce = 0;
  const uint32_t produceBits = UnpackBool(buffer, &hasProduce, bits) + bits;
  if (hasProduce != 0) {
    obj::gameIdComplete_s id{};
    UnpackId(buffer, &id, produceBits);
    part->producePatchup = game::gameIdPatchupAddTask(&id, nullptr, entityAvatarPinataHomeNetSyncProduceCreatedCallback, home);
  }
  entityAvatarPinataHomeSetMode(home, mode);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82345CB8, entityAvatarPinataHomeNetSyncHandleMode);

// entityAvatarPinataHomeNetSyncProduceCreatedCallback(produce, id, home): the produce the home waited for.
void entityAvatarPinataHomeNetSyncProduceCreatedCallback(avatarInst_s* produce, [[maybe_unused]] const obj::gameIdComplete_s* id, void* home) {
  HomeOf(static_cast<avatarInst_s*>(home))->produce.produceAvatar = produce;
}
DETIP_NATIVE(sub_82345DE0, entityAvatarPinataHomeNetSyncProduceCreatedCallback);

}  // namespace detip::native::entity
