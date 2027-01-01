// entity_strategy_pinata_animal_id_helpergiveprop, native: the HelperGiveProp strategy: a helper gives the player a
// prop.

#include <bit>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_strategy/entity_strategy_support_id06.h"
#include "game/scene/scene_pinata_types.h"
#include "game/stats/stats.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id06;

namespace {

constexpr int32_t kStrategyIdHelperGiveProp = 1121;

constexpr int32_t kSubStateDone = 43;
constexpr int32_t kSubStateLoad = 98;  // loading the prop's assets
constexpr int32_t kSubStateGive = 104;
constexpr int32_t kSubStateTakeBack = 137;
constexpr int32_t kSubStateWait = 151;

constexpr float kGiveTime = 10.0f;     // 0x8210A9F4
constexpr float kTakeBackTime = 8.0f;  // 0x82152408
constexpr float kWaitTime = 5.0f;      // 0x820E6E90

// The props a helper gives (0x82BD3AEC on, 16 bytes each): a tag and the names of the prop's default anim and its
// events. The fourth entry is the guest's next data, which index 3 (the index's value at start) reads.
struct PropEntry {
  uint32_t unknown_00;
  int32_t tag;
  const char* anim;
  const char* animEvents;
};

constexpr PropEntry kProps[] = {
    {0, 803, "aid_anim_pinata_avatar_prop_journal_givejournal", "aid_animevents_pinata_avatar_prop_journal_givejournal"},
    {1, 804, "aid_anim_pinata_avatar_prop_spade_givespade", "aid_animevents_pinata_avatar_prop_spade_givespade"},
    {2, 805, "aid_anim_pinata_avatar_prop_sweet_givesweet", "aid_animevents_pinata_avatar_prop_sweet_givesweet"},
    {1, 0, nullptr, nullptr},
};

// The index of the prop given (0x82BD3A44, guest .data).
uint32_t gPropIndex = 3;

// The current prop's entry.
const PropEntry& CurrentProp() {
  return kProps[gPropIndex];
}

// The idle timer (+4940) run down by the actor's step when it is set: true when it just ran out.
bool TimerRanOut(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  if (std::bit_cast<uint32_t>(strategy->idTimer) == 0) {
    return false;
  }
  return RunDown(&strategy->idTimer, actor) == 0.0f;
}

// The pinata workspace's cursors of the avatar's scene as the cursor module lays them out (cursorMain_s over the scene's
// scenePinataCursorTargets_s), or null outside a scene.
cursor::cursorMain_s* SceneCursors(avatar::avatarInst_s* avatar) {
  app::appScene_s* scene = avatar->scene;
  return scene != nullptr ? reinterpret_cast<cursor::cursorMain_s*>(scene::appSceneGetPinataCursorTargets(scene)) : nullptr;
}

}  // namespace

uint32_t& entityStrategyPinataAnimalIdHelperGivePropIndex() {
  return gPropIndex;
}

// meDestroyProp(strategy): the prop the helper gives leaves its scene's cursor ignore list and, unless it is already in
// the delete list, its parent and the scene; it is forgotten.
static void meDestroyProp(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* prop = strategy->_helperGiveProp.prop;
  if (prop == nullptr) {
    return;
  }
  cursor::cursorMainRemoveAvatarFromIgnoreList(SceneCursors(prop), prop);
  avatar::avatarInst_s* avatar = strategy->_helperGiveProp.prop;
  if (static_cast<ds::dsLinkedListNode_s*>(avatar->deleteListNode.prevPtr) == nullptr) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
    scene::meRemoveInst(avatar);
  }
  strategy->_helperGiveProp.prop = nullptr;
}
DETIP_NATIVE(sub_8246B010, meDestroyProp);

// meCreateProp(strategy): the current prop made at the helper's position and turn, its assets' unit freed, its default
// anims set from the entry's names, and put at the head of the cursor's target list.
static void meCreateProp(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  mlVec pos;
  ml::mlRot_s rot;
  avatar::avatarPosGet(actor, &pos);
  avatar::avatarRotGetPYR(actor, &rot);
  const PropEntry& entry = CurrentProp();
  char animName[128];
  char eventsName[128];
  CopyName(animName, sizeof(animName), entry.anim);
  CopyName(eventsName, sizeof(eventsName), entry.animEvents);
  strategy->_helperGiveProp.prop = spawn::spawn_supportPinataCreateGeneral(actor->scene, &pos, &rot, 1.0f, entry.tag, 0.0f, 0u);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&strategy->propLoadUnit.unit);
  uint8_t eventsAid[8];
  uint8_t animAid[8];
  asset::statsCommonGetStatsAidFromTag(eventsName, eventsAid);
  asset::statsCommonGetStatsAidFromTag(animName, animAid);
  avatar::avatarAnimSetAnimDefault(strategy->_helperGiveProp.prop, animAid, eventsAid);
  // Retail quirk: the helper is stored as the node's owner cursor (the original passes it in r5, and 0 in r6, unread).
  cursor::cursorMain_s* cursors = SceneCursors(actor);
  cursor::cursorTargetListAddAvatarToHead(cursors->ignoreLists[0], strategy->_helperGiveProp.prop, reinterpret_cast<cursor::cursorInst_s*>(actor));
}
DETIP_NATIVE(sub_8246AF00, meCreateProp);

// entityStrategyPinataAnimalIdHelperGivePropCanDo(strategy): 1 while the selector's next strategy is HelperGiveProp
// (1121), else 0.
float entityStrategyPinataAnimalIdHelperGivePropCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_selector.priorityNextStrategy == kStrategyIdHelperGiveProp ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8246A950, entityStrategyPinataAnimalIdHelperGivePropCanDo);

// entityStrategyPinataAnimalIdHelperGivePropInit(strategy): the giving starts (sub state 98).
void entityStrategyPinataAnimalIdHelperGivePropInit(entityStrategyPinataAnimalInst_s* strategy) {
  entityStrategyPinataAnimalIdHelperGiveProp_meSetSubState(strategy, kSubStateLoad);
}
DETIP_NATIVE(sub_8246A978, entityStrategyPinataAnimalIdHelperGivePropInit);

// entityStrategyPinataAnimalIdHelperGivePropRelease(strategy): the prop destroyed, the sub state cleared.
void entityStrategyPinataAnimalIdHelperGivePropRelease(entityStrategyPinataAnimalInst_s* strategy) {
  meDestroyProp(strategy);
  strategy->subState = 0;
}
DETIP_NATIVE(sub_8246A980, entityStrategyPinataAnimalIdHelperGivePropRelease);

// entityStrategyPinataAnimalIdHelperGivePropTick(strategy): the prop turns with the helper. 151 waits, then loads the
// prop (98); once loaded the helper gives it (104), takes it back after a while (137) and is done (43), then does
// something else.
void entityStrategyPinataAnimalIdHelperGivePropTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  if (strategy->_helperGiveProp.prop != nullptr) {
    ml::mlRot_s rot;
    avatar::avatarRotGetPYR(actor, &rot);
    avatar::avatarRotSetPYR(strategy->_helperGiveProp.prop, &rot);
  }
  switch (strategy->subState) {
    case kSubStateWait:
      if (TimerRanOut(strategy, actor)) {
        entityStrategyPinataAnimalIdHelperGiveProp_meSetSubState(strategy, kSubStateLoad);
      }
      return;
    case kSubStateLoad:
      if (asset::assetDbPackageManagerIsUnitLoaded(&strategy->propLoadUnit.unit) != 0) {
        entityStrategyPinataAnimalIdHelperGiveProp_meSetSubState(strategy, kSubStateGive);
      }
      return;
    case kSubStateGive:
      if (TimerRanOut(strategy, actor)) {
        entityStrategyPinataAnimalIdHelperGiveProp_meSetSubState(strategy, kSubStateTakeBack);
      }
      return;
    case kSubStateTakeBack:
      if (TimerRanOut(strategy, actor)) {
        entityStrategyPinataAnimalIdHelperGiveProp_meSetSubState(strategy, kSubStateDone);
      }
      return;
    case kSubStateDone:
      if (GoalListEmpty(mind)) {
        DoSomething(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8246A9B8, entityStrategyPinataAnimalIdHelperGivePropTick);

// entityStrategyPinataAnimalIdHelperGiveProp_meSetSubState(strategy, subState): 98 starts loading the current prop's
// assets; 104 makes the prop and plays the give prop transition for 10 seconds; 137 destroys it, 8 seconds; 151
// stands and waits 5 seconds.
void entityStrategyPinataAnimalIdHelperGiveProp_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, uint32_t subState) {
  actor::actorMindInst_s* mind = MindThroughBody(Actor(strategy));
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kSubStateLoad: {
      char statsAid[128];
      uint8_t aid[8];
      stats::statsCommonGetStatsAidFromTag(CurrentProp().tag, statsAid);
      asset::statsCommonGetStatsAidFromTag(statsAid, aid);
      asset::assetDbPackageManagerInitLoadUnit(&strategy->propLoadUnit.unit);
      asset::assetDbPackageManagerLoadBundlesX(aid, &strategy->propLoadUnit.unit, 0, 0);
      return;
    }
    case kSubStateGive:
      strategy->idTimer = kGiveTime;
      meCreateProp(strategy);
      AddTransitionGoal(mind, kTransitionGiveProp);
      return;
    case kSubStateTakeBack:
      strategy->idTimer = kTakeBackTime;
      meDestroyProp(strategy);
      return;
    case kSubStateWait:
      actor::actorMindGoalListClear(mind);
      AddGoal(mind, kGoalGetStanding);
      strategy->idTimer = kWaitTime;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8246ACF0, entityStrategyPinataAnimalIdHelperGiveProp_meSetSubState);

}  // namespace detip::native::entity
