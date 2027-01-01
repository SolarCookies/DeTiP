#pragma once

// pinataactor net sync, native: what the pinata actor's create packers (the live, version 1 and version 2 ones) share
// (stage 1 game/pinataactor/pinataactor_netsync_create.h): the packer over the bit offset, the questions the packers ask
// the actor, its accessory slots, its active feelings packed and unpacked, and the packs other modules keep that the
// create messages use.

#include <bit>
#include <cstdint>
#include <cstring>

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_donetsync.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings.h"
#include "game/entity/entity_body_types.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_netsync.h"
#include "game/pinataactor/pinataactor_netsync_create.h"
#include "game/pinataactor/pinataactor_netsync_pending.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "ml/ml_fpu.h"

namespace detip::native::pinataactor::netsyncpack {

using pinatajuice::netsync::EntryBits;

// A pack another module's pending header hands out under another type name: the same netPackInst_s.
inline const net::netPackInst_s* AsPack(const void* pack) {
  return static_cast<const net::netPackInst_s*>(pack);
}

// The create messages' steps over the bit offset: a value packed or unpacked at it with a pack's entry (a pack nothing
// set up handled as retail's zero memory), and the offset moved on.
struct Packer {
  uint8_t* buffer;
  const uint8_t* source;
  uint32_t* offset;

  void Field(const net::netPackInst_s* pack, const void* data, uint32_t index) const { pinatajuice::netsync::CompressTo(pack, buffer, data, index, *offset); }
  void Read(const net::netPackInst_s* pack, void* data, uint32_t index) const { pinatajuice::netsync::CompressFrom(pack, source, data, index, *offset); }
  void Advance(uint32_t bits) const { *offset = *offset + bits; }
};

inline Packer PackerTo(uint8_t* buffer, uint32_t* offset) {
  return Packer{buffer, buffer, offset};
}

inline Packer PackerFrom(const uint8_t* buffer, uint32_t* offset) {
  return Packer{nullptr, buffer, offset};
}

// The animal body of a pinata actor.
inline entity::entityBodyPinataAnimalInst_s* AnimalOf(avatar::avatarInst_s* actor) {
  return entity::EntityAnimalBodyOf(actor::ActorOf(actor)->body);
}

using pinatajuice::JuiceOf;

// A message with two words after its id, the first preset; its answer is the first word afterwards. (The original
// clears the second word for message 624 only and leaves it as its frame had it otherwise; it always starts cleared
// here.)
struct AskMsg {
  obj::objMsg_s header;
  uint32_t first;
  uint32_t second;
};

inline uint32_t AskActor(avatar::avatarInst_s* actor, uint32_t id, uint32_t preset) {
  AskMsg msg;
  obj::objMsgInit(&msg.header, id);
  msg.first = preset;
  msg.second = 0;
  obj::objInstSendMsg(actor::AsObj(actor), &msg.header);
  return msg.first;
}

// The accessory in a slot of the actor's list (dsListGetBlock, inlined): null past its end or without a list.
inline const pinataactorAccessory_s* AccessorySlot(avatar::avatarInst_s* actor, uint32_t slot) {
  const ds::dsList_s* list = PinataActorOf(actor)->accessoryWorkspace.list;
  if (list == nullptr || !(list->listSize > slot)) {
    return nullptr;
  }
  return reinterpret_cast<const pinataactorAccessory_s*>(list->base.get() + list->blockSize * slot);
}

// The accessory tag and colour a slot sends: 1903 (netsynccreate::kNoAccessory) and 14 for an empty slot (a tag of 1
// sent as 1903 too).
inline constexpr uint32_t kDefaultAccessoryColour = 14;

inline uint32_t AccessoryTag(const pinataactorAccessory_s* accessory) {
  const uint32_t tag = accessory != nullptr ? static_cast<uint32_t>(accessory->tag) : 1u;
  return tag == 1 ? static_cast<uint32_t>(netsynccreate::kNoAccessory) : tag;
}

inline uint32_t AccessoryColour(const pinataactorAccessory_s* accessory) {
  return accessory != nullptr ? static_cast<uint32_t>(accessory->colour) : kDefaultAccessoryColour;
}

// The body's state id a create sends, 106 without a body or a state.
inline constexpr uint32_t kDefaultBodyState = 106;

inline uint32_t BodyState(avatar::avatarInst_s* actor) {
  const actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  const uint32_t state = body != nullptr ? body->_state.id : 0u;
  return state != 0 ? state : kDefaultBodyState;
}

// Each of the first `count` feelings whose flag is set on the body and whose value is above 0 or -1 (held for ever)
// packed as its index and value; the offset moves past both packs after each pair.
inline void PackActiveFeelings(const Packer& packer, entity::entityBodyPinataAnimalInst_s* body, uint32_t count, const net::netPackInst_s* indexPack, const net::netPackInst_s* valuePack) {
  for (uint32_t feeling = 0; feeling < count; ++feeling) {
    if (body->pinataBody.pinataBody.flags[entity::entityBodyPinataAnimalFeelingRow(feeling)->flag] == 0) {
      continue;
    }
    const float value = body->_feelings.units[feeling].timer;
    if (!(value > netsynccreate::kFeelingOff) && !(value == netsynccreate::kFeelingForever)) {
      continue;
    }
    packer.Field(indexPack, &feeling, 0u);
    packer.Advance(indexPack->sizeInBits);
    packer.Field(valuePack, &value, 0u);
    packer.Advance(valuePack->sizeInBits);
  }
}

// `pairs` index and value pairs read into the first `count` values, every other value 0.
inline void UnpackActiveFeelings(const Packer& packer, float* values, uint32_t count, const net::netPackInst_s* indexPack, const net::netPackInst_s* valuePack, uint32_t pairs) {
  uint32_t index = 0;
  for (uint32_t i = 0; i < count; ++i) {
    values[i] = 0.0f;
  }
  for (; pairs != 0; --pairs) {
    float value = netsynccreate::kFeelingOff;
    packer.Read(indexPack, &index, 0u);
    packer.Advance(indexPack->sizeInBits);
    packer.Read(valuePack, &value, 0u);
    packer.Advance(valuePack->sizeInBits);
    values[index] = value;
  }
}

// The birth time a create sends: rounded to a whole number (less a hair under a half, then fctid), as a float.
inline float BirthTimeWord(double birth) {
  constexpr double kAlmostHalf = std::bit_cast<double>(UINT64_C(0x3FDFFFFFF543388F));  // 0x821611A0
  return static_cast<float>(ml::fpu::ConvertToInt64(birth - kAlmostHalf));
}

// A time as the word the time pack sends: -1 above 2^32, else the low word of fctidz.
inline uint32_t TimeWord(float time) {
  constexpr float kTwoTo32 = std::bit_cast<float>(0x4F800000u);  // 0x82161988
  if (time > kTwoTo32) {
    return 0xFFFFFFFFu;
  }
  return static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(time));
}

// The age the time pack sends for an actor: the garden clock of its scene less its juice's creation time, 0 without a
// scene. (Retail quirk: no test for a scene without a garden.)
inline uint32_t AgeWord(avatar::avatarInst_s* actor) {
  app::appScene_s* scene = actor->scene;
  if (scene == nullptr) {
    return 0;
  }
  const garden::gardenMain_s* garden = netsynccreate::GardenOfScene(scene);
  return TimeWord(garden::gardenMainGetPlayedSeconds(garden) - JuiceOf(actor)->creationPlayedTime);
}

// The body's two trick words packed as whether each is learnt (the flag pack), then how often a doctor healed it,
// clamped to 0 to 11 (the colour pack); each pack moves the offset on.
inline void PackTricksAndHealed(const Packer& packer, const entity::entityBodyPinataAnimalInst_s* body, const net::netPackInst_s* flagPack, const net::netPackInst_s* colourPack) {
  uint32_t value = body->_tricks.primaryTrickLearnt != 0 ? 1u : 0u;
  packer.Field(flagPack, &value, 0u);
  packer.Advance(EntryBits(flagPack));
  value = body->_tricks.secondaryTrickLearnt != 0 ? 1u : 0u;
  packer.Field(flagPack, &value, 0u);
  packer.Advance(EntryBits(flagPack));
  int32_t healed = body->numberOfTimesHealedByDoctor;
  if (healed < 0) {
    healed = 0;
  } else if (healed > 11) {
    healed = 11;
  }
  value = static_cast<uint32_t>(healed);
  packer.Field(colourPack, &value, 0u);
  packer.Advance(colourPack->sizeInBits);
}

// A word of create params by its byte offset (the version 1 params' slot words run past their named fields).
inline void* ParamsAt(void* params, uint32_t offset) {
  return static_cast<uint8_t*>(params) + offset;
}

}  // namespace detip::native::pinataactor::netsyncpack
