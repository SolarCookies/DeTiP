// support_pinata_animal, native: queries and changes on pinata animals: their variant, the homes that suit them, traps,
// what they may eat, fights, frowning, producing, copying one animal's looks onto another and playing together.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/avatar/avatar.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_factory.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/variants/variant_standins.h"
#include "game/modding/variants/variant_traits.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

constexpr float kSecondsPerHour = 3600.0f;  // 0x8216144C

// The searches for homes: the class searched for, and the search flags of a home search (0x820DA08C, all zero).
constexpr int32_t kClassHome = 18;
constexpr scene::scenePinataSearchFlags_s kNoSearch = {0, 0, 0};

// The list of homes a home search fills: room for 2048 found, a block of 4 bytes.
constexpr uint32_t kHomeListAttributes = 2048;

// The requirements an animal's requirement set holds by index: what it eats (2, +8) and its home (4, +16).
constexpr uint32_t kRequirementFood = 2;
constexpr uint32_t kRequirementHome = 4;

// The kinds of requirement set an animal that does not choose its own requirements may still use.
constexpr int32_t kSetDragon = 32;
constexpr int32_t kSetAngry = 29;

// The blend shapes and model switch names the animal code sets.
constexpr const char* kAngryLids = "MORPH_TARGET_ANGRY_LIDS";  // 0x82123D90
constexpr const char* kSurprised = "MORPH_TARGET_SUPRISED";    // 0x82123E08
constexpr const char* kMisc1 = "MORPH_TARGET_MISC1";           // 0x82123CCC
constexpr const char* kNoProduce = "noprod";                   // 0x8213D6BC
constexpr const char* kDefaultName = "default";                // 0x82115BCC

constexpr int32_t kTagDragon = 32;
constexpr int32_t kTagAngry = 29;
constexpr int32_t kTagNoBlend = 69;
constexpr uint32_t kStrategyFight = 1141;
constexpr uint32_t kFactoryUnitFight = 1;

// The animation postfix a body carries while it is not ready to produce (actorBodyAnim_s.animPostfix, 16 bytes).
constexpr uint32_t kPostfixSize = 16;

// The pinata body flag that lets an animal fight now (+1139).
constexpr uint32_t kFlagCanFight = 1139 - 1040;

// The strategies a play partner may be in: the find play mate strategy, or one of the play strategies.
constexpr int32_t kStrategyFindPlayMate = 1097;
constexpr int32_t kStrategyPlayFirst = 1174;
constexpr int32_t kStrategyPlayLast = 1178;

// The message that sets an action (296) and the action the wild abilities set: data 18 in action 3, and ability 18.
constexpr uint32_t kObjMsgActionSet = 296;
constexpr uint32_t kWildActionGroup = 3;
constexpr uint32_t kWildActionData = 18;
constexpr uint32_t kWildAbility = 18;

// Message 296: the action group, its slot and the action block it fills.
struct ActionSetMsg {
  obj::objMsg_s msg;
  uint32_t group;
  uint32_t slot;
  Ptr<uint32_t> action;
  uint32_t unknown_10;
};

// A strategy's id set, through actorStrategyInstSetStrategyId when the actor is in a scene, directly otherwise.
void SetStrategyId(actor::actorStrategyInst_s* strategy, uint32_t id) {
  if (strategy->actor->scene != nullptr) {
    actor::actorStrategyInstSetStrategyId(strategy, id);
  } else {
    strategy->initialStrategyId = id;
  }
}

// The animal's requirement of the given index: the default one for animals that do not choose their own requirements
// (the juice's avatar is not mature), unless its set is a dragon's or an angry animal's; else the set's (null without a
// set).
const requirements::reqAnimal_Structure_s* Requirement(avatar::avatarInst_s* actor, uint32_t index) {
  pinatajuice::pinatajuiceInst_s* juice = ActorJuice(actor);
  const requirements::requirementsManagerUnit_s* set = juice->requirementsUnit;
  if (juice->avatar->_pinata.isMature == 0) {
    if (set == nullptr) {
      return requirements::requirementsGetWorkspace()->defaultRequirement;
    }
    if (set->tag != kSetDragon && set->tag != kSetAngry) {
      return requirements::requirementsGetWorkspace()->defaultRequirement;
    }
  }
  return set != nullptr ? set->requirements[index].get() : nullptr;
}

// The variant colours a resting animal's stats name, as the variant types 2, 3 and 4.
constexpr uint32_t kVariantTypes[] = {2, 3, 4};

}  // namespace

// supportPinataAnimalGetVariantType(actor): which of the three variants (2, 3 or 4) a resting animal's body colour is,
// by its juice's stats; 1 for none (also when the animal is not resting or has no variant colour). Retail quirk: a
// juice without stats reads its variant colours from address 0.
uint32_t supportPinataAnimalGetVariantType(avatar::avatarInst_s* actor) {
  if (TagClassOf(actor) != 0) {
    return 1;
  }
  const int32_t variant = AnimalBody(actor)->variantColour;
  if (variant < 0) {
    return 1;
  }
  const pinatajuice::pinatajuiceInst_s* juice = AvatarJuice(actor);
  const stats::statsCommon_s* stats = nullptr;
  if (juice != nullptr && juice->statsUnit != nullptr) {
    stats = juice->statsUnit->common;
  }
  for (uint32_t i = 0; i < 3; ++i) {
    if (stats::statsActorAnimalGetVariantColour(stats, i) == static_cast<uint32_t>(variant)) {
      return kVariantTypes[i];
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8255CEC0, supportPinataAnimalGetVariantType);

// supportPinataAnimalFindClosestHomeMeetingRequirements(actor): the closest home in the scene the animal would live in.
avatar::avatarInst_s* supportPinataAnimalFindClosestHomeMeetingRequirements(avatar::avatarInst_s* actor) {
  const int32_t tagClass = kClassHome;
  return scene::meFindClose(actor->scene, actor, nullptr, 0, scene::meMatchPinataClass, &tagClass, &kNoSearch, 0, 0.0f, nullptr, 1, meDoesHomeMeetAnimalRequirementsCallback, actor, nullptr);
}
DETIP_NATIVE(sub_8255CF40, supportPinataAnimalFindClosestHomeMeetingRequirements);

// supportPinataAnimalGetHomeListMeetingRequirements(actor, list): every home in the scene the animal would live in,
// collected into list (constructed here). Nonzero when there is any.
uint32_t supportPinataAnimalGetHomeListMeetingRequirements(avatar::avatarInst_s* actor, ds::dsList2_s* list) {
  const scene::scenePinataSearchFlags_s flags = {kHomeListAttributes, 0, 0};
  const int32_t tagClass = kClassHome;
  const int32_t tag = kNullTag;
  app::appScene_s* scene = actor->scene;
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);  // blocks of home Ptrs (4 bytes on the guest)
  const ClassOrTagMatch match = MatchClassOrTag(&tagClass, &tag);
  scene::meFindClose(scene, actor, nullptr, match.exact, match.match, match.value, &flags, 0, 0.0f, nullptr, 1, meDoesHomeMeetAnimalRequirementsCallback, actor, list);
  return list->base != list->top ? 1u : 0u;
}
DETIP_NATIVE(sub_8255CFC8, supportPinataAnimalGetHomeListMeetingRequirements);

// supportPinataAnimalIsPositionInTrap(actor, pos): nonzero when the A* node at pos is one of the trap's nodes the
// animal is held in (its mind's trap node list; each entry a half word holding the node shifted left once).
uint32_t supportPinataAnimalIsPositionInTrap(avatar::avatarInst_s* actor, const ml::mlVec* pos) {
  const astar::aStarNodeList_s* nodes = AnimalMind(actor)->_trapped.trapNodes;
  if (nodes == nullptr) {
    return 0;
  }
  const int32_t node = scene::sceneAStarGetNodeFromPosition(&actor->scene->aStar, pos);
  const uint8_t* end = nodes->nodeList.top;
  for (const uint8_t* entry = nodes->nodeList.base; entry < end; entry += sizeof(uint16_t)) {
    uint16_t value = 0;
    std::memcpy(&value, entry, sizeof(value));
    if (static_cast<int32_t>(static_cast<uint32_t>(value) >> 1) == node) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8255D110, supportPinataAnimalIsPositionInTrap);

// supportPinataAnimalCanEatAvatarEx(actor, food, data): requirementsMet on the animal's food requirement for food.
int32_t supportPinataAnimalCanEatAvatarEx(avatar::avatarInst_s* actor, avatar::avatarInst_s* food, uint32_t data) {
  const requirements::reqAnimal_Structure_s* requirement = Requirement(actor, kRequirementFood);
  if (requirement == nullptr) {
    return 0;
  }
  return requirements::requirementsMet(ActorJuice(actor)->garden, requirement, food, data, actor, nullptr);
}
DETIP_NATIVE(sub_8255D198, supportPinataAnimalCanEatAvatarEx);

// supportPinataAnimalTryToFight(actor, other, reason): a fight between two animals started through the scene's factory
// when the other can fight now and neither is wild while resting. Both get the fight strategy and the fight as their
// controller. Returns the fight object, null when none started.
obj::objInst_s* supportPinataAnimalTryToFight(avatar::avatarInst_s* actor, avatar::avatarInst_s* other, int32_t reason) {
  if (cheats::cheatsNoFights()) {  // native only: the cheat No Fights (game/cheats)
    return nullptr;
  }
  if (supportPinataActorIsAvailableToFight(other) == 0) {
    return nullptr;
  }
  if (TagClassOf(actor) == 0 && AnimalBody(actor)->isWildcard != 0) {
    return nullptr;
  }
  if (TagClassOf(other) == 0 && AnimalBody(other)->isWildcard != 0) {
    return nullptr;
  }
  if (BodyFlag(Body(other), kFlagCanFight) == 0) {
    return nullptr;
  }
  if (modding::variants::VariantImmune(actor, modding::variants::Immunity::kFights)) {  // native only: a mod's variant; the other one's is asked above
    return nullptr;
  }
  auto* factory = static_cast<entity::scenecontrol::entitySceneControlPinataFactoryInst_s*>(actor->scene->game->controllers.get());
  if (factory == nullptr) {
    return nullptr;
  }
  obj::objParams_s* params = entity::scenecontrol::entitySceneControlPinataFactoryGetParams(factory, kFactoryUnitFight);
  auto* fightParams = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataFight2Params_s*>(params);
  fightParams->first = actor;
  fightParams->second = other;
  fightParams->nextStrategy = reason;
  obj::objInst_s* fight = entity::scenecontrol::entitySceneControlPinataFactoryAddNewObject(factory, params, kFactoryUnitFight);
  gl::glMemFree(params);
  if (fight != nullptr) {
    SetStrategyId(&AnimalStrategy(actor)->_strategy, kStrategyFight);
    SetStrategyId(&AnimalStrategy(other)->_strategy, kStrategyFight);
    entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(actor), nullptr);
    entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(other), nullptr);
    entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(actor), actor::AsAvatar(fight));
    entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(other), actor::AsAvatar(fight));
  }
  return fight;
}
DETIP_NATIVE(sub_8255D210, supportPinataAnimalTryToFight);

// supportPinataAnimalSetBlendShapesForFrown(avatar): the angry lids and surprised blend shapes of the model set full.
void supportPinataAnimalSetBlendShapesForFrown(avatar::avatarInst_s* avatar) {
  model::modelInst_s* model = avatar->_model.draw;
  if (model != nullptr) {
    float* weight = gl::glModelBlendShapeGetWeightPtrFromName(model, kAngryLids);
    if (weight != nullptr) {
      *weight = 1.0f;
    }
  }
  model::modelInst_s* again = avatar->_model.draw;
  if (again != nullptr) {
    float* weight = gl::glModelBlendShapeGetWeightPtrFromName(again, kSurprised);
    if (weight != nullptr) {
      *weight = 1.0f;
    }
  }
}
DETIP_NATIVE(sub_8255D370, supportPinataAnimalSetBlendShapesForFrown);

// supportPinataAnimalSetReadyToProduce(actor, ready): the animal marked ready (or not) to produce: the other boxes told
// (unless a session is running and this box does not host it), the MISC1 blend shapes set to the stats' ready or not
// ready weight, the model switch turned, and the noprod animation postfix cleared or set with the production time (the
// stats' hours over the garden clock's time scale).
void supportPinataAnimalSetReadyToProduce(avatar::avatarInst_s* actor, uint32_t ready) {
  const stats::statsCommon_s* stats = ActorStats(actor);
  entity::entityBodyPinataAnimalInst_s* animal = AnimalBody(actor);
  actor::actorBodyInst_s* body = Body(actor);
  const live::liveSessionInst_s* session = live::liveSessionsGetByKey(0);
  if (session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0) {
    pinataactor::pinataactorNetSyncSendReadyToProduce(actor, ready);
  }
  if (actor->scene == nullptr) {
    animal->readyToProduce = ready;
    return;
  }
  for (uint32_t i = 0;; ++i) {
    if (actor->_model.draw == nullptr) {
      break;
    }
    if (gl::glModelBlendShapeGetWeightNameFromAbsoluteIndex(actor->_model.draw, i) == nullptr) {
      break;
    }
    model::modelInst_s* model = actor->_model.draw;
    const char* name = model != nullptr ? gl::glModelBlendShapeGetWeightNameFromAbsoluteIndex(model, i) : nullptr;
    if (std::strstr(name, kMisc1) == nullptr) {
      continue;
    }
    const float value = ready != 0 ? stats::statsActorAnimalGetProduceReadyWeight(stats) : stats::statsActorAnimalGetProduceNotReadyWeight(stats);
    model::modelInst_s* current = actor->_model.draw;
    if (current != nullptr) {
      gl::glModelGetBlendShapeWeights(current)[i] = value;
    }
  }
  if (stats::statsActorAnimalGetProduceSwitch(stats) != 0) {
    avatar::avatarModelSetSwitchState(actor, 0, ready == 0 ? 1u : 0u);
  }
  char* postfix = body->_anim.animPostfix;
  if (ready == 0) {
    body->_anim.animPostfixSet = 1;
    libcmt::strncpy_s(postfix, kPostfixSize, kNoProduce, kPostfixSize - 1);
    animal->readyToProduce = ready;
    return;
  }
  const char* current = body->_anim.animPostfixSet != 0 ? postfix : nullptr;
  const float hours = stats::statsActorAnimalGetProduceHours(stats);
  const pinata::pinataClockState_s* clock = garden::gardenMainGetClock(ActorJuice(actor)->garden);
  const float time = hours * kSecondsPerHour;
  animal->_specialAbility.delayTimer = time;
  animal->_specialAbility.delayTimer = time / pinata::pinataClockStateGetTimeScale(clock);
  if (current == nullptr) {
    animal->readyToProduce = ready;
    return;
  }
  const int32_t order = gl::glStringCompare(current, kNoProduce);
  animal->readyToProduce = ready;
  if (order != 0) {
    return;
  }
  body->_anim.animPostfixSet = 0;
}
DETIP_NATIVE(sub_8255D3E8, supportPinataAnimalSetReadyToProduce);

// supportPinataAnimalIsVariant(actor): nonzero for an animal whose body has a variant colour (zero or more), and native
// only for one that is a mod's custom variant.
uint32_t supportPinataAnimalIsVariant(avatar::avatarInst_s* actor) {
  if (supportPinataTagClassify(actor->_pinata.tag) != 0) {
    return 0;
  }
  return AnimalBody(actor)->variantColour >= 0 || modding::variants::VariantWornBy(actor) != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_8255D5A8, supportPinataAnimalIsVariant);

// supportPinataAnimalCopyAppearance(from, to): everything that makes an animal look like itself copied from one to the
// other: accessories, colour displacements and variant colour, the juice's labels and label texture, a dragon's
// switches and textures, an angry animal's anger, or a wildcard's mark. Nonzero when the juice's labels were copied.
uint32_t supportPinataAnimalCopyAppearance(avatar::avatarInst_s* from, avatar::avatarInst_s* to) {
  entity::entityBodyPinataAnimalInst_s* fromBody = AnimalBody(from);
  entity::entityBodyPinataAnimalInst_s* toBody = AnimalBody(to);
  uint32_t copied = 0;
  pinataactor::pinataactorAccessoryCopyAll(&PinataActorOf(from)->accessoryWorkspace, &PinataActorOf(to)->accessoryWorkspace, 0);
  if (from->_pinata.tag == kTagNoBlend) {
    model::modelInst_s* model = to->_model.draw;
    if (model != nullptr) {
      gl::glModelSetColourDisplacementBlendByName(model, kDefaultName, 0.0f);
    }
  }
  toBody->variantColour = fromBody->variantColour;
  modding::variants::StandInFor(to, from);
  PinataActorOf(to)->variantColBlendTimer = 1.0f;
  avatar::avatarModelCopyColourDisplacements(from, to);
  pinatajuice::pinatajuiceInst_s* toJuice = AvatarJuice(to);
  if (toJuice != nullptr) {
    const pinatajuice::pinatajuiceInst_s* fromJuice = AvatarJuice(from);
    toJuice->labelIsPlayerLabel = fromJuice->labelIsPlayerLabel;
    const supportPinataLabelRawData_s* label = fromJuice->originalOwnersLabelData;
    if (label != nullptr) {
      supportPinataLabelSetOriginalOwnersLabel(to, label);
    }
    db::dbTexture_s* texture = supportPinataLabelGetCurrentTexture(to);
    if (texture != nullptr) {
      pinatajuice::pinatajuiceInst_s* juice = AvatarJuice(to);
      supportPinataLabelClearTextureOverrides(juice);
      juice->labelTexOverride = supportPinataLabelCreateTextureOverride(to, texture);
    }
    copied = 1;
  }
  const int32_t tag = from->_pinata.tag;
  if (tag == kTagDragon) {
    supportPinataAnimalDragonCopySwitches(to, from);
    char* names = AnimalBody(to)->textures[entity::kAnimalTextureDragon].textureAid;
    libcmt::strncpy_s(names, entity::kAidTextSize, AnimalBody(from)->textures[entity::kAnimalTextureDragon].textureAid, entity::kAidTextSize - 1);
    entity::entityBodyPinataAnimalDragonApplyOverrideTextures(to, &AnimalBody(to)->textures[entity::kAnimalTextureDragon]);
    return copied;
  }
  if (tag == kTagAngry) {
    supportPinataAnimalDinosaurCopySwitches(to, from);
    const uint32_t anger = supportPinataAnimalDinosaurGetColourIndex(from);
    supportPinataAnimalDinosaurSetColourIndex(to, anger);
    return copied;
  }
  if (TagClassOf(from) == 0 && AnimalBody(from)->isWildcard != 0) {
    entity::entityBodyPinataAnimalSetIsWildcard(toBody, std::bit_cast<uint32_t>(fromBody->wildcardSwitchId));
  }
  return copied;
}
DETIP_NATIVE(sub_8255D608, supportPinataAnimalCopyAppearance);

// supportPinataAnimalIsStillPlaying(actor) (name proposed): nonzero while the animal plays with a partner (its play
// mate is in the find play mate strategy or one of the play strategies 1174 to 1178, with the animal as its own play
// mate) and their play timer (the strategy's id timer), counted down here by the tick's step and held at zero, still
// runs. A timer whose bits are zero counts as running.
uint32_t supportPinataAnimalIsStillPlaying(avatar::avatarInst_s* actor) {
  entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategy(actor);
  avatar::avatarInst_s* target = strategy->_play.playmate;
  if (target == nullptr) {
    return 0;
  }
  const entity::entityStrategyPinataAnimalInst_s* targetStrategy = AnimalStrategy(target);
  const int32_t id = static_cast<int32_t>(targetStrategy->_strategy.strategyId);
  if (id != kStrategyFindPlayMate && (id < kStrategyPlayFirst || id > kStrategyPlayLast)) {
    return 0;
  }
  if (actor != targetStrategy->_play.playmate) {
    return 0;
  }
  if (std::bit_cast<uint32_t>(strategy->idTimer) == 0) {
    return 1;
  }
  const float left = strategy->idTimer - actor->_timer.secs;
  strategy->idTimer = std::max(left, 0.0f);
  if (strategy->idTimer == 0.0f) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_8255D7A0, supportPinataAnimalIsStillPlaying);

// supportPinataAnimalSetWildAbilities(actor) (name proposed): message 296 (group 3) sent to the animal, then action 3
// modified with data 18 and ability 18 turned on, as an animal entering the garden or a wild pinata does. The message
// points at the action block before it is filled, as in the original (whose block holds stack bytes there; here it is
// cleared).
void supportPinataAnimalSetWildAbilities(avatar::avatarInst_s* actor) {
  uint32_t action[4] = {};
  ActionSetMsg msg{};
  obj::objMsgInit(&msg.msg, kObjMsgActionSet);
  msg.slot = 0;
  msg.group = kWildActionGroup;
  msg.action = action;
  msg.unknown_10 = 0;
  actor::SendMsg(actor, &msg.msg);
  action[0] = kWildActionData;
  action[3] = 1;
  supportPinataMsg_Send_ActionModify(actor, kWildActionGroup, 0, action);
  supportPinataMsg_Send_AbilityModify(actor, kWildAbility, 1);
}
DETIP_NATIVE(sub_8255DB38, supportPinataAnimalSetWildAbilities);

// meDoesHomeMeetAnimalRequirementsCallback(actor, home): requirementsMet on the animal's home requirement for home (the
// home searches' extra test, the actor as its context).
int32_t meDoesHomeMeetAnimalRequirementsCallback(void* context, avatar::avatarInst_s* home) {
  auto* actor = static_cast<avatar::avatarInst_s*>(context);
  const requirements::requirementsManagerUnit_s* set = ActorJuice(actor)->requirementsUnit;
  const requirements::reqAnimal_Structure_s* requirement = set != nullptr ? set->requirements[kRequirementHome].get() : nullptr;
  if (requirement == nullptr) {
    return 0;
  }
  return requirements::requirementsMet(ActorJuice(actor)->garden, requirement, home, 0, actor, nullptr);
}
DETIP_NATIVE(sub_8255DBD8, meDoesHomeMeetAnimalRequirementsCallback);

}  // namespace detip::native::support
