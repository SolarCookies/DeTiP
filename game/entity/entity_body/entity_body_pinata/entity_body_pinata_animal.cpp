// entity_body_pinata_animal, native: the animal body, the pinata body of the garden's animals: its class table, its
// wildcard and variant colour, special ability and pulse displacement, dynamic movement attributes and the dragon's
// textures; and its net pack set up (the pack instances themselves are with the version 1 create's initial speeds,
// entity_body_pinata_animal/entity_body_pinata_animal_donetsync.cpp).

#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"

#include <algorithm>
#include <bit>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_colourcycle.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_donetsync.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_feelings.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_impact.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_lifecycle.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_pulse.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_specialability.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_support.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_tricks.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags_save.h"
#include "ml/ml_scalar.h"

namespace detip::native::entity {

using namespace animal;

namespace {

constexpr const char* kNameSpecialAbility = "SpecialAbility";
constexpr const char* kNameDefault = "default";
constexpr const char* kNameDragonGold = "aid_texture_pinata_actor_animal_dragon_gold";

constexpr int32_t kStateIdAnimal = 106;   // actorBodyStateId_e: the animal body's initial and default state
constexpr int32_t kHitPoints = 60;
constexpr int32_t kAbilityIdProducer = 9;
constexpr uint32_t kMsgInteraction = 529;
constexpr uint32_t kFrownSwitchByte = 9;  // the model's switch state byte of the frown switch (+221)
constexpr uint32_t kJuiceValueWildcard = 3;
constexpr float kInteractSpread = std::bit_cast<float>(0x3DCCCCD0u);  // 0.1 (0x821616B8)
constexpr float kStuckInWaterTime = 120.0f;

// The pinata animal body's table (0x83EE30A8) and whether it is filled (the byte at 0x83EE3174).
ClassFuncTable<entityBodyPinataFunc_s>& AnimalFuncs() {
  static ClassFuncTable<entityBodyPinataFunc_s> table{New<entityBodyPinataFunc_s>(), false};
  return table;
}

// The dragon's textures by the surface it stands on (0x82BA65C0, 11 entries of a surface type and a texture's name).
struct DragonTexture_s {
  uint8_t surface;
  const char* name;
};

constexpr DragonTexture_s kDragonTextures[] = {
    {18, "aid_texture_pinata_actor_animal_dragon_dirt"},
    {26, "aid_texture_pinata_actor_animal_dragon_gold"},
    {6, "aid_texture_pinata_actor_animal_dragon_grass"},
    {19, "aid_texture_pinata_actor_animal_dragon_grass"},
    {25, "aid_texture_pinata_actor_animal_dragon_grass"},
    {23, "aid_texture_pinata_actor_animal_dragon_water"},
    {24, "aid_texture_pinata_actor_animal_dragon_water"},
    {13, "aid_texture_pinata_actor_animal_dragon_water"},
    {16, "aid_texture_pinata_actor_animal_dragon_water"},
    {4, "aid_texture_pinata_actor_animal_dragon_sand"},
    {20, "aid_texture_pinata_actor_animal_dragon_snow"},
};
constexpr uint32_t kDragonTextureCount = sizeof(kDragonTextures) / sizeof(kDragonTextures[0]);

// The model switches a net sync create carries (0x820D5F70: nine entries of a word and the switch at +4).
constexpr uint8_t kNetSyncSwitches[] = {10, 11, 12, 13, 14, 15, 16, 17, 18};
constexpr uint32_t kNetSyncSwitchCount = sizeof(kNetSyncSwitches);

// The movement styles each dynamic movement attribute is worked out for (meWalkStyles 0x820E75BC, meSwimStyles
// 0x820E75C8): walking's tiptoe, walk and run, then swimming's walk and run.
constexpr uint32_t kWalkStyles[] = {1, 2, 3};
constexpr uint32_t kSwimStyles[] = {2, 3};
constexpr uint32_t kMovementWalk = 1;  // statsActorMovementType_e
constexpr uint32_t kMovementSwim = 2;
constexpr float kPercent = std::bit_cast<float>(0x3C23D70Au);  // 0.01 (0x820E62A4)

// The happy meter's events of company.
constexpr uint32_t kHappyEventAlone = 25;
constexpr uint32_t kHappyEventCompany = 26;
constexpr int32_t kHappyEventPriority = 32000;
constexpr float kCheeredFor = 10.0f;  // 0x8210A9F4

}  // namespace

// meGetSize(sizeInfo): the sizes of a pinata animal body and of its parameters (4152 and 1016 bytes on the guest).
static void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityBodyPinataAnimalInst_s);
  sizeInfo->parameters = sizeof(entityBodyPinataAnimalParams_s);
}
DETIP_NATIVE(sub_82382BC0, meGetSize);

namespace {

// mePersonaliseMovementAttributes(body): each walking and swimming style's anim speed maximum personalised: a random
// percentage between the stats' low and high for the style, of the style's maximum, never below its minimum; set in
// the body's initial speeds and its current speeds (as meSetMovementAnimSpeeds does, inlined). The percentages are
// the stats' 16 bit pairs: tiptoe, walk, an unused pair, run.
void mePersonaliseMovementAttributes(entityBodyPinataAnimalInst_s* body) {
  const stats::statsCommon_s* stats = JuiceStats(Actor(body));
  stats::statsActorMovementAnimSpeeds_s* speeds = &body->pinataBody.initialSpeeds;
  stats::statsActorMovementAnimSpeeds_s* copy = &body->pinataBody.currentSpeeds;
  // Retail quirk: a style outside 1 to 3 would keep the last range; the style tables hold none.
  uint32_t low = 0;
  uint32_t high = 0;
  auto setWalk = [](stats::statsActorMovementAnimSpeeds_s* table, uint32_t style, float min, float max) {
    if (style == 0 || style == 1) {
      table->walk.tiptoeAnimSpeedMin = min;
      table->walk.tiptoeAnimSpeedMax = max;
    }
    if (style == 0 || style == 2) {
      table->walk.walkAnimSpeedMin = min;
      table->walk.walkAnimSpeedMax = max;
    }
    if (style == 0 || style == 3) {
      table->walk.runAnimSpeedMax = max;
      table->walk.runAnimSpeedMin = min;
    }
  };
  auto setSwim = [](stats::statsActorMovementAnimSpeeds_s* table, uint32_t style, float min, float max) {
    if (style == 0 || style == 2) {
      table->swim.walkAnimSpeedMin = min;
      table->swim.walkAnimSpeedMax = max;
    }
    if (style == 0 || style == 3) {
      table->swim.runAnimSpeedMax = max;
      table->swim.runAnimSpeedMin = min;
    }
  };
  for (uint32_t pass = 0; pass < 2; ++pass) {
    const bool swim = pass == 1;
    const uint32_t* styles = swim ? kSwimStyles : kWalkStyles;
    const uint32_t count = swim ? 2u : 3u;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t style = styles[i];
      float min = 0.0f;
      float max = 0.0f;
      entityBodyPinata_meGetMovementAnimSpeeds(speeds, static_cast<int32_t>(style), &min, &max, swim ? kMovementSwim : kMovementWalk);
      // The personal speed percentages of the style: tiptoe, walk and run (the jog's are not read).
      const stats::statsActorMovementVariation_s& percents = stats::StatsAs<stats::statsActorCommon_s>(stats)->movement.db.speedVariation;
      switch (style) {
        case 1:
          low = percents._tiptoe.percentMin;
          high = percents._tiptoe.percentMax;
          break;
        case 2:
          low = percents._walk.percentMin;
          high = percents._walk.percentMax;
          break;
        case 3:
          low = percents._run.percentMin;
          high = percents._run.percentMax;
          break;
        default:
          break;
      }
      const float lowPercent = static_cast<float>(low);
      const float styleMax = max;
      const float styleMin = min;
      const float highPercent = static_cast<float>(high);
      const float percent = lowPercent + (highPercent - lowPercent) * RandomUnit();
      const float personal = (percent * styleMax) * kPercent;
      const float kept = std::max(personal, styleMin);
      if (swim) {
        setSwim(speeds, style, styleMin, kept);
        setSwim(copy, style, styleMin, kept);
      } else if (style <= 3) {
        setWalk(speeds, style, styleMin, kept);
        setWalk(copy, style, styleMin, kept);
      }
    }
  }
}
DETIP_NATIVE(sub_82383868, mePersonaliseMovementAttributes);

// meInstConstruct(body, params, fromStream): a new animal body: its movement attributes personalised, the feeling
// table's halo aids looked up once, its hit points, special ability (from its stats, with the model's colour
// displacement), colour cycle, a wild animal's interaction timer drawn at random, its texture variant, and its first
// state. Always succeeds.
int32_t meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  entityBodyPinataAnimalInst_s* body = reinterpret_cast<entityBodyPinataAnimalInst_s*>(inst);
  avatar::avatarInst_s* actor = Actor(body);
  body->health = 1.0f;
  body->numberOfTimesHealedByDoctor = 0;
  body->unknown_B58 = 0;
  body->unknown_B54 = 0;
  if (fromStream == 0) {
    mePersonaliseMovementAttributes(body);
    Flags(body)[kFlagResident] = 0;
    Flags(body)[kFlagWantResident] = 0;
    body->overrideCoughUpSweetTag = 1;
    body->stuckInWaterTimer = kStuckInWaterTime;
  }
  actor::actorBodyInst_s* actorBody = ActorBody(body);
  actorBody->_state.defaultStateId = kStateIdAnimal;
  actorBody->_state.initialStateId = kStateIdAnimal;
  if (!IsAid(entityBodyPinataAnimalFeelingRow(0)->haloAid)) {
    for (uint32_t feeling = 0; feeling < kAnimalFeelings; ++feeling) {
      entityBodyPinataAnimalFeeling_s* row = entityBodyPinataAnimalFeelingRow(feeling);
      if (gl::glStringCompare(row->haloName, "feeling_none") != 0) {
        game::gameAssetRefGetAidString(row->haloName, row->haloAid);
      }
    }
  }
  body->_impact.successivePokesRequired = 0;
  body->_impact.hitPoints = kHitPoints;
  body->_impact.successionTimer = 0.0f;
  entityBodyPinataAnimalSpecialAbility_s* ability = &body->_specialAbility;
  avatar::avatarInst_s* owner = Actor(body);
  const stats::statsCommon_s* stats = OwnStats(owner);
  // The ability exists when the stats name a special ability asset. Without stats the original reads that id at
  // guest address 0x5B8; natively the accessor answers for none.
  if (stats::statsAnimalGetSpecialAbilityAid(stats) != 0) {
    ability->hasSpecialAbility = 1;
    if (support::supportPinataSpecialAbilityGetAbilityId(owner) == kAbilityIdProducer) {
      ability->isProducer = 1;
    }
    ability->hasUnlimitedUses = stats::statsAnimalGetSpecialAbilityUnlimited(stats);
    const int32_t uses = stats::statsAnimalGetSpecialAbilityUses(stats);
    ability->maxUses = uses;
    ability->usageCount = uses;
    ability->canUseAutomatically = stats::statsAnimalGetSpecialAbilityAutomatic(stats);
    model::modelInst_s* model = owner->_model.draw;
    const int32_t displacement = model != nullptr ? gl::glModelGetDoesColourDisplacementNameExist(model, kNameSpecialAbility) : 0;
    ability->hasColourDisplacement = displacement;
    ability->displacementMode = 0;
    if (displacement != 0) {
      entityBodyPinataAnimalSpecialAbility_meSetDisplacementMode(ability, kDisplacementPulse);
    }
  } else {
    ability->hasSpecialAbility = 0;
  }
  entityBodyPinataAnimalColourCycleConstruct(&body->_colourCycle, actor);
  support::supportPinataAnimalTricksIsTrickPerformer(Actor(body));  // its answer unused
  if (actor->_pinata.tagClass == kTagClassWild) {
    const float delay = stats::statsAnimalGetInteractionDelay(JuiceStats(actor));
    body->growUpTimer = (RandomUnit() * kInteractSpread + 1.0f) * delay;
  } else {
    body->growUpTimer = 0.0f;
  }
  body->loadBalanceKey = 0;
  body->interactLoadBalanceKey = 0;
  body->variantColour = -1;
  body->isSpeciesAlone = 0;
  if (actor->_pinata.tagClass == kTagClassWild) {
    const uint32_t variant = stats::statsAnimalGetTextureVariant(OwnStats(actor));
    if (variant != 0) {
      support::supportPinataAnimalSetTextureVariant(actor, body, variant);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_82382D68, meInstConstruct);

// meInstDestruct(body): a wild animal's texture override freed and its texture closed (the dragon's own pair for a
// dragon, the texture variant's for the others); the chameleon has its own clean up. A resident's are kept.
void meInstDestruct(obj::objInst_s* inst) {
  entityBodyPinataAnimalInst_s* body = reinterpret_cast<entityBodyPinataAnimalInst_s*>(inst);
  avatar::avatarInst_s* actor = Actor(body);
  if (actor->_pinata.tagClass != kTagClassWild) {
    return;
  }
  const int32_t tag = actor->_pinata.tag;
  if (tag == kTagChameleon) {
    support::supportPinataAnimalDinosaurReleaseTextures(actor);
    return;
  }
  entityBodyPinataAnimalInst_s* own = BodyOfActor(actor);
  entityBodyPinataAnimalDragonTexture_s& texture = own->textures[tag == kTagDragon ? kAnimalTextureDragon : kAnimalTextureVariant];
  gl::glModelTexOverride_s* texOverride = texture.texOverride;
  if (texOverride != nullptr) {
    gl::glModelTexOverrideReplaceTexture(texOverride, nullptr, 0);
    gl::glMemFree(texOverride);
    texture.texOverride = nullptr;
  }
  if (texture.data != nullptr) {
    asset::assetManCloseData(texture.data);
    texture.data = nullptr;
  }
}
DETIP_NATIVE(sub_82382FF8, meInstDestruct);

// A load balance key taken from the scene's counter (1 to 127, wrapping to 1) when the body has none yet.
void TakeKey(uint8_t& key, avatar::avatarInst_s* actor, uint32_t counter) {
  if (key != 0) {
    return;
  }
  uint8_t* counters = PinataOf(actor->scene)->flags;
  if (key != 0) {
    return;
  }
  key = counters[counter];
  const uint32_t next = (counters[counter] + 1u) & 0xFFu;
  counters[counter] = static_cast<uint8_t>(next);
  if (next > 127) {
    counters[counter] = 1;
  }
}

// mePreAnimUpdate(body, pad): the pinata body's update, then the animal's: its load balance keys taken from the
// scene's counters, its feelings, the hit point timer, special ability, colour cycle, pulse and tricks timer, and a
// young animal's interaction check (or a resident adult's lifecycle), and its burn timer. The feeling icons show while
// the actor may mate (pinataactorInst_s +0xE30, which stage 1 calls the icons' switch).
void mePreAnimUpdate(actor::actorBodyInst_s* actorBody, pad::padInfo_s* pad) {
  entityBodyPinataAnimalInst_s* body = AnimalOf(actorBody);
  avatar::avatarInst_s* actor = Actor(body);
  _entityBodyPinataPreAnimUpdate(actorBody, pad);
  TakeKey(body->loadBalanceKey, actor, 5);
  TakeKey(body->interactLoadBalanceKey, actor, 2);
  avatar::avatarInst_s* owner = Actor(body);
  const uint32_t showIcons = PinataActorPart(owner)->canMate;
  for (uint32_t feeling = 0; feeling < kAnimalFeelings; ++feeling) {
    entityBodyPinataAnimalFeelings_meUnitPreAnimUpdate(body, owner, &body->_feelings.units[feeling], feeling, showIcons);
  }
  if (IsSet(body->_impact.successionTimer)) {
    if (RunDown(body->_impact.successionTimer, Actor(body)) == 0.0f) {
      body->_impact.hitPoints = kHitPoints;
      body->_impact.successivePokesRequired = 0;
    }
  }
  entityBodyPinataAnimalSpecialAbilityPreAnimUpdate(body);
  entityBodyPinataAnimalColourCyclePreAnimUpdate(&body->_colourCycle, actor);
  entityBodyPinataAnimalPulsePreAnimUpdate(body);
  entityBodyPinataAnimalTricks_s* tricks = &body->_tricks;
  avatar::avatarInst_s* performer = Actor(body);
  if (tricks->timerDisabled == 0 && support::supportPinataAnimalTricksIsTrickPerformer(performer) != 0 && IsSet(tricks->trickRequestedTimer)) {
    RunDown(tricks->trickRequestedTimer, performer);
  }
  if (actor->_pinata.isMature == 0) {
    if (IsSet(body->growUpTimer)) {
      RunDown(body->growUpTimer, actor);
    }
    if (((SceneTick(actor) ^ body->interactLoadBalanceKey) & 0x3Fu) == 0 && !(body->growUpTimer > 0.0f)) {
      const pinatajuice::pinatajuiceInst_s& juice = PinataActorPart(actor)->juice;
      const requirements::requirementsManagerUnit_s* requirements = juice.requirementsUnit;
      const requirements::reqAnimal_Structure_s* interaction = requirements != nullptr ? requirements->requirements[kRequirementInteraction].get() : nullptr;
      if (requirements == nullptr || interaction == nullptr || requirements::requirementsMet(juice.garden, interaction, nullptr, 0, actor, nullptr) != 0) {
        Flags(body)[kFlagMayInteract] = 1;
      }
    }
  } else if (Flags(body)[kFlagResident] != 0) {
    entityBodyPinataAnimalLifecycleTick(body, &body->_lifecycle);
  }
  if (IsSet(body->burnTimer)) {
    RunDown(body->burnTimer, actor);
  }
}
DETIP_NATIVE(sub_823830D8, mePreAnimUpdate);

// mePostAnimBuild(body): on its ticks, a wild or resident animal that may not become resident and is free to interact
// is told so; a frowning animal whose model has no frown switch set gets its frown blend shapes; then the pinata
// body's post anim build. The frown is the impact's pokes count (stage 1 names the word the frown).
void mePostAnimBuild(actor::actorBodyInst_s* actorBody) {
  entityBodyPinataAnimalInst_s* body = AnimalOf(actorBody);
  avatar::avatarInst_s* actor = Actor(body);
  if (((SceneTick(actor) ^ body->loadBalanceKey) & 0x3Fu) == 0) {
    const uint32_t mode = actor->_pinata.tagClass;
    if (mode == kTagClassWild || mode == kTagClassResident) {
      entityBodyPinataAnimalInst_s* own = BodyOfActor(actor);
      if (own != nullptr && Flags(own)[kFlagWantResident] == 0 && support::supportPinataMsg_Send_IsAvailableForInteraction(actor) != 0) {
        obj::objMsg_s msg{kMsgInteraction};
        SendMsg(actor, &msg);
      }
    }
  }
  if (body->_impact.successivePokesRequired != 0) {
    avatar::avatarInst_s* avatar = Actor(body);
    model::modelInst_s* model = avatar->_model.draw;
    const uint32_t frown = model != nullptr ? (gl::glModelGetSwitchStates(model)[kFrownSwitchByte] & 3u) : 0u;
    if (frown == 0) {
      support::supportPinataAnimalSetBlendShapesForFrown(avatar);
    }
  }
  _entityBodyPinataPostAnimBuild(actorBody);
}
DETIP_NATIVE(sub_82383350, mePostAnimBuild);

// The "SpecialAbility" colour displacement layer blended in by amount and the "default" layer out by as much.
void BlendSpecialAbility(avatar::avatarInst_s* avatar, float amount) {
  if (avatar->_model.draw != nullptr) {
    gl::glModelSetColourDisplacementBlendByName(avatar->_model.draw, kNameSpecialAbility, amount);
  }
  if (avatar->_model.draw != nullptr) {
    gl::glModelSetColourDisplacementBlendByName(avatar->_model.draw, kNameDefault, 1.0f - amount);
  }
}

// meInstDraw(body, flags): the special ability's colour displacement blended in while the animal has no variant
// colour, the colour cycle drawn, then the pulse's colour blended the same way while it runs.
void meInstDraw(actor::actorBodyInst_s* actorBody, [[maybe_unused]] uint32_t flags) {
  entityBodyPinataAnimalInst_s* body = AnimalOf(actorBody);
  avatar::avatarInst_s* actor = Actor(body);
  const entityBodyPinataAnimalSpecialAbility_s& ability = body->_specialAbility;
  if (ability.hasSpecialAbility != 0 && ability.hasColourDisplacement != 0 && !(body->variantColour > -1)) {
    avatar::avatarModelClearColourDisplacement(actor);
    BlendSpecialAbility(actor, ability.displacementBlend);
  }
  entityBodyPinataAnimalColourCycleDraw(&body->_colourCycle, actor);
  if (body->_pulse.pulseActive != 0) {
    // The original takes the avatar back from avatarModelClearColourDisplacement's r3, which it leaves as the avatar.
    avatar::avatarInst_s* avatar = Actor(body);
    avatar::avatarModelClearColourDisplacement(avatar);
    BlendSpecialAbility(avatar, body->_pulse.colourAmount);
  }
}
DETIP_NATIVE(sub_82383448, meInstDraw);

}  // namespace

// entityBodyPinataAnimalClassFuncGet(): the pinata animal body's function table, filled on the first call:
// entityBodyPinataClassFuncInit's, with its own slots.
obj::objFunc_s* entityBodyPinataAnimalClassFuncGet() {
  ClassFuncTable<entityBodyPinataFunc_s>& table = AnimalFuncs();
  if (!table.ready) {
    entityBodyPinataFunc_s* funcs = table.funcs;
    entityBodyPinataClassFuncInit(funcs);
    funcs->body.obj.getSize = meGetSize;
    funcs->body.obj.constructor = meInstConstruct;
    funcs->body.obj.destructor = meInstDestruct;
    funcs->body.preAnimUpdate = mePreAnimUpdate;
    funcs->body.postAnimBuild = mePostAnimBuild;
    funcs->body.draw = meInstDraw;
    funcs->body.obj.message = entityBodyPinataAnimalMessageHandler;
    table.ready = true;
  }
  return &table.funcs->body.obj;
}
DETIP_NATIVE(sub_82382BD8, entityBodyPinataAnimalClassFuncGet);

// entityBodyPinataAnimalInitDataTable(): the animal body's three net pack instances over their entries (netPackInstInit,
// inlined): the live create's two keys, the fourteen initial speeds and the version 2 create's two keys.
void entityBodyPinataAnimalInitDataTable() {
  entityBodyPinataAnimalNetSyncInitPacks();
}
DETIP_NATIVE(sub_82382C80, entityBodyPinataAnimalInitDataTable);

// entityBodyPinataAnimalSetIsWildcard(body, isWildcard): the juice's wildcard value from the wildcard parameters'
// bonus, the wildcard state stored, and the model's switch set. The original keeps isWildcard's word in the float it
// saves as wildcardSwitchId, and sets the word it saves as isWildcard.
void entityBodyPinataAnimalSetIsWildcard(entityBodyPinataAnimalInst_s* body, uint32_t isWildcard) {
  uint8_t aid[asset::kAidSize] = {};
  game::gameAssetRefGetAid("wildcardParams", aid);
  const auto* params = static_cast<const entityBodyPinataWildcardParams_s*>(asset::assetManOpen_821D1CD0(aid));
  avatar::avatarInst_s* actor = Actor(body);
  if (params != nullptr) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
    const float bonus = params->valueBonus;
    const float value = juice->extraValueBreakdown.multiply[kJuiceValueWildcard];
    pinatajuice::pinatajuiceSetValueMultiplier(juice, kJuiceValueWildcard, value * bonus);
    asset::assetManCloseData(params);
  }
  body->wildcardSwitchId = std::bit_cast<float>(isWildcard);
  body->isWildcard = 1;
  model::modelInst_s* model = actor->_model.draw;
  if (model != nullptr) {
    SetModelSwitch(model, isWildcard, 1);
  }
}
DETIP_NATIVE(rex_entityBodyPinataAnimalSetIsWildcard_82383538, entityBodyPinataAnimalSetIsWildcard);

// entityBodyPinataAnimalSetVariantColour(body, colour): the variant colour stored, the juice's basic value set to the
// animal's cost with it, and the colour sent to the other boxes unless the running session holds it back.
void entityBodyPinataAnimalSetVariantColour(entityBodyPinataAnimalInst_s* body, int32_t colour) {
  avatar::avatarInst_s* actor = Actor(body);
  body->variantColour = colour;
  const int32_t cost = entityBodyPinataAnimalGetBasicCost(body);
  pinatajuice::pinatajuiceSetBasicValue(JuiceOf(actor), cost);
  if (!SessionLetsSend()) {
    return;
  }
  pinataactor::pinataactorNetSyncSendVariantColour(actor, colour);
}
DETIP_NATIVE(rex_entityBodyPinataAnimalSetVariantColour_82383600, entityBodyPinataAnimalSetVariantColour);

// entityBodyPinataAnimalGetBasicCost(body): a wild animal's cost: its stats' basic cost, or the cost of its variant
// colour, three quarters of it (at least 1) while it is younger than half. Others cost the basic cost.
int32_t entityBodyPinataAnimalGetBasicCost(entityBodyPinataAnimalInst_s* body) {
  avatar::avatarInst_s* actor = Actor(body);
  const stats::statsCommon_s* stats = JuiceStats(actor);
  const uint32_t mode = actor->_pinata.tagClass;
  int32_t cost = stats::statsAnimalGetBasicCost(stats);
  if (mode != kTagClassWild) {
    return cost;
  }
  const int32_t colour = body->variantColour;
  if (colour >= 0) {
    for (uint32_t i = 0; i < 3; ++i) {
      if (static_cast<uint32_t>(colour) == stats::statsActorAnimalGetVariantColour(stats, i)) {
        cost = stats::statsAnimalGetVariantCost(stats, i);
        break;
      }
    }
  }
  if (!(actor->_pinata.age < 0.5f)) {
    return cost;
  }
  const float young = static_cast<float>(cost) * 0.75f;
  const uint32_t reduced = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(young));
  return reduced != 0 ? static_cast<int32_t>(reduced) : 1;
}
DETIP_NATIVE(sub_823837A0, entityBodyPinataAnimalGetBasicCost);

namespace {

// meIsAnimalInValid(context, candidate): the extra test of the company search: 1 (kept) for a candidate that is
// neither wild nor resident, or has no body or one that wants to be resident; 0 otherwise.
int32_t meIsAnimalInValid([[maybe_unused]] void* context, avatar::avatarInst_s* candidate) {
  const uint32_t mode = candidate->_pinata.tagClass;
  if (mode != kTagClassWild && mode != kTagClassResident) {
    return 1;
  }
  entityBodyPinataAnimalInst_s* body = BodyOfActor(candidate);
  if (body == nullptr || Flags(body)[kFlagWantResident] != 0) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82383D30, meIsAnimalInValid);

// meUpdateDynamicMovementAttributes(movement, actor, body, movementType, style, young, oldAged): a style's anim speed
// range from the body's initial speeds, the maximum scaled by the stats' young (by age) and old aged percentages and
// kept above the minimum, set in the body's current speeds.
void meUpdateDynamicMovementAttributes(const stats::statsActorMovement_s* movement, avatar::avatarInst_s* actor, entityBodyPinataAnimalInst_s* body, uint32_t movementType, uint32_t style, uint32_t young, uint32_t oldAged) {
  float maxSpeed = 0.0f;
  float minSpeed = 0.0f;
  if (movementType <= 4) {
    entityBodyPinata_meGetMovementAnimSpeeds(&body->pinataBody.initialSpeeds, static_cast<int32_t>(style), &minSpeed, &maxSpeed, movementType);
  }
  float scale = 1.0f;
  if (young != 0) {
    // The baby's speed percentages of the movement's speed variation.
    const stats::statsActorMovementVariation_s& percents = movement->db.speedVariation;
    const float youngMin = static_cast<float>(percents._baby.percentMin);
    const float youngMax = static_cast<float>(percents._baby.percentMax);
    const float age = static_cast<float>(support::supportPinataMsg_Send_GetAge(actor));
    const float mapped = ml::mlMap(age, 0.0f, 1.0f, youngMin, youngMax);
    scale = mapped * kPercent + 1.0f;
  }
  if (oldAged != 0) {
    // The old aged speed percentages.
    const stats::statsActorMovementVariation_s& percents = movement->db.speedVariation;
    const float oldMin = static_cast<float>(percents._old.percentMin);
    const float oldMax = static_cast<float>(percents._old.percentMax);
    const float mapped = ml::mlMap(0.0f, 0.0f, 1.0f, oldMin, oldMax);
    scale *= mapped * kPercent;
  }
  const float scaled = scale * maxSpeed;
  const float low = minSpeed;
  const float high = std::max(low, scaled);
  entityBodyPinata_meSetMovementAnimSpeeds(&body->pinataBody.currentSpeeds, static_cast<int32_t>(movementType), style, low, high);
}
DETIP_NATIVE(sub_82383D68, meUpdateDynamicMovementAttributes);

}  // namespace

// _entityBodyPinataAnimalUpdateDynamicMovementAttributes(body): the movement attributes that change with the animal
// worked out again: three walking styles and two swimming ones, for a young animal and an old aged one (lifecycle mode
// 3).
void _entityBodyPinataAnimalUpdateDynamicMovementAttributes(entityBodyPinataAnimalInst_s* body) {
  avatar::avatarInst_s* actor = Actor(body);
  const stats::statsCommon_s* stats = StatsOfJuice(JuiceOf(actor));
  const stats::statsActorMovement_s* movement = stats != nullptr ? &stats::StatsAs<stats::statsActorCommon_s>(stats)->movement : nullptr;
  const uint32_t young = actor->_pinata.isMature == 0 ? 1u : 0u;
  const uint32_t oldAged = body->_lifecycle.mode == kLifecycleOldAged ? 1u : 0u;
  for (const uint32_t style : kWalkStyles) {
    meUpdateDynamicMovementAttributes(movement, actor, body, kMovementWalk, style, young, oldAged);
  }
  for (const uint32_t style : kSwimStyles) {
    meUpdateDynamicMovementAttributes(movement, actor, body, kMovementSwim, style, young, oldAged);
  }
}
DETIP_NATIVE(sub_82383C60, _entityBodyPinataAnimalUpdateDynamicMovementAttributes);

// entityBodyPinataAnimalDragonTexture_Serialise(stream, dragonTexture): the dragonTexture (136 bytes): textureAid, an
// asset id kept as its text.
int32_t entityBodyPinataAnimalDragonTexture_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalDragonTexture_s* dragonTexture) {
  using namespace serialise;
  constexpr uint32_t kNodeAssetIdText = 1001;
  SetSize<entityBodyPinataAnimalDragonTexture_s>(stream);
  if (serialiseStreamRW_BeginStructureX(stream, dragonTexture->textureAid, "textureAid", kNodeAssetIdText, 1) != 0) {
    audio::assetIdText_Serialise(stream, dragonTexture->textureAid);
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return 1;
    }
  }
  serialiseStreamRW_Failed(stream, dragonTexture->textureAid, kAidTextSize);
  return 1;
}
DETIP_NATIVE(sub_82384B78, entityBodyPinataAnimalDragonTexture_Serialise);

// entityBodyPinataAnimalSetNetSyncSwitches(actor, values): the nine model switches a net sync create carries set from
// values (a word each, its low byte used), while the actor has a model.
void entityBodyPinataAnimalSetNetSyncSwitches(avatar::avatarInst_s* actor, const uint32_t* values) {
  for (uint32_t i = 0; i < kNetSyncSwitchCount; ++i) {
    model::modelInst_s* model = actor->_model.draw;
    const uint32_t value = values[i];
    const uint32_t index = kNetSyncSwitches[i];
    if (model != nullptr) {
      SetModelSwitch(model, index, value);
    }
  }
}
DETIP_NATIVE(sub_82559CF0, entityBodyPinataAnimalSetNetSyncSwitches);

// entityBodyPinataAnimalDragonSetupTextures(actor, surface): the dragon's texture for the surface it stands on (the
// last matching entry, the first one when none does) copied into its body and applied.
void entityBodyPinataAnimalDragonSetupTextures(avatar::avatarInst_s* actor, uint32_t surface) {
  uint32_t found = 0;
  for (uint32_t i = 0; i < kDragonTextureCount; ++i) {
    if (kDragonTextures[i].surface == (surface & 0xFFu)) {
      found = i;
    }
  }
  entityBodyPinataAnimalDragonTexture_s* texture = &BodyOfActor(actor)->textures[kAnimalTextureDragon];
  libcmt::strncpy_s(texture->textureAid, kAidTextSize, kDragonTextures[found].name, kAidTextSize - 1);
  entityBodyPinataAnimalDragonApplyOverrideTextures(actor, texture);
}
DETIP_NATIVE(sub_82559D88, entityBodyPinataAnimalDragonSetupTextures);

// entityBodyPinataAnimalDragonGetTextureIndex(actor): the entry of the dragon texture table the body's texture name
// is, 0 when it is none of them.
uint32_t entityBodyPinataAnimalDragonGetTextureIndex(avatar::avatarInst_s* actor) {
  const char* name = BodyOfActor(actor)->textures[kAnimalTextureDragon].textureAid;
  for (uint32_t i = 0; i < kDragonTextureCount; ++i) {
    if (gl::glStringCompare(name, kDragonTextures[i].name) == 0) {
      return i;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82559E20, entityBodyPinataAnimalDragonGetTextureIndex);

// entityBodyPinataAnimalDragonApplyOverrideTextures(actor, texture): a "swap" texture override on the model replaced
// by the named texture; the model reflects colour only for the gold dragon's texture. Retail quirk: when the texture
// does not open, the override is let go only when there is none (the test is the wrong way round), so a made override
// stays.
void entityBodyPinataAnimalDragonApplyOverrideTextures(avatar::avatarInst_s* actor, entityBodyPinataAnimalDragonTexture_s* texture) {
  model::modelInst_s* model = actor->_model.draw;
  texture->texOverride = gl::glModelTexOverrideAlloc(model, "swap");
  void* data = asset::assetManOpen(texture->textureAid);
  texture->data = data;
  bool named = false;
  if (data != nullptr) {
    gl::glModelTexOverrideReplaceTexture(texture->texOverride, data, 0);
    named = true;
  } else {
    if (texture->texOverride == nullptr) {
      scene::sceneMainPinataStallUntilGraphicsThreadIdle(actor->scene);
      gl::glModelTexOverride_s* texOverride = texture->texOverride;
      gl::glModelTexOverrideReplaceTexture(texOverride, nullptr, 0);
      gl::glMemFree(texOverride);
      texture->texOverride = nullptr;
    }
    texture->data = nullptr;
    named = asset::assetIdIsEqual(texture->textureAid, "") == 0 && IsAid(texture->textureAid);
  }
  if (named && gl::glStringCompare(texture->textureAid, kNameDragonGold) == 0) {
    *gl::glModelGetEnableReflectedColour(model) = 1;
    return;
  }
  *gl::glModelGetEnableReflectedColour(model) = 0;
}
DETIP_NATIVE(sub_82559E98, entityBodyPinataAnimalDragonApplyOverrideTextures);

// entityBodyPinataAnimalCheckForOtherAnimals(body): looks for another animal of the same tag in the garden
// (meFindClose, its extra test meIsAnimalInValid). With none the happy meter records the animal is alone and the alone
// flag is set; with one, an animal that was alone is cheered for 10 seconds and records it has company. Returns
// nonzero (the original's r3 is an address).
uint32_t entityBodyPinataAnimalCheckForOtherAnimals(entityBodyPinataAnimalInst_s* body) {
  avatar::avatarInst_s* actor = Actor(body);
  const scene::scenePinataSearchFlags_s flags{0, scene::kSearchLocationGarden, 0};
  const int32_t tag = actor->_pinata.tag;
  app::appScene_s* scene = actor->scene;
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  const uint32_t type = scene::scenePinataClassType(tagClass);
  float distance = 0.0f;
  avatar::avatarInst_s* found = scene::meFindClose(scene, actor, nullptr, type == 1 ? 1u : 0u, scene::meMatchPinataTag, &tag, &flags, 0, 0.0f, &distance, 1, meIsAnimalInValid, nullptr, nullptr);
  if (found == nullptr) {
    entityBodyPinataAddHappyMeterEvent(&body->pinataBody, &body->pinataBody._happyMeter, kHappyEventAlone, kHappyEventPriority);
    body->isSpeciesAlone = 1;
    return 1;
  }
  if (body->isSpeciesAlone == 0) {
    return 1;
  }
  support::supportPinataMsg_Send_SetCheered(actor, kCheeredFor, nullptr);
  entityBodyPinataAddHappyMeterEvent(&body->pinataBody, &body->pinataBody._happyMeter, kHappyEventCompany, kHappyEventPriority);
  return 1;
}
DETIP_NATIVE(sub_82383680, entityBodyPinataAnimalCheckForOtherAnimals);

// entityBodyPinataAnimalInst_Serialise(stream, body): the animal body (4152 bytes): its feelings, impact, lifecycle
// and special ability, how scared it is and of whom, its health, floor colour, growth and wildcard state, variant
// colour, the dragon's and dino's textures, its rival and cheer targets, timers, colour cycle, pulse, tricks and fight
// record. Returns 1.
int32_t entityBodyPinataAnimalInst_Serialise(serialise::serialiseStream_s* stream, entityBodyPinataAnimalInst_s* body) {
  using namespace serialise;
  constexpr uint32_t kNodeFeelings = 0xFFFF84D2u;
  constexpr uint32_t kNodeImpact = 0xFFFF84D4u;
  constexpr uint32_t kNodeLifecycle = 0xFFFF84D5u;
  constexpr uint32_t kNodeSpecialAbility = 0xFFFF84D6u;
  constexpr uint32_t kNodeColourCycle = 0xFFFF84D7u;
  constexpr uint32_t kNodePulse = 0xFFFF84D8u;
  constexpr uint32_t kNodeTricks = 0xFFFF84D9u;
  constexpr uint32_t kNodeDragonTexture = 34001;
  static constexpr const char* kTextureNames[kAnimalTexturesSaved] = {"dragonTexture", "dinoHeadTexture", "dinoBodyTexture", "dinoTailTexture", "dinoHeadIncandescenceTexture", "dinoBodyIncandescenceTexture", "dinoTailIncandescenceTexture"};
  SetSize<entityBodyPinataAnimalInst_s>(stream);
  SerialiseMember(stream, &body->_feelings, "feelings", kNodeFeelings, 1, entityBodyPinataAnimalFeelings_Serialise);
  SerialiseMember(stream, &body->_impact, "impact", kNodeImpact, 1, entityBodyPinataAnimalImpact_Serialise);
  SerialiseMember(stream, &body->_lifecycle, "lifecycle", kNodeLifecycle, 1, entityBodyPinataAnimalLifecycle_Serialise);
  SerialiseMember(stream, &body->_specialAbility, "specialAbility", kNodeSpecialAbility, 1, entityBodyPinataAnimalSpecialAbility_Serialise);
  RWFloat(stream, &body->scaredPanicLimit, "scaredPanicLimit");
  SerialiseMember(stream, &body->scaredWp, "scaredWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWPointer(stream, &body->scarerAvatar, "scarerAvatar");
  RWFloat(stream, &body->health, "health");
  RWInt(stream, &body->numberOfTimesHealedByDoctor, "numberOfTimesHealedByDoctor");
  SerialiseSubStructure(stream, &body->floorColour, "floorColour", [&] {
    SetSize<entityBodyPinataAnimalFloorColour_s>(stream);
    RWFloat(stream, &body->floorColour.r, "r");
    RWFloat(stream, &body->floorColour.g, "g");
    RWFloat(stream, &body->floorColour.b, "b");
  });
  RWFloat(stream, &body->growUpTimer, "growUpTimer");
  RWBool(stream, &body->isSpeciesAlone, "isSpeciesAlone");
  RWBool(stream, &body->isWildcard, "isWildcard");
  RWFloat(stream, &body->wildcardSwitchId, "wildcardSwitchId");
  RWBool(stream, &body->readyToProduce, "readyToProduce");
  RWInt(stream, &body->variantColour, "variantColour");
  for (uint32_t i = 0; i < kAnimalTexturesSaved; ++i) {
    SerialiseMember(stream, &body->textures[i], kTextureNames[i], kNodeDragonTexture, 1, entityBodyPinataAnimalDragonTexture_Serialise);
  }
  RWPointer(stream, &body->rivalTarget, "rivalTarget");
  RWPointer(stream, &body->cheerTarget, "cheerTarget");
  RWFloat(stream, &body->stuckInWaterTimer, "stuckInWaterTimer");
  SerialiseMember(stream, &body->_colourCycle, "colourCycle", kNodeColourCycle, 1, entityBodyPinataAnimalColourCycle_Serialise);
  RWFloat(stream, &body->burnTimer, "burnTimer");
  SerialiseMember(stream, &body->_pulse, "pulse", kNodePulse, 1, entityBodyPinataAnimalPulse_Serialise);
  SerialiseMember(stream, &body->_tricks, "tricks", kNodeTricks, 1, entityBodyPinataAnimalTricks_Serialise);
  RWTag(stream, &body->overrideCoughUpSweetTag, "overrideCoughUpSweetTag");
  RWInt(stream, &body->fightsWonThisLevelCount, "fightsWonThisLevelCount");
  RWIntLeaveSuccess(stream, &body->fightLevel, "fightLevel");
  return 1;
}
DETIP_NATIVE(sub_82383EA8, entityBodyPinataAnimalInst_Serialise);

// The animal body's instance serialiser by its class node type.
void entityBodyPinataAnimalSerialiseInstall() {
  constexpr uint32_t kClassNodeTypeBase = 10000;
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + static_cast<uint32_t>(kDefIdEntityBodyPinataAnimal)), serialise::SerialiseFuncOf<entityBodyPinataAnimalInst_s, entityBodyPinataAnimalInst_Serialise>);
}

}  // namespace detip::native::entity
