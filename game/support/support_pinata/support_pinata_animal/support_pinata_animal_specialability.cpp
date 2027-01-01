// support_pinata_animal_specialability, native: an animal's special ability (from its stats' ability asset): which
// targets suit it, whether its conditions hold, doing it through the strategy selector, and the production check.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_factory_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fightaudience.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fightaudience_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/fx/fx.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

// The flag a resting or hungry animal's body needs to act (+1120), and the one that lets it fight now (+1139).
constexpr uint32_t kFlagCanAct = 1120 - 1040;
constexpr uint32_t kFlagCanFight = 1139 - 1040;

// The ability search: class 5 objects within 128 that suit the ability; the search flags at 0x820DA098.
constexpr int32_t kClassAbilityTarget = 5;
constexpr float kAbilityRange = 128.0f;  // 0x82161134
constexpr scene::scenePinataSearchFlags_s kAbilitySearch = {0x800, 4, 0};

constexpr float kRuffianRange = 1000.0f;                     // 0x82161168

// An aid text's first four characters, "aid_" (the original compares its first word with 0x6169645F).
constexpr const char* kAidPrefix = "aid_";

// The effect lists the ability effects join.
constexpr uint32_t kEffectListBeam = 1;
constexpr uint32_t kEffectListTie = 19;

// The ability ids (the first word of the ability asset).
constexpr uint32_t kAbilityCatalyst = 1;
constexpr uint32_t kAbilityAcidBreath = 2;
constexpr uint32_t kAbilityHeal = 3;
constexpr uint32_t kAbilityDizzy = 4;
constexpr uint32_t kAbilityScareRuffians = 5;
constexpr uint32_t kAbilityStopFight = 6;
constexpr uint32_t kAbilityFood1 = 7;
constexpr uint32_t kAbilityFood2 = 8;
constexpr uint32_t kAbilityGoTo = 9;
constexpr uint32_t kAbilityHatchEgg = 10;
constexpr uint32_t kAbilityPester = 11;
constexpr uint32_t kAbilityParalyse = 12;
constexpr uint32_t kAbilityScareRuffian = 13;
constexpr uint32_t kAbilityHappyMeter = 14;

// supportPinataSpecialAbilityUse: the abilities' player stats (raised for the local player) and messages.
constexpr uint32_t kStatCatalyst = 9096;
constexpr uint32_t kStatHeal = 9097;
constexpr uint32_t kStatCalmTag6 = 9098;
constexpr uint32_t kStatCalmTag27 = 9099;
constexpr uint32_t kStatScareTag133 = 9100;
constexpr uint32_t kStatHatchEgg = 9095;
constexpr uint32_t kObjMsgHitByAcidBreath = 636;
constexpr uint32_t kObjMsgDastardosDoDizzy = 612;  // to every scene controller and the ui: +4 the actor, +12 the strength
constexpr uint32_t kObjMsgHatchEgg = 629;
constexpr uint32_t kObjMsgHappyMeterEvent = 517;   // +4 the event 38, +8 the value 32000
constexpr uint32_t kHappyMeterEvent = 38;
constexpr int32_t kHappyMeterValue = 32000;
constexpr uint32_t kCatalystKind = 4;
constexpr uint32_t kRuffianKind = 3;  // the word both callers hand the ruffian search in a register it does not read
constexpr int32_t kTagCalm6 = 6;
constexpr int32_t kTagCalm27 = 27;
constexpr int32_t kTagScare133 = 133;

// The special ability requirement (index 12, +48 of the requirement set), and the locator a breath ability's fx comes
// from.
constexpr uint32_t kRequirementSpecialAbility = 12;
constexpr uint32_t kAbilityLocator = 5;

// The fight a stop fight ability ends, its audience's calmed mode, and the ambient tune's events.
constexpr uint32_t kFightControllerId = 132;
constexpr uint32_t kNotifyCalmed = 1;
constexpr uint32_t kNotifyRefused = 2;
constexpr int32_t kAudienceCalmed = 5;
constexpr uint32_t kTuneEventStop = 9;
constexpr uint32_t kTuneEventCalm = 6;

// The displacement mode a special ability's last use returns to.
constexpr uint32_t kDisplacementModeReturn = 4;

// The factory unit of a fight, and what a pester ability and the ruffian ability look for.
constexpr int32_t kFactoryUnitFight = 1;
constexpr uint32_t kStatTutorialFight = 9080;
constexpr int32_t kTagPester = 403;
constexpr int32_t kTagRuffianFirst = 390;
constexpr int32_t kTagRuffianLast = 393;
constexpr int32_t kTagHatchEgg = 208;
constexpr int32_t kAccessoryHatchEgg = 1916;

// The strategies a special ability is offered as.
constexpr int32_t kStrategyAbility = 1213;
constexpr int32_t kStrategyAbilityPester = 1222;
constexpr int32_t kStrategyAbilityGoTo = 1110;
constexpr int32_t kStrategyAbilityFood = 1105;

// The production check: a body in produce state 3 cannot produce, and the happy meter must be at 13.
constexpr int32_t kLifecycleNoProduce = 3;
constexpr uint32_t kHappyMeterProduce = 13;

// Messages with nothing after their id, and the two with words of their own.
struct PlainMsg {
  obj::objMsg_s msg;
};

struct DizzyMsg {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> actor;
  uint32_t unknown_08;
  float strength;
};

struct HappyMeterEventMsg {
  obj::objMsg_s msg;
  uint32_t event;
  int32_t value;
};

// The fight a scene's factory runs: its first object of unit 1, null for none.
entity::scenecontrol::entitySceneControlPinataFight2Inst_s* FactoryFight(app::appScene_s* scene) {
  auto* factory = static_cast<entity::scenecontrol::entitySceneControlPinataFactoryInst_s*>(scene->game->controllers.get());
  if (factory == nullptr) {
    return nullptr;
  }
  const ds::dsList2_s& units = factory->sceneControlList;
  for (const uint8_t* entry = units.base; entry < units.top.get(); entry += units.blockSize) {
    const auto* unit = reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataFactoryUnit_s*>(entry);
    if (unit->id == kFactoryUnitFight) {
      return reinterpret_cast<entity::scenecontrol::entitySceneControlPinataFight2Inst_s*>(unit->control.get());
    }
  }
  return nullptr;
}

uint32_t TryToDo(entity::entityStrategyPinataAnimalInst_s* strategy, int32_t id) {
  return static_cast<uint32_t>(entity::entityStrategyPinataSelectorTryToDo(strategy, id, &strategy->_selector));
}

// The fx of a special ability played from the actor towards the target: the effects' op code runtime gets flag 64 and
// a scale of a tenth of the distance between the two, and the ability's fx asset (named in the ability) runs in the
// scene's fx scene. The handle goes to *handle.
void ExecAbilityFx(const ml::mlVec& target, const ml::mlVec& actor, const char* name, fx::fxNextGenSceneWorkspace_s* fxScene, uint32_t* handle) {
  avatar::dbOpCodeRunTime_s* params = avatar::avatarGetFxRunTime();
  params->flags |= avatar::kRunTimeHasScale;
  params->scale = Distance(actor, target) * 0.1f;
  uint8_t aid[kAidBytes];
  asset::statsCommonGetStatsAidFromTag(name, aid);
  *handle = static_cast<uint32_t>(fx::fxNextGenSceneExecAsset(fxScene, aid, params));
}

// The effects' op code runtime set from an avatar locator when it was found: its position and rotation.
void SetFxExecLocator(int32_t found, const ml::mlVec& pos, const ml::mlRot_s& rot) {
  avatar::dbOpCodeRunTime_s* params = avatar::avatarGetFxRunTime();
  params->flags = 0;
  if (found == 0) {
    return;
  }
  params->flags = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR;
  params->wp = pos;
  params->pyr = rot;
}

// The scene controllers of a scene (its control list from the sentinel's next), each from its list node.
scene::sceneControlObjInst_s* ControllerOf(ds::dsLinkedListNode_s* link) {
  return reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(link) - offsetof(scene::sceneControlObjInst_s, listNode));
}

}  // namespace

// supportPinataSpecialAbilityUse(params, body, target, notify): the ability of the params used by the animal on the
// target, the box that owns the animal doing the work. Ability 1 sends the target a catalyst, 2 the acid breath
// message, 3 heals it to full, 4 sends the dizzy message to every scene controller and the ui, 5 scares the ruffians in
// range, 6 stops a fight with the target (calmed with the calm tune and sound for notify 1, refused for notify 2), 10
// sends the hatch message, 12 paralyses the target, 13 scares the ruffian target and 14 sends a happy meter event (on
// every box). Some raise a player stat. With notify 1 the body's special ability use ends, and with its last use the
// displacement mode it saved comes back. Returns the answer of the last call that gives one (the original returns what
// its last call left in r3, the params' address when none did; that is 0 here).
uint32_t supportPinataSpecialAbilityUse(const entity::entityStatePinataSpecialParams_s* params, actor::actorBodyInst_s* body, avatar::avatarInst_s* target, uint32_t notify) {
  const supportPinataSpecialAbilityParams_s* ability = AsAbilityParams(params);
  avatar::avatarInst_s* actor = body->actor;
  uint32_t result = 0;
  const auto isLocal = [&] {
    const obj::gameIdComplete_s& id = actor::AsObj(actor)->_id.complete;
    result = obj::objIdIsLocal(id.key, id.save);
    return static_cast<int8_t>(result) == -1;
  };
  const auto raiseStat = [&](uint32_t stat) { supportPinataMsg_Send_SetClearPlayerStat(stat, 1); };

  switch (ability->id) {
    case kAbilityCatalyst:
      if (isLocal()) {
        result = supportPinataMsg_Send_Catalyst(target, kCatalystKind, 1, actor->scene, 0xFFFFFFFFu);
      }
      raiseStat(kStatCatalyst);
      break;
    case kAbilityAcidBreath:
      if (isLocal()) {
        PlainMsg msg{};
        obj::objMsgInit(&msg.msg, kObjMsgHitByAcidBreath);
        result = actor::SendMsg(target, &msg.msg);
      }
      break;
    case kAbilityHeal:
      if (isLocal()) {
        supportPinataMsg_Send_SetHealth(target, 1.0f, 0, 0);
      }
      raiseStat(kStatHeal);
      break;
    case kAbilityDizzy:
      if (isLocal()) {
        const float strength = ability->strength;
        app::appScene_s* scene = garden::gardenMainGetScene(garden::gardenMainGetGarden());
        DizzyMsg msg{};
        obj::objMsgInit(&msg.msg, kObjMsgDastardosDoDizzy);
        msg.strength = strength;
        msg.actor = actor;
        for (ds::dsLinkedListNode_s* link = scene->control.sentinel.nextPtr; link != nullptr;) {
          scene::sceneControlObjInst_s* object = ControllerOf(link);
          link = link->nextPtr;
          result = actor::SendMsg(&object->objInstance, &msg.msg);
        }
        result = ui::uiSystemMessageHandler(&msg.msg);
      }
      if (actor->_pinata.tag == kTagCalm6) {
        raiseStat(kStatCalmTag6);
      } else if (actor->_pinata.tag == kTagCalm27) {
        raiseStat(kStatCalmTag27);
      }
      break;
    case kAbilityScareRuffians: {
      const pinatajuice::pinatajuiceInst_s* juice = AvatarJuice(actor);
      garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
      const float range = ability->strength;
      if (!isLocal()) {
        break;
      }
      ml::mlVec pos;
      ds::dsList2_s ruffians;
      avatar::avatarPosGet(actor, &pos);
      result = static_cast<uint32_t>(entity::scenecontrol::entitySceneControlPinataRuffiansGetRuffiansInRange(garden::gardenMainGetRuffians(garden), range, &pos, kRuffianKind, &ruffians));
      if (actor->_pinata.tag == kTagScare133) {
        raiseStat(kStatScareTag133);
      }
      const uint8_t* end = ruffians.top;
      for (const uint8_t* entry = ruffians.base; entry < end; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
        result = supportPinataMsg_Send_TryScareRuffian(*reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry), &pos, 0);
      }
      ds::dsList2Destruct(&ruffians);
      break;
    }
    case kAbilityStopFight: {
      if (target == nullptr || !isLocal()) {
        break;
      }
      avatar::avatarInst_s* controller = AnimalStrategy(target)->_controller;
      if (controller == nullptr || actor::AsObj(controller)->defId != kFightControllerId) {
        break;
      }
      auto* fight = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataFight2Inst_s*>(controller);
      if (notify == kNotifyRefused) {
        entity::scenecontrol::entitySceneControlPinataFight2SetMode(fight, entity::scenecontrol::kFightModeAbort);
        return supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 0);
      }
      if (notify != kNotifyCalmed) {
        break;
      }
      fight->distractionActor = actor;
      entity::scenecontrol::entitySceneControlPinataFight2SetMode(fight, entity::scenecontrol::kFightModeDistracted);
      auto* tune = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataFight2Inst_s*>(supportPinataSceneGetFightController());
      if (tune->startedFightTune != 0) {
        entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kTuneEventStop);
        tune->startedFightTune = 0;
      }
      entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kTuneEventCalm);
      app::appScene_s* scene = actor->scene;
      const uint32_t token = audio::audioCueIdGetToken(tune->interruptCue);
      scene::sceneSfxUnitRequestHash(&scene->sfx, &tune->mandrillSfx, 0, nullptr, &token, 0, nullptr, 0, 1.0f);
      tune->startedMandrillTune = 1;
      entity::scenecontrol::entitySceneControlPinataFightAudienceInst_s* audience = fight->audienceController;
      if (audience != nullptr) {
        audience->distractionActor = actor;
        entity::scenecontrol::entitySceneControlPinataFightAudience_meSetMode(audience, kAudienceCalmed);
      }
      result = supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(actor, 1);
      break;
    }
    case kAbilityHatchEgg:
      if (target == nullptr) {
        break;
      }
      if (isLocal()) {
        PlainMsg msg{};
        obj::objMsgInit(&msg.msg, kObjMsgHatchEgg);
        result = actor::SendMsg(target, &msg.msg);
      }
      raiseStat(kStatHatchEgg);
      break;
    case kAbilityParalyse:
      if (target != nullptr && isLocal()) {
        result = supportPinataMsg_Send_Paralyse(target);
      }
      break;
    case kAbilityScareRuffian:
      if (isLocal()) {
        ml::mlVec pos;
        avatar::avatarPosGet(actor, &pos);
        result = supportPinataMsg_Send_TryScareRuffian(target, &pos, 1);
      }
      break;
    case kAbilityHappyMeter: {
      if (target == nullptr) {
        break;
      }
      HappyMeterEventMsg msg{};
      obj::objMsgInit(&msg.msg, kObjMsgHappyMeterEvent);
      msg.event = kHappyMeterEvent;
      msg.value = kHappyMeterValue;
      result = actor::SendMsg(target, &msg.msg);
      break;
    }
    default:
      break;
  }

  if (notify != kNotifyCalmed) {
    return result;
  }
  entity::entityBodyPinataAnimalSpecialAbility_s* special = &entity::EntityAnimalBodyOf(body)->_specialAbility;
  if (special->hasUnlimitedUses != 0 || special->hasSpecialAbility == 0) {
    return result;
  }
  --special->usageCount;
  if (special->usageCount != 0 || special->hasColourDisplacement == 0) {
    return result;
  }
  entity::entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(special, static_cast<int32_t>(kDisplacementModeReturn));
  // The original returns what the call leaves in r3: the ability's address, so nonzero.
  return 1;
}
DETIP_NATIVE(sub_8255C038, supportPinataSpecialAbilityUse);

// supportPinataSpecialAbilityIsTargetSuitable(actor, target): nonzero when the target suits the animal's ability: a
// fighting resting animal (ability 6), a free tag 403 (11), tags 390 to 393 (12 and 13); abilities 7 to 9 never; the
// rest by the ability requirement (ability 10 on tag 208 only with accessory 1916 on).
int32_t supportPinataSpecialAbilityIsTargetSuitable(avatar::avatarInst_s* actor, avatar::avatarInst_s* target) {
  const uint32_t ability = static_cast<uint32_t>(supportPinataSpecialAbilityGetAbilityId(actor));
  switch (ability) {
    case kAbilityStopFight: {
      const int32_t tagClass = TagClassOf(target);
      if (tagClass != 0 && tagClass != 2) {
        return 0;
      }
      return supportPinataMsg_Send_IsActorFighting(target) != 0 ? 1 : 0;
    }
    case kAbilityFood1:
    case kAbilityFood2:
    case kAbilityGoTo:
      return 0;
    case kAbilityHatchEgg:
      if (target->_pinata.tag == kTagHatchEgg && pinataactor::pinataactorAccessoryHasAccessory(actor, kAccessoryHatchEgg) == 0) {
        return 0;
      }
      break;
    case kAbilityPester:
      if (target->_pinata.tag != kTagPester) {
        return 0;
      }
      return meIsSpecialAbilityTargetFree(actor, target) != 0 ? 1 : 0;
    case kAbilityParalyse:
    case kAbilityScareRuffian: {
      const int32_t tag = target->_pinata.tag;
      return tag >= kTagRuffianFirst && tag <= kTagRuffianLast ? 1 : 0;
    }
    default:
      break;
  }
  const requirements::requirementsManagerUnit_s* set = ActorJuice(actor)->requirementsUnit;
  const requirements::reqAnimal_Structure_s* requirement = set != nullptr ? set->requirements[kRequirementSpecialAbility].get() : nullptr;
  return requirements::requirementsMet(ActorJuice(actor)->garden, requirement, target, 1, actor, nullptr);
}
DETIP_NATIVE(sub_8255BB28, supportPinataSpecialAbilityIsTargetSuitable);

// supportPinataSpecialAbilityConditionsValid(actor): for ability 6, nonzero only while the scene's factory runs a fight
// that has not thrown its first projectile; every other ability is always valid.
uint32_t supportPinataSpecialAbilityConditionsValid(avatar::avatarInst_s* actor) {
  if (static_cast<uint32_t>(supportPinataSpecialAbilityGetAbilityId(actor)) != kAbilityStopFight) {
    return 1;
  }
  const entity::scenecontrol::entitySceneControlPinataFight2Inst_s* fight = FactoryFight(actor->scene);
  if (fight == nullptr) {
    return 0;
  }
  return fight->thrownFirstProjectile != 0 ? 0u : 1u;
}
DETIP_NATIVE(sub_8255BC70, supportPinataSpecialAbilityConditionsValid);

// supportPinataSpecialAbilityCreateEffect(ability, actor, target, handle): the effect of the ability whose id is its
// first word: a crocodile tears effect (id 1, its two textures opened, falling toward the target's position), a fx from
// the actor's locator 5 or the ability's locator to the target (2 and 13, the handle in *handle), or a unicorn heal
// effect tying the actor to the target (3). *handle is -1 unless a fx runs. Returns the effect, null otherwise.
fx::effectBase* supportPinataSpecialAbilityCreateEffect(const entity::entityStatePinataSpecialParams_s* params, avatar::avatarInst_s* actor, avatar::avatarInst_s* target, uint32_t* handle) {
  const supportPinataSpecialAbilityParams_s* ability = AsAbilityParams(params);
  *handle = 0xFFFFFFFFu;
  switch (ability->id) {
    case kAbilityCatalyst: {
      app::appScene_s* scene = actor->scene;
      auto* effect = static_cast<fx::effectPinataCrocodileTears*>(Allocate(sizeof(fx::effectPinataCrocodileTears)));
      if (effect == nullptr) {
        return nullptr;
      }
      fx::effectBase__effectBase(&effect->base, scene, kEffectListBeam);
      const char* second = ability->secondFx.c_str();
      effect->base.vtable = fx::effectPinataCrocodileTearsGetFuncs();
      effect->texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(ability->firstFx.c_str()));
      if (ability->secondFx.starts_with(kAidPrefix)) {
        effect->texture2 = static_cast<db::dbTexture_s*>(asset::assetManOpen(second));
      } else {
        effect->texture2 = nullptr;
      }
      effect->avatar = actor;
      effect->ended = 0;
      effect->first = 1;
      effect->banked = 0.0f;
      avatar::avatarPosGet(target, &effect->target);
      return &effect->base;
    }
    case kAbilityAcidBreath:
    case kAbilityScareRuffian: {
      Ptr<const db::dbLocatorUnit_s> iterator = nullptr;
      fx::fxNextGenSceneWorkspace_s* fxScene = &actor->scene->fxNextGen;
      ml::mlVec pos;
      ml::mlRot_s rot;
      const uint32_t locator = ability->id == kAbilityAcidBreath ? kAbilityLocator : ability->locator;
      const int32_t found = fx::fxNextGenAvatarGetLocator(actor, &pos, &rot, locator, &iterator);
      SetFxExecLocator(found, pos, rot);
      ml::mlVec actorPos;
      ml::mlVec targetPos;
      avatar::avatarPosGet(actor, &actorPos);
      avatar::avatarPosGet(target, &targetPos);
      ExecAbilityFx(targetPos, actorPos, ability->firstFx.c_str(), fxScene, handle);
      return nullptr;
    }
    case kAbilityHeal: {
      app::appScene_s* scene = actor->scene;
      auto* effect = static_cast<fx::effectPinataUnicornHeal*>(Allocate(sizeof(fx::effectPinataUnicornHeal)));
      if (effect == nullptr) {
        return nullptr;
      }
      fx::effectBase* constructed = fx::effectBase__effectBase(&effect->base, scene, kEffectListTie);
      auto* heal = reinterpret_cast<fx::effectPinataUnicornHeal*>(constructed);
      heal->unicorn = actor;
      heal->pinata = target;
      heal->ended = 0;
      heal->base.vtable = fx::effectPinataUnicornHealGetFuncs();
      return constructed;
    }
    default:
      return nullptr;
  }
}
DETIP_NATIVE(sub_8255BD20, supportPinataSpecialAbilityCreateEffect);

// supportPinataSpecialAbilitySelectSuitableTarget(ability, actor): a target for the ability whose id is the first word
// of ability: the closest suitable class 5 object within 128 (id 1), the tutorial ruffian's fighter once stat 9080 is
// set (4), the factory's fight's first fighter while the conditions hold (6), the ruffians' free pester on the box that
// owns the actor (11), or the first ruffian of tags 390 to 393 within 1000 (12); null otherwise.
avatar::avatarInst_s* supportPinataSpecialAbilitySelectSuitableTarget(const entity::entityStatePinataSpecialParams_s* params, avatar::avatarInst_s* actor) {
  const supportPinataSpecialAbilityParams_s* ability = AsAbilityParams(params);
  app::appScene_s* scene = actor->scene;
  garden::gardenMain_s* garden = scene->game->garden;
  switch (ability->id) {
    case kAbilityCatalyst: {
      const int32_t tagClass = kClassAbilityTarget;
      return scene::meFindClose(scene, actor, nullptr, 0, scene::meMatchPinataClass, &tagClass, &kAbilitySearch, 0, kAbilityRange, nullptr, 0, jSupportPinataSpecialAbilityIsTargetSuitable, actor, nullptr);
    }
    case kAbilityDizzy: {
      if (supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTutorialFight, player::playerInstGetCurrentPlayer()) == 0) {
        return nullptr;
      }
      // Dastardos (the garden's Dastardos controller, +0x4B1C, and its actor, +0xA0), while he can fight.
      const entity::scenecontrol::entitySceneControlPinataDastardosInst_s* dastardos = garden::gardenMainGetDastardosWorkspace(garden)->dastardosControllerInst;
      if (dastardos == nullptr) {
        return nullptr;
      }
      avatar::avatarInst_s* fighter = dastardos->dastardosActor;
      if (fighter == nullptr) {
        return nullptr;
      }
      return BodyFlag(Body(fighter), kFlagCanFight) != 0 ? fighter : nullptr;
    }
    case kAbilityStopFight: {
      entity::scenecontrol::entitySceneControlPinataFight2Inst_s* fight = FactoryFight(scene);
      if (fight == nullptr || fight->fighter[0].actor == nullptr) {
        return nullptr;
      }
      if (supportPinataSpecialAbilityConditionsValid(actor) == 0) {
        return nullptr;
      }
      return fight->fighter[0].actor;
    }
    case kAbilityPester: {
      const pinatajuice::pinatajuiceInst_s* juice = AvatarJuice(actor);
      garden::gardenMain_s* workspace = juice != nullptr ? juice->garden.get() : nullptr;
      if (!IsLocal(actor)) {
        return nullptr;
      }
      avatar::avatarInst_s* pester = entity::scenecontrol::entitySceneControlPinataRuffiansGetPester(garden::gardenMainGetRuffians(workspace));
      if (pester == nullptr) {
        return nullptr;
      }
      if (meIsSpecialAbilityTargetFree(actor, pester) == 0) {
        return nullptr;
      }
      return pester;
    }
    case kAbilityParalyse: {
      avatar::avatarInst_s* found = nullptr;
      ml::mlVec pos;
      avatar::avatarPosGet(actor, &pos);
      ds::dsList2_s list;
      if (entity::scenecontrol::entitySceneControlPinataRuffiansGetRuffiansInRange(garden::gardenMainGetRuffians(garden), kRuffianRange, &pos, kRuffianKind, &list) == 0) {
        return nullptr;
      }
      const uint8_t* end = list.top;
      for (const uint8_t* entry = list.base; entry < end && found == nullptr; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
        avatar::avatarInst_s* other = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry);
        const int32_t tag = other->_pinata.tag;
        if (tag >= kTagRuffianFirst && tag <= kTagRuffianLast) {
          found = other;
        }
      }
      ds::dsList2Destruct(&list);
      return found;
    }
    default:
      return nullptr;
  }
}
DETIP_NATIVE(sub_8255C530, supportPinataSpecialAbilitySelectSuitableTarget);

// supportPinataSpecialAbilityGetAbilityId(actor): the id in the first word of the animal's ability asset (its stats'
// aid copied, the asset opened and closed again). Retail quirk: an actor without stats copies the aid from address
// 1464.
int32_t supportPinataSpecialAbilityGetAbilityId(avatar::avatarInst_s* actor) {
  uint8_t aid[kAidBytes];
  std::memcpy(aid, stats::statsActorAnimalGetAbilityAid(ActorStats(actor)), kAidBytes);
  const auto* unit = static_cast<const supportPinataSpecialAbilityParams_s*>(asset::assetManOpen_821D1CD0(aid));
  const int32_t id = static_cast<int32_t>(unit->id);
  asset::assetManCloseUnitX(asset::meFindUnitByData(unit));
  return id;
}
DETIP_NATIVE(sub_8255C7E8, supportPinataSpecialAbilityGetAbilityId);

// supportPinataSpecialAbilityDoAbility(actor): the strategy of the animal's ability offered to its selector on the
// strategy's ability target (1213 by default, 1222 for ability 11, 1110 for 9 and 1105, on the target's food source,
// for 7 and 8); returns what the selector's TryToDo does, 0 without a target or food source.
uint32_t supportPinataSpecialAbilityDoAbility(avatar::avatarInst_s* actor) {
  const uint32_t ability = static_cast<uint32_t>(supportPinataSpecialAbilityGetAbilityId(actor));
  entity::entityStrategyPinataAnimalInst_s* strategy = AnimalStrategy(actor);
  avatar::avatarInst_s* target = strategy->_specialAbilityAuto.target;
  if (target == nullptr) {
    return 0;
  }
  switch (ability) {
    case kAbilityFood1:
    case kAbilityFood2: {
      scene::scenePinataFoodSource_s* food = supportPinataMsg_Send_GetFoodSource(target);
      if (food == nullptr) {
        return 0;
      }
      strategy->_selectorTryToDoTargets.foodSource = food;
      const uint32_t result = TryToDo(strategy, kStrategyAbilityFood);
      strategy->_selectorTryToDoTargets.foodSource = nullptr;
      return result;
    }
    case kAbilityGoTo:
      return TryToDo(strategy, kStrategyAbilityGoTo);
    case kAbilityPester: {
      strategy->_selectorTryToDoTargets.avatar = target;
      const uint32_t result = TryToDo(strategy, kStrategyAbilityPester);
      strategy->_selectorTryToDoTargets.avatar = nullptr;
      return result;
    }
    default: {
      strategy->_selectorTryToDoTargets.avatar = target;
      const uint32_t result = TryToDo(strategy, kStrategyAbility);
      strategy->_selectorTryToDoTargets.avatar = nullptr;
      return result;
    }
  }
}
DETIP_NATIVE(sub_8255C898, supportPinataSpecialAbilityDoAbility);

// supportPinataSpecialAbilityCanProduceRequirementsCheck(actor, ignoreHappiness): nonzero when the animal can produce
// (its body is a producer and not in produce state 3, it is mature, a resting or hungry body may act) and, unless
// ignoreHappiness or the just for fun mode, its happy meter is at 13.
int32_t supportPinataSpecialAbilityCanProduceRequirementsCheck(avatar::avatarInst_s* actor, uint32_t ignoreHappiness) {
  entity::entityBodyPinataAnimalInst_s* body = AnimalBody(actor);
  if (body->_specialAbility.isProducer == 0 || body->_lifecycle.mode == kLifecycleNoProduce || actor->_pinata.isMature == 0) {
    return 0;
  }
  const int32_t tagClass = TagClassOf(actor);
  if ((tagClass == 0 || tagClass == 2) && body != nullptr && BodyFlag(Body(actor), kFlagCanAct) == 0) {
    return 0;
  }
  if (ignoreHappiness != 0 || player::playerInstGetJustForFunFlag() != 0) {
    return 1;
  }
  return entity::entityBodyPinataHappyMeterGetValue(reinterpret_cast<entity::entityBodyPinataInst_s*>(body)) == kHappyMeterProduce ? 1 : 0;
}
DETIP_NATIVE(sub_8255C9A0, supportPinataSpecialAbilityCanProduceRequirementsCheck);

// meIsSpecialAbilityTargetFree(actor, target) (name proposed): nonzero unless another animal of the actor's tag in the
// scene already has the target as its body's special ability target or its strategy's.
uint32_t meIsSpecialAbilityTargetFree(avatar::avatarInst_s* actor, avatar::avatarInst_s* target) {
  const scene::scenePinataSearchFlags_s flags = {0x400000, 4, 0};
  const int32_t tagClass = kNoneClass;
  app::appScene_s* scene = actor->scene;
  const int32_t tag = actor->_pinata.tag;
  ds::dsList2_s list;
  ds::dsList2ConstructX(&list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);  // 4 on the guest
  const ClassOrTagMatch match = MatchClassOrTag(&tagClass, &tag);
  scene::meFindClose(scene, actor, nullptr, match.exact, match.match, match.value, &flags, 0, 0.0f, nullptr, 1, nullptr, nullptr, &list);
  const uint8_t* end = list.top;
  for (const uint8_t* entry = list.base; entry < end; entry += sizeof(Ptr<avatar::avatarInst_s>)) {
    avatar::avatarInst_s* other = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry);
    if (other == actor) {
      continue;
    }
    if (AnimalBody(other)->_specialAbility.potentialTarget == target || AnimalStrategy(other)->_specialAbilityAuto.target == target) {
      ds::dsList2Destruct(&list);
      return 0;
    }
  }
  ds::dsList2Destruct(&list);
  return 1;
}
DETIP_NATIVE(sub_8255CA70, meIsSpecialAbilityTargetFree);

// j_supportPinataSpecialAbilityIsTargetSuitable(actor, target): the ability search's extra test, a jump to
// supportPinataSpecialAbilityIsTargetSuitable (the actor as its context).
int32_t jSupportPinataSpecialAbilityIsTargetSuitable(void* context, avatar::avatarInst_s* target) {
  return supportPinataSpecialAbilityIsTargetSuitable(static_cast<avatar::avatarInst_s*>(context), target);
}
DETIP_NATIVE(sub_8255CA68, jSupportPinataSpecialAbilityIsTargetSuitable);

}  // namespace detip::native::support
