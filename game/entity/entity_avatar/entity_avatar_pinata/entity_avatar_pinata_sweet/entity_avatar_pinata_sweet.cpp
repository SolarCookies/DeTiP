// entity_avatar_pinata_sweet, native: the sweets pinatas eat: the sweet's class, its sweet part, what eating it does to
// the pinata and its save. (The toy's functions stage 1 keeps in the same file are in
// entity_avatar_pinata_sweet_toy.cpp.)

#include <cstdint>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_pending.h"
#include "game/entity/entity_body_types.h"
#include "game/modding/variants/variant_meals.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/db/db_types.h"
#include "game/scene/scene_obj.h"
#include "game/serialise/serialise.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/tags/sweet_tags.h"
#include "game/tags/tags.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using avatar::avatarInst_s;

namespace {

constexpr int32_t kDefIdSweet = 33;  // objDefId_e of the class
constexpr uint32_t kSweetEatenAddress = 0x8236F1A8;  // entityAvatarPinataSweetEaten, a save's function address

constexpr float kNegate = -1.0f;            // 0x820F5ABC
constexpr float kSecondsPerMinute = 60.0f;  // 0x821611C0

constexpr int32_t kNoReaction = 68;
constexpr uint32_t kMsgReact = 517;          // +4 the reaction, +8 its priority
constexpr uint32_t kReactPriority = 32000;
constexpr uint32_t kMsgEatenEffect = 544;
constexpr uint32_t kHealthKindA = 11;
constexpr uint32_t kHealthKindB = 2;
constexpr uint32_t kScaredBySweet = 1;
constexpr uint32_t kStrategyYoung = 1114;
constexpr uint32_t kValueBonusSweet = 3;

// The actor body flags eaten sweets set (actorBody flags 0 and 1: the bytes the flag table, 0x82BF7DE8, puts at 38 and
// 39 of the pinata body's flags).
constexpr uint32_t kBodyFlag0 = 38;
constexpr uint32_t kBodyFlag1 = 39;

constexpr uint32_t kNodeSweet = 0xFFFFB401u;  // supportPinataAvatarSweet_s

// Message 517, a reaction played.
struct ReactMsg {
  obj::objMsg_s head;
  int32_t reaction;
  uint32_t priority;
};

// A function answering 1, which the guest puts in the juice's can be eaten slot (0x8237ACF8; IDA calls it
// rex_dbLoctextInitLoctextAsset). Native only: the slot's own stand in.
uint32_t ReturnOne([[maybe_unused]] avatarInst_s* avatar) {
  return 1;
}

// The actor part of a pinata, and its body as a pinata body.
actor::actorInst_s* ActorOf(avatarInst_s* avatar) {
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(avatar) + PartOffset<actor::actorInst_s>(avatar_support::AvatarSizes().instance));
}

entityBodyPinataInst_s* PinataBody(avatarInst_s* avatar) {
  return EntityPinataBodyOf(ActorOf(avatar)->body);
}

// Whether an effect applies: an amount above 0, for a pest or another pinata as its flags say.
bool Applies(const entityAvatarPinataSweetEatenEffect_s& effect, bool pest) {
  if (!(static_cast<float>(effect.effectValue) > 0.0f)) {
    return false;
  }
  return (effect.effectNonPests != 0 && !pest) || (effect.effectPests != 0 && pest);
}

// The effects that only apply to pinatas other than pests.
bool AppliesToOthers(const entityAvatarPinataSweetEatenEffect_s& effect, bool pest) {
  return static_cast<float>(effect.effectValue) > 0.0f && effect.effectNonPests != 0 && !pest;
}

void Tick(avatarInst_s* sweet) {
  entityAvatarPinataSweet_meInstTick(sweet);
}

}  // namespace

// entityAvatarPinataSweet_meGetSize(sizeInfo): a sweet's instance and parameter sizes (4488 and 768 bytes on the guest).
void entityAvatarPinataSweet_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataSweetInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataSweetParams_s>();
}
DETIP_NATIVE(sub_8236EE28, entityAvatarPinataSweet_meGetSize);

// entityAvatarPinataSweetClassFuncGet(): the sweet's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataSweetClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataSweetInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataSweetClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_8236EE40, entityAvatarPinataSweetClassFuncGet);

// entityAvatarPinataSweetClassFuncInit(funcs): the pinata avatar's table with the sweet's slots over it: its size,
// constructor, destructor and messages, its tick and draw, and the live create (0), version 1 (4) and version 2 (5) net
// sync sets, some of them the life sweet's. It always fills the sweet's own table, whatever it is given.
void entityAvatarPinataSweetClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataSweetInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataSweet_meGetSize;
  objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataSweet_meInstConstruct>;
  objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataSweet_meInstDestruct>;
  objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataSweet_meInstMessage>;
  table->avatar.tickX = Tick;
  table->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataSweetNetSyncPackCreate, j_supportPinataAvatarSweetNetSyncUnpackCreate, _entityAvatarPinataSweetNetSyncGetCreateSize, _entityAvatarPinataSweetNetSyncGetCreateParamsSize, _entityAvatarPinataSweetNetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _entityAvatarPinataSweetDOV1NetSyncPackCreate, _entityAvatarPinataLifeSweetDOV1NetSyncUnpackCreate, _entityAvatarPinataSweetDOV1NetSyncGetCreateSize, _entityAvatarPinataLifeSweetDOV1NetSyncGetCreateParamsSize, _entityAvatarPinataSweetDOV1NetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], _entityAvatarPinataSweetDOV2NetSyncPackCreate, _entityAvatarPinataLifeSweetDOV2NetSyncUnpackCreate, _entityAvatarPinataSweetDOV2NetSyncGetCreateSize, _entityAvatarPinataLifeSweetDOV2NetSyncGetCreateParamsSize, _entityAvatarPinataSweetDOV2NetSyncCreateExecute);
}
DETIP_NATIVE(sub_8236EEA0, entityAvatarPinataSweetClassFuncInit);

// entityAvatarPinataSweet_meInstConstruct(sweet, params, loading): the juice's callbacks, a negated juice value for the
// bad sweets when they are made (not loaded), and the sweet part set up from its stats' times. The
// original reads the stats from guest address 0 on when there are none. Returns 1.
uint32_t entityAvatarPinataSweet_meInstConstruct(avatarInst_s* sweet, const obj::objParams_s* params, int32_t loading) {
  const stats::statsAvatarSweet_s* stats = SweetStats(sweet);
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(sweet);
  if (juice != nullptr) {
    pinatajuice::pinatajuiceSetCanBeEaten(juice, ReturnOne);
    pinatajuice::pinatajuiceSetRePos(juice, support::supportPinataAvatarPosRePosOnDiggSurfByVolume);
  }
  if (loading == 0) {
    if (tags::IsBadSweet(avatar_support::PinataAvatarOf(sweet)->juice.tag)) {
      pinatajuice::pinatajuiceInst_s* owner = pinatajuice::JuiceOf(sweet);
      const float value = static_cast<float>(owner->basicValue);
      const int32_t negated = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(value * kNegate));
      pinatajuice::pinatajuiceSetBasicValue(owner, negated);
    }
  }
  const float time = stats->sweetStats.hiddenFromAiTime;
  const float extraTime = stats->sweetStats.badSmellRange;
  const uint32_t extra = static_cast<uint32_t>(stats->sweetStats.hasBadSmell);
  const float size = stats->sweetStats.damping;
  const float timeSeconds = time * kSecondsPerMinute;
  const float rotting = support::supportPinataAvatarSweetCommonStatsGetRottingTime(SweetCommonStats(stats));
  const float healthy = support::supportPinataAvatarSweetCommonStatsGetHealthyTime(SweetCommonStats(stats));
  entityAvatarPinataSweetInst_s* part = SweetOf(sweet);
  support::supportPinataAvatarSweetInit(sweet, &part->sweet, &SweetParamsOf(params)->init, healthy, rotting, size, timeSeconds, extra, extraTime, loading);
  part->sweet.eatenCallback = entityAvatarPinataSweetEaten;
  return 1;
}
DETIP_NATIVE(sub_8236EFC0, entityAvatarPinataSweet_meInstConstruct);

// entityAvatarPinataSweet_meInstDestruct(sweet): the sweet part destroyed (a tail call).
void entityAvatarPinataSweet_meInstDestruct(avatarInst_s* sweet) {
  support::supportPinataAvatarSweetDestruct(sweet, &SweetOf(sweet)->sweet);
}
DETIP_NATIVE(sub_8236F110, entityAvatarPinataSweet_meInstDestruct);

// entityAvatarPinataSweet_meInstTick(sweet): the sweet part ticked, then the pinata avatar.
void entityAvatarPinataSweet_meInstTick(avatarInst_s* sweet) {
  support::supportPinataAvatarSweetTick(sweet, &SweetOf(sweet)->sweet);
  pinataavatar::pinataavatarInstTick(sweet);
}
DETIP_NATIVE(sub_8236F118, entityAvatarPinataSweet_meInstTick);

// entityAvatarPinataSweet_meInstMessage(sweet, msg): the message to the sweet part, then (unless it took it, answering
// 0) to the pinata avatar. Returns the last handler's answer.
uint32_t entityAvatarPinataSweet_meInstMessage(avatarInst_s* sweet, obj::objMsg_s* msg) {
  const uint32_t result = support::supportPinataAvatarSweetMessage(sweet, &SweetOf(sweet)->sweet, msg);
  if (result == 0) {
    return result;
  }
  return pinataavatar::_pinataavatarMessageHandler(sweet, msg);
}
DETIP_NATIVE(sub_8236F150, entityAvatarPinataSweet_meInstMessage);

// entityAvatarPinataSweetEaten(sweet, eater): what the sweet's stats say it does to the pinata that ate it: a reaction
// first, then each effect that applies: health set to a quarter (twice, two kinds), dizzy, angry, scared of the sweet,
// cheered, whacked, made resident or not, a young pinata's strategy, exploded and removed from the scene, made young
// again (its age to a quarter and its juice scale to a half), two body flags set, a value bonus on its owner's box, and
// message 544. The original reads the stats from guest address 0 on when there are none.
// Native only: a sweet that makes a mod's variant of the pinata leaves its health alone.
void entityAvatarPinataSweetEaten(avatarInst_s* sweet, avatarInst_s* eater) {
  const stats::statsAvatarSweet_s* stats = SweetStats(sweet);
  const int32_t tag = eater->_pinata.tag;
  bool pest = false;
  if (support::supportPinataTagClassify(tag) == 0) {
    pest = tags::IsSour(tag);
  }
  const entityAvatarPinataSweetEatenEffect_s dizzy = stats->dizzy;
  const entityAvatarPinataSweetEatenEffect_s healthA = stats->sick;
  const entityAvatarPinataSweetEatenEffect_s healthB = stats->poison;
  const entityAvatarPinataSweetEatenEffect_s angry = stats->angry;
  const entityAvatarPinataSweetEatenEffect_s scared = stats->scared;
  const entityAvatarPinataSweetEatenEffect_s cheered = stats->cheered;
  const entityAvatarPinataSweetEatenEffect_s whacked = stats->whacked;
  const entityAvatarPinataSweetEatenEffect_s resident = stats->becomeResident;
  const entityAvatarPinataSweetEatenEffect_s notResident = stats->becomeNonResident;
  const entityAvatarPinataSweetEatenEffect_s youngStrategy = stats->growUp;
  const entityAvatarPinataSweetEatenEffect_s age = stats->becomeYoung;
  const entityAvatarPinataSweetEatenEffect_s explode = stats->explode;
  const entityAvatarPinataSweetEatenEffect_s bodyFlag0 = stats->sleep;
  const entityAvatarPinataSweetEatenEffect_s bodyFlag1 = stats->eat;
  const entityAvatarPinataSweetEatenEffect_s message = stats->makeExit;
  const int32_t reaction = stats->happyMeterEventId;
  const bool harmless = modding::variants::IsVariantItemOf(tag, sweet->_pinata.tag);
  const entityAvatarPinataSweetEatenEffect_s valueBonus = stats->priceIncrease;
  if (reaction != kNoReaction) {
    ReactMsg msg{};
    obj::objMsgInit(&msg.head, kMsgReact);
    msg.reaction = reaction;
    msg.priority = kReactPriority;
    avatar::SendMsg(eater, &msg.head);
  }
  if (Applies(healthA, pest) && !harmless) {
    support::supportPinataMsg_Send_SetHealth(eater, 0.25f, kHealthKindA, 0u);
  }
  if (Applies(dizzy, pest)) {
    support::supportPinataMsg_Send_SetDizzy(eater, static_cast<float>(dizzy.effectValue));
  }
  if (Applies(healthB, pest) && !harmless) {
    support::supportPinataMsg_Send_SetHealth(eater, 0.25f, kHealthKindB, 0u);
  }
  if (Applies(angry, pest)) {
    support::supportPinataMsg_Send_SetAngry(eater, static_cast<float>(angry.effectValue));
  }
  if (Applies(scared, pest)) {
    ml::mlVec pos;
    avatar::avatarPosGet(eater, &pos);
    support::supportPinataMsg_Send_SetScared(eater, &pos, sweet, kScaredBySweet, static_cast<float>(scared.effectValue));
  }
  if (Applies(cheered, pest)) {
    support::supportPinataMsg_Send_SetCheered(eater, static_cast<float>(cheered.effectValue), nullptr);
  }
  if (Applies(whacked, pest)) {
    support::supportPinataMsg_Send_SetWhacked(eater, static_cast<float>(whacked.effectValue));
  }
  if (Applies(resident, pest)) {
    support::supportPinataMsg_Send_SetResident(eater, 1u, 1u);
  }
  if (Applies(notResident, pest)) {
    support::supportPinataMsg_Send_SetResident(eater, 0u, 1u);
  }
  if (AppliesToOthers(youngStrategy, pest)) {
    const float years = support::supportPinataMsg_Send_GetAge(eater);
    if (years < 0.5f) {
      actor::actorStrategyInstSetStrategyId(ActorOf(eater)->strategy, kStrategyYoung);
    }
  }
  if (Applies(explode, pest)) {
    const db::dbModel_s* model = eater->_model.model;
    if (model != nullptr) {
      const scenegraph::dbScenegraph_s* graph = model->runtime->scenegraph;
      if (graph != nullptr && graph->numExtendedJoints != 0) {
        support::supportAvatarFxExplode(eater);
      }
    }
    scene::sceneAvatarRemoveInstX(eater);
  }
  if (AppliesToOthers(age, pest)) {
    const float years = support::supportPinataMsg_Send_GetAge(eater);
    if (!(years < 0.5f)) {
      support::supportPinataMsg_Send_SetAge(eater, 0.25f);
      pinatajuice::pinatajuiceSetGameScale(pinatajuice::JuiceOf(eater), 0.5f);
    }
  }
  if (Applies(bodyFlag1, pest)) {
    PinataBody(eater)->pinataBody.flags[kBodyFlag1] = 1;
  }
  if (Applies(bodyFlag0, pest)) {
    PinataBody(eater)->pinataBody.flags[kBodyFlag0] = 1;
  }
  if (Applies(valueBonus, pest) && avatar::IsLocal(eater)) {
    pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(eater);
    const float value = static_cast<float>(pinatajuice::pinatajuiceGetCurrentValue(juice)) + static_cast<float>(valueBonus.effectValue);
    pinatajuice::pinatajuiceSetValueBonus(juice, kValueBonusSweet, ml::fpu::ConvertToInt32TowardZero(value));
  }
  if (Applies(message, pest)) {
    obj::objMsg_s msg{};
    obj::objMsgInit(&msg, kMsgEatenEffect);
    avatar::SendMsg(eater, &msg);
  }
}
DETIP_NATIVE(sub_8236F1A8, entityAvatarPinataSweetEaten);

// entityAvatarPinataSweetInst_Serialise(stream, sweet): sweetData.
int32_t entityAvatarPinataSweetInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* sweet) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataSweetInst_s>());
  serialise::RWStructure(stream, &SweetOf(sweet)->sweet, "sweetData", kNodeSweet, 1u, support::supportPinataAvatarSweet_Serialise);
  return 1;
}
DETIP_NATIVE(sub_8236F938, entityAvatarPinataSweetInst_Serialise);

// The sweet's class getter put on the native object factory (native only: the guest's class table has it from the
// start) and its eaten callback on the save's function addresses. Runs once before the first sweet is made.
void entityAvatarPinataSweetInstall() {
  obj::objDefSetClassFuncGet(kDefIdSweet, entityAvatarPinataSweetClassFuncGet);
  serialise::serialiseFunctionAddressInstall(kSweetEatenAddress, reinterpret_cast<serialise::serialiseAnyFunction>(&entityAvatarPinataSweetEaten));
}

support::supportPinataAvatarSweet_s* entityAvatarPinataSweetGetSweetData(avatar::avatarInst_s* sweet) {
  return &SweetOf(sweet)->sweet;
}

}  // namespace detip::native::entity
