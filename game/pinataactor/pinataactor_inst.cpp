// pinataactor_inst, native: the pinata actor instance: its destruction, drawing, saved state, requirements, placement,
// feelings driven by body flags, its animation table and its construction.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_pending.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/requirements/requirements.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "ml/ml_colour_b1.h"

namespace detip::native::pinataactor {

namespace {

// The colour displacement blends the draw sets by name ("pink" at 0x8213B05C, "sick" at 0x82123224).
constexpr char kBlendPink[] = "pink";
constexpr char kBlendSick[] = "sick";

// The colour a hurt pinata blends from (built byte by byte on the stack) and to (the word at 0x820E8FF8).
constexpr uint32_t kDamageColour = 0xFF5050FFu;
constexpr uint32_t kDamageColourBase = 0xFFFFFFFFu;

// The requirement set the garden's defaults stand in for, and the tags that have their own.
constexpr uint32_t kRequirementSetGarden = 2;
constexpr int32_t kRequirementTagOwnA = 32;
constexpr int32_t kRequirementTagOwnB = 29;

// The feelings the randy and the fourteenth feeling setters drive.
constexpr uint32_t kFeelingRandy = 7;
constexpr uint32_t kFeeling14 = 14;
constexpr uint32_t kTypeNoFeeling14 = 2;  // an actor of this type never gets feeling 14

// The actor types (avatarInstGetType) the constructor tells apart: a remote pinata (46) and a helper (2).
constexpr uint32_t kTypeRemote = 46;
constexpr uint32_t kTypeHelper = 2;
constexpr int32_t kObjTypeActor = 1;  // supportPinataTagClassObjType's answer for an actor's class

// The juice's display defaults the constructor sets.
constexpr uint32_t kAbilityHiredHelp = 2;
constexpr int32_t kMeterMax = 13;
constexpr int32_t kMeterMin = -13;

// The fly in and out animations a flying pinata's timings come from (0x8213AFB4, 0x8213AFE0, 0x8213B008, 0x8213B034),
// by its tag's class: 0 an animal, 2 a helper.
constexpr char kFlyOutOfAnimal[] = "aid_anim_pinata_actor_animal_%s_flyoutof";
constexpr char kFlyIntoAnimal[] = "aid_anim_pinata_actor_animal_%s_flyinto";
constexpr char kFlyOutOfHelper[] = "aid_anim_pinata_actor_helper_%s_flyoutof";
constexpr char kFlyIntoHelper[] = "aid_anim_pinata_actor_helper_%s_flyinto";
constexpr int32_t kTagClassAnimal = 0;
constexpr int32_t kTagClassHelper = 2;
constexpr uint32_t kJuiceFlies = 2;            // pinatajuiceRuntime_s.hasFlagsTo: the pinata flies in and out
constexpr float kDefaultFlySpeed = 0.05f;      // 0x820CC434
constexpr int32_t kRunSpeedType = 3;           // statsActorMovementGetRuntimeSpeed's type and kind for the run
constexpr uint32_t kRunSpeedKind = 3;

// The entries each of a helper's speech bank priority lists has room for.
constexpr uint32_t kSpeechEntries = 10;

// The bytes of the aid texts the constructor and the fly timings build.
constexpr uint32_t kAidTextSize = 128;
constexpr uint32_t kStatsNameSize = 288;

// What pinataactorInst_Serialise names and the structure type ids of its members.
constexpr const char* kBonusNames[kBonusCount] = {
    "fightValue",        // 0x8213B08C
    "baseValue",         // 0x8213B098
    "trainingLevel",     // 0x8213B0A4
    "happyMeter",        // 0x8213B0B4
    "aggressionValue",   // 0x8213B0C0
    "lifespan",          // 0x8212C600
    "immortality",       // 0x8213B0D0
    "mateRequirements",  // 0x8213B0DC
    "healthcare",        // 0x8213B0F0
};

constexpr uint32_t kTypeJuice = static_cast<uint32_t>(-28532);
constexpr uint32_t kTypeSpeechbank = static_cast<uint32_t>(-19437);
constexpr uint32_t kTypeBonuses = 19;
constexpr uint32_t kTypeLinkedListNode = 1003;
constexpr uint32_t kTypeTrigger = static_cast<uint32_t>(-26520);
constexpr uint32_t kTypeTriggerActivator = static_cast<uint32_t>(-26519);
constexpr uint32_t kTypeTalkToPlayerData = static_cast<uint32_t>(-19445);
constexpr uint32_t kTypeAccessoryWorkspace = static_cast<uint32_t>(-19467);
constexpr uint32_t kTypeAnim = 7001;

// Whether a pinata body's flag byte is set (its byte offset into the flags).
bool BodyFlagSet(actor::actorBodyInst_s* body, uint32_t flagByte) {
  return PinataBodyOf(body)->flags[flagByte] != 0;
}

// A speech bank with its three empty priority lists (dsList_s headers with room for 10 entries each after them).
pinataactorSpeechbankInst_s* NewSpeechbank(avatar::avatarInst_s* actor) {
  auto* bank = static_cast<pinataactorSpeechbankInst_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(pinataactorSpeechbankInst_s))));
  bank->randomGossipEnabled = 0;
  bank->actor = actor;
  for (uint32_t i = 0; i < kSpeechPriorities; ++i) {
    constexpr uint32_t kEntrySize = static_cast<uint32_t>(sizeof(speechbankEntry_s));
    auto* list = static_cast<ds::dsList_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(ds::dsList_s)) + kEntrySize * kSpeechEntries));
    uint8_t* entries = reinterpret_cast<uint8_t*>(list + 1);
    list->blockSize = static_cast<uint16_t>(kEntrySize);
    list->allocSize = static_cast<uint16_t>(kSpeechEntries);
    list->base = entries;
    list->top = entries;
    list->max = entries + kEntrySize * kSpeechEntries;
    list->listSize = 0;
    bank->list[i] = list;
  }
  return bank;
}

// The fly in and out timings of the stats' movement, filled the first time for a flying pinata: the fly out of and
// fly into animations' moves (scaled), the model's height clearance, and the run speed's share.
void FillFlyTimings(avatar::avatarInst_s* actor, const pinatajuice::pinatajuiceInst_s* juice, stats::statsCommon_s* stats, int32_t tag) {
  stats::statsActorMovement_s* movement = &stats::StatsAs<stats::statsActorCommon_s>(stats)->movement;
  stats::statsActorMovementOpen(movement, stats);
  if ((juice->runtime.hasFlagsTo & kJuiceFlies) == 0 || movement->runTime.fly.isSet != 0) {
    return;
  }
  ml::mlVec4 move{};
  // Retail quirk: for a tag of another class the two aids are whatever the frame held; natively they are empty, so
  // they are not used (as a frame not holding an "aid_" text is not).
  char flyOutOf[kAidTextSize] = {};
  char flyInto[kAidTextSize] = {};
  const int32_t kind = support::supportPinataTagClassify(tag);
  if (kind == kTagClassAnimal) {
    stats::statsCommonGetAid(stats, flyOutOf, kFlyOutOfAnimal);
    stats::statsCommonGetAid(stats, flyInto, kFlyIntoAnimal);
  } else if (kind == kTagClassHelper) {
    stats::statsCommonGetAid(stats, flyOutOf, kFlyOutOfHelper);
    stats::statsCommonGetAid(stats, flyInto, kFlyIntoHelper);
  }
  float outHeight = 0.0f;
  float outSpeed = kDefaultFlySpeed;
  if (actor::IsAid(flyOutOf) && support::supportAnimGetTotalMoveData(&move, flyOutOf) != 0) {
    const float scale = stats::statsCommonGetMoveScale(stats);
    move.z *= scale;
    move.x *= scale;
    outSpeed = move.z;
    const float scaledY = scale * move.y;
    outHeight = -scaledY;
  }
  float clearance = 0.0f;
  const db::dbModel_s* model = avatar::avatarInstGetDbModel(actor);
  if (model != nullptr) {
    const db::dbExtent_s* bounds = db::dbModelGetExtent(model);
    if (bounds != nullptr) {
      clearance = std::fabs((bounds->boundingSphereRadius * avatar::avatarInstGetModelScale(actor)) * avatar::avatarInstGetScale(actor)->z);
    }
  }
  clearance += 1.0f;
  outHeight = std::max(outHeight, clearance);
  float inSpeed = kDefaultFlySpeed;
  if (actor::IsAid(flyInto) && support::supportAnimGetTotalMoveData(&move, flyInto) != 0) {
    inSpeed = stats::statsCommonGetMoveScale(stats) * move.z;
  }
  // The guest passes nothing in the unused argument (whatever r5 holds).
  const float runSpeed = stats::statsActorMovementGetRuntimeSpeed(movement, kRunSpeedType, 0, kRunSpeedKind, 0.0f);
  const float runShare = runSpeed / stats::statsCommonGetRunSpeedScale(stats);
  movement->runTime.fly.takeOffDistance = inSpeed;
  movement->runTime.fly.landingHeight = outHeight;
  movement->runTime.fly.isSet = 1;
  movement->runTime.fly.landingDistance = outSpeed;
  movement->runTime.fly.turningCircleRadius = runShare;
}

// A structure the actor points to, serialised through the pointer; when it is not there a read stream clears the
// pointer. The end's result is not checked.
template <typename T>
void SerialisePointedTo(serialise::serialiseStream_s* stream, Ptr<T>* field, const char* name, uint32_t type, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, field->get(), name, type, 1) != 0) {
    serialise(stream, field->get());
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  if (stream->streamType == serialise::kStreamRead) {
    *field = nullptr;
  }
}

}  // namespace

// _pinataactorInstDestruct(actor): the accessories taken off, the animation table let go, the speech bank cleared and
// freed, the triggers freed, and the actor's lists and bundles let go.
void _pinataactorInstDestruct(avatar::avatarInst_s* actor) {
  pinataactorInst_s* self = PinataActorOf(actor);
  pinataactorAccessoryRemoveAll(actor, 0, 1);
  modding::variants::VariantTakeOff(actor);
  support::supportPinataAnimTableDiscardReference(avatar::avatarInstGetTag(actor));
  pinataactorSpeechbankInst_s* speechbank = self->speechbank;
  if (speechbank != nullptr) {
    speechbank->actor = nullptr;
    for (uint32_t priority = 0; priority < kSpeechPriorities; ++priority) {
      pinataactorSpeechbankInstClearPriority(speechbank, priority);
    }
    for (uint32_t i = 0; i < kSpeechPriorities; ++i) {
      gl::glMemFree(speechbank->list[i]);
    }
    gl::glMemFree(speechbank);
  }
  if (self->trigger != nullptr) {
    scene::scenePinataTriggerFree(self->trigger);
    self->trigger = nullptr;
  }
  if (self->triggerActivator != nullptr) {
    scene::scenePinataTriggerUnregisterAvatar(self->triggerActivator);
    self->triggerActivator = nullptr;
  }
  ds::dsList2Destruct(&self->ignoreList);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&self->loadUnit.unit);
  live::liveSupportStringVerifyReleaseData(&self->stringVerify);
  ds::dsList2Destruct(&self->stringVerify.strings);
}
DETIP_NATIVE(sub_82508178, _pinataactorInstDestruct);

// _pinataactorInstDraw(actor, drawParams): nothing while a cutscene hides the pinata (0); else its light scalar and
// colour displacements set (sick for a resident whose body flags it sick or hungry, cleared otherwise), its variant's
// colour, the hurt colour when it was hit, then the actor drawn and its accessories after it. Returns what the actor
// draw returns.
int32_t _pinataactorInstDraw(avatar::avatarInst_s* actor, const scene::sceneObjDrawParams_s* drawParams) {
  pinataactorInst_s* self = PinataActorOf(actor);
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  const float lightScalar = self->resColBlendTimer;
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  const int32_t variant = entity::entityBodyGetVariant(EntityBodyOf(body));
  if (app::appGetAllocatedCutscenes() != 0 && support::supportPinataCutsceneAvatarShouldBeHidden(juice->avatar) != 0) {
    return 0;
  }
  model::modelInst_s* model = avatar::avatarInstGetModel(actor);
  if (model != nullptr) {
    *gl::glModelGetLightScalar(model) = lightScalar;
  }
  if ((BodyFlagSet(body, kBodyFlagSick) || BodyFlagSet(body, kBodyFlagHungry)) && BodyFlagSet(body, kBodyFlagWantResident)) {
    avatar::avatarModelClearColourDisplacement(actor);
    if (avatar::avatarInstGetModel(actor) != nullptr) {
      gl::glModelSetColourDisplacementBlendByName(avatar::avatarInstGetModel(actor), kBlendSick, self->sickColBlendTimer);
    }
  } else {
    if (avatar::avatarInstGetModel(actor) != nullptr) {
      gl::glModelSetColourDisplacementBlendByName(avatar::avatarInstGetModel(actor), kBlendPink, 0.0f);
    }
    if (avatar::avatarInstGetModel(actor) != nullptr) {
      gl::glModelSetColourDisplacementBlendByName(avatar::avatarInstGetModel(actor), kBlendSick, 0.0f);
    }
  }
  avatar::avatarModelSetColourDisplacementForVariant(actor, variant, self->variantColBlendTimer);
  const float hurt = self->angryAmount;
  if (hurt > 0.0f) {
    const uint32_t colour = ml::mlColourBlendPacked(kDamageColour, kDamageColourBase, hurt);
    pinatajuice::pinatajuiceInst_s* juiceNow = avatar::avatarInstGetJuice(actor);
    if (juiceNow != nullptr) {
      juiceNow->colour.rgb = colour;
    }
  }
  const uint32_t frameCount = avatar::avatarInstGetDrawFrame(actor);
  const uint32_t sceneFrame = scene::sceneObjDrawParamsGetFrame(drawParams);
  const int32_t drawn = actor::_actorDrawInst(actor, drawParams);
  if (drawn != 0) {
    pinataactorAccessoryDraw(&self->accessoryWorkspace, drawParams, sceneFrame != frameCount ? 1u : 0u, 0u);
  }
  return drawn;
}
DETIP_NATIVE(sub_82508258, _pinataactorInstDraw);

// pinataactorGetRequirements(actor, setId): the actor's requirements of a set; the garden set of a pinata that is not
// mature and whose requirements are not of tag 32 or 29 is the garden's default.
const requirements::reqAnimal_Structure_s* pinataactorGetRequirements(avatar::avatarInst_s* actor, uint32_t setId) {
  const pinatajuice::pinatajuiceInst_s& juice = PinataActorOf(actor)->juice;
  const requirements::requirementsManagerUnit_s* requirements = juice.requirementsUnit;
  if (avatar::avatarInstGetIsMature(juice.avatar) == 0 && setId == kRequirementSetGarden) {
    if (requirements == nullptr || (requirements->tag != kRequirementTagOwnA && requirements->tag != kRequirementTagOwnB)) {
      return requirements::requirementsGetWorkspace()->defaultRequirement;
    }
  }
  return requirements::requirementsManagerLookUp(requirements, setId);
}
DETIP_NATIVE(sub_825083F0, pinataactorGetRequirements);

// pinataactorSetXZ(avatar, xyz, pyr): the actor placed and turned (either may be null; a turn clears the body's wanted
// rotation), then its matrix built. The juice calls it to move its actor.
void pinataactorSetXZ(avatar::avatarInst_s* avatar, const ml::mlVec* xyz, const ml::mlRot_s* pyr) {
  if (xyz != nullptr) {
    actor::actorPosSet(avatar, xyz);
  }
  if (pyr != nullptr) {
    avatar::avatarRotSetPYR(avatar, pyr);
    actor::actorBodyInst_s* body = actor::ActorOf(avatar)->body;
    if (body != nullptr) {
      actor::actorBodyRotationClearWantedRotation(body);
    }
  }
  avatar::avatarMtxBuild(avatar);
}
DETIP_NATIVE(sub_82508440, pinataactorSetXZ);

// _pinataactorSetRandy(actor, canMate): the randy feeling set when the pinata may mate and is not already (only in the
// active scene, or with no scene), cleared when it may not and is.
void _pinataactorSetRandy(avatar::avatarInst_s* actor, uint32_t canMate) {
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  const app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  const bool flag = BodyFlagSet(body, kBodyFlagFeelingRandy);
  entity::entityBodyPinataAnimalInst_s* animal = entity::EntityAnimalBodyOf(body);
  if (canMate == 0) {
    if (flag) {
      entity::entityBodyPinataAnimalFeelingsClear(animal, entity::entityBodyGetFeelings(animal), kFeelingRandy, 0);
    }
    return;
  }
  if (flag) {
    return;
  }
  if (scene != nullptr && scene != ActiveScene()) {
    return;
  }
  entity::entityBodyPinataAnimalFeelingsSet(animal, entity::entityBodyGetFeelings(animal), kFeelingRandy, 0.0f, nullptr);
}
DETIP_NATIVE(sub_825084B0, _pinataactorSetRandy);

// _pinataactorSetFeeling14(actor, on) (name proposed; like _pinataactorSetRandy for feeling 14, which an actor of type
// 2 never gets): the feeling set when on and not already, cleared when off and set.
void _pinataactorSetFeeling14(avatar::avatarInst_s* actor, uint32_t on) {
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  const bool flag = BodyFlagSet(body, kBodyFlagFeeling14);
  entity::entityBodyPinataAnimalInst_s* animal = entity::EntityAnimalBodyOf(body);
  if (on == 0) {
    if (flag) {
      entity::entityBodyPinataAnimalFeelingsClear(animal, entity::entityBodyGetFeelings(animal), kFeeling14, 0);
    }
    return;
  }
  if (flag || avatar::avatarInstGetType(actor) == kTypeNoFeeling14) {
    return;
  }
  entity::entityBodyPinataAnimalFeelingsSet(animal, entity::entityBodyGetFeelings(animal), kFeeling14, 0.0f, nullptr);
}
DETIP_NATIVE(sub_82508558, _pinataactorSetFeeling14);

// pinataactorInstSetAnimTable(actor): the animation table of the actor's tag taken (when there is one) as its body
// actor's table, the old one closed when the actor owned it.
void pinataactorInstSetAnimTable(avatar::avatarInst_s* actor) {
  anim::animTable_s* table = support::supportPinataAnimTableGetReference(PinataActorOf(actor)->juice.tag);
  if (table == nullptr) {
    return;
  }
  avatar::avatarInst_s* owner = actor::ActorOf(actor)->body->actor;
  anim::animTable_s* old = avatar::avatarInstGetAnimTable(owner);
  if (old != nullptr) {
    if (*avatar::avatarInstGetAnimTableIsAsset(owner) != 0) {
      asset::assetManCloseData(old);
    }
    avatar::avatarInstSetAnimTable(owner, nullptr);
  }
  avatar::avatarInstSetAnimTable(owner, table);
  *avatar::avatarInstGetAnimTableIsAsset(owner) = 0;
}
DETIP_NATIVE(sub_825085C8, pinataactorInstSetAnimTable);

// meGetAvatarMeterValue(avatar): the happy meter of the actor's body. The juice asks it for its meter.
uint32_t meGetAvatarMeterValue(avatar::avatarInst_s* avatar) {
  return entity::entityBodyPinataHappyMeterGetValue(EntityBodyOf(actor::ActorOf(avatar)->body));
}
DETIP_NATIVE(sub_82508630, meGetAvatarMeterValue);

// pinataactorInst_Serialise(stream, actor): the actor's saved state: its juice, speech bank, accessory bonuses, the
// two requirement sentinels, mating and evolving, the colour blend timers and light scalars, the triggers, the talk
// data, the accessory workspace and the animation. Returns 1.
int32_t pinataactorInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* actor) {
  pinataactorInst_s* self = PinataActorOf(actor);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, PinataActorInstanceSize());
  serialise::RWStructure(stream, &self->juice, "juice", kTypeJuice, 1, pinatajuice::pinatajuiceInst_Serialise);
  SerialisePointedTo(stream, &self->speechbank, "speechbank", kTypeSpeechbank, pinataactorSpeechbankInst_Serialise);

  // The bonuses as one structure of nine ints, not registered as a pointer; its end's result is not checked.
  int32_t* bonuses = self->accessoryBonuses;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, bonuses, "accessoryBonuses", kTypeBonuses, 0) != 0) {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(self->accessoryBonuses)));
    for (uint32_t bonus = 0; bonus < kBonusCount; ++bonus) {
      serialise::RWInt(stream, &bonuses[bonus], kBonusNames[bonus]);
    }
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else {
    serialise::serialiseStreamRW_Failed(stream, bonuses, static_cast<uint32_t>(sizeof(self->accessoryBonuses)));
  }

  serialise::RWStructure(stream, &self->mateReqsMetSentinel, "mateReqsMetSentinel", kTypeLinkedListNode, 1, ds::dsLinkedListNode_Serialise);
  serialise::RWStructure(stream, &self->resideReqsSentinel, "resideReqsSentinel", kTypeLinkedListNode, 1, ds::dsLinkedListNode_Serialise);
  serialise::RWBool(stream, &self->canMate, "canMate");
  // Retail quirk: the result of canEvolveType is not kept as the stream's success.
  serialise::RWIntLeaveSuccess(stream, &self->canEvolveType, "canEvolveType");
  serialise::RWBool(stream, &self->isOccupyingVirtualSpace, "isOccupyingVirtualSpace");
  serialise::RWFloat(stream, &self->resColBlendTimer, "resColBlendTimer");
  serialise::RWFloat(stream, &self->sickColBlendTimer, "sickColBlendTimer");
  serialise::RWFloat(stream, &self->variantColBlendTimer, "variantColBlendTimer");
  serialise::RWFloat(stream, &self->desiredLightScalar, "desiredLightScalar");
  serialise::RWFloat(stream, &self->lightScalar, "lightScalar");
  serialise::RWBool(stream, &self->usingLightScalar, "usingLightScalar");
  serialise::RWFloat(stream, &self->angryAmount, "angryAmount");
  serialise::RWBool(stream, &self->shouldGeneratorSaveDetails, "shouldGeneratorSaveDetails");
  SerialisePointedTo(stream, &self->trigger, "trigger", kTypeTrigger, scene::scenePinataTrigger_Serialise);
  SerialisePointedTo(stream, &self->triggerActivator, "triggerActivator", kTypeTriggerActivator, scene::scenePinataTriggerAvatar_Serialise);
  serialise::RWStructure(stream, &self->talkToPlayerData, "talkToPlayerData", kTypeTalkToPlayerData, 1, support::supportPinataTalkToPlayerData_Serialise);
  serialise::RWStructure(stream, &self->accessoryWorkspace, "accessoryWorkspace", kTypeAccessoryWorkspace, 1, support::supportPinataActorAccessoryWorkspace_Serialise);
  serialise::RWStructure(stream, avatar::avatarInstGetAnim(actor), "_anim", kTypeAnim, 1, avatar::avatarAnim_Serialise);
  return 1;
}
DETIP_NATIVE(sub_82508638, pinataactorInst_Serialise);

// _pinataactorInstConstruct(actor, params, fromLoad): the pinata actor set up after its creation (or a load): the
// juice's callbacks, the animation table and the A* occupancy, the body's water distances from the stats' scale, the
// strategy, the callouts, the deflection mask, the requirement sentinels and the accessory workspace, the defaults of
// its colour timers and light scalars, its label, a helper's speech bank and the juice's display, its triggers, its
// fly timings, the talk data, the ignore list, its stats bundle loading and the string verify. Returns 1.
uint32_t _pinataactorInstConstruct(avatar::avatarInst_s* actor, const obj::objParams_s* params, int32_t fromLoad) {
  pinataactorInst_s* self = PinataActorOf(actor);
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  const int32_t tag = avatar::avatarInstGetTag(actor);
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetOnSetXZ(juice, pinataactorSetXZ);
    pinatajuice::pinatajuiceInstSetOnInsertFirst(juice, pinataavatar::pinataavatarAdjustOccupancyFromParams);
    juice->onInsert = pinataavatar::pinataavatarAdjustOccupancyFromParams;
  }
  stats::statsCommon_s* stats = OwnJuiceStats(actor);
  if (fromLoad == 0) {
    pinataactorInstSetAnimTable(actor);
    pinataobj::pinataobjAffectAStar(actor, 1);
  }
  if (stats != nullptr) {
    body->_hit.water.hitDist = stats::statsCommonGetActorScale(stats);
    body->_hit.water.testDist = 0.0f;
  }
  const pinataactorParams_s* pinataParams = PinataActorParamsOf(params);
  if (fromLoad == 0 && actor::IsAid(pinataParams->strategyAid)) {
    actor::actorInstSetStrategyName(actor, pinataParams->strategyAid);
  }
  const uint32_t type = avatar::avatarInstGetType(actor);
  if (type != kTypeRemote && support::supportPinataTagClassObjType(type) == kObjTypeActor) {
    support::supportPinataCallout_meRegisterActorCalloutAsset(actor);
  } else {
    support::supportPinataCallout_meRegisterAvatarCalloutAsset(actor);
  }
  if (fromLoad == 0) {
    support::supportPinataAvatarDeflectRepairDeflectionMaskUsingSolidVols(actor);
  }

  self->mateReqsMetSentinel.prevPtr = nullptr;
  self->mateReqsMetSentinel.nextPtr = nullptr;
  self->resideReqsSentinel.prevPtr = nullptr;
  self->resideReqsSentinel.nextPtr = nullptr;
  const int32_t workspaceTag = avatar::avatarInstGetTag(actor);
  self->canMate = 0;
  self->accessoryWorkspace.tag = workspaceTag;
  self->accessoryWorkspace.actor = actor;
  self->resColBlendTimer = 1.0f;
  model::modelInst_s* model = avatar::avatarInstGetModel(actor);
  self->variantColBlendTimer = 0.0f;
  self->stateTransitionGoalPending = 0;
  self->stateTransitionGoal = 0;
  if (model != nullptr) {
    db::dbTexture_s* texture = support::supportPinataLabelGetCurrentTexture(actor);
    if (texture != nullptr) {
      pinatajuice::pinatajuiceInst_s* labelJuice = avatar::avatarInstGetJuice(actor);
      support::supportPinataLabelClearTextureOverrides(labelJuice);
      labelJuice->labelTexOverride = support::supportPinataLabelCreateTextureOverride(actor, texture);
    }
  }
  const uint32_t typeNow = avatar::avatarInstGetType(actor);
  self->desiredLightScalar = 1.0f;
  self->lightScalar = 1.0f;
  self->shouldGeneratorSaveDetails = 1;
  self->speechbank = typeNow != kTypeHelper ? nullptr : NewSpeechbank(actor);

  // Retail quirk: the juice's callback and display below are written without the null test above.
  pinatajuice::pinatajuiceInstSetGetMeterValue(juice, meGetAvatarMeterValue);
  if (avatar::avatarInstGetType(actor) != kTypeHelper) {
    juice->display.showMeter = 0;
    juice->display.shown = 0;
  } else {
    const uint32_t hired = support::supportPinataTagIsHiredHelp(avatar::avatarInstGetTag(actor));
    juice->display.showMeter = hired;
    juice->display.shown = 1;
    support::supportPinataMsg_Send_AbilityModify(actor, kAbilityHiredHelp, hired);
  }
  juice->display.unknown_08 = 1;
  juice->display.meterMax = kMeterMax;
  juice->display.meterMin = kMeterMin;
  app::appScene_s* scene = params->scene;
  if (stats != nullptr && stats::statsCommonGetTrigger(stats) != 0) {
    self->trigger = scene::scenePinataTriggerInit(SceneTriggers(scene), actor, stats::statsCommonGetTriggerRadius(stats));
  } else {
    self->trigger = nullptr;
  }
  if (stats != nullptr && stats::statsCommonGetTriggerAvatar(stats) != 0) {
    self->triggerActivator = scene::scenePinataTriggerRegisterAvatar(SceneTriggers(scene), actor, stats::statsCommonGetTriggerAvatarRadius(stats));
  } else {
    self->triggerActivator = nullptr;
  }
  if (stats != nullptr) {
    FillFlyTimings(actor, juice, stats, tag);
  }

  // The talk data cleared, with this box's session key.
  std::memset(&self->talkToPlayerData, 0, sizeof(self->talkToPlayerData));
  self->talkToPlayerData.state = 0;
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  uint32_t key = 0xFFFFFFFFu;
  if (live::liveUserGroupIsUserSet(user) != 0) {
    key = live::liveUserGroupGetSessionKey(user, 0);
  }
  self->talkToPlayerData.sessionKey = static_cast<uint8_t>(key);

  ds::dsList2ConstructX(&self->ignoreList, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  self->rampageHits = 0;
  self->tickSlot = 0;
  self->mateTick = 0;
  char statsName[kStatsNameSize];
  uint8_t statsAid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(avatar::avatarInstGetTag(actor), statsName);
  asset::statsCommonGetStatsAidFromTag(statsName, statsAid);
  asset::assetDbPackageManagerInitLoadUnit(&self->loadUnit.unit);
  asset::assetDbPackageManagerLoadBundlesX(statsAid, &self->loadUnit.unit, 1, 0);
  live::liveSupportStringVerify_s& verify = self->stringVerify;
  verify.reply = nullptr;
  verify.lastError = 0;
  verify.flags = 0;
  ds::dsList2ConstructX(&verify.strings, static_cast<int32_t>(sizeof(live::liveSupportString_s)), 1, 0);
  gl::glMemClear1(&verify.overlapped, 0, static_cast<uint32_t>(sizeof(verify.overlapped)));
  return 1;
}
DETIP_NATIVE(sub_82507BD0, _pinataactorInstConstruct);

}  // namespace detip::native::pinataactor
