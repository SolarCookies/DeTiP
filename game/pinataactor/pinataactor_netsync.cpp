// pinataactor_netsync, native: the pinata actor's net sync: its pack table, the create and update messages (sizes,
// packing, unpacking and executes), the listeners told of an inserted pinata, and the live messages that keep the other
// box's copy in step (health, residency, colours, burning, tinker effects, evolving, trails, flags and positions).
//
// The live messages go through game/net/net_msg_support.h: the pinata actor's pending headers declare the live calls
// differently from game/live, so these files cannot include it.

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_body.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_path/entity_body_pinata_path_netsync.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_tinker_types.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/game/game.h"
#include "game/garden/garden.h"
#include "game/garden/garden_access.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/net/net_msg_support.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_accessory_pending.h"
#include "game/pinataactor/pinataactor_netsync.h"
#include "game/pinataactor/pinataactor_netsync_create.h"
#include "game/pinataactor/pinataactor_netsync_support.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/player/player.h"
#include "game/scene/scene_access.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_fpu.h"

namespace detip::native::pinataactor {

using namespace netsynccreate;
using namespace netsyncpack;

namespace {

constexpr int32_t kTagTotem = 402;
constexpr int32_t kTagGardenVisitor = 387;
constexpr int32_t kStatePet = 2;

constexpr uint32_t kAbilityWalk = 3;
constexpr uint32_t kAbilityRun = 4;
constexpr uint32_t kAbilityJump = 6;
constexpr uint32_t kAbilityRomance = 17;

}  // namespace

// pinataactorNetSyncNotifyInserted(actor) (name proposed): the listener for the actor's tag or kind told it was
// inserted, and on a client the garden's Seedos controller too for a garden visitor (tag 387).
void pinataactorNetSyncNotifyInserted(avatar::avatarInst_s* actor) {
  const int32_t tag = avatar::avatarInstGetTag(actor);
  const int32_t kind = avatar::avatarInstGetState(actor);
  obj::objInst_s* listener = nullptr;
  bool listens = true;
  if (tag == kTagTotem) {
    listener = support::supportPinataGetInsertListener(support::kInsertListenerTotem);
  } else if (IsHelperTag(tag)) {
    listener = support::supportPinataGetInsertListener(support::kInsertListenerHelper);
  } else if (kind == kStatePet) {
    listener = support::supportPinataGetInsertListener(support::kInsertListenerPet);
  } else {
    listens = false;
  }
  if (listens && listener != nullptr) {
    support::supportMsg_Send_NotifyOfAvatarInserted(listener, actor);
  }
  if (live::liveSessionInstIsClient(0u) != 0 && tag == kTagGardenVisitor) {
    scene::sceneControlObjInst_s* seedos = garden::gardenMainGetSeedosController(GardenOfScene(avatar::avatarInstGetScene(actor)));
    if (seedos != nullptr) {
      support::supportMsg_Send_NotifyOfAvatarInserted(&seedos->objInstance, actor);
    }
  }
}
DETIP_NATIVE(sub_8250BCB8, pinataactorNetSyncNotifyInserted);

// _pinataactorNetSyncGetCreateParamsSize(params): the size of the create params (1808 bytes).
uint32_t _pinataactorNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(pinataactorNetSyncCreateParams_s));
}
DETIP_NATIVE(sub_8250C008, _pinataactorNetSyncGetCreateParamsSize);

// _pinataactorNetSyncCreateExecute([unused] obj, params): the pinata the create message describes, spawned in the
// scene of the params' state for the net and given everything the message carried: model, accessories, keys, path,
// names, feelings, values, cursor, label, abilities, memories, age, switches and the journal entry. Returns the pinata,
// null when there is no such scene or it could not be spawned.
avatar::avatarInst_s* _pinataactorNetSyncCreateExecute([[maybe_unused]] obj::objInst_s* obj, pinataactorNetSyncCreateParams_s* params) {
  app::appScene_s* scene = appSceneGetSceneInState(params->netState);
  if (scene == nullptr) {
    return nullptr;
  }
  const obj::gameIdComplete_s* spawnGameId = (params->generic.properties & 1u) != 0 ? nullptr : &params->generic.gameId;
  garden::gardenMain_s* garden = GardenOfScene(scene);
  const float clock = garden != nullptr ? garden::gardenMainGetPlayedSeconds(garden) : 0.0f;
  avatar::avatarInst_s* actor = support::supportPinataCreateGeneralForNet(scene, &params->position, &params->rotation, params->scale, params->tag, params->age, clock, params->juiceOwner, spawnGameId);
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
  pinataBody->flags[kFlagWantResident] = params->shown != 0 ? 1 : 0;
  SetInteractionPossible(juice, params->interactionPossible);
  juice->speechevents.statusLocked = params->speechStatusLocked;
  std::memcpy(&juice->opponentId, params->opponentId, kGameKeyBytes);
  pinataBody->actorBody._state.initialStateId = params->bodyState;
  std::memcpy(entity::entityBodyGetKeys(body), params->bodyKeys[0], kBodyKeyBytes);
  std::memcpy(entity::entityBodyGetKeys(body) + kBodyKeyBytes, params->bodyKeys[1], kBodyKeyBytes);
  entity::entityBodyPinataPathNetSyncExecute(reinterpret_cast<const entity::entityBodyPinataPathNetSyncParams_s*>(params->path), body, params->netState);
  if (avatar::avatarInstGetState(actor) == 0) {
    const char16_t* name = ui::uiGameAvatarGetDefaultNameForAvatar(actor, 1u);
    pinatajuice::pinatajuiceRenameAvatar(actor, name);
  }

  // The name the other box gave, kept for the live service to check.
  live::liveSupportStringVerify_s* verify = &PinataActorOf(actor)->stringVerify;
  live::liveSupportStringVerifyAddString(verify, params->name);
  const uint32_t flags = verify->flags | kStringVerifyFlags;
  verify->flags = flags;
  if (live::liveNetGetStringVerifyMode() != kStringVerifyAtOnce) {
    verify->flags = flags | kStringVerifyPending;
  } else {
    live::meExecuteStringVerify(verify);
  }

  SendSetJuiceValue(actor, params->health);
  for (uint32_t feeling = 0; feeling < kCreateFeelings; ++feeling) {
    const float value = params->feelings[feeling];
    if (value > kFeelingOff || value == kFeelingForever) {
      entity::entityBodyPinataAnimalFeelingsSet(AnimalOf(actor), entity::entityBodyGetFeelings(AnimalOf(actor)), feeling, value, scene);
    }
  }
  SetReconstruct(body, params->bodyWord, params->bodyFloat);
  if (!IsLocal(actor)) {
    pinataBody->availableForInteractionUseOnlyForLive = params->availableForInteraction;
    pinataBody->availableForCursorInteractionUseOnlyForLive = params->availableForCursorInteraction;
  }
  PinataActorOf(actor)->canMate = params->canMate;
  _pinataactorSetRandy(actor, params->canMate);

  // Feeling 14 set when the params ask for it and it is off (unless the actor is a pet), or expired when they do not
  // and it is on (the other box told first when the body's actor is this box's).
  const uint32_t wantFeeling = params->feeling14;
  entity::entityBodyPinataInst_s* feelingBody = avatar::avatarInstGetBody(actor);
  entity::entityBodyPinataAnimalInst_s* feelingAnimal = reinterpret_cast<entity::entityBodyPinataAnimalInst_s*>(feelingBody);
  const uint8_t feelingOn = PinataBodyOf(actor::ActorOf(actor)->body)->flags[kFeelingFlag14];
  if (wantFeeling != 0) {
    if (feelingOn == 0 && avatar::avatarInstGetState(actor) != kStatePet) {
      entity::entityBodyPinataAnimalFeelingsSet(feelingAnimal, entity::entityBodyGetFeelings(feelingAnimal), kFeeling14, 0.0f, nullptr);
    }
  } else if (feelingOn != 0) {
    avatar::avatarInst_s* bodyOwner = BodyActor(feelingBody);
    entity::entityBodyPinataAnimalFeelingsUnit_s* unit = &entity::entityBodyGetFeelings(feelingAnimal)->units[kFeeling14];
    if (IsLocal(bodyOwner)) {
      entity::entityBodyPinataFeelingsNetSyncSendClearFeeling(bodyOwner, kFeeling14);
    }
    entity::meUnitExpire(feelingAnimal, unit, kFeeling14, 1u);
    unit->timer = 0.0f;
    unit->hasExpired = 1u;
  }

  *entity::entityBodyGetScale(body) = params->bodyScale;
  entity::entityBodyPinataAnimalSetVariantColour(AnimalOf(actor), params->variantColour);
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
  pinatajuice::pinatajuiceFloatIcons_s& icons = avatar::avatarInstGetJuice(actor)->floaticons;
  const uint32_t wantedPulse = params->floatIconPulse;
  if (static_cast<int32_t>(wantedPulse) != static_cast<int32_t>(icons.pulseActive)) {
    icons.pulseActive = wantedPulse;
    icons.fadesHaveCompleted = 0;
    icons.pulseSpeed = kFloatIconPulseSpeed;
  }

  // The cursor the other box carried the pinata with takes it as its target again.
  const int8_t cursorKey = params->cursorKey;
  if (cursorKey >= 0) {
    cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(scene::scenePinataGetCursorMain(app::appSceneGetPinata(scene)), static_cast<uint8_t>(cursorKey));
    if (cursor != nullptr && cursor::cursorInstGetActive(cursor) != 0) {
      cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(cursor);
      cursor::meFillTargetInfoStructureEx(cursor::cursorInstGetTarget(cursor), actor, nullptr, 0u, 1u);
      cursor::cursorMarkerSetMarkerMode(marker, 4u, 0u);
    }
  }
  if (params->hasOriginalOwnersLabel != 0) {
    SetOriginalOwnersLabel(actor, params->originalOwnersLabel);
  }

  juice->display.showMeter = params->displayShowMeter;
  juice->props = params->props;
  const int32_t juiceOwner = params->juiceOwner;
  juice->owner = juiceOwner;
  float weight = 1.0f;
  if (juiceOwner >= kOwnerHeldA && juiceOwner <= kOwnerHeldC) {
    const int32_t ownerState = avatar::avatarInstGetState(juice->avatar);
    weight = kJuiceWeight;
    if (ownerState != kStateRemote && kStateWeightTable[ownerState] == 1) {
      weight = 1.0f;
    }
  }
  juice->colour.persistentAlphaScalar = weight;
  juice->speechevents.unknown_1C[0] = params->speechUnknown;
  *entity::entityBodyGetHappiness(body) = params->happiness;
  for (uint32_t i = 0; i < kBonusCount; ++i) {
    PinataActorOf(actor)->accessoryBonuses[i] = params->accessoryBonuses[i];
  }
  pinatajuice::pinatajuiceNetSyncExtraValueExecute(juice, reinterpret_cast<const pinatajuice::pinatajuiceCreateData_s*>(&params->scale));
  meSetStuffForBurningOnOff(actor, params->burning);

  // Abilities by tag: a helper (17 on, 3 off, 4 on, 19 off, 21 as sent), tags 383, 387 and 402 (17 on, 3 off, 4 on; 387
  // also talks on A and takes 19 as sent), every move off when the params say so, and ability 2 on.
  const int32_t tag = juice->tag;
  const auto ability = [actor](uint32_t id, uint32_t on) { support::supportPinataMsg_Send_AbilityModify(actor, id, on); };
  if (IsHelperTag(tag)) {
    ability(17, 1);
    ability(3, 0);
    ability(4, 1);
    ability(19, 0);
    ability(21, params->helperAbility21);
  } else if (tag == 383 || tag == kTagGardenVisitor || tag == kTagTotem) {
    ability(17, 1);
    ability(3, 0);
    ability(4, 1);
    if (juice->tag == kTagWithAbility19) {
      support::supportPinataHelperSetAButtonToTalk(actor);
      ability(19, params->ability19);
    }
  }
  if (params->allMovesOff != 0) {
    ability(17, 0);
    ability(3, 0);
    ability(4, 0);
    ability(6, 0);
  }
  ability(2, 1);
  requirements::requirementsManagerAddMemories(actor, reinterpret_cast<const requirements::requirementsMemory_s*>(params->memories), params->memoryCount);

  juice->creationPlayedTime = ActiveGardenClock() - FloatFromWord(params->ageWord);
  if (support::supportPinataTagClassify(juice->tag) == 0) {
    entity::entityBodyGetFlagWords(body)[0] = params->flagWords[0];
    entity::entityBodyGetFlagWords(body)[1] = params->flagWords[1];
    *entity::entityBodyGetColour(body) = params->colour;
  }

  const int32_t kind = juice->tag;
  if (kind == kTagDragon || kind == kTagDinosaur) {
    ApplyAnimalSwitches(actor, body, kind, params->dragonSwitches, params->dinosaurSwitches);
  } else if (kind == kTagHelper) {
    model::modelInst_s* helper = avatar::avatarInstGetModel(actor);
    if (helper != nullptr) {
      uint8_t* state = gl::glModelGetHelperStateByte(helper);
      const uint32_t bits = params->helperBits & 0xFFu;
      *state = static_cast<uint8_t>((*state & 0xCFu) | ((bits << 4) & 0xFF0u));
    }
  } else if (IsPestTag(kind)) {
    const int32_t tamed = static_cast<int32_t>(params->pestTamed);
    const int32_t answered = static_cast<int32_t>(params->pestAnswered);
    uint32_t pestState = 0;
    if (tamed != 0 && answered == 0) {
      pestState = 2;
    } else if (answered != 0) {
      pestState = 1;
    }
    *entity::entityBodyGetPestState(avatar::avatarInstGetBody(actor)) = pestState;
    *entity::entityBodyGetPestStateCopy(avatar::avatarInstGetBody(actor)) = pestState;
  }

  support::supportPinataMsg_Send_JournalEntryUnlock(params->tag);
  cursor::cursorMainCarryNewRemoteItem(static_cast<uint8_t>(params->carrierSessionKey), actor, params->carriedItem, scene);
  if (params->carriedByLocalUser != 0) {
    const uint32_t user = ui::uiSystemInstGetUserIndex();
    int8_t key = -1;
    if (live::liveUserGroupIsUserSet(user) != 0) {
      key = static_cast<int8_t>(live::liveUserGroupGetSessionKey(user, 0u));
    }
    if (params->carrierSessionKey == key) {
      support::supportPinataLabelNetSyncExecuteOrignalOwners();
    }
  }
  return actor;
}
DETIP_NATIVE(sub_8250D4B0, _pinataactorNetSyncCreateExecute);

// _pinataactorNetSyncGetUpdateParamsSize(params): the size of the update params (156 bytes).
uint32_t _pinataactorNetSyncGetUpdateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(pinataactorNetSyncUpdateParams_s));
}
DETIP_NATIVE(sub_8250E278, _pinataactorNetSyncGetUpdateParamsSize);

// _pinataactorNetSyncUpdateExecute(obj, params): the actor's update applied: the actor's own, the path, the fields,
// the randy and feeling 14 flags, and the body's flag 141; the update marked received. Returns obj.
avatar::avatarInst_s* _pinataactorNetSyncUpdateExecute(avatar::avatarInst_s* obj, pinataactorNetSyncUpdateParams_s* params) {
  entity::entityBodyPinataInst_s* body = avatar::avatarInstGetBody(obj);
  pinataactorBodyInst_s* pinataBody = PinataBodyOf(actor::ActorOf(obj)->body);
  actor::_actorNetSyncUpdateExecute(obj, &params->actor);
  entity::entityBodyPinataPathNetSyncExecute(reinterpret_cast<const entity::entityBodyPinataPathNetSyncParams_s*>(params->path), body, 0);
  *entity::entityBodyGetSpeed(body) = params->speed;
  PinataActorOf(obj)->stateTransitionGoal = static_cast<int32_t>(params->state);
  *entity::entityBodyGetHappiness(body) = params->happiness;
  pinataBody->availableForInteractionUseOnlyForLive = params->availableForInteraction;
  pinataBody->availableForCursorInteractionUseOnlyForLive = params->availableForCursorInteraction;
  PinataActorOf(obj)->canMate = params->canMate;
  _pinataactorSetRandy(obj, params->canMate);
  _pinataactorSetFeeling14(obj, params->feeling14);
  pinataBody->flags[kFlagNetSync141] = params->flag141 != 0 ? 1 : 0;
  PinataActorOf(obj)->stateTransitionGoalPending = 1;
  return obj;
}
DETIP_NATIVE(sub_8250E280, _pinataactorNetSyncUpdateExecute);

// meSetStuffForFrozenOnOff(actor, on) (name proposed, after meSetStuffForBurningOnOff): romance, walk, run and jump
// taken away while on and given back when off.
void meSetStuffForFrozenOnOff(avatar::avatarInst_s* actor, uint32_t on) {
  const uint32_t value = on == 0 ? 1u : 0u;
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityRomance, value);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityWalk, value);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityRun, value);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityJump, value);
}
DETIP_NATIVE(sub_82510360, meSetStuffForFrozenOnOff);

// meSetStuffForBurningOnOff(actor, burning): a burning pinata can neither walk nor romance; it gets the burning
// emitter (its size from the actor's scale) when it has none, and loses it when it stops.
void meSetStuffForBurningOnOff(avatar::avatarInst_s* actor, uint32_t burning) {
  constexpr const char* kBurningName = "aid_fxemitter_pinata_misc_candleflame";  // 0x8213B2F8
  constexpr float kEmitterScale = 6.0f;                                          // 0x821319B0
  constexpr uint32_t kRunTimeHasScale = 64;
  constexpr uint32_t kAllVolumes = 0xFFFFFFFFu;
  const uint32_t value = burning == 0 ? 1u : 0u;
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityWalk, value);
  support::supportPinataMsg_Send_AbilityModify(actor, kAbilityRomance, value);
  pinataactorBodyInst_s* body = PinataBodyOf(actor::ActorOf(actor)->body);
  if (burning == 0) {
    const uint32_t emitter = body->_netsync.burningEmitter;
    if (emitter != 0) {
      avatar::avatarEmitterReleaseFromRef(actor, emitter);
      PinataBodyOf(actor::ActorOf(actor)->body)->_netsync.burningEmitter = 0;
    }
    return;
  }
  if (body->_netsync.burningEmitter != 0) {
    return;
  }
  char text[stats::kAidTextSize];
  uint8_t aid[kAccessoryAidSize];
  asset::assetIdPrintf(text, kBurningName);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  runTime->scale = (avatar::avatarInstGetModelScaleVec(actor)->x * avatar::avatarInstGetScale(actor)->x) * kEmitterScale;
  runTime->flags = kRunTimeHasScale;
  asset::statsCommonGetStatsAidFromTag(text, aid);
  const uint32_t emitter = avatar::avatarEmitterInsertFromAidVolumes(actor, aid, kAllVolumes, 0u, runTime);
  PinataBodyOf(actor::ActorOf(actor)->body)->_netsync.burningEmitter = emitter;
}
DETIP_NATIVE(sub_825105C0, meSetStuffForBurningOnOff);

// pinataactorNetSyncVerifyName(target, name): native only (pinataactor_netsync.h): the juice's rename handlers' check of
// a received name, on the pinata actor's string verify.
void pinataactorNetSyncVerifyName(avatar::avatarInst_s* target, const char16_t* name) {
  live::liveSupportStringVerify_s* verify = &PinataActorOf(target)->stringVerify;
  if (verify->flags != 0) {
    return;
  }
  live::liveSupportStringVerifyAddString(verify, name);
  const uint32_t flags = verify->flags | kStringVerifyFlags;
  verify->flags = flags;
  if (live::liveNetGetStringVerifyMode() != kStringVerifyAtOnce) {
    verify->flags = flags | kStringVerifyPending;
  } else {
    live::meExecuteStringVerify(verify);
  }
}

namespace {

pinataactorNetSyncPacks_s g_packs;

// The pack table's entries, read from the retail data (from 0x82BBD2E4: the create's 2444 bytes before it, the update's
// 468, the health's 52, the colour's at it).
constexpr net::netPackEntry_s kCreateEntries[] = {
    net::TagEntry(),     net::TagEntry(),     net::U32Entry(0u, 156u),     net::U32Entry(0u, 1u),
    net::U32Entry(1903u, 2148u),  net::U32Entry(1903u, 2148u),  net::U32Entry(1903u, 2148u), net::U32Entry(1903u, 2148u),
    net::U32Entry(1903u, 2148u),  net::U32Entry(1903u, 2148u),  net::U32Entry(0u, 14u),     net::U32Entry(0u, 14u),
    net::U32Entry(0u, 14u),       net::U32Entry(0u, 14u),       net::U32Entry(0u, 14u),      net::U32Entry(0u, 14u),
    net::U32Entry(0u, 16u),       net::U32Entry(0u, 1u),        net::U32Entry(0u, 1u),       net::U32Entry(0u, 1u),
    net::U32Entry(0u, 1u),        net::FloatEntry(12, 0.0f, 4095.0f), net::U32Entry(0u, 1u), net::U32Entry(0u, 255u),
    net::FloatEntry(17, 0.0f, 100000.0f), net::U32Entry(0u, 1u), net::U32Entry(0u, 1u),      net::U32Entry(0u, 1u),
    net::IntEntry(-20, 20),       net::IntEntry(0, 100000),     net::IntEntry(0, 100000),    net::IntEntry(-12, 12),
    net::IntEntry(-10, 100000),   net::IntEntry(-99, 100),      net::IntEntry(0, 1),         net::IntEntry(0, 100000),
    net::IntEntry(0, 100),        net::IntEntry(-13, 13),
};
constexpr net::netPackEntry_s kUpdateEntries[] = {
    net::FloatEntry(7, 0.0f, 2.0f), net::U32Entry(0u, 124u), net::IntEntry(-13, 13), net::U32Entry(0u, 1u),
    net::U32Entry(0u, 1u),          net::U32Entry(0u, 1u),   net::U32Entry(0u, 1u),   net::U32Entry(0u, 1u),
};
constexpr net::netPackEntry_s kHealthEntries[] = {net::FloatEntry(10, 0.0f, 1.0f)};
constexpr net::netPackEntry_s kColourEntries[] = {net::IntEntry(-1, 16)};

// The create pack's entries: the tag, pest taming, the body's state and shown byte, six accessory tags and colours,
// three message answers, the two availabilities' answers (17, 18), mating and the mate check, the grow up timer, the
// wildcard and its switch, the extra value, ready to produce, the icon pulse, whether a strategy keeps it still, nine
// accessory bonuses and the happy meter.
constexpr uint32_t kEntryTag = 0;
constexpr uint32_t kEntryTamed = 1;
constexpr uint32_t kEntryBodyState = 2;
constexpr uint32_t kEntryShown = 3;
constexpr uint32_t kEntryFirstTag = 4;
constexpr uint32_t kEntryFirstColour = 10;
constexpr uint32_t kEntryFeelingCount = 16;
constexpr uint32_t kEntryQuery624 = 17;
constexpr uint32_t kEntryQuery625 = 18;
constexpr uint32_t kEntryCanMate = 19;
constexpr uint32_t kEntryMateFeeling = 20;
constexpr uint32_t kEntryGrowUpTimer = 21;
constexpr uint32_t kEntryWildcard = 22;
constexpr uint32_t kEntryWildcardSwitch = 23;
constexpr uint32_t kEntryBirthTime = 24;
constexpr uint32_t kEntryReadyToProduce = 25;
constexpr uint32_t kEntryIconPulse = 26;
constexpr uint32_t kEntryHeldStill = 27;
constexpr uint32_t kEntryFirstBonus = 28;
constexpr uint32_t kEntryHappyMeter = 37;

// The update pack's entries.
constexpr uint32_t kUpdateSpeed = 0;
constexpr uint32_t kUpdateState = 1;
constexpr uint32_t kUpdateHappiness = 2;
constexpr uint32_t kUpdateAvailable = 3;
constexpr uint32_t kUpdateAvailableCursor = 4;
constexpr uint32_t kUpdateCanMate = 5;
constexpr uint32_t kUpdateMateFeeling = 6;
constexpr uint32_t kUpdateFlag141 = 7;
constexpr uint32_t kUpdateEntryCount = 8;

// The pinata packs the messages use besides the bool pack (byte offsets into the pinata pack workspace): the hit
// points and their timer, the tinker level, the tag, a time, a switch, the doctor's healing count and the trail type.
constexpr uint32_t kHitPointsPack = 0x0C0;
constexpr uint32_t kTimerPack = 0x0D0;
constexpr uint32_t kLevelPack = 0x140;
constexpr uint32_t kTagPack = 0x110;
constexpr uint32_t kTimePack = 0x1B0;
constexpr uint32_t kSwitchPack = 0x1D0;
constexpr uint32_t kHealedPack = 0x1E0;
constexpr uint32_t kTrailPack = 0x270;

// Live message ids, and the channels they go on.
constexpr uint32_t kMsgResidency = 122;
constexpr uint32_t kMsgVariantColour = 123;
constexpr uint32_t kMsgBurning = 124;
constexpr uint32_t kMsgTinkerFx = 125;
constexpr uint32_t kMsgToHost = 135;
constexpr uint32_t kMsgHealth = 136;
constexpr uint32_t kMsgPosToHost = 142;
constexpr uint32_t kMsgLiveReadyToProduce = 143;
constexpr uint32_t kMsgEvolveStuff = 144;
constexpr uint32_t kMsgSplash = 146;
constexpr uint32_t kMsgFlagWithKey = 153;
constexpr uint32_t kMsgFlag154 = 154;
constexpr uint32_t kMsgFlagToHost = 155;
constexpr uint32_t kMsgTwoFlags = 156;
constexpr uint32_t kMsgFlag157 = 157;
constexpr uint32_t kMsgTargetTag = 158;
constexpr uint32_t kChannelReliable = 6;
constexpr uint32_t kChannelOrdered = 2;

// The object messages the create packer and the handlers send.
constexpr uint32_t kMsgFeelingCount = 555;
constexpr uint32_t kMsgQuery624 = 624;
constexpr uint32_t kMsgQuery625 = 625;
constexpr uint32_t kMsgQuery554 = 554;
constexpr uint32_t kMsgEvolve = 561;

constexpr uint32_t kAbilityHostQuery = 21;
constexpr uint32_t kAbility19 = 19;
constexpr uint32_t kStrategyHeldStill = 1131;
constexpr int32_t kTagTinker = 388;
constexpr int32_t kRegionGarden = 3;
constexpr uint32_t kStateWild = 0;
constexpr uint32_t kStateMating = 47;     // sent as 98
constexpr uint32_t kStateMatingSent = 98;
constexpr uint32_t kStateEvolving = 115;
constexpr int8_t kNoCursor = -2;
constexpr uint32_t kPestAnswered = 1;
constexpr uint32_t kPropertyDirtyRelations = 0x01000000u;  // the juice's relations need sending
constexpr uint32_t kEvolveNameChars = 64;
constexpr uint32_t kFlagSyncSent = 2;      // the pinata body's flag byte 2 (+1042) the create sends
constexpr uint32_t kHelperStateShift = 4;  // a helper's model state bits 4 and 5

// The body's word both the tinker effect and the burning emitter keep their handle in (pinataactorBody _netsync).
constexpr int32_t kNoTinkerFx = 0;
constexpr int32_t kTinkerFxNoHandle = -1;

// The smoke a tinker level shows: bronze, silver, gold.
constexpr const char* kTinkerSmokeNames[] = {
    "aid_fxemitter_pinata_actor_helper_tinker_smokebronze",  // 0x8213B22C
    "aid_fxemitter_pinata_actor_helper_tinker_smokesilver",  // 0x8213B264
    "aid_fxemitter_pinata_actor_helper_tinker_smokegold",    // 0x8213B29C
};
constexpr uint32_t kTinkerLevels = 3;
constexpr float kSmokeScale = std::bit_cast<float>(0x3E19999Au);  // 0x82161138, 0.15
constexpr const char* kEvolveBlurName = "aid_texture_pinata_misc_evolveblur";  // 0x8213B2D0
constexpr float kEvolveEffectTime = 8.0f;                         // 0x82152408
constexpr float kEvolveAnimSpeed = 1.0f;                          // 0x8215C734
constexpr uint32_t kRunTimeHasWpAndScale = avatar::kRunTimeHasWp | avatar::kRunTimeHasScale;

// The evolve message (561): the effect's name and its speed.
struct EvolveMsg {
  obj::objMsg_s header;
  char name[32];
  uint8_t unknown_24[8];
  float speed;
  int32_t answer;
};

const net::netPackInst_s* PinataPack(uint32_t offset) {
  return net::netPackPinataGetPack(offset);
}

const net::netPackInst_s* BoolPack() {
  return PinataPack(net::kPinataPackBool);
}

const net::netPackInst_s* KeyPack() {
  return &net::netPackCommonGetWorkspace()->sessionKey;
}

const obj::gameIdComplete_s* GameIdOf(const avatar::avatarInst_s* avatar) {
  return &actor::AsObj(avatar)->_id.complete;
}

// The live message bytes as the net module's message helpers take them.
const platform::online::liveMsg_s* AsNetMsg(const live::liveMsg_s* msg) {
  return reinterpret_cast<const platform::online::liveMsg_s*>(msg);
}

// The create message's feeling pair packs and the body's two words pack, other modules' packs.
const net::netPackInst_s* CreateFeelingIndexPack() {
  return AsPack(net::netPackGetPinataFeelingsPack());
}

const net::netPackInst_s* CreateFeelingValuePack() {
  return AsPack(net::netPackGetPinataFeelingTimePack());
}

const net::netPackInst_s* CreateKeysPack() {
  return AsPack(entity::entityBodyPinataAnimalGetCreateKeysPack());
}

// A fresh send buffer with the actor's game id packed first.
uint8_t* NewSendBuffer(const avatar::avatarInst_s* actor) {
  uint8_t* buffer = net::GetDataBuffer(1u);
  net::netPackCommonAvatarTo(buffer, GameIdOf(actor), 0u, 1u);
  return buffer;
}

// A message of the actor's game id and one flag (the bool pack after the id) sent to the running session.
void SendFlag(const avatar::avatarInst_s* actor, uint32_t flag, uint32_t messageId, uint32_t channel) {
  uint8_t* buffer = NewSendBuffer(actor);
  const uint32_t value = flag != 0 ? 1u : 0u;
  net::netPackInstCompressTo(BoolPack(), buffer, &value, 0u, net::kGameIdBits);
  net::SendToSessionMembers(messageId, buffer, EntryBits(BoolPack()) + net::kGameIdBits, channel);
  net::ReleaseDataBuffer(buffer);
}

}  // namespace

pinataactorNetSyncPacks_s* pinataactorNetSyncGetPacks() {
  return &g_packs;
}

// pinataactorNetSyncInitDataTable(): the pack table's four instances over their entries (38, 8, 1 and 1).
void pinataactorNetSyncInitDataTable() {
  net::netPackInstInit(&g_packs.create, kCreateEntries);
  net::netPackInstInit(&g_packs.update, kUpdateEntries);
  net::netPackInstInit(&g_packs.health, kHealthEntries);
  net::netPackInstInit(&g_packs.colour, kColourEntries);
}
DETIP_NATIVE(sub_8250BD88, pinataactorNetSyncInitDataTable);

// _pinataactorNetSyncPackCreate(obj, buffer, offset): the create message: the actor's 38 fields, the body's health and
// variant colour, the active feelings, the body's two words and path, the juice with its name, the directing cursor,
// the body's hit points and timer and its flag 2, a helper's host answer, the requirement memories, the age, the tricks
// and healing of an actor in state 0, and what the tag adds (switches, a helper's model bits, a pest's two answers or
// ability 19 for tag 387).
void _pinataactorNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* actor = actor::AsAvatar(inst);
  const Packer packer = PackerTo(buffer, offset);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  entity::entityBodyPinataAnimalInst_s* body = AnimalOf(actor);
  pinataactorBodyInst_s* pinataBody = &body->pinataBody.pinataBody;
  const net::netPackInst_s* pack = &g_packs.create;

  uint32_t value = static_cast<uint32_t>(actor->_pinata.tag);
  packer.Field(pack, &value, kEntryTag);
  value = 0;
  uint32_t tamed = 0;
  if (support::supportPinataMsg_Send_WasTamedFromPest(actor, &tamed) != 0) {
    value = tamed;
  }
  packer.Field(pack, &value, kEntryTamed);
  value = BodyState(actor);
  packer.Field(pack, &value, kEntryBodyState);
  uint32_t shown = 1;
  const uint32_t state = actor->_pinata.tagClass;
  if ((state == kStateWild || state == static_cast<uint32_t>(kStatePet)) && actor::ActorOf(actor)->body != nullptr) {
    shown = pinataBody->flags[kFlagWantResident];
  }
  packer.Field(pack, &shown, kEntryShown);
  for (uint32_t slot = 0; slot < kCreateAccessorySlots; ++slot) {
    const pinataactorAccessory_s* accessory = AccessorySlot(actor, slot);
    const uint32_t tag = AccessoryTag(accessory);
    const uint32_t colour = AccessoryColour(accessory);
    packer.Field(pack, &tag, kEntryFirstTag + slot);
    packer.Field(pack, &colour, kEntryFirstColour + slot);
  }

  value = AskActor(actor, kMsgFeelingCount, 0u);
  packer.Field(pack, &value, kEntryFeelingCount);
  value = AskActor(actor, kMsgQuery624, 1u);
  packer.Field(pack, &value, kEntryQuery624);
  value = AskActor(actor, kMsgQuery625, 1u);
  packer.Field(pack, &value, kEntryQuery625);
  uint32_t mateFeeling = 0;
  if (juice->garden != nullptr) {
    support::supportPinataAnimalMateIsPossible(actor, nullptr, &mateFeeling);
  }
  packer.Field(pack, &PinataActorOf(actor)->canMate, kEntryCanMate);
  packer.Field(pack, &mateFeeling, kEntryMateFeeling);
  packer.Field(pack, &body->growUpTimer, kEntryGrowUpTimer);
  const uint32_t wildcard = body->isWildcard != 0 ? 1u : 0u;
  const uint32_t wildcardSwitch = wildcard != 0 ? std::bit_cast<uint32_t>(body->wildcardSwitchId) : 0u;
  packer.Field(pack, &wildcard, kEntryWildcard);
  packer.Field(pack, &wildcardSwitch, kEntryWildcardSwitch);
  const float birth = BirthTimeWord(body->_lifecycle.extraValue);
  packer.Field(pack, &birth, kEntryBirthTime);
  packer.Field(pack, &body->readyToProduce, kEntryReadyToProduce);
  packer.Field(pack, &juice->floaticons.pulseActive, kEntryIconPulse);
  value = 0;
  const actor::actorStrategyInst_s* strategy = actor::ActorOf(actor)->strategy;
  if (strategy != nullptr) {
    value = strategy->strategyId == kStrategyHeldStill ? 1u : 0u;
  }
  packer.Field(pack, &value, kEntryHeldStill);
  for (uint32_t i = 0; i < kBonusCount; ++i) {
    packer.Field(pack, &PinataActorOf(actor)->accessoryBonuses[i], kEntryFirstBonus + i);
  }
  value = static_cast<uint32_t>(entity::entityBodyPinataHappyMeterGetValue(reinterpret_cast<entity::entityBodyPinataInst_s*>(body)));
  packer.Field(pack, &value, kEntryHappyMeter);
  packer.Advance(pack->sizeInBits);

  packer.Field(&g_packs.health, &body->health, 0u);
  packer.Advance(g_packs.health.sizeInBits);
  packer.Field(&g_packs.colour, &body->variantColour, 0u);
  packer.Advance(g_packs.colour.sizeInBits);
  PackActiveFeelings(packer, body, kCreateFeelings, CreateFeelingIndexPack(), CreateFeelingValuePack());
  packer.Field(CreateKeysPack(), &body->fightsWonThisLevelCount, 0u);
  packer.Field(CreateKeysPack(), &body->fightLevel, 1u);
  packer.Advance(CreateKeysPack()->sizeInBits);
  entity::entityBodyPinataPathNetSyncPack(&body->pinataBody, buffer, offset);
  pinatajuice::pinatajuiceNetSyncPackCreate(juice, actor, buffer, offset, 1u);

  const cursor::cursorInst_s* cursor = cursor::cursorMainGetCursorDirectingActor(actor);
  const int8_t cursorKey = cursor != nullptr ? cursor->sessionKey : kNoCursor;
  value = static_cast<uint32_t>(static_cast<int32_t>(cursorKey));
  packer.Field(KeyPack(), &value, 0u);
  packer.Advance(EntryBits(KeyPack()));
  packer.Field(PinataPack(kHitPointsPack), &body->_impact.hitPoints, 0u);
  packer.Advance(EntryBits(PinataPack(kHitPointsPack)));
  packer.Field(PinataPack(kTimerPack), &body->_impact.successionTimer, 0u);
  packer.Advance(EntryBits(PinataPack(kTimerPack)));
  value = pinataBody->flags[kFlagSyncSent] != 0 ? 1u : 0u;
  packer.Field(BoolPack(), &value, 0u);
  packer.Advance(EntryBits(BoolPack()));

  if (IsHelperTag(actor->_pinata.tag)) {
    value = support::supportPinataMsg_Send_AbilityQuery(actor, kAbilityHostQuery, 0u, player::playerMainGetHost()) != 0 ? 1u : 0u;
    packer.Field(BoolPack(), &value, 0u);
    packer.Advance(EntryBits(BoolPack()));
  }
  requirements::requirementsManagerPackMemories(buffer, actor, offset);
  value = AgeWord(actor);
  packer.Field(PinataPack(kTimePack), &value, 0u);
  packer.Advance(PinataPack(kTimePack)->sizeInBits);
  if (actor->_pinata.tagClass == kStateWild) {
    PackTricksAndHealed(packer, body, BoolPack(), PinataPack(kHealedPack));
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
    packer.Field(PinataPack(kSwitchPack), &index, 0u);
    packer.Advance(PinataPack(kSwitchPack)->sizeInBits);
    return;
  }
  if (tag == kTagHelper) {
    model::modelInst_s* helper = actor->_model.draw;
    const uint32_t bits = helper != nullptr ? (static_cast<uint32_t>(*gl::glModelGetHelperStateByte(helper)) >> kHelperStateShift) & 3u : 0u;
    value = bits != 0 ? 1u : 0u;
    packer.Field(BoolPack(), &value, 0u);
    packer.Advance(EntryBits(BoolPack()));
    return;
  }
  if (IsPestTag(tag)) {
    value = AskActor(actor, kMsgQuery554, 0u) == 0 ? 1u : 0u;
    packer.Field(BoolPack(), &value, 0u);
    packer.Advance(EntryBits(BoolPack()));
    value = *entity::entityBodyGetPestState(reinterpret_cast<entity::entityBodyPinataInst_s*>(body)) == kPestAnswered ? 1u : 0u;
    packer.Field(BoolPack(), &value, 0u);
    packer.Advance(EntryBits(BoolPack()));
    return;
  }
  if (actor->_pinata.tag == kTagWithAbility19) {
    const uint32_t bit = *offset;
    const int32_t able = support::supportPinataMsg_Send_AbilityQuery(actor, kAbility19, 0u, player::playerMainGetHost());
    const uint32_t bits = net::netPackPinataCompressBoolTo(buffer, static_cast<uint32_t>(able), bit);
    *offset += bits;
  }
}
DETIP_NATIVE(sub_8250C010, _pinataactorNetSyncPackCreate);

// _pinataactorNetSyncUnpackCreate(obj, params, buffer, offset): the create message read into the create params in the
// order it was packed. The tricks and healing come for a tag the classifier gives 0 (the pack sends them for an actor in
// state 0). (The flags the original reads into frame words it does not clear first are cleared here.)
void _pinataactorNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* objParams, const uint8_t* buffer, uint32_t* offset) {
  pinataactorNetSyncCreateParams_s* params = reinterpret_cast<pinataactorNetSyncCreateParams_s*>(objParams);
  const Packer packer = PackerFrom(buffer, offset);
  const net::netPackInst_s* pack = &g_packs.create;
  packer.Read(pack, &params->tag, kEntryTag);
  packer.Read(pack, &params->tamedFromPest, kEntryTamed);
  packer.Read(pack, &params->shown, kEntryShown);
  packer.Read(pack, &params->bodyState, kEntryBodyState);
  for (uint32_t slot = 0; slot < kCreateAccessorySlots; ++slot) {
    packer.Read(pack, &params->accessoryTags[slot], kEntryFirstTag + slot);
    packer.Read(pack, &params->accessoryColours[slot], kEntryFirstColour + slot);
  }
  uint32_t feelingPairs = 0;
  packer.Read(pack, &feelingPairs, kEntryFeelingCount);
  for (uint32_t index = kEntryQuery624; index <= kEntryGrowUpTimer; ++index) {
    packer.Read(pack, ParamsAt(params, offsetof(pinataactorNetSyncCreateParams_s, availableForInteraction) + (index - kEntryQuery624) * 4), index);
  }
  for (uint32_t index = kEntryWildcard; index <= kEntryHappyMeter; ++index) {
    packer.Read(pack, ParamsAt(params, offsetof(pinataactorNetSyncCreateParams_s, isWildcard) + (index - kEntryWildcard) * 4), index);
  }
  packer.Advance(pack->sizeInBits);
  packer.Read(&g_packs.health, &params->health, 0u);
  packer.Advance(g_packs.health.sizeInBits);
  packer.Read(&g_packs.colour, &params->variantColour, 0u);
  packer.Advance(g_packs.colour.sizeInBits);
  UnpackActiveFeelings(packer, params->feelings, kCreateFeelings, CreateFeelingIndexPack(), CreateFeelingValuePack(), feelingPairs);
  packer.Read(CreateKeysPack(), params->bodyKeys[0], 0u);
  packer.Read(CreateKeysPack(), params->bodyKeys[1], 1u);
  packer.Advance(CreateKeysPack()->sizeInBits);
  entity::entityBodyPinataPathNetSyncUnpack(reinterpret_cast<entity::entityBodyPinataPathNetSyncParams_s*>(params->path), buffer, offset);
  pinatajuice::pinatajuiceNetSyncUnpackCreate(reinterpret_cast<pinatajuice::pinatajuiceNetSyncCreateData_s*>(&params->scale), buffer, offset, 1u);

  uint32_t value = 0;
  packer.Read(KeyPack(), &value, 0u);
  params->cursorKey = static_cast<int8_t>(value);
  packer.Advance(EntryBits(KeyPack()));
  packer.Read(PinataPack(kHitPointsPack), &params->bodyWord, 0u);
  packer.Advance(EntryBits(PinataPack(kHitPointsPack)));
  packer.Read(PinataPack(kTimerPack), &params->bodyFloat, 0u);
  packer.Advance(EntryBits(PinataPack(kTimerPack)));
  value = 0;
  packer.Read(BoolPack(), &value, 0u);
  params->burning = value != 0 ? 1u : 0u;
  packer.Advance(EntryBits(BoolPack()));
  if (IsHelperTag(params->tag)) {
    value = 0;
    packer.Read(BoolPack(), &value, 0u);
    params->helperAbility21 = value != 0 ? 1u : 0u;
    packer.Advance(EntryBits(BoolPack()));
  }
  requirements::requirementsManagerUnpackMemories(buffer, offset, params->memories, &params->memoryCount);
  packer.Read(PinataPack(kTimePack), &params->ageWord, 0u);
  packer.Advance(PinataPack(kTimePack)->sizeInBits);
  if (support::supportPinataTagClassify(params->tag) == 0) {
    value = 0;
    packer.Read(BoolPack(), &value, 0u);
    params->flagWords[0] = value != 0 ? 1u : 0u;
    packer.Advance(EntryBits(BoolPack()));
    value = 0;
    packer.Read(BoolPack(), &value, 0u);
    params->flagWords[1] = value != 0 ? 1u : 0u;
    packer.Advance(EntryBits(BoolPack()));
    packer.Read(PinataPack(kHealedPack), &params->colour, 0u);
    packer.Advance(PinataPack(kHealedPack)->sizeInBits);
  }

  const int32_t tag = params->tag;
  if (tag == kTagDragon || tag == kTagDinosaur) {
    uint32_t* switches = tag == kTagDragon ? params->dragonSwitches : params->dinosaurSwitches;
    const uint32_t count = tag == kTagDragon ? kDragonSwitches : kDinosaurSwitches;
    for (uint32_t i = 0; i < count; ++i) {
      packer.Read(PinataPack(kSwitchPack), &switches[i], 0u);
      packer.Advance(PinataPack(kSwitchPack)->sizeInBits);
    }
    return;
  }
  const auto readFlag = [&packer](uint32_t* field) {
    uint32_t flag = 0;
    packer.Read(BoolPack(), &flag, 0u);
    *field = flag != 0 ? 1u : 0u;
    packer.Advance(EntryBits(BoolPack()));
  };
  if (tag == kTagHelper) {
    readFlag(&params->helperBits);
    return;
  }
  if (IsPestTag(tag)) {
    readFlag(&params->pestTamed);
    readFlag(&params->pestAnswered);
    return;
  }
  if (params->tag == kTagWithAbility19) {
    readFlag(&params->ability19);
  }
}
DETIP_NATIVE(sub_8250CC20, _pinataactorNetSyncUnpackCreate);

// _pinataactorNetSyncGetCreateSize(obj): the bits of the actor's create message: the pack table's fields, health and
// colour, a pair per active feeling, the body's path and two words, the juice with its name, the cursor key, the hit
// points and timer, the flag, a helper's host answer, the memories, the time, the tricks and healing unless the tag
// classifies, then by kind: the switches of a dragon (ten) or a dinosaur (four), a flag for a helper, two for a pest
// and one for tag 387.
uint32_t _pinataactorNetSyncGetCreateSize(const obj::objInst_s* inst) {
  avatar::avatarInst_s* actor = actor::AsAvatar(const_cast<obj::objInst_s*>(inst));
  entity::entityBodyPinataAnimalInst_s* body = AnimalOf(actor);
  const uint32_t fixedBits = g_packs.colour.sizeInBits + g_packs.health.sizeInBits + g_packs.create.sizeInBits;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  const uint32_t feelingBits = CreateFeelingValuePack()->sizeInBits + CreateFeelingIndexPack()->sizeInBits;
  const uint32_t feelings = support::supportPinataMsg_Send_CountActiveFeelings(actor);
  const uint32_t withFeelings = feelings * feelingBits + fixedBits;
  const uint32_t withPath = entity::entityBodyPinataPathNetSyncGetSizeInBits(&body->pinataBody) + CreateKeysPack()->sizeInBits + withFeelings;
  const uint32_t withJuice = pinatajuice::pinatajuiceNetSyncGetCreateSize(juice, 1u) + withPath;
  const int32_t tag = juice->tag;
  uint32_t bits = EntryBits(KeyPack()) + PinataPack(kTimerPack)->sizeInBits + PinataPack(kHitPointsPack)->sizeInBits + withJuice + 1u;
  if (IsHelperTag(tag)) {
    bits += 1u;
  }
  bits = requirements::requirementsManagerGetPackedMemoriesSize(actor) + PinataPack(kTimePack)->sizeInBits + bits;
  if (support::supportPinataTagClassify(tag) == 0) {
    bits = PinataPack(kHealedPack)->sizeInBits + bits + 2u;
  }
  if (tag == kTagDragon) {
    return PinataPack(kSwitchPack)->sizeInBits * kDragonSwitches + bits;
  }
  if (tag == kTagDinosaur) {
    return PinataPack(kSwitchPack)->sizeInBits * kDinosaurSwitches + bits;
  }
  if (actor->_pinata.tag == kTagHelper) {
    return bits + 1u;
  }
  if (support::supportPinataTagIsPest(tag) != 0) {
    return bits + 2u;
  }
  return actor->_pinata.tag == kTagWithAbility19 ? bits + 1u : bits;
}
DETIP_NATIVE(sub_8250BE90, _pinataactorNetSyncGetCreateSize);

// _pinataactorNetSyncPackUpdate(obj, buffer, offset): the actor's net sync marked still unless the body moved, the
// update fields (speed, state, happy meter, the two availabilities, mating, the mate check and the body's flag 141)
// written at *offset, then the body's path; a juice whose relations are dirty (its properties' low bit) sends its extra
// values and clears the dirty relations bit.
void _pinataactorNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset) {
  avatar::avatarInst_s* actor = actor::AsAvatar(inst);
  entity::entityBodyPinataAnimalInst_s* body = AnimalOf(actor);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  const net::netPackInst_s* pack = &g_packs.update;
  actor->_netsync.still = body->pinataBody.pinataBody.actorBody._move.haveMoved == 0 ? 1 : 0;
  net::netPackInstCompressTo(pack, buffer, &body->pinataBody.urgency, kUpdateSpeed, *offset);
  const uint32_t state = body->pinataBody.pinataBody._netsync.wantedStateTransition;
  uint32_t value = state == kStateMating ? kStateMatingSent : state;
  net::netPackInstCompressTo(pack, buffer, &value, kUpdateState, *offset);
  value = static_cast<uint32_t>(entity::entityBodyPinataHappyMeterGetValue(reinterpret_cast<entity::entityBodyPinataInst_s*>(body)));
  net::netPackInstCompressTo(pack, buffer, &value, kUpdateHappiness, *offset);
  value = static_cast<uint32_t>(support::supportPinataMsg_Send_IsAvailableForInteraction(actor));
  net::netPackInstCompressTo(pack, buffer, &value, kUpdateAvailable, *offset);
  value = support::supportPinataMsg_Send_IsAvailableForCursorInteraction(actor);
  net::netPackInstCompressTo(pack, buffer, &value, kUpdateAvailableCursor, *offset);
  uint32_t mateFeeling = 0;
  support::supportPinataAnimalMateIsPossible(actor, nullptr, &mateFeeling);
  net::netPackInstCompressTo(pack, buffer, &PinataActorOf(actor)->canMate, kUpdateCanMate, *offset);
  net::netPackInstCompressTo(pack, buffer, &mateFeeling, kUpdateMateFeeling, *offset);
  value = body->pinataBody.pinataBody.flags[kFlagNetSync141] != 0 ? 1u : 0u;
  net::netPackInstCompressTo(pack, buffer, &value, kUpdateFlag141, *offset);
  *offset += pack->sizeInBits;
  entity::entityBodyPinataPathNetSyncPack(&body->pinataBody, buffer, offset);
  if ((juice->props & 1u) == 0) {
    return;
  }
  pinatajuice::pinatajuiceNetSyncSendExtraValues(juice);
  const uint32_t flags = juice->props;
  const uint32_t cleared = flags & ~kPropertyDirtyRelations;
  if (cleared != flags) {
    juice->props = cleared;
  }
}
DETIP_NATIVE(sub_8250DF88, _pinataactorNetSyncPackUpdate);

// _pinataactorNetSyncUnpackUpdate(obj, params, buffer, offset): the update fields read into the update params, then the
// body's path.
void _pinataactorNetSyncUnpackUpdate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* objParams, const uint8_t* buffer, uint32_t* offset) {
  pinataactorNetSyncUpdateParams_s* params = reinterpret_cast<pinataactorNetSyncUpdateParams_s*>(objParams);
  void* const fields[kUpdateEntryCount] = {&params->speed, &params->state, &params->happiness, &params->availableForInteraction, &params->availableForCursorInteraction, &params->canMate, &params->feeling14, &params->flag141};
  for (uint32_t i = 0; i < kUpdateEntryCount; ++i) {
    net::netPackInstCompressFrom(&g_packs.update, buffer, fields[i], i, *offset);
  }
  *offset += g_packs.update.sizeInBits;
  entity::entityBodyPinataPathNetSyncUnpack(reinterpret_cast<entity::entityBodyPinataPathNetSyncParams_s*>(params->path), buffer, offset);
}
DETIP_NATIVE(sub_8250E138, _pinataactorNetSyncUnpackUpdate);

// _pinataactorNetSyncGetUpdateSize(obj): the bits of the update: the body's path and the update fields.
uint32_t _pinataactorNetSyncGetUpdateSize(const obj::objInst_s* inst) {
  avatar::avatarInst_s* actor = actor::AsAvatar(const_cast<obj::objInst_s*>(inst));
  return entity::entityBodyPinataPathNetSyncGetSizeInBits(&AnimalOf(actor)->pinataBody) + g_packs.update.sizeInBits;
}
DETIP_NATIVE(sub_8250E240, _pinataactorNetSyncGetUpdateSize);

// pinataactorNetSyncHandleDirectedTowards(actor, msg, offset, extra) (name proposed): the other box's pinata directed
// towards an avatar: for the tinker (tag 388) the level goes to the tinker controller, and an avatar of this box in the
// garden region 3 of its garden is told. (The original takes no fourth argument and returns nothing; the message
// handlers' declaration has both, and 0 is returned. The words it reads into its frame without clearing are cleared.)
uint32_t pinataactorNetSyncHandleDirectedTowards(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset, [[maybe_unused]] uint32_t extra) {
  uint8_t* buffer = net::UnpackLiveMsg(AsNetMsg(msg), offset);
  obj::gameIdComplete_s directing{};
  obj::gameIdComplete_s targetId{};
  uint8_t key = 0;
  net::netPackCommonAvatarFrom(buffer, &directing, 0u, 1u);
  net::netPackCommonAvatarFrom(buffer, &targetId, net::kGameIdBits, 1u);
  const uint32_t levelAt = net::netPackCommonCompressSessionKeyFrom(buffer, &key, net::kGameIdBits * 2) + net::kGameIdBits * 2;
  if (actor->_pinata.tag == kTagTinker) {
    uint32_t level = 0;
    net::netPackInstCompressFrom(PinataPack(kLevelPack), buffer, &level, 0u, levelAt);
    auto* tinker = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataTinkerInst_s*>(support::supportPinataSceneGetTinkerController());
    if (tinker != nullptr) {
      tinker->controllerJob = level;
    }
  }
  avatar::avatarInst_s* target = game::gameIdFindOwner(&targetId, 1u, 1u);
  if (target != nullptr && target->deleteListNode.prevPtr == nullptr && target->_teamData != nullptr) {
    garden::gardenMain_s* garden = JuiceOf(target)->garden;
    if (garden != nullptr && garden::gardenRegionGetClosestRegionId(garden, &target->position) == kRegionGarden) {
      support::supportPinataMsg_Send_DirectedTowardsAvatar(actor, target, key);
    }
  }
  net::ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_8250E330, pinataactorNetSyncHandleDirectedTowards);

// pinataactorNetSyncHandleDirectedTowardsPos(actor, msg, offset) (name proposed): the other box's pinata directed
// towards a position: when the position is in region 3 of the actor's garden the actor is told. The position is read
// over the game id read before it, where the common avatar with position pack puts it. (The original returns nothing;
// 0 here.)
uint32_t pinataactorNetSyncHandleDirectedTowardsPos(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = net::UnpackLiveMsg(AsNetMsg(msg), offset);
  app::appScene_s* scene = actor->scene;
  const net::netPackInst_s* withPos = &net::netPackCommonGetWorkspace()->avatarWithPos;
  ml::mlVec position{};
  uint8_t key = 0;
  net::netPackCommonAvatarFrom(buffer, reinterpret_cast<obj::gameIdComplete_s*>(&position), 0u, 1u);
  ml::mlNetPosCompressFrom(buffer, &position, withPos->firstEntry[1].indexInBits, scene, 0);
  net::netPackCommonCompressSessionKeyFrom(buffer, &key, withPos->sizeInBits);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (juice != nullptr) {
    garden::gardenMain_s* garden = juice->garden;
    if (garden != nullptr && garden::gardenRegionGetClosestRegionId(garden, &position) == kRegionGarden) {
      support::supportPinataMsg_Send_DirectedTowardsPosition(actor, &position, key);
    }
  }
  net::ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_8250E490, pinataactorNetSyncHandleDirectedTowardsPos);

// pinataactorNetSyncSendHealth(actor, health, fromNetwork): the actor's health and the flag sent to the running
// session.
void pinataactorNetSyncSendHealth(avatar::avatarInst_s* actor, float health, uint32_t fromNetwork) {
  uint8_t* buffer = NewSendBuffer(actor);
  net::netPackInstCompressTo(&g_packs.health, buffer, &health, 0u, net::kGameIdBits);
  const uint32_t flagAt = g_packs.health.sizeInBits + net::kGameIdBits;
  const uint32_t value = fromNetwork != 0 ? 1u : 0u;
  net::netPackInstCompressTo(BoolPack(), buffer, &value, 0u, flagAt);
  net::SendToSessionMembers(kMsgHealth, buffer, EntryBits(BoolPack()) + flagAt, kChannelReliable);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8250E590, pinataactorNetSyncSendHealth);

// pinataactorNetSyncHandleHealth(actor, msg, offset): the other box's health set here; a flagged one also counts as a
// doctor's healing. (The original returns nothing; 0 here. The words it reads into its frame without clearing are
// cleared.)
uint32_t pinataactorNetSyncHandleHealth(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = net::UnpackLiveMsg(AsNetMsg(msg), offset);
  float health = 0.0f;
  uint32_t flag = 0;
  net::netPackInstCompressFrom(&g_packs.health, buffer, &health, 0u, net::kGameIdBits);
  net::netPackPinataCompressBoolFrom(buffer, &flag, g_packs.health.sizeInBits + net::kGameIdBits);
  support::supportPinataMsg_Send_SetHealth(actor, health, 0u, flag);
  if (flag != 0) {
    entity::entityBodyPinataAnimalInst_s* body = AnimalOf(actor);
    ++body->numberOfTimesHealedByDoctor;
  }
  net::ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_8250E740, pinataactorNetSyncHandleHealth);

// pinataactorNetSyncSendToHost(actor) (name proposed): the actor's game id sent to the session's host (135).
void pinataactorNetSyncSendToHost(avatar::avatarInst_s* actor) {
  uint8_t* buffer = NewSendBuffer(actor);
  net::SendToHost(kMsgToHost, buffer, net::kGameIdBits, kChannelReliable);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8250E828, pinataactorNetSyncSendToHost);

// pinataactorNetSyncSendResidency(avatar, resident): whether the pinata is resident, sent to the running session.
void pinataactorNetSyncSendResidency(avatar::avatarInst_s* actor, uint32_t resident) {
  SendFlag(actor, resident, kMsgResidency, kChannelReliable);
}
DETIP_NATIVE(sub_8250E918, pinataactorNetSyncSendResidency);

// pinataactorNetSyncSendVariantColour(actor, colour): the actor's variant colour sent to the running session.
void pinataactorNetSyncSendVariantColour(avatar::avatarInst_s* actor, int32_t colour) {
  uint8_t* buffer = NewSendBuffer(actor);
  net::netPackInstCompressTo(&g_packs.colour, buffer, &colour, 0u, net::kGameIdBits);
  net::SendToSessionMembers(kMsgVariantColour, buffer, g_packs.colour.sizeInBits + net::kGameIdBits, kChannelReliable);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8250EAA0, pinataactorNetSyncSendVariantColour);

// pinataactorNetSyncSendBurning(actor, burning): whether the pinata burns, sent to the running session.
void pinataactorNetSyncSendBurning(avatar::avatarInst_s* actor, uint32_t burning) {
  SendFlag(actor, burning, kMsgBurning, kChannelReliable);
}
DETIP_NATIVE(sub_8250EC10, pinataactorNetSyncSendBurning);

// pinataactorNetSyncSendTinkerFX(avatar, on, target, level): the tinker effect switched on (towards target, at a level)
// or off, sent to the running session. Switching it on needs a target.
void pinataactorNetSyncSendTinkerFX(avatar::avatarInst_s* actor, uint32_t on, avatar::avatarInst_s* target, int32_t level) {
  if (on != 0 && target == nullptr) {
    return;
  }
  uint8_t* buffer = NewSendBuffer(actor);
  uint32_t bits = net::netPackPinataCompressBoolTo(buffer, on, net::kGameIdBits) + net::kGameIdBits;
  if (on != 0) {
    net::netPackCommonAvatarTo(buffer, GameIdOf(target), bits, 1u);
    const uint32_t levelAt = bits + net::kGameIdBits;
    net::netPackInstCompressTo(PinataPack(kLevelPack), buffer, &level, 0u, levelAt);
    bits = EntryBits(PinataPack(kLevelPack)) + levelAt;
  }
  net::SendToSessionMembers(kMsgTinkerFx, buffer, bits, kChannelReliable);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8250ED98, pinataactorNetSyncSendTinkerFX);

// pinataactorNetSyncSendReadyToProduce(actor, ready): whether the pinata is ready to produce, sent to the running
// session.
void pinataactorNetSyncSendReadyToProduce(avatar::avatarInst_s* actor, uint32_t ready) {
  SendFlag(actor, ready, kMsgLiveReadyToProduce, kChannelReliable);
}
DETIP_NATIVE(sub_8250F1E0, pinataactorNetSyncSendReadyToProduce);

// pinataactorNetSyncSendEvolveStuff(actor, isEvolving, name, blurScreen): an evolve message sent to the running
// session: the evolve effect's name (64 characters) while evolving, else whether to blur the screen.
void pinataactorNetSyncSendEvolveStuff(avatar::avatarInst_s* actor, uint32_t isEvolving, const char* name, uint32_t blurScreen) {
  uint8_t* buffer = NewSendBuffer(actor);
  const uint32_t value = isEvolving != 0 ? 1u : 0u;
  net::netPackInstCompressTo(BoolPack(), buffer, &value, 0u, net::kGameIdBits);
  const uint32_t payloadAt = EntryBits(BoolPack()) + net::kGameIdBits;
  uint32_t bits = payloadAt;
  if (isEvolving != 0) {
    net::netPackCommonStringTo(name, kEvolveNameChars, buffer, &bits);
  } else {
    bits = net::netPackPinataCompressBoolTo(buffer, blurScreen, payloadAt) + payloadAt;
  }
  net::SendToSessionMembers(kMsgEvolveStuff, buffer, bits, kChannelReliable);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8250F368, pinataactorNetSyncSendEvolveStuff);

// pinataactorNetSyncHandleTrailFx(actor, msg, offset): the other box's trail effect started here (the actor's callout
// of the trail's type making its emitters) or released. (The original returns nothing; 0 here.)
uint32_t pinataactorNetSyncHandleTrailFx(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset) {
  uint32_t type = 0;
  uint32_t on = 0;
  pinataactorBodyInst_s* body = PinataBodyOf(actor::ActorOf(actor)->body);
  uint8_t* buffer = net::UnpackLiveMsg(AsNetMsg(msg), offset);
  const uint32_t typeAt = net::netPackPinataCompressBoolFrom(buffer, &on, net::kGameIdBits) + net::kGameIdBits;
  if (on != 0) {
    net::netPackInstCompressFrom(PinataPack(kTrailPack), buffer, &type, 0u, typeAt);
  }
  net::ReleaseDataBuffer(buffer);
  if (on != 0) {
    avatar::avatarCalloutExec(&actor->_callout, static_cast<int32_t>(type), support::meCreateEmittersCalloutCallback, nullptr, actor, reinterpret_cast<avatar::avatarInst_s*>(&body->trailFx));
  } else {
    support::supportAvatarTrailRelease(actor, &body->trailFx);
  }
  return 0;
}
DETIP_NATIVE(sub_8250F738, pinataactorNetSyncHandleTrailFx);

// pinataactorNetSyncSendPosToHost(actor, pos) (name proposed): a position sent to the session's host (142).
void pinataactorNetSyncSendPosToHost(avatar::avatarInst_s* actor, const ml::mlVec* pos) {
  uint8_t* buffer = NewSendBuffer(actor);
  const uint32_t bits = ml::mlNetPosCompressTo(buffer, pos, net::kGameIdBits, actor->scene, 0) + net::kGameIdBits;
  net::SendToHost(kMsgPosToHost, buffer, bits, kChannelReliable);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8250F9C8, pinataactorNetSyncSendPosToHost);

// pinataactorNetSyncSendFlagWithKey(actor, flag, key) (name proposed): a flag and a signed key sent to the running
// session (153). Retail quirk: the message's size adds the session key pack's first entry address, not its bits; the
// low word of that address here.
void pinataactorNetSyncSendFlagWithKey(avatar::avatarInst_s* actor, uint32_t flag, uint32_t key) {
  uint8_t* buffer = NewSendBuffer(actor);
  uint32_t value = flag != 0 ? 1u : 0u;
  net::netPackInstCompressTo(BoolPack(), buffer, &value, 0u, net::kGameIdBits);
  value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(key)));
  const uint32_t keyAt = EntryBits(BoolPack()) + net::kGameIdBits;
  net::netPackInstCompressTo(KeyPack(), buffer, &value, 0u, keyAt);
  const uint32_t entryWord = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(KeyPack()->firstEntry.get()));
  net::SendToSessionMembers(kMsgFlagWithKey, buffer, entryWord + keyAt, kChannelOrdered);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8250FAB8, pinataactorNetSyncSendFlagWithKey);

// pinataactorNetSyncSendFlag154(actor, flag) (name proposed): a flag sent to the running session (154).
void pinataactorNetSyncSendFlag154(avatar::avatarInst_s* actor, uint32_t flag) {
  SendFlag(actor, flag, kMsgFlag154, kChannelOrdered);
}
DETIP_NATIVE(sub_8250FC70, pinataactorNetSyncSendFlag154);

// pinataactorNetSyncSendFlagToHost(actor, flag) (name proposed): a flag sent to the session's host (155).
void pinataactorNetSyncSendFlagToHost(avatar::avatarInst_s* actor, uint32_t flag) {
  uint8_t* buffer = NewSendBuffer(actor);
  const uint32_t value = flag != 0 ? 1u : 0u;
  net::netPackInstCompressTo(BoolPack(), buffer, &value, 0u, net::kGameIdBits);
  net::SendToHost(kMsgFlagToHost, buffer, EntryBits(BoolPack()) + net::kGameIdBits, kChannelOrdered);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8250FDF8, pinataactorNetSyncSendFlagToHost);

// pinataactorNetSyncSendTwoFlags(actor, first, second) (name proposed): two flags sent to the running session (156).
void pinataactorNetSyncSendTwoFlags(avatar::avatarInst_s* actor, uint32_t first, uint32_t second) {
  uint8_t* buffer = NewSendBuffer(actor);
  uint32_t value = first != 0 ? 1u : 0u;
  net::netPackInstCompressTo(BoolPack(), buffer, &value, 0u, net::kGameIdBits);
  value = second != 0 ? 1u : 0u;
  const uint32_t secondAt = EntryBits(BoolPack()) + net::kGameIdBits;
  net::netPackInstCompressTo(BoolPack(), buffer, &value, 0u, secondAt);
  net::SendToSessionMembers(kMsgTwoFlags, buffer, EntryBits(BoolPack()) + secondAt, kChannelOrdered);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8250FF08, pinataactorNetSyncSendTwoFlags);

// pinataactorNetSyncHandleTwoFlags(actor, msg, offset) (name proposed): the two flags of message 156 set the body's pest
// state and its copy: 1 for the second flag, else 2 for the first, else 0. (The original returns nothing; 0 here. The
// flags it reads into frame words without clearing are cleared.)
uint32_t pinataactorNetSyncHandleTwoFlags(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset) {
  uint32_t first = 0;
  uint32_t second = 0;
  uint8_t* buffer = net::UnpackLiveMsg(AsNetMsg(msg), offset);
  const uint32_t secondAt = net::netPackPinataCompressBoolFrom(buffer, &first, net::kGameIdBits) + net::kGameIdBits;
  net::netPackPinataCompressBoolFrom(buffer, &second, secondAt);
  net::ReleaseDataBuffer(buffer);
  const uint32_t value = second != 0 ? 1u : (first != 0 ? 2u : 0u);
  entity::entityBodyPinataInst_s* body = reinterpret_cast<entity::entityBodyPinataInst_s*>(actor::ActorOf(actor)->body.get());
  *entity::entityBodyGetPestState(body) = value;
  *entity::entityBodyGetPestStateCopy(body) = value;
  return 0;
}
DETIP_NATIVE(sub_825100C8, pinataactorNetSyncHandleTwoFlags);

// pinataactorNetSyncSendFlag157(actor, flag) (name proposed): a flag sent to the running session (157).
void pinataactorNetSyncSendFlag157(avatar::avatarInst_s* actor, uint32_t flag) {
  SendFlag(actor, flag, kMsgFlag157, kChannelOrdered);
}
DETIP_NATIVE(sub_825101D8, pinataactorNetSyncSendFlag157);

// pinataactorNetSyncSendTargetTag(actor, target, flag) (name proposed): for an actor in the active scene, a flag and the
// target's tag (0 without one) sent to the running session (158).
void pinataactorNetSyncSendTargetTag(avatar::avatarInst_s* actor, avatar::avatarInst_s* target, uint32_t flag) {
  if (actor->scene != ActiveScene()) {
    return;
  }
  uint8_t* buffer = NewSendBuffer(actor);
  const uint32_t tagAt = net::netPackPinataCompressBoolTo(buffer, flag, net::kGameIdBits) + net::kGameIdBits;
  const uint32_t tag = target != nullptr ? static_cast<uint32_t>(target->_pinata.tag) : 0u;
  net::netPackInstCompressTo(PinataPack(kTagPack), buffer, &tag, 0u, tagAt);
  net::SendToSessionMembers(kMsgTargetTag, buffer, EntryBits(PinataPack(kTagPack)) + tagAt, kChannelOrdered);
  net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825103D8, pinataactorNetSyncSendTargetTag);

// pinataactorNetSyncHandleTinkerFX(actor, msg, offset): the other box's tinker effect. Switched on (with a target and
// none running), the smoke of its level (bronze, silver, gold) starts at the target's centre, scaled by the target's
// size; switched off, the running one is told to finish. The effect's handle is kept in the body's word the burning
// emitter uses too. (The original returns nothing; 0 here. Retail quirk: a level of 3 or more names no smoke and starts
// the effect from its frame's uninitialised name; natively the name is then empty.)
uint32_t pinataactorNetSyncHandleTinkerFX(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset) {
  uint32_t level = 0;
  uint32_t on = 0;
  avatar::avatarInst_s* target = nullptr;
  uint8_t* buffer = net::UnpackLiveMsg(AsNetMsg(msg), offset);
  const uint32_t targetAt = net::netPackPinataCompressBoolFrom(buffer, &on, net::kGameIdBits) + net::kGameIdBits;
  if (on != 0) {
    obj::gameIdComplete_s id{};
    net::netPackCommonAvatarFrom(buffer, &id, targetAt, 1u);
    target = game::gameIdFindOwner(&id, 1u, 1u);
    net::netPackInstCompressFrom(PinataPack(kLevelPack), buffer, &level, 0u, targetAt + net::kGameIdBits);
  }
  net::ReleaseDataBuffer(buffer);
  pinataactorBodyInst_s* body = PinataBodyOf(actor::ActorOf(actor)->body);
  if (on == 0) {
    const int32_t handle = static_cast<int32_t>(body->_netsync.burningEmitter);
    if (handle == kNoTinkerFx) {
      return 0;
    }
    if (handle != kTinkerFxNoHandle) {
      fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(actor->scene);
      fx::fxNextGenEmitter_s* emitter = workspace->lists[(static_cast<uint32_t>(handle) >> 8) & 0xFFu]->slots[static_cast<uint32_t>(handle) & 0xFFu];
      emitter->spawnPeriod = fx::kPeriodStopped;
      emitter->flags |= fx::kEmitterDeleteWhenDone;
    }
    PinataBodyOf(actor::ActorOf(actor)->body)->_netsync.burningEmitter = 0;
    return 0;
  }
  if (static_cast<int32_t>(body->_netsync.burningEmitter) != kNoTinkerFx || target == nullptr) {
    return 0;
  }
  char text[stats::kAidTextSize] = {};
  if (level < kTinkerLevels) {
    asset::assetIdPrintf(text, kTinkerSmokeNames[level]);
  }
  fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(actor->scene);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  ml::mlVec centre{};
  avatar::avatarExtentGetApproxCentre(target, &centre);
  double size = 0.0;
  const db::dbModel_s* model = target->_model.model;
  if (model != nullptr) {
    const db::dbExtent_s* volume = model->runtime->unit5;
    if (volume != nullptr) {
      size = std::fabs(static_cast<double>((target->_model.scale.z * volume->boundingSphereRadius) * target->scale.z));
    }
  }
  runTime->wp = centre;
  runTime->flags |= kRunTimeHasWpAndScale;
  runTime->scale = static_cast<float>(size * static_cast<double>(kSmokeScale));
  uint8_t aid[kAccessoryAidSize];
  asset::statsCommonGetStatsAidFromTag(text, aid);
  const int32_t handle = fx::fxNextGenSceneExecAsset(workspace, aid, runTime);
  PinataBodyOf(actor::ActorOf(actor)->body)->_netsync.burningEmitter = static_cast<uint32_t>(handle);
  return 0;
}
DETIP_NATIVE(sub_8250EF60, pinataactorNetSyncHandleTinkerFX);

// pinataactorNetSyncHandleEvolveStuff(actor, msg, offset): the other box's evolve message. While evolving, the body
// takes state 115 (when it has states) and its state controller is sent the evolve message (561) with the effect's
// name; otherwise, unless the actor is on its way out, the evolve blur effect starts (when asked) or the screen blurs at
// the actor's position. (The original returns nothing; 0 here.)
uint32_t pinataactorNetSyncHandleEvolveStuff(avatar::avatarInst_s* actor, live::liveMsg_s* msg, uint32_t offset) {
  uint32_t blur = 0;
  uint32_t evolving = 0;
  char name[kEvolveNameChars] = {};
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  uint8_t* buffer = net::UnpackLiveMsg(AsNetMsg(msg), offset);
  const uint32_t payloadAt = net::netPackPinataCompressBoolFrom(buffer, &evolving, net::kGameIdBits) + net::kGameIdBits;
  uint32_t next = payloadAt;
  if (evolving != 0) {
    net::netPackCommonStringFrom(name, kEvolveNameChars, buffer, &next);
  } else {
    net::netPackPinataCompressBoolFrom(buffer, &blur, payloadAt);
  }
  net::ReleaseDataBuffer(buffer);
  if (evolving != 0) {
    if (body->_state.table.entries != nullptr) {
      actor::actorBodyStateTableEntry_s* entry = actor::actorBodyStateTableFindEntry(&body->_state.table, kStateEvolving);
      if (entry != nullptr) {
        actor::meSetStateFromPtr(body, entry, kStateEvolving);
      }
    }
    EvolveMsg evolve{};
    obj::objMsgInit(&evolve.header, kMsgEvolve);
    evolve.speed = kEvolveAnimSpeed;
    libcmt::strncpy_s(evolve.name, sizeof(evolve.name), name, sizeof(evolve.name) - 1);
    actor::actorStateInst_s* controller = body->_state.controller;
    if (controller != nullptr) {
      actor::SendMsg(actor::AsObj(controller), &evolve.header);
    }
    return 0;
  }
  if (actor->deleteListNode.prevPtr != nullptr) {
    return 0;
  }
  if (blur != 0) {
    char texture[stats::kAidTextSize];
    asset::assetIdPrintf(texture, kEvolveBlurName);
    void* memory = Allocate(sizeof(fx::effectPinataEvolve));
    fx::effectPinataEvolve* effect = nullptr;
    if (memory != nullptr) {
      effect = fx::effectPinataEvolve__effectPinataEvolve(static_cast<fx::effectPinataEvolve*>(memory), actor->scene, actor, texture, 1u);
    }
    PinataBodyOf(body)->link = reinterpret_cast<pinataactorBodyLink_s*>(effect);
    // Retail quirk: without memory for the effect its time is still written, to guest address 60; natively only an
    // effect gets one.
    if (effect != nullptr) {
      effect->timeLeft = kEvolveEffectTime;
    }
    return 0;
  }
  if (actor->scene != nullptr) {
    ml::mlVec pos;
    avatar::avatarPosGet(actor, &pos);
    fx::effectPinataEvolveBlurScreen(actor->scene, &pos);
  }
  return 0;
}
DETIP_NATIVE(sub_8250F530, pinataactorNetSyncHandleEvolveStuff);

// pinataactorNetSyncSendSplash(actor, splash) (name proposed): whether the pinata splashes, sent to the running session
// (146).
void pinataactorNetSyncSendSplash(avatar::avatarInst_s* actor, uint32_t splash) {
  SendFlag(actor, splash, kMsgSplash, kChannelOrdered);
}
DETIP_NATIVE(sub_8250F840, pinataactorNetSyncSendSplash);

}  // namespace detip::native::pinataactor
