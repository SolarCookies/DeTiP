// pinataactor_donetsync, native: the pinata actor as a digital object, version 1 of its create message: its size, the
// pack and unpack of the actor's state, the pest test and the execute that spawns the pinata from the received params.
//
// Nothing in retail sets up the version 1 packs (the pinata actor's, the juice's, the version 1 pinata packs and the
// feeling packs at 0x83DBDB48); they are read as retail's zero memory (pinatajuice_netsync.h's netsync steps).

#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_accessory_pending.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/pinataactor/pinataactor_netsync_create.h"
#include "game/pinataactor/pinataactor_netsync_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::pinataactor {

using namespace netsynccreate;
using namespace netsyncpack;

namespace {

pinataactorDOV1NetSyncPacks_s g_dov1Packs;

// The actor pack's entries: the tag, pest taming, the body's state and shown byte, nine accessory tags and colours,
// three message answers, mating, the body's grow up timer, variant colour, wildcard and extra value, nine accessory
// bonuses and the happy meter.
constexpr uint32_t kEntryTag = 0;
constexpr uint32_t kEntryTamed = 1;
constexpr uint32_t kEntryBodyState = 2;
constexpr uint32_t kEntryShown = 3;
constexpr uint32_t kEntryFirstTag = 4;
constexpr uint32_t kEntryFirstColour = 13;
constexpr uint32_t kEntryFeelingCount = 22;
constexpr uint32_t kEntryQuery624 = 23;
constexpr uint32_t kEntryQuery625 = 24;
constexpr uint32_t kEntryCanMate = 25;
constexpr uint32_t kEntryGrowUpTimer = 26;
constexpr uint32_t kEntryVariantColour = 27;
constexpr uint32_t kEntryWildcard = 28;
constexpr uint32_t kEntryBirthTime = 29;
constexpr uint32_t kEntryFirstBonus = 30;
constexpr uint32_t kEntryHappyMeter = 39;

// The version 1 pinata packs the body's hit points and their timer go with.
constexpr uint32_t kHitPointsPack = 1;
constexpr uint32_t kTimerPack = 2;

// The messages whose answers the message carries: 555's is the number of feeling pairs that follow.
constexpr uint32_t kMsgFeelingCount = 555;
constexpr uint32_t kMsgQuery624 = 624;
constexpr uint32_t kMsgQuery625 = 625;

// The actor states whose shown byte is sent, and the cursor key sent without a directing cursor.
constexpr uint32_t kStateWild = 0;
constexpr uint32_t kStatePet = 2;
constexpr int8_t kNoCursor = -2;

constexpr float kPestScale = 0.5f;  // 0x820CC70C
constexpr uint32_t kWildcardSwitch = 10;
constexpr uint32_t kPestOwnerA = 0;  // what the pest spawn is given in r9 and r10
constexpr uint32_t kPestOwnerB = 5;

// A word of the version 1 accessory slots by its index from slotWords (the colours run past the slots' words).
int32_t SlotWord(const pinataactorDOV1CreateParams_s* params, uint32_t index) {
  int32_t word = 0;
  std::memcpy(&word, reinterpret_cast<const uint8_t*>(params) + offsetof(pinataactorDOV1CreateParams_s, slotWords) + index * sizeof(word), sizeof(word));
  return word;
}

}  // namespace

pinataactorDOV1NetSyncPacks_s* pinataactorDOV1NetSyncGetPacks() {
  return &g_dov1Packs;
}

// _pinataactorDOV1NetSyncGetCreateSize(obj): the bits of the actor's version 1 create message: the actor's and the
// body's packs, an index and value pair per active feeling, the initial speeds, the juice's part with its name, the
// cursor's session key and the hit points and their timer.
uint32_t _pinataactorDOV1NetSyncGetCreateSize(const obj::objInst_s* inst) {
  avatar::avatarInst_s* actor = actor::AsAvatar(const_cast<obj::objInst_s*>(inst));
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  const uint32_t fixed = g_dov1Packs.body.sizeInBits + g_dov1Packs.actor.sizeInBits;
  const uint32_t feelingA = g_dov1Packs.feelingIndex.sizeInBits;
  const uint32_t feelingB = g_dov1Packs.feelingValue.sizeInBits;
  const uint32_t feelings = support::supportPinataMsg_Send_CountActiveFeelings(actor);
  const uint32_t header = AsPack(entity::entityBodyPinataAnimalGetInitialSpeedsPack())->sizeInBits;
  const uint32_t withFeelings = feelings * (feelingB + feelingA) + fixed;
  const uint32_t juiceBits = pinatajuice::pinatajuiceDOV1NetSyncGetCreateSize(juice, 1u);
  const net::netPackDOV1PinataWorkspace_s* pinataPacks = net::netPackDOV1PinataGetWorkspace();
  const uint32_t tail = EntryBits(&net::netPackCommonGetWorkspace()->sessionKey) + pinataPacks->packs[kTimerPack].sizeInBits + pinataPacks->packs[kHitPointsPack].sizeInBits;
  return tail + (juiceBits + header + withFeelings);
}
DETIP_NATIVE(sub_825057C8, _pinataactorDOV1NetSyncGetCreateSize);

// _pinataactorDOV1NetSyncPackCreate(obj, buffer, offset): the version 1 create message: the actor's 40 fields (its tag,
// pest taming, the body's state and shown byte, the nine accessory slots, three message answers, mating, the body's
// grow up timer, variant colour, wildcard and extra value, the accessory bonuses and the happy meter), the body's
// health, each active feeling's index and value, the body's initial speeds, the juice with its name, the cursor
// directing it and the body's hit points and timer. The offset moves past each pack.
void _pinataactorDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* actor = actor::AsAvatar(inst);
  const Packer packer = PackerTo(buffer, offset);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  entity::entityBodyPinataAnimalInst_s* body = AnimalOf(actor);
  const net::netPackInst_s* actorPack = &g_dov1Packs.actor;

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

  for (uint32_t slot = 0; slot < kDOV1AccessorySlots; ++slot) {
    const pinataactorAccessory_s* accessory = AccessorySlot(actor, slot);
    const uint32_t tag = AccessoryTag(accessory);
    const uint32_t colour = AccessoryColour(accessory);
    packer.Field(actorPack, &tag, kEntryFirstTag + slot);
    packer.Field(actorPack, &colour, kEntryFirstColour + slot);
  }

  value = AskActor(actor, kMsgFeelingCount, 0u);
  packer.Field(actorPack, &value, kEntryFeelingCount);
  value = AskActor(actor, kMsgQuery624, 1u);
  packer.Field(actorPack, &value, kEntryQuery624);
  value = AskActor(actor, kMsgQuery625, 1u);
  packer.Field(actorPack, &value, kEntryQuery625);
  packer.Field(actorPack, &PinataActorOf(actor)->canMate, kEntryCanMate);
  packer.Field(actorPack, &body->growUpTimer, kEntryGrowUpTimer);
  packer.Field(actorPack, &body->variantColour, kEntryVariantColour);
  value = body->isWildcard != 0 ? 1u : 0u;
  packer.Field(actorPack, &value, kEntryWildcard);
  const float birth = BirthTimeWord(body->_lifecycle.extraValue);
  packer.Field(actorPack, &birth, kEntryBirthTime);
  for (uint32_t i = 0; i < kBonusCount; ++i) {
    packer.Field(actorPack, &PinataActorOf(actor)->accessoryBonuses[i], kEntryFirstBonus + i);
  }
  value = static_cast<uint32_t>(entity::entityBodyPinataHappyMeterGetValue(reinterpret_cast<entity::entityBodyPinataInst_s*>(body)));
  packer.Field(actorPack, &value, kEntryHappyMeter);
  packer.Advance(actorPack->sizeInBits);

  packer.Field(&g_dov1Packs.body, &body->health, 0u);
  packer.Advance(g_dov1Packs.body.sizeInBits);
  PackActiveFeelings(packer, body, kDOV1Feelings, &g_dov1Packs.feelingIndex, &g_dov1Packs.feelingValue);

  entity::entityBodyPinataAnimalDOV1NetSyncPackInitialSpeeds(body, buffer, offset);
  pinatajuice::pinatajuiceDOV1NetSyncPackCreate(juice, buffer, offset, 1u);
  const cursor::cursorInst_s* cursor = cursor::cursorMainGetCursorDirectingActor(actor);
  const int8_t cursorKey = cursor != nullptr ? cursor->sessionKey : kNoCursor;
  value = static_cast<uint32_t>(static_cast<int32_t>(cursorKey));
  const net::netPackInst_s* keyPack = &net::netPackCommonGetWorkspace()->sessionKey;
  packer.Field(keyPack, &value, 0u);
  packer.Advance(EntryBits(keyPack));
  const net::netPackDOV1PinataWorkspace_s* pinataPacks = net::netPackDOV1PinataGetWorkspace();
  packer.Field(&pinataPacks->packs[kHitPointsPack], &body->_impact.hitPoints, 0u);
  packer.Advance(EntryBits(&pinataPacks->packs[kHitPointsPack]));
  packer.Field(&pinataPacks->packs[kTimerPack], &body->_impact.successionTimer, 0u);
  packer.Advance(EntryBits(&pinataPacks->packs[kTimerPack]));
}
DETIP_NATIVE(sub_82505848, _pinataactorDOV1NetSyncPackCreate);

// _pinataactorDOV1NetSyncUnpackCreate(obj, params, buffer, offset): the version 1 create message read into the create
// params, in the order it was packed. The feelings come as a count (the answer of message 555) of index and value
// pairs, every other feeling 0. The nine slots' colours land over the last three tags, the body state and the initial
// speeds' first word, at the retail offsets.
void _pinataactorDOV1NetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* objParams, const uint8_t* buffer, uint32_t* offset) {
  pinataactorDOV1CreateParams_s* params = reinterpret_cast<pinataactorDOV1CreateParams_s*>(objParams);
  const Packer packer = PackerFrom(buffer, offset);
  const net::netPackInst_s* actorPack = &g_dov1Packs.actor;
  packer.Read(actorPack, &params->spawnTag, kEntryTag);
  packer.Read(actorPack, &params->tag, kEntryTamed);
  packer.Read(actorPack, &params->slotWords[kDOV1SlotWords - 1], kEntryShown);
  packer.Read(actorPack, &params->bodyState, kEntryBodyState);
  for (uint32_t slot = 0; slot < kDOV1AccessorySlots; ++slot) {
    packer.Read(actorPack, ParamsAt(params, offsetof(pinataactorDOV1CreateParams_s, slotWords) + slot * 4), kEntryFirstTag + slot);
    packer.Read(actorPack, ParamsAt(params, offsetof(pinataactorDOV1CreateParams_s, slotWords) + (kDOV1ColourSlot + slot) * 4), kEntryFirstColour + slot);
  }
  uint32_t feelingPairs = 0;
  packer.Read(actorPack, &feelingPairs, kEntryFeelingCount);
  for (uint32_t index = kEntryQuery624; index <= kEntryHappyMeter; ++index) {
    packer.Read(actorPack, ParamsAt(params, offsetof(pinataactorDOV1CreateParams_s, availableForInteraction) + (index - kEntryQuery624) * 4), index);
  }
  packer.Advance(actorPack->sizeInBits);
  packer.Read(&g_dov1Packs.body, &params->health, 0u);
  packer.Advance(g_dov1Packs.body.sizeInBits);
  UnpackActiveFeelings(packer, params->feelings, kDOV1Feelings, &g_dov1Packs.feelingIndex, &g_dov1Packs.feelingValue, feelingPairs);

  entity::entityBodyPinataAnimalDOV1NetSyncUnpackInitialSpeeds(params, buffer, offset);
  pinatajuice::pinatajuiceDOV1NetSyncUnpackCreate(reinterpret_cast<pinatajuice::pinatajuiceDOV1NetSyncCreateData_s*>(&params->scale), buffer, offset, 1u);
  uint32_t cursorKey = 0;
  const net::netPackInst_s* keyPack = &net::netPackCommonGetWorkspace()->sessionKey;
  packer.Read(keyPack, &cursorKey, 0u);
  params->cursorKey = static_cast<int8_t>(cursorKey);
  packer.Advance(EntryBits(keyPack));
  const net::netPackDOV1PinataWorkspace_s* pinataPacks = net::netPackDOV1PinataGetWorkspace();
  packer.Read(&pinataPacks->packs[kHitPointsPack], &params->bodyWord, 0u);
  packer.Advance(EntryBits(&pinataPacks->packs[kHitPointsPack]));
  packer.Read(&pinataPacks->packs[kTimerPack], &params->bodyFloat, 0u);
  packer.Advance(EntryBits(&pinataPacks->packs[kTimerPack]));
}
DETIP_NATIVE(sub_82505EA0, _pinataactorDOV1NetSyncUnpackCreate);

// pinataActorDOV1NetSyncIsPest(params): nonzero when the create params' tag (+60) is a pinata whose totem pole head in
// the garden is missing or not turned on. The stats unit opened for the tag is not closed, as in the original.
uint32_t pinataActorDOV1NetSyncIsPest(const pinataactorDOV1CreateParams_s* params) {
  return IsPest(params->tag);
}
DETIP_NATIVE(sub_825066A8, pinataActorDOV1NetSyncIsPest);

// _pinataactorDOV1NetSyncCreateExecute([unused] obj, params): the pinata the version 1 create message describes,
// spawned in the top garden scene. A pest is spawned plainly at half scale (its result returned); otherwise the pinata
// is spawned for the net, given its model, accessories, residency, names, feelings, values and label, and returned
// (null when it could not be spawned).
avatar::avatarInst_s* _pinataactorDOV1NetSyncCreateExecute([[maybe_unused]] obj::objInst_s* obj, pinataactorDOV1CreateParams_s* params) {
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  if (pinataActorDOV1NetSyncIsPest(params) != 0) {
    return spawn::spawn_supportPinataCreateGeneralEx(scene, &params->position, &params->rotation, params->tag, kPestOwnerA, kPestOwnerB, params->scale, kPestScale);
  }
  avatar::avatarInst_s* actor = support::supportPinataCreateGeneralForNet(scene, &params->position, &params->rotation, params->scale, params->spawnTag, params->age, params->spawnScale, params->juiceOwner, nullptr);
  if (actor == nullptr) {
    return nullptr;
  }
  entity::entityBodyPinataInst_s* body = avatar::avatarInstGetBody(actor);
  pinataactorBodyInst_s* pinataBody = PinataBodyOf(actor::ActorOf(actor)->body);
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  support::supportPinataModelChangeModelSpecificById(actor, params->modelId);
  // The nine slots' colours are read over the last three tags and the two words after the slots (retail offsets).
  for (uint32_t slot = 0; slot < kDOV1AccessorySlots; ++slot) {
    const int32_t tag = SlotWord(params, slot);
    if (tag != kNoAccessory) {
      pinataactorAccessoryAddEx(actor, tag, 0.0f, 1.0f, 0u, 0u, SlotWord(params, kDOV1ColourSlot + slot));
    }
  }
  support::supportPinataMsg_Send_SetResident(actor, 1u, 1u);
  SetInteractionPossible(juice, params->interactionPossible);
  std::memcpy(&juice->opponentId, params->opponentId, kGameKeyBytes);
  pinataBody->actorBody._state.initialStateId = params->bodyState;
  uint8_t* speeds = entity::entityBodyGetInitialSpeeds(body);
  std::memcpy(speeds, params->initialSpeeds, sizeof(params->initialSpeeds));
  std::memcpy(speeds + sizeof(params->initialSpeeds), params->initialSpeeds, sizeof(params->initialSpeeds));
  pinatajuice::pinatajuiceRenameAvatar(actor, params->name);
  SendSetJuiceValue(actor, params->health);
  SetFeelings(body, params->feelings, scene);
  SetReconstruct(body, params->bodyWord, params->bodyFloat);
  if (!IsLocal(actor)) {
    pinataBody->availableForInteractionUseOnlyForLive = params->availableForInteraction;
    pinataBody->availableForCursorInteractionUseOnlyForLive = params->availableForCursorInteraction;
  }
  PinataActorOf(actor)->canMate = params->canMate;
  _pinataactorSetRandy(actor, params->canMate);
  *entity::entityBodyGetScale(body) = params->bodyScale;
  entity::entityBodyPinataAnimalSetVariantColour(AnimalOf(actor), params->variantColour);
  if (params->isWildcard != 0) {
    entity::entityBodyPinataAnimalSetIsWildcard(AnimalOf(actor), kWildcardSwitch);
  }
  *entity::entityBodyGetBirthTime(body) = static_cast<double>(params->birthTime);
  if (params->hasOriginalOwnersLabel != 0) {
    SetOriginalOwnersLabel(actor, params->originalOwnersLabel);
  }
  juice->display.showMeter = params->displayShowMeter;
  *entity::entityBodyGetHappiness(body) = params->happiness;
  for (uint32_t i = 0; i < kBonusCount; ++i) {
    PinataActorOf(actor)->accessoryBonuses[i] = params->accessoryBonuses[i];
  }
  pinatajuice::pinatajuiceDOV1NetSyncExtraValueExecute(juice, reinterpret_cast<const pinatajuice::pinatajuiceDOV1CreateData_s*>(&params->scale));
  return actor;
}
DETIP_NATIVE(sub_825062C0, _pinataactorDOV1NetSyncCreateExecute);

}  // namespace detip::native::pinataactor
