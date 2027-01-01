// pinataactor_dov2netsync, native: the pinata actor as a digital object, version 2 of its create message: its sizes, the
// pack and unpack of the actor's state (with the dragon's and the dinosaur's switches and the requirement memories), the
// pest test and the execute that spawns the pinata from the received params.

#include <bit>
#include <cstddef>
#include <cstring>
#include <string>

#include "core/native.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_accessory_pending.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/pinataactor/pinataactor_netsync_create.h"
#include "game/pinataactor/pinataactor_netsync_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/tags/tags_raw.h"

namespace detip::native::pinataactor {

using namespace netsynccreate;
using namespace netsyncpack;

namespace {

// The actor pack's entries: the tag, pest taming, the body's state and shown byte, six accessory tags and colours, the
// feeling count, mating, the body's grow up timer, variant colour, wildcard, its switch, extra value and ready to
// produce flag, nine accessory bonuses and the happy meter.
constexpr uint32_t kEntryTag = 0;
constexpr uint32_t kEntryTamed = 1;
constexpr uint32_t kEntryBodyState = 2;
constexpr uint32_t kEntryShown = 3;
constexpr uint32_t kEntryFirstTag = 4;
constexpr uint32_t kEntryFirstColour = 10;
constexpr uint32_t kEntryFeelingCount = 16;
constexpr uint32_t kEntryCanMate = 17;
constexpr uint32_t kEntryGrowUpTimer = 18;
constexpr uint32_t kEntryVariantColour = 19;
constexpr uint32_t kEntryWildcard = 20;
constexpr uint32_t kEntryWildcardSwitch = 21;
constexpr uint32_t kEntryBirthTime = 22;
constexpr uint32_t kEntryReadyToProduce = 23;
constexpr uint32_t kEntryFirstBonus = 24;
constexpr uint32_t kEntryHappyMeter = 33;

// The pinata packs the message uses besides the bool pack (byte offsets into the pinata pack workspace): a time, a
// switch and the doctor's healing count.
constexpr uint32_t kTimePack = 0x1B0;
constexpr uint32_t kSwitchPack = 0x1D0;
constexpr uint32_t kHealedPack = 0x1E0;

constexpr uint32_t kMsgFeelingCount = 555;
constexpr uint32_t kStateWild = 0;
constexpr uint32_t kStatePet = 2;

// The packs other modules keep: the live main's actor and body packs and feeling pair packs, and the animal body's two
// words pack.
const net::netPackInst_s* ActorPack() {
  return AsPack(net::netPackGetPinataActorDOV2Pack());
}

const net::netPackInst_s* BodyPack() {
  return AsPack(net::netPackGetPinataActorDOV2BodyPack());
}

const net::netPackInst_s* FeelingIndexPack() {
  return AsPack(net::netPackGetPinataDOV2FeelingsPack());
}

const net::netPackInst_s* FeelingValuePack() {
  return AsPack(net::netPackGetPinataDOV2FeelingTimePack());
}

const net::netPackInst_s* KeysPack() {
  return AsPack(entity::entityBodyPinataAnimalGetDOV2CreateKeysPack());
}

constexpr float kPestScale = 0.5f;  // 0x820CC70C
constexpr uint32_t kPestOwnerA = 0;  // what the pest spawn is given in r9 and r10
constexpr uint32_t kPestOwnerB = 5;
constexpr uint32_t kPropertyFlag = 0x4000000u;

// Native only: the mod's custom variant a pinata is, as the message carries it at its end; empty for none, and for a name too
// long to be sent whole.
std::u16string ModVariantOf(const avatar::avatarInst_s* actor) {
  std::u16string variant = modding::variants::VariantPacked(actor);
  return variant.size() < kCreateModVariantLength ? variant : std::u16string();
}

// Native only: a mod's accessories. The message's accessory entries hold only the game's own (1903 to 2148), so a worn
// accessory of a mod is sent as an empty slot there and by its tag in one entry a slot at the message's very end.
struct ModAccessories {
  int32_t tags[kCreateAccessorySlots] = {};  // the null tag for a slot without one
  bool any = false;
};

ModAccessories ModAccessoriesOf(avatar::avatarInst_s* actor) {
  ModAccessories found;
  for (uint32_t slot = 0; slot < kCreateAccessorySlots; ++slot) {
    const int32_t tag = static_cast<int32_t>(AccessoryTag(AccessorySlot(actor, slot)));
    found.tags[slot] = tag >= tags::kFirstModTag ? tag : tags::kNullTag;
    found.any = found.any || tag >= tags::kFirstModTag;
  }
  return found;
}

// Native only: the bits the message has after the game's own: the custom variant's name, then the mods' accessories.
// Neither is there for a pinata of the game's own, and the name alone when no mod's accessory is worn.
uint32_t ModPartBits(avatar::avatarInst_s* actor) {
  const std::u16string variant = ModVariantOf(actor);
  const bool accessories = ModAccessoriesOf(actor).any;
  if (variant.empty() && !accessories) {
    return 0;
  }
  return net::netPackCommonStringUnicodeGetSize(variant.c_str(), kCreateModVariantLength) + (accessories ? kCreateAccessorySlots * net::kTagEntryBits : 0u);
}

void PackModPart(avatar::avatarInst_s* actor, uint8_t* buffer, uint32_t* offset) {
  const std::u16string variant = ModVariantOf(actor);
  const ModAccessories accessories = ModAccessoriesOf(actor);
  if (variant.empty() && !accessories.any) {
    return;
  }
  net::netPackCommonStringUnicodeTo(variant.c_str(), kCreateModVariantLength, buffer, offset);
  if (!accessories.any) {
    return;
  }
  for (const int32_t tag : accessories.tags) {
    net::netPackTagTo(buffer, tag, *offset);
    *offset += net::kTagEntryBits;
  }
}

// What the message has up to `end` after the game's own part. Bits that are not laid out as PackModPart does are no mod's
// part: no variant and no accessory is taken from them.
void UnpackModPart(pinataactorDOV2ModCreateParams_s* params, const uint8_t* buffer, uint32_t* offset, uint32_t end) {
  params->variant[0] = 0;
  if (*offset >= end) {
    return;
  }
  net::netPackCommonStringUnicodeFrom(params->variant, kCreateModVariantLength, buffer, offset);
  const bool accessories = *offset + kCreateAccessorySlots * net::kTagEntryBits == end;
  params->variant[*offset == end || accessories ? kCreateModVariantLength - 1 : 0] = 0;
  for (uint32_t slot = 0; accessories && slot < kCreateAccessorySlots; ++slot) {
    const int32_t tag = net::netPackTagFrom(buffer, *offset);
    tags::TracePackedTag(*offset, tag);
    *offset += net::kTagEntryBits;
    if (tag >= tags::kFirstModTag) {
      params->game.accessoryTags[slot] = tag;
    }
  }
  *offset = end;
}

// The spawn's position: the identity quaternion's first three words (0x820EB760), the origin.
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};

}  // namespace

// _pinataactorDOV2NetSyncGetCreateSize(obj): the bits of the actor's version 2 create message: the actor's and the
// body's packs, an index and value pair per active feeling, the body's two words, the juice's part with its name, the
// tricks and healing of a tag of no class, the switches of tags 32 and 29, the requirement memories and two times.
uint32_t _pinataactorDOV2NetSyncGetCreateSize(const obj::objInst_s* inst) {
  avatar::avatarInst_s* actor = actor::AsAvatar(const_cast<obj::objInst_s*>(inst));
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  const uint32_t fixed = BodyPack()->sizeInBits + ActorPack()->sizeInBits;
  const uint32_t feelingA = FeelingIndexPack()->sizeInBits;
  const uint32_t feelingB = FeelingValuePack()->sizeInBits;
  const uint32_t feelings = support::supportPinataMsg_Send_CountActiveFeelings(actor);
  const uint32_t header = KeysPack()->sizeInBits;
  const uint32_t withFeelings = feelings * (feelingB + feelingA) + fixed;
  const uint32_t juiceBits = pinatajuice::pinatajuiceDOV2NetSyncGetCreateSize(juice, 1u);
  const int32_t tag = juice->tag;
  uint32_t bits = juiceBits + header + withFeelings;
  if (support::supportPinataTagClassify(tag) == 0) {
    bits = net::netPackPinataGetPack(kHealedPack)->sizeInBits + bits + 2;
  }
  const uint32_t switchBits = net::netPackPinataGetPack(kSwitchPack)->sizeInBits;
  if (tag == kTagDragon) {
    bits += switchBits * kDragonSwitches;
  } else if (tag == kTagDinosaur) {
    bits += switchBits * kDinosaurSwitches;
  }
  const uint32_t extra = requirements::requirementsManagerGetPackedMemoriesSize(actor);
  bits += ModPartBits(actor);
  return extra + net::netPackPinataGetPack(kTimePack)->sizeInBits * 2 + bits;
}
DETIP_NATIVE(sub_82506740, _pinataactorDOV2NetSyncGetCreateSize);

// _pinataactorDOV2NetSyncPackCreate(obj, buffer, offset): the version 2 create message: the actor's 34 fields (its tag,
// pest taming, the body's state and shown byte, six accessory slots, the feeling count, mating, the body's grow up
// timer, variant colour, wildcard and its switch, extra value and ready to produce flag, the accessory bonuses and the
// happy meter), the body's health, the active feelings, the body's two words, the juice with its name, the tricks and
// healing of an actor in state 0, the dragon's or dinosaur's switches, the requirement memories and two times (the
// distance travelled and the age).
void _pinataactorDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* actor = actor::AsAvatar(inst);
  const Packer packer = PackerTo(buffer, offset);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  entity::entityBodyPinataAnimalInst_s* body = AnimalOf(actor);
  const net::netPackInst_s* actorPack = ActorPack();

  uint32_t value = static_cast<uint32_t>(actor->_pinata.tag);
  packer.Field(actorPack, &value, kEntryTag);
  value = 0;
  uint32_t tamed = 0;
  if (support::supportPinataMsg_Send_WasTamedFromPest(actor, &tamed) != 0) {
    value = tamed;
  }
  packer.Field(actorPack, &value, kEntryTamed);
  value = BodyState(actor);
  packer.Field(actorPack, &value, kEntryBodyState);
  uint32_t shown = 1;
  const uint32_t state = actor->_pinata.tagClass;
  if ((state == kStateWild || state == kStatePet) && actor::ActorOf(actor)->body != nullptr) {
    shown = PinataBodyOf(actor::ActorOf(actor)->body)->flags[kFlagWantResident];
  }
  value = shown != 0 ? 1u : 0u;
  packer.Field(actorPack, &value, kEntryShown);

  for (uint32_t slot = 0; slot < kCreateAccessorySlots; ++slot) {
    const pinataactorAccessory_s* accessory = AccessorySlot(actor, slot);
    const uint32_t worn = AccessoryTag(accessory);
    const uint32_t tag = worn >= static_cast<uint32_t>(tags::kFirstModTag) ? static_cast<uint32_t>(kNoAccessory) : worn;  // a mod's goes at the end
    const uint32_t colour = AccessoryColour(accessory);
    packer.Field(actorPack, &tag, kEntryFirstTag + slot);
    packer.Field(actorPack, &colour, kEntryFirstColour + slot);
  }

  value = AskActor(actor, kMsgFeelingCount, 0u);
  packer.Field(actorPack, &value, kEntryFeelingCount);
  packer.Field(actorPack, &PinataActorOf(actor)->canMate, kEntryCanMate);
  packer.Field(actorPack, &body->growUpTimer, kEntryGrowUpTimer);
  packer.Field(actorPack, &body->variantColour, kEntryVariantColour);
  const uint32_t wildcard = body->isWildcard != 0 ? 1u : 0u;
  packer.Field(actorPack, &wildcard, kEntryWildcard);
  value = wildcard != 0 ? std::bit_cast<uint32_t>(body->wildcardSwitchId) : 0u;
  packer.Field(actorPack, &value, kEntryWildcardSwitch);
  const float birth = BirthTimeWord(body->_lifecycle.extraValue);
  packer.Field(actorPack, &birth, kEntryBirthTime);
  packer.Field(actorPack, &body->readyToProduce, kEntryReadyToProduce);
  for (uint32_t i = 0; i < kBonusCount; ++i) {
    packer.Field(actorPack, &PinataActorOf(actor)->accessoryBonuses[i], kEntryFirstBonus + i);
  }
  value = static_cast<uint32_t>(entity::entityBodyPinataHappyMeterGetValue(reinterpret_cast<entity::entityBodyPinataInst_s*>(body)));
  packer.Field(actorPack, &value, kEntryHappyMeter);
  packer.Advance(actorPack->sizeInBits);

  packer.Field(BodyPack(), &body->health, 0u);
  packer.Advance(BodyPack()->sizeInBits);
  PackActiveFeelings(packer, body, kCreateFeelings, FeelingIndexPack(), FeelingValuePack());
  packer.Field(KeysPack(), &body->fightsWonThisLevelCount, 0u);
  packer.Field(KeysPack(), &body->fightLevel, 1u);
  packer.Advance(KeysPack()->sizeInBits);
  pinatajuice::pinatajuiceDOV2NetSyncPackCreate(juice, actor, buffer, offset, 1u);

  if (actor->_pinata.tagClass == kStateWild) {
    PackTricksAndHealed(packer, body, net::netPackPinataGetPack(net::kPinataPackBool), net::netPackPinataGetPack(kHealedPack));
  }

  const int32_t tag = actor->_pinata.tag;
  if (tag == kTagDragon || tag == kTagDinosaur) {
    uint32_t index = 0;
    if (tag == kTagDragon) {
      support::supportPinataAnimalDragonPackSwitches(buffer, actor, offset);
      index = entity::entityBodyPinataAnimalDragonGetTextureIndex(actor);
    } else {
      support::supportPinataAnimalDinosaurPackSwitches(buffer, actor, offset);
      index = support::supportPinataAnimalDinosaurGetColourIndex(actor);
    }
    const net::netPackInst_s* switchPack = net::netPackPinataGetPack(kSwitchPack);
    packer.Field(switchPack, &index, 0u);
    packer.Advance(switchPack->sizeInBits);
  }
  requirements::requirementsManagerPackMemories(buffer, actor, offset);

  const net::netPackInst_s* timePack = net::netPackPinataGetPack(kTimePack);
  value = TimeWord(body->pinataBody.pinataBody.distanceTravelled);
  packer.Field(timePack, &value, 0u);
  packer.Advance(timePack->sizeInBits);
  value = AgeWord(actor);
  packer.Field(timePack, &value, 0u);
  packer.Advance(timePack->sizeInBits);
  PackModPart(actor, buffer, offset);
}
DETIP_NATIVE(sub_82506810, _pinataactorDOV2NetSyncPackCreate);

// _pinataactorDOV2NetSyncUnpackCreate(obj, params, buffer, offset): the version 2 create message read into the create
// params. The tricks and healing come for a tag the classifier gives 0 (the pack sends them for an actor in state 0),
// the 10 dragon or 4 dinosaur switches by the tag. (Retail reads only the first 12 feelings' values clear before the
// pairs; the other four keep what the params held.)
void _pinataactorDOV2NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* objParams, const uint8_t* buffer, uint32_t* offset) {
  pinataactorDOV2CreateParams_s* params = reinterpret_cast<pinataactorDOV2CreateParams_s*>(objParams);
  const Packer packer = PackerFrom(buffer, offset);
  const net::netPackInst_s* actorPack = ActorPack();
  packer.Read(actorPack, &params->spawnTag, kEntryTag);
  tags::TracePackedOwnTag();
  packer.Read(actorPack, &params->tag, kEntryTamed);
  packer.Read(actorPack, &params->resident, kEntryShown);
  packer.Read(actorPack, &params->bodyState, kEntryBodyState);
  for (uint32_t slot = 0; slot < kCreateAccessorySlots; ++slot) {
    packer.Read(actorPack, &params->accessoryTags[slot], kEntryFirstTag + slot);
    packer.Read(actorPack, &params->accessoryColours[slot], kEntryFirstColour + slot);
  }
  uint32_t feelingPairs = 0;
  packer.Read(actorPack, &feelingPairs, kEntryFeelingCount);
  for (uint32_t index = kEntryCanMate; index <= kEntryHappyMeter; ++index) {
    packer.Read(actorPack, ParamsAt(params, offsetof(pinataactorDOV2CreateParams_s, canMate) + (index - kEntryCanMate) * 4), index);
  }
  packer.Advance(actorPack->sizeInBits);
  packer.Read(BodyPack(), &params->health, 0u);
  packer.Advance(BodyPack()->sizeInBits);
  UnpackActiveFeelings(packer, params->feelings, kDOV1Feelings, FeelingIndexPack(), FeelingValuePack(), feelingPairs);
  packer.Read(KeysPack(), params->bodyKeys[0], 0u);
  packer.Read(KeysPack(), params->bodyKeys[1], 1u);
  packer.Advance(KeysPack()->sizeInBits);
  pinatajuice::pinatajuiceDOV2NetSyncUnpackCreate(reinterpret_cast<pinatajuice::pinatajuiceDOV2NetSyncCreateData_s*>(&params->scale), buffer, offset, 1u);

  if (support::supportPinataTagClassify(params->spawnTag) == 0) {
    const net::netPackInst_s* flagPack = net::netPackPinataGetPack(net::kPinataPackBool);
    uint32_t flag = 0;
    packer.Read(flagPack, &flag, 0u);
    params->flagWords[0] = flag != 0 ? 1u : 0u;
    packer.Advance(EntryBits(flagPack));
    packer.Read(flagPack, &flag, 0u);
    params->flagWords[1] = flag != 0 ? 1u : 0u;
    packer.Advance(EntryBits(flagPack));
    const net::netPackInst_s* healedPack = net::netPackPinataGetPack(kHealedPack);
    packer.Read(healedPack, &params->colour, 0u);
    packer.Advance(healedPack->sizeInBits);
  }
  const int32_t tag = params->spawnTag;
  if (tag == kTagDragon || tag == kTagDinosaur) {
    uint32_t* switches = tag == kTagDragon ? params->dragonSwitches : params->dinosaurSwitches;
    const uint32_t count = tag == kTagDragon ? kDragonSwitches : kDinosaurSwitches;
    const net::netPackInst_s* switchPack = net::netPackPinataGetPack(kSwitchPack);
    for (uint32_t i = 0; i < count; ++i) {
      packer.Read(switchPack, &switches[i], 0u);
      packer.Advance(switchPack->sizeInBits);
    }
  }
  requirements::requirementsManagerUnpackMemories(buffer, offset, params->memories, &params->memoryCount);
  const net::netPackInst_s* timePack = net::netPackPinataGetPack(kTimePack);
  packer.Read(timePack, &params->distanceWord, 0u);
  packer.Advance(timePack->sizeInBits);
  packer.Read(timePack, &params->ageWord, 0u);
  packer.Advance(timePack->sizeInBits);
  // The size is the message's end (objNetSyncUnpackDOV2CreateParams).
  UnpackModPart(reinterpret_cast<pinataactorDOV2ModCreateParams_s*>(params), buffer, offset, objParams->size);
}
DETIP_NATIVE(sub_82506FC8, _pinataactorDOV2NetSyncUnpackCreate);

// _pinataactorDOV2NetSyncGetCreateParamsSize(params): the size of the version 2 create params (1644 bytes, and natively a
// mod's custom variant's name after them).
uint32_t _pinataactorDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params) {
  const bool mod_variant = reinterpret_cast<const pinataactorDOV2ModCreateParams_s*>(params)->variant[0] != 0;
  return static_cast<uint32_t>(mod_variant ? sizeof(pinataactorDOV2ModCreateParams_s) : sizeof(pinataactorDOV2CreateParams_s));
}
DETIP_NATIVE(sub_82506808, _pinataactorDOV2NetSyncGetCreateParamsSize);

// pinataActorDOV2NetSyncIsPest(params): as the version 1 test, with the tag at +44. The stats unit opened for the tag
// is not closed, as in the original.
uint32_t pinataActorDOV2NetSyncIsPest(const pinataactorDOV2CreateParams_s* params) {
  return IsPest(params->tag);
}
DETIP_NATIVE(sub_82507B38, pinataActorDOV2NetSyncIsPest);

// _pinataactorDOV2NetSyncCreateExecute([unused] obj, params): the pinata the version 2 create message describes,
// spawned in the active scene. A pest is spawned plainly at half scale and made not resident (and returned);
// otherwise the pinata is spawned for the net and given everything the message carried: transmutation, age,
// maturity, model, accessories, residency, keys, name, feelings, values, label, switches, memories, distance, age and
// properties. Returns it, null when it could not be spawned.
avatar::avatarInst_s* _pinataactorDOV2NetSyncCreateExecute([[maybe_unused]] obj::objInst_s* obj, pinataactorDOV2CreateParams_s* params) {
  app::appScene_s* scene = ActiveScene();
  if (pinataActorDOV2NetSyncIsPest(params) != 0) {
    avatar::avatarInst_s* pest = spawn::spawn_supportPinataCreateGeneralEx(scene, &kOrigin, &params->rotation, params->tag, kPestOwnerA, kPestOwnerB, params->scale, kPestScale);
    support::supportPinataMsg_Send_SetResident(pest, 0u, 1u);
    return pest;
  }
  garden::gardenMain_s* garden = GardenOfScene(scene);
  const float clock = garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
  avatar::avatarInst_s* actor = support::supportPinataCreateGeneralForNet(scene, &kOrigin, &params->rotation, params->scale, params->spawnTag, params->age, clock, params->juiceOwner, nullptr);
  if (actor == nullptr) {
    return nullptr;
  }
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  entity::entityBodyPinataInst_s* body = avatar::avatarInstGetBody(actor);
  pinataactorBodyInst_s* pinataBody = PinataBodyOf(actor::ActorOf(actor)->body);
  const int32_t transmutedFrom = params->transmutedFrom;
  if (transmutedFrom != 1) {
    support::supportPinataMsg_Send_CreatedByTransmute(actor, transmutedFrom);
  }
  support::supportPinataMsg_Send_SetAge(actor, params->age);
  const uint32_t mature = params->isMature;
  avatar::avatarInstSetIsMature(actor, mature);
  pinataavatar::pinataavatarInstSetMature(actor, mature);
  support::supportPinataModelChangeModelSpecificById(actor, params->modelId);
  for (uint32_t slot = 0; slot < kCreateAccessorySlots; ++slot) {
    const int32_t tag = params->accessoryTags[slot];
    if (tag != kNoAccessory) {
      pinataactorAccessoryAddEx(actor, tag, 0.0f, 1.0f, 0u, 0u, params->accessoryColours[slot]);
    }
  }
  support::supportPinataMsg_Send_SetResident(actor, params->resident, 1u);
  pinataBody->actorBody._state.initialStateId = params->bodyState;
  std::memcpy(entity::entityBodyGetKeys(body), params->bodyKeys[0], kBodyKeyBytes);
  std::memcpy(entity::entityBodyGetKeys(body) + kBodyKeyBytes, params->bodyKeys[1], kBodyKeyBytes);

  if (params->name[0] != 0) {
    pinatajuice::pinatajuiceSetUserDefinedName(avatar::avatarInstGetJuice(actor), params->name);
  } else if (avatar::avatarInstGetState(actor) == 0 && params->resident != 0) {
    pinatajuice::pinatajuiceInst_s* nameJuice = avatar::avatarInstGetJuice(actor);
    const char16_t* name = ui::uiGameAvatarGetDefaultNameForAvatar(actor, 0u);
    pinatajuice::pinatajuiceSetUserDefinedName(nameJuice, name);
  }

  SendSetJuiceValue(actor, params->health);
  SetFeelings(body, params->feelings, scene);
  PinataActorOf(actor)->canMate = params->canMate;
  _pinataactorSetRandy(actor, params->canMate);
  *entity::entityBodyGetScale(body) = params->bodyScale;
  entity::entityBodyPinataAnimalSetVariantColour(AnimalOf(actor), params->variantColour);
  if (reinterpret_cast<const obj::objNetSyncCreateParams_s*>(params)->size >= sizeof(pinataactorDOV2ModCreateParams_s)) {
    modding::variants::VariantUnpacked(actor, reinterpret_cast<const pinataactorDOV2ModCreateParams_s*>(params)->variant);
  }
  if (params->isWildcard != 0) {
    entity::entityBodyPinataAnimalSetIsWildcard(AnimalOf(actor), params->wildcardSwitch);
  }
  *entity::entityBodyGetBirthTime(body) = static_cast<double>(params->birthTime);
  if (params->readyToProduce != 0) {
    obj::objMsg_s produce;
    obj::objMsgInit(&produce, kMsgReadyToProduce);
    actor::SendMsg(actor, &produce);
    support::supportPinataAnimalSetReadyToProduce(actor, 1u);
  }
  if (params->hasOriginalOwnersLabel != 0) {
    SetOriginalOwnersLabel(actor, params->originalOwnersLabel);
  }
  *entity::entityBodyGetHappiness(body) = params->happiness;
  for (uint32_t i = 0; i < kBonusCount; ++i) {
    PinataActorOf(actor)->accessoryBonuses[i] = params->accessoryBonuses[i];
  }
  pinatajuice::pinatajuiceDOV2NetSyncExtraValueExecute(juice, reinterpret_cast<const pinatajuice::pinatajuiceDOV2CreateData_s*>(&params->scale));
  if (support::supportPinataTagClassify(juice->tag) == 0) {
    entity::entityBodyGetFlagWords(body)[0] = params->flagWords[0];
    entity::entityBodyGetFlagWords(body)[1] = params->flagWords[1];
    *entity::entityBodyGetColour(body) = params->colour;
  }
  ApplyAnimalSwitches(actor, body, juice->tag, params->dragonSwitches, params->dinosaurSwitches);
  requirements::requirementsManagerAddMemories(actor, reinterpret_cast<const requirements::requirementsMemory_s*>(params->memories), params->memoryCount);
  PinataBodyOf(actor::ActorOf(actor)->body)->distanceTravelled = FloatFromWord(params->distanceWord);
  juice->creationPlayedTime = ActiveGardenClock() - FloatFromWord(params->ageWord);

  if ((params->props & kPropertyFlag) != 0) {
    const uint32_t flags = juice->props;
    const uint32_t withFlag = flags | kPropertyFlag;
    if (withFlag != flags) {
      juice->props = withFlag;
      if (SessionLetsSend()) {
        avatar::avatarInst_s* owner = juice->avatar;
        if (avatar::avatarInstGetScene(owner) != nullptr) {
          pinatajuice::pinatajuiceNetSyncSendProperty(owner, withFlag);
        }
      }
    }
  }
  return actor;
}
DETIP_NATIVE(sub_82507550, _pinataactorDOV2NetSyncCreateExecute);

}  // namespace detip::native::pinataactor
