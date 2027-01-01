// entity_avatar_pinata_egg, native: the egg a stork brings and a baby pinata hatches from: its class, its construction,
// its parents, its effects, the bundles of the baby it holds, the food source an egg on the ground becomes, its fall,
// its modes from laid to hatched, its tick, its messages, its save and the hatching.

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_strategy_types.h"
#include "game/actor/actor_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/db/db.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_food_serialise.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/entity/entity_body_types.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_rnd/ml_rnd_clock.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_region.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"
#include "ml/ml_constants.h"
#include "ml/ml_rnd.h"
#include "ml/ml_rotate.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace egg;
namespace {

// The messages the egg reads (guest offsets in the comments).
struct AvatarMsg {  // 13, 23, 160, 253, 316, 317, 319, 320: an avatar at +4
  obj::objMsg_s head;
  Ptr<avatarInst_s> avatar;
};

struct WordsMsg {  // 260, 265, 625, 626, 642, 679: words at +4 and +8
  obj::objMsg_s head;
  uint32_t word04;
  uint32_t word08;
};

struct LiveMsg {  // 124: a live message from another box, its offset and its id (the halfword at +16)
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t id;
};

template <typename T>
struct ReplyMsg {  // 269: an address answered at +4
  obj::objMsg_s head;
  Ptr<T> reply;
};

struct ImpactMsg {  // 455: the hit's origin at +8 and its kind at +16
  obj::objMsg_s head;
  Ptr<avatarInst_s> maker;   // +0x04
  Ptr<avatarInst_s> source;  // +0x08
  Ptr<avatarInst_s> part;    // +0x0C
  uint32_t kind;             // +0x10
};

struct EggAlertMsg {  // 515: the parent told of an avatar, where it is, and what
  obj::objMsg_s head;
  Ptr<avatarInst_s> parent;  // +0x04
  Ptr<avatarInst_s> avatar;  // +0x08
  ml::mlVec pos;             // +0x0C
  uint32_t what;             // +0x18
  uint8_t flag;              // +0x1C
  uint8_t unknown_1D[3];
};

struct EggHatchedMsg {  // 627: the baby at +4
  obj::objMsg_s head;
  Ptr<avatarInst_s> baby;
};

struct DisappointedMsg {  // 447: for how long
  obj::objMsg_s head;
  float time;
};

constexpr uint32_t kMsgPickedUpBy = 13;
constexpr uint32_t kMsgDroppedBy = 23;
constexpr uint32_t kMsgLive = 124;
constexpr uint32_t kMsgForget = 160;
constexpr uint32_t kMsgBeginEgg = 163;
constexpr uint32_t kMsgRemovedEgg = 167;
constexpr uint32_t kMsgLoadBaby = 173;
constexpr uint32_t kMsgBabyLeft = 253;
constexpr uint32_t kMsgPickUpQuery = 260;
constexpr uint32_t kMsgEat = 262;
constexpr uint32_t kMsgHatchNow = 265;
constexpr uint32_t kMsgGetFoodSource = 269;
constexpr uint32_t kMsgPickedUp = 276;
constexpr uint32_t kMsgPutDown = 279;
constexpr uint32_t kMsgLeaveHome = 316;
constexpr uint32_t kMsgHide = 317;
constexpr uint32_t kMsgShow = 319;
constexpr uint32_t kMsgShowAgain = 320;
constexpr uint32_t kMsgLifted = 336;
constexpr uint32_t kMsgSetDisappointed = 447;
constexpr uint32_t kMsgImpact = 455;
constexpr uint32_t kMsgEggAlert = 515;
constexpr uint32_t kMsgCanBeCursorTarget = 625;
constexpr uint32_t kMsgCanBePickedUp = 626;
constexpr uint32_t kMsgEggHatched = 627;
constexpr uint32_t kMsgBreak = 629;
constexpr uint32_t kMsgSmash = 642;
constexpr uint32_t kMsgHideForCutscene = 679;

constexpr uint16_t kLiveMode = 192;
constexpr uint16_t kLiveAttach = 210;
constexpr uint16_t kLiveDetach = 211;

constexpr uint32_t kRelationChild = 1;
constexpr uint32_t kRelationTwin = 2;
constexpr uint32_t kRelationParent = 3;
constexpr uint32_t kLocatorCarry = 2;    // the carrier's locator the egg hangs from
constexpr uint32_t kLocatorHome = 28;    // the home's locator an egg comes down on
constexpr int32_t kCalloutLanded = 12;
constexpr int32_t kCalloutImpact = 135;
constexpr int32_t kCalloutSplash = 169;
constexpr int32_t kOwnerCursor = 15;     // the juice's owner while a player's cursor holds it
constexpr uint32_t kSurfaceWater = 16;
constexpr uint32_t kSurfaceDeepWater = 24;
constexpr uint32_t kJuicePropsFromCrate = 8;
constexpr uint32_t kFxKind = 21;

constexpr float kGravity = 250.0f;                                  // 0x82161734
constexpr float kHatchSpread = std::bit_cast<float>(0x3DCCCCD0u);   // 0x821616B8, 0.1
constexpr float kFramesPerSecond = 60.0f;                           // 0x821611C0
constexpr float kPreHatchTime = 10.0f;                              // 0x8210A9F4
constexpr float kFxHeight = 5.0f;                                   // 0x820E6E90
constexpr float kExplodeFade = 2.0f;                                // 0x820E6F80
constexpr float kHatchedValue = std::bit_cast<float>(0x3F866666u);  // 0x82161D80, 1.05
constexpr float kTwinValue = 1.5f;                                  // 0x820F5AA8
constexpr float kDisappointedTime = 10.0f;                          // 0x8210A9F4

constexpr ml::mlVec kAxisZ = {0.0f, 0.0f, 1.0f};  // mlVecConstAxisZ (0x820EB790): the fall's fallback direction
constexpr ml::mlRot_s kRotZero = {0.0f, 0.0f, 0.0f};  // 0x8211A2EC

// The abilities a mode allows or not: all of them by the first flag, ability 9 (picking up) by the second.
constexpr uint32_t kAbilitiesBefore[] = {3, 4, 10};
constexpr uint32_t kAbilityPickUp = 9;
constexpr uint32_t kAbilitiesAfter[] = {122, 5, 6, 64, 65, 2};

// The hatching: the tags that always hatch, the characters that announce it and their lines, the player stats it
// counts, the garden budget's exception reset and what a hatched baby is worth.
constexpr int32_t kTagDinosaur = 29;
constexpr int32_t kTagDragon = 32;
constexpr uint32_t kTagHelperDedos = 383;
constexpr uint32_t kTagHelperStork = 385;
constexpr int32_t kClassAnimal = 0;
constexpr int32_t kExceptionNoneTag = 1;
constexpr int32_t kExceptionNoneClass = 46;
constexpr uint32_t kLineDragon = 62;
constexpr uint32_t kLineWildcardTwins = 193;
constexpr uint32_t kLineTwins = 192;
constexpr uint32_t kLineWildcard = 199;
constexpr uint32_t kLineHatched = 65;
constexpr uint32_t kNetSyncEveryone = 0xFFFFFFFFu;
constexpr uint32_t kStatHatched = 9239;
constexpr uint32_t kStatFirstOfTwins = 9213;
constexpr uint32_t kStatTwins = 9240;
constexpr uint32_t kStatFirstWildcard = 9214;
constexpr uint32_t kStatWildcard = 9241;
constexpr uint32_t kStatWildcardTwins = 9242;
constexpr uint32_t kAutoStatTwins = 33;
constexpr uint32_t kAutoStatWildcards = 34;
constexpr uint32_t kResidentMode = 6;
constexpr uint32_t kValueHatched = 7;
constexpr uint32_t kValueTwin = 2;
constexpr uint32_t kStrategyAtHome = 1233;  // the strategy a baby hatched at a home starts in
constexpr int32_t kPavingTagSpecial = 1447;
constexpr uint32_t kSurfacePaving = 26;

Egg* PartOf(avatarInst_s* egg) {
  return EggOf(egg);
}

// The actor part of a baby and its body as an animal's.
actor::actorInst_s* ActorPart(avatarInst_s* actor) {
  return avatar_support::AvatarPartOf<actor::actorInst_s>(actor);
}

entityBodyPinataAnimalInst_s* AnimalBody(avatarInst_s* actor) {
  return EntityAnimalBodyOf(ActorPart(actor)->body);
}

// The anim of the name started from the egg's anim table (when it has one and the anim is there).
void PlayEggAnim(avatarInst_s* egg, const char* name) {
  if (egg->_anim.table.get() == nullptr) {
    return;
  }
  houseblock::PlayBlockAnim(egg, name);
}

// A float's bits are not 0 (the original tests the word before counting a timer down).
bool IsSet(const float* timer) {
  uint32_t bits;
  std::memcpy(&bits, timer, sizeof(bits));
  return bits != 0;
}

// A timer less the egg's step, held at 0 (fsel: a NaN stays). True once it is 0.
bool CountDown(avatarInst_s* egg, float* timer) {
  const float left = *timer - egg->_timer.secs;
  const float held = std::max(left, 0.0f);
  *timer = held;
  return held == 0.0f;
}

// The emitter of an fx handle: its page (bits 8 to 15) and slot (bits 0 to 7) in the scene's emitter lists.
fx::fxNextGenEmitter_s* FxEmitter(fx::fxNextGenSceneWorkspace_s* workspace, int32_t handle) {
  const uint32_t page = static_cast<uint32_t>(handle >> 8) & 0xFFu;
  const uint32_t slot = static_cast<uint32_t>(handle) & 0xFFu;
  return workspace->lists[page]->slots.get()[slot];
}

// The egg's explode parts made, and the egg taken out of the scene unless it is in the delete list already.
void ExplodeIntoParts(avatarInst_s* egg) {
  MakeExplodeParts(egg);
  egg->_fx.didExplosionLeadToItsRemoval = 1;
  if (egg->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(egg->tickTreeNode.childPtr, egg);
    scene::meRemoveInst(egg);
  }
}

// The egg's shell bursts from origin as the avatar effect does it.
void ExplodeFrom(avatarInst_s* egg, const ml::mlVec* origin) {
  support::supportAvatarFxExplodeFrom(egg, kExplodeFade, kExplodeFade, 0u, 0u, origin, kFxKind);
}

// The home's links to the egg cut.
void LeaveHome(avatarInst_s* egg) {
  Egg* part = PartOf(egg);
  if (part->targetHome.get() != nullptr) {
    *entityAvatarPinataHomeGetMatingRoomBusy(part->targetHome) = 0;
    *entityAvatarPinataHomeGetEggPositionUsed(part->targetHome) = 0;
  }
}

// The count of the egg's parents (meCountById over its juice's relations).
int32_t CountParents(avatarInst_s* egg) {
  pinatajuice::pinatajuiceRelationQuery_s query{};
  query.type = kRelationParent;
  query.result = 0;
  ds::dsListIterateAll(Juice(egg)->juiceRelations.units, pinatajuice::meCountById, &query);
  return static_cast<int32_t>(query.result);
}

// The baby's bundles of one stats tag loaded into a load unit.
void LoadBabyBundles(int32_t statsTag, asset::assetDbPackageManagerLoadUnit_s* unit, uint32_t forceSync) {
  char name[stats::kAidTextSize];
  alignas(8) uint8_t aid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(statsTag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  asset::assetDbPackageManagerInitLoadUnit(unit);
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, forceSync, 0);
}

// Returns one, the shared function (ReturnOne, 0x8237ACF8) the egg puts in its juice's three replies.
uint32_t ReturnOne([[maybe_unused]] avatarInst_s* avatar) {
  return 1;
}

// A species whose baby is not its base's: one that stands beside its base (a colour of it), or a mod's.
bool IsOwnKind(int32_t tag) {
  return support::supportPinataAnimalGetBaseTag(tag) != tag || tag >= tags::kFirstModTag;
}

constexpr const char* kPatternFormat = "aid_texture_pinata_avatar_egg_%s_light";

// The picture a mod's species says its egg has (modding/pinatas/pinata_register.cpp), all zeros for one that says none.
std::array<uint8_t, obj::kAidSize> EggPictureOf(int32_t species) {
  std::array<uint8_t, obj::kAidSize> picture{};
  if (stats::statsManagerUnit_s* const unit = stats::meLoadStats(species); unit != nullptr) {
    if (const auto* const animal = stats::StatsAs<stats::statsActorAnimal_s>(unit->common.get()); animal != nullptr) {
      std::ranges::copy(animal->eggTextureAid, picture.begin());
    }
    --unit->refCount;
  }
  return picture;
}

}  // namespace

// entityAvatarPinataEggShowPatternOf(egg, species), native only: the egg in the pattern a mod's species has for it. One that
// has none leaves it in that of the egg it is by its tag, and so does a species of the game.
void entityAvatarPinataEggShowPatternOf(avatarInst_s* egg, int32_t species) {
  Egg* part = PartOf(egg);
  if (species < tags::kFirstModTag || part->texOverride.get() == nullptr) {
    return;
  }
  const std::array<uint8_t, obj::kAidSize> picture = EggPictureOf(species);
  if (asset::assetDbExists(picture.data()) == 0) {
    return;
  }
  void* const before = part->lightTexture;
  part->lightTexture = asset::assetManOpen_821D1CD0(picture.data());
  gl::glModelTexOverrideReplaceTexture(part->texOverride, part->lightTexture, 0u);
  if (before != nullptr) {
    asset::assetManCloseData(before);
  }
}

// entityAvatarPinataEgg_meGetSize(sizeInfo): an egg's instance and parameter sizes (4888 and 624 bytes on the guest).
void entityAvatarPinataEgg_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<Egg>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataEggParams_s>();
}
DETIP_NATIVE(sub_823342D8, entityAvatarPinataEgg_meGetSize);

// entityAvatarPinataEggClassFuncGet(): the egg's function table, filled on the first call.
obj::objFunc_s* entityAvatarPinataEggClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<Egg>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataEggClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_823342F0, entityAvatarPinataEggClassFuncGet);

// entityAvatarPinataEggClassFuncInit(funcs): the pinata avatar's table with the egg's functions over it: its size,
// constructor, destructor, messages, tick and draw, and the create (0), version 1 (4) and version 2 (5) net sync sets.
// The original fills the egg's own table whatever it is given.
void entityAvatarPinataEggClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<Egg>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataEgg_meGetSize;
  objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataEgg_meInstConstruct>;
  objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataEgg_meInstDestruct>;
  objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataEgg_meInstMessage>;
  table->avatar.tickX = entityAvatarPinataEgg_meInstTick;
  table->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataEggNetSyncPackCreate, _entityAvatarPinataEggNetSyncUnpackCreate, _entityAvatarPinataEggNetSyncGetCreateSize, _entityAvatarPinataEggNetSyncGetCreateParamsSize, _entityAvatarPinataEggNetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _entityAvatarPinataEggDOV1NetSyncPackCreate, _entityAvatarPinataEggDOV1NetSyncUnpackCreate, _entityAvatarPinataEggDOV1NetSyncGetCreateSize, entityAvatarPinataEggDOV1NetSyncGetCreateParamsSize, _entityAvatarPinataEggDOV1NetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], _entityAvatarPinataEggDOV2NetSyncPackCreate, _entityAvatarPinataEggDOV2NetSyncUnpackCreate, _entityAvatarPinataEggDOV2NetSyncGetCreateSize, _entityAvatarPinataEggDOV2NetSyncGetCreateParamsSize, _entityAvatarPinataEggDOV2NetSyncCreateExecute);
}
DETIP_NATIVE(sub_82335D00, entityAvatarPinataEggClassFuncInit);

// entityAvatarPinataEgg_meAlertParent(inst, avatar, what): on the host, the egg's first parent is told (message 515)
// about avatar (where it is) and what.
void entityAvatarPinataEgg_meAlertParent(avatarInst_s* inst, avatarInst_s* avatar, uint32_t what) {
  if (IsClient()) {
    return;
  }
  const ds::dsList_s* relations = Juice(inst)->juiceRelations.units;
  auto* entry = reinterpret_cast<const pinatajuice::pinatajuiceRelationsUnit_s*>(relations->base.get());
  auto* end = reinterpret_cast<const pinatajuice::pinatajuiceRelationsUnit_s*>(relations->top.get());
  for (; entry < end; ++entry) {
    if (entry->type == kRelationParent) {
      break;
    }
  }
  if (entry >= end) {
    return;
  }
  avatarInst_s* parent = entry->relative;
  if (parent == nullptr) {
    return;
  }
  EggAlertMsg msg{};
  obj::objMsgInit(&msg.head, kMsgEggAlert);
  msg.avatar = avatar;
  avatar::avatarPosGet(avatar, &msg.pos);
  msg.what = what;
  msg.flag = 0;
  msg.parent = parent;
  SendMsg(parent, &msg.head);
}
DETIP_NATIVE(sub_82334350, entityAvatarPinataEgg_meAlertParent);

// entityAvatarPinataEgg_meStartFx(inst): the egg's emitter of its stats' kind started where it lies, sized by its model.
void entityAvatarPinataEgg_meStartFx(avatarInst_s* inst) {
  char name[stats::kAidTextSize];
  alignas(8) uint8_t aid[obj::kAidSize];
  const stats::statsCommon_s* common = avatar_support::PinataAvatarOf(inst)->juice.statsUnit->common;
  if (stats::statsCommonGetAid(common, name, "aid_fxemitter_pinata_misc_eggs_%s_default") == 0) {
    return;
  }
  app::appScene_s* scene = inst->scene;
  ml::mlVec pos;
  avatar::avatarPosGet(inst, &pos);
  // The shared run time (0x83EA04C0): the position, no rotation and the model's size.
  avatar::dbOpCodeRunTime_s runTime{};
  runTime.flags = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR;
  runTime.pyr = kRotZero;
  runTime.wp = pos;
  runTime.scale = inst->_model.scale.z * inst->scale.z;
  runTime.flags = avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR | avatar::kRunTimeHasScale;
  asset::statsCommonGetStatsAidFromTag(name, aid);
  PartOf(inst)->fx = fx::fxNextGenSceneExecAsset(&scene->fxNextGen, aid, &runTime);
}
DETIP_NATIVE(sub_82334420, entityAvatarPinataEgg_meStartFx);

// entityAvatarPinataEgg_meInstDestruct(inst): the egg's food source, its home's links to it, its textures, eat state
// and the baby's bundles let go.
void entityAvatarPinataEgg_meInstDestruct(avatarInst_s* inst) {
  Egg* part = PartOf(inst);
  if (part->foodSource.get() != nullptr) {
    scene::scenePinataFoodSourceRemove(part->foodSource);
    part->foodSource = nullptr;
  }
  LeaveHome(inst);
  if (part->lightTexture.get() != nullptr) {
    gl::glModelReleaseTextureOverides(inst->_model.draw);
    part->lightTexture = nullptr;
  }
  gl::glModelTexOverride_s* texOverride = part->texOverride;
  if (texOverride != nullptr) {
    gl::glModelTexOverrideReplaceTexture(texOverride, nullptr, 0u);
    gl::glMemFree(texOverride);
    part->texOverride = nullptr;
  }
  support::supportPinataAvatarEatRelease(&part->eatData);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&part->babyBundles2.unit);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&part->babyBundles.unit);
}
DETIP_NATIVE(sub_82336000, entityAvatarPinataEgg_meInstDestruct);

// entityAvatarPinataEgg_meLoadBundlesForBaby(inst, forceSync): the bundles of the baby's two stats tags loaded.
// Retail quirk: without stats the tags are read at guest addresses 852 and 856; a native egg always has them.
// Natively the first tag is the mod species the egg hatches when it has one.
void entityAvatarPinataEgg_meLoadBundlesForBaby(avatarInst_s* inst, uint32_t forceSync) {
  Egg* part = PartOf(inst);
  const Stats* stats = EggStats(inst);
  LoadBabyBundles(EggBabyTag(inst), &part->babyBundles.unit, forceSync);
  LoadBabyBundles(stats->specialProduceDb, &part->babyBundles2.unit, forceSync);
}
DETIP_NATIVE(sub_823360A8, entityAvatarPinataEgg_meLoadBundlesForBaby);

// entityAvatarPinataEggCreateFoodSource(inst, scene): the egg becomes one of the scene's food sources (kind 3), unless
// it is one.
void entityAvatarPinataEggCreateFoodSource(avatarInst_s* inst, app::appScene_s* scene) {
  Egg* part = PartOf(inst);
  if (part->foodSource.get() != nullptr) {
    return;
  }
  part->foodSource = scene::scenePinataFoodSourceInsert(&scene->game->foodSource, inst, inst, nullptr, 3u, 1u);
}
DETIP_NATIVE(sub_82337C08, entityAvatarPinataEggCreateFoodSource);

// entityAvatarPinataEgg_meExplode(a, egg, origin, b, quiet): the host bursts the egg's shell from origin unless asked
// to be quiet; otherwise (and on a client) it explodes into parts and leaves the scene.
void entityAvatarPinataEgg_meExplode([[maybe_unused]] avatarInst_s* a, avatarInst_s* egg, const ml::mlVec* origin, [[maybe_unused]] uint32_t b, int32_t quiet) {
  if (quiet == 0 && !IsClient()) {
    ExplodeFrom(egg, origin);
    return;
  }
  ExplodeIntoParts(egg);
}
DETIP_NATIVE(sub_823344F0, entityAvatarPinataEgg_meExplode);

// entityAvatarPinataEgg_meInstConstruct(egg, params, fromNet): alive, its hatch time from the stats (60 times the
// stats' time, up to a tenth longer at random; -1 when it never hatches by itself), no stork or fx, its baby's scale,
// the light texture of its kind over its model, never in the way of the A star, and laid (mode 0). A new egg (not from
// the network) has no previous mode and baby tag 1. Returns 1.
uint32_t entityAvatarPinataEgg_meInstConstruct(avatarInst_s* egg, [[maybe_unused]] const obj::objParams_s* params, int32_t fromNet) {
  Egg* part = PartOf(egg);
  part->isDead = 0;
  part->actorBaby = nullptr;
  part->secondBaby = nullptr;
  const Stats* stats = EggStats(egg);
  const float unit = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f;
  part->timer = (unit * kHatchSpread + 1.0f) * stats->hatch.time * kFramesPerSecond;
  if (stats->hatch.noAutoHatch != 0) {
    part->timer = -1.0f;
  }
  part->stork = nullptr;
  part->fx = -1;
  if (fromNet == 0) {
    part->prevMode = 0;
    part->babyTag = 1;
  }
  part->babyScale = Juice(egg)->gameScale;
  part->texOverride = gl::glModelTexOverrideAlloc(egg->_model.draw, "Bever_Egg_Light");
  char aid[stats::kAidTextSize];
  stats::statsCommonGetAidFromTag(avatar_support::PinataAvatarOf(egg)->juice.tag, aid, kPatternFormat);
  if (std::memcmp(aid, "aid_", 4) == 0) {
    void* texture = asset::assetManOpen(aid);
    part->lightTexture = texture;
    gl::glModelTexOverrideReplaceTexture(part->texOverride, texture, 0u);
  }
  pinatajuice::pinatajuiceInst_s* juice = Juice(egg);
  part->createdEgg = 0;
  part->createdSpecialEgg = 0;
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetPlaceHere(juice, ReturnOne);
    pinatajuice::pinatajuiceInstSetImpactReply(juice, ReturnOne);
    pinatajuice::pinatajuiceInstSetHardImpactReply(juice, ReturnOne);
  }
  SetMode(egg, kEggModeLaid, 0u);
  return 1;
}
DETIP_NATIVE(sub_82335E20, entityAvatarPinataEgg_meInstConstruct);

// meSetupParents(egg, parent): the parent takes each of the egg's parents as its own parent, and each of them takes the
// parent as a child (pinatajuiceAddRelationship, its list's grow inlined by the original).
void meSetupParents(avatarInst_s* egg, avatarInst_s* parent) {
  const int32_t parents = CountParents(egg);
  for (int32_t i = 0; i < parents; ++i) {
    avatarInst_s* other = pinatajuice::pinatajuiceGetActorFromRelationship(Juice(egg), kRelationParent, i);
    pinatajuice::pinatajuiceAddRelationship(Juice(parent), kRelationParent, nullptr, other);
    pinatajuice::pinatajuiceAddRelationship(Juice(other), kRelationChild, nullptr, parent);
  }
}
DETIP_NATIVE(sub_82337A40, meSetupParents);

// entityAvatarPinataEgg_meEggDrop(egg, step): an egg in the air falls with gravity. Over a home it falls along the line
// to the home's locator 28 and lands there (the home told so); elsewhere it lands on the diggable surface, running its
// landed callout. It never goes below the ground it found; the fx that follows it moves with it. Once it is down it
// stops, becomes a food source, is in the way of the A star and (away from a home) marks the surface.
void entityAvatarPinataEgg_meEggDrop(avatarInst_s* egg, float step) {
  Egg* part = PartOf(egg);
  if (part->still != 0 || part->held != 0) {
    return;
  }
  part->vy -= step * kGravity;
  bool atHome = false;
  float ground = 0.0f;
  ml::mlVec pos;
  avatar::avatarPosGet(egg, &pos);
  ml::mlVec place{pos.x, 0.0f, pos.z};
  avatarInst_s* home = part->targetHome;
  const db::dbLocatorUnit_s* marker = home != nullptr ? avatar::avatarModelLocatorGetFirst(home, kLocatorHome) : nullptr;
  if (marker != nullptr) {
    model::modelInst_s* model = home->_model.draw;
    anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
    ml::mlVec locator;
    db::dbLocatorGetPosition(marker, &home->_mtx.basis, pose, &locator);
    atHome = true;
    ml::mlVec away = pos - locator;
    ml::mlVecNormalizeOr(&away, &away, &kAxisZ);
    const float fall = step * part->vy;
    place = pos + away * fall;
    if (place.y < locator.y || away.y < 0.0f) {
      part->still = 1;
      avatar::avatarRotSetPYR(egg, &kRotZero);
      place = locator;
      *entityAvatarPinataHomeGetEggPositionUsed(home) = 1;
    }
  } else {
    place.y = pos.y + step * part->vy;
    // The garden is only passed when the egg has no scene; with one the surface is found from it.
    garden::gardenMain_s* garden = egg->scene.get() == nullptr ? avatar_support::PinataAvatarOf(egg)->juice.garden.get() : nullptr;
    ground = support::supportPinataDiggableSurfaceGetSurfaceHeightAtAvatarWp(egg, garden);
    if (!(pos.y < ground) && !(place.y > ground)) {
      place.y = ground;
      avatar::avatarCalloutExec(&egg->_callout, kCalloutLanded, nullptr, nullptr, egg, egg);
      part->still = 1;
      avatar::avatarRotSetPYR(egg, &kRotZero);
    }
  }
  if (place.y < ground) {
    place.y = ground;
  }
  avatar::avatarPosSet(egg, &place);
  avatar::avatarMtxBuild(egg);
  if (part->fx != -1) {
    fx::fxNextGenEmitter_s* emitter = FxEmitter(&egg->scene->fxNextGen, part->fx);
    const float height = place.y + egg->scale.y * kFxHeight;
    emitter->basePos = {place.x, height, place.z};
  }
  if (part->still == 0) {
    return;
  }
  part->vy = 0.0f;
  if (part->foodSource.get() == nullptr) {
    entityAvatarPinataEggCreateFoodSource(egg, egg->scene);
  }
  pinataobj::pinataobjAffectAStar(egg, 1u);
  if (!atHome) {
    pinatajuice::pinatajuiceAffectDiggableSurface(Juice(egg), egg, 1u);
  }
}
DETIP_NATIVE(sub_82336168, entityAvatarPinataEgg_meEggDrop);

// entityAvatarPinataEggSetMode(egg, mode, send): a new mode (sent to the others when asked, on the host). Leaving the
// hidden modes 11 and 12 turns the egg's food source back on; leaving 11 to 13 makes it available again. Then the
// mode's anim and work: wobble, break (its food source gone), prehatch (with a 10 second timer unless it breaks at
// once, its parent alerted), smashed (its parent alerted; the host broadcasts it and removes it), carried (its juice
// kept off the A star when inserted), eaten, the hidden modes (the food source off; no hits and the model's mask bit 4
// cleared on its 40 parts). Last, which abilities the mode allows. The original returns what the last ability call
// left (the egg when the mode is unchanged); the scene controls declare it returning nothing.
void entityAvatarPinataEggSetMode(avatarInst_s* egg, uint32_t mode, uint32_t send) {
  Egg* part = PartOf(egg);
  const int32_t next = static_cast<int32_t>(mode);
  if (next == part->mode) {
    return;
  }
  if (send != 0 && !IsClient()) {
    entityAvatarPinataEggNetSyncSendMode(egg, mode);
  }
  const int32_t old = part->mode;
  if (old == kEggModeHiddenA || old == kEggModeHiddenB) {
    if (part->foodSource.get() != nullptr) {
      EnableFoodSource(part->foodSource);
    }
    support::supportPinataAvatarSetupAvailability(egg, 1u);
  } else if (old == kEggModeHiddenC) {
    support::supportPinataAvatarSetupAvailability(egg, 1u);
  }
  part->mode = next;
  uint32_t allowed = 1;
  uint32_t pickUp = 1;
  switch (next) {
    case kEggModeWobble:
      PlayEggAnim(egg, "wobble");
      break;
    case kEggModeBreak:
    case kEggModeBreakTwin:
      allowed = 0;
      pickUp = 0;
      PlayEggAnim(egg, "break");
      if (part->foodSource.get() != nullptr) {
        scene::scenePinataFoodSourceRemove(part->foodSource);
        part->foodSource = nullptr;
      }
      break;
    case kEggModePreHatch:
      if (EggStats(egg)->specialProduceDb != 1) {
        part->timer = kPreHatchTime;
      }
      entityAvatarPinataEgg_meAlertParent(egg, egg, 2u);
      PlayEggAnim(egg, "prehatch");
      break;
    case kEggModeLoading:
      pickUp = 0;
      break;
    case kEggModePreHatchAgain:
      PlayEggAnim(egg, "prehatch");
      break;
    case kEggModeSmashed:
      allowed = 0;
      pickUp = 0;
      entityAvatarPinataEgg_meAlertParent(egg, egg, 1u);
      if (!IsClient()) {
        support::supportPinataMsg_BroadcastToScene_AvatarSmashed(egg);
        scene::sceneAvatarRemoveInstX(egg);
      }
      break;
    case kEggModeCarried:
      Juice(egg)->dontAffectAStarUponInsert = 1;
      allowed = 0;
      pickUp = 0;
      break;
    case kEggModeEaten:
      part->eatData.variable = nullptr;
      part->eatData.timer = 0.0f;
      allowed = 0;
      part->eatData.health = 1.0f;
      pickUp = 0;
      support::supportPinataAvatarEat_meSetMode(egg, &part->eatData, part->foodSource, 1);
      break;
    case kEggModeHiddenA:
    case kEggModeHiddenB:
    case kEggModeHiddenC:
      if (next == kEggModeHiddenA) {
        pickUp = 1;
        allowed = 0;
      } else if (next == kEggModeHiddenB) {
        allowed = 0;
        pickUp = 0;
      }
      if (next != kEggModeHiddenC && part->foodSource.get() != nullptr) {
        DisableFoodSource(part->foodSource);
      }
      if (part->mode == kEggModeHiddenC) {
        allowed = 0;
        pickUp = 0;
      }
      if (egg->scene.get() != nullptr) {
        egg->_hit.hitMask = 0;
        avatar::avatarLookAtRemoveAll(egg);
        model::modelInst_s* model = egg->_model.draw;
        if (model != nullptr) {
          uint32_t* masks = gl::glModelGetMaskWords(model);
          for (int32_t index = 0; index < 40; ++index) {
            masks[index] &= ~4u;
          }
        }
      }
      break;
    case kEggModeOnStork:
      allowed = 0;
      pickUp = 0;
      break;
    default:
      break;
  }
  for (const uint32_t ability : kAbilitiesBefore) {
    support::supportPinataMsg_Send_AbilityModify(egg, ability, allowed);
  }
  support::supportPinataMsg_Send_AbilityModify(egg, kAbilityPickUp, pickUp);
  for (const uint32_t ability : kAbilitiesAfter) {
    support::supportPinataMsg_Send_AbilityModify(egg, ability, allowed);
  }
}
DETIP_NATIVE(sub_82335830, entityAvatarPinataEggSetMode);

namespace {

// The breaking egg's hatch once its break anim has run: the host makes the baby (twins when asked) and bursts the
// shell; a client explodes it into parts. Hatched when a baby came, else gone.
void Hatch(avatarInst_s* egg, uint32_t twin) {
  if (avatar::avatarAnimIsStreamAtEnd(egg, 0u) == 0) {
    return;
  }
  int32_t hatched = 1;
  if (!IsClient()) {
    hatched = entityAvatarPinataEgg_meCreateBaby(egg, egg, static_cast<int32_t>(twin));
  }
  if (!IsClient()) {
    ExplodeFrom(egg, nullptr);
  } else {
    ExplodeIntoParts(egg);
  }
  SetMode(egg, hatched != 0 ? kEggModeHatched : kEggModeGone, 0u);
}

}  // namespace

// entityAvatarPinataEgg_meInstTick(egg): a decoy does nothing but the pinata avatar's tick. An egg not carried or on
// its stork falls (meEggDrop). Then its mode: the host's laid egg waits out its timer and loads its baby; once loaded it
// prehatches; prehatching breaks at once or after its timer; breaking (with twins or not) hatches the baby on the host
// and bursts the shell (on a client it explodes into parts), hatched when the baby came, else gone; an eaten egg is
// eaten; a gone one leaves the scene. Its light texture runs on, then the pinata avatar's tick.
void entityAvatarPinataEgg_meInstTick(avatarInst_s* egg) {
  Egg* part = PartOf(egg);
  const float step = egg->_timer.secs;
  if (support::supportPinataObjIsDecoy(egg) == 0) {
    const int32_t mode = part->mode;
    if (mode != kEggModeCarried && mode != kEggModeOnStork) {
      entityAvatarPinataEgg_meEggDrop(egg, step);
    }
    switch (part->mode) {
      case kEggModeWobble:
        if (!IsClient() && part->timer != -1.0f) {
          if (IsSet(&part->timer)) {
            CountDown(egg, &part->timer);
          }
          if (part->timer == 0.0f && part->held == 0) {
            SetMode(egg, kEggModeLoading, 1u);
          }
        }
        break;
      case kEggModeBreak:
        Hatch(egg, 0u);
        break;
      case kEggModePreHatch:
        if (avatar::avatarAnimIsStreamAtEnd(egg, 0u) != 0) {
          if (EggStats(egg)->specialProduceDb == 1) {
            SetMode(egg, kEggModeBreak, 1u);
          } else if (IsSet(&part->timer) && CountDown(egg, &part->timer)) {
            SetMode(egg, kEggModePreHatchAgain, 1u);
          }
        }
        break;
      case kEggModeLoading:
        if (asset::assetDbPackageManagerIsUnitLoaded(&part->babyBundles.unit) != 0 && asset::assetDbPackageManagerIsUnitLoaded(&part->babyBundles2.unit) != 0) {
          SetMode(egg, kEggModePreHatch, 1u);
        }
        break;
      case kEggModePreHatchAgain:
        if (avatar::avatarAnimIsStreamAtEnd(egg, 0u) != 0) {
          SetMode(egg, kEggModeBreak, 1u);
        }
        break;
      case kEggModeBreakTwin:
        Hatch(egg, 1u);
        break;
      case kEggModeEaten:
        support::supportPinataAvatarEatTick(egg, &part->eatData, part->foodSource);
        break;
      case kEggModeGone:
        scene::sceneAvatarRemoveInstX(egg);
        break;
      default:
        break;
    }
    if (part->texOverride.get() != nullptr) {
      gl::glModelTexOverrideUpdate(part->texOverride, step);
    }
  }
  pinataavatar::pinataavatarInstTick(egg);
}
DETIP_NATIVE(sub_82336440, entityAvatarPinataEgg_meInstTick);

namespace {

// The live messages of the egg (124): its mode, attached to a parent (patched up once the parent is known) and
// detached. They do not go on to the pinata avatar's handler. The original returns what it leaves in r3 (the egg, a
// patch up task or the mode's last ability call); natively 0 except the detach's and other ids' answers.
uint32_t HandleLive(avatarInst_s* egg, LiveMsg* live) {
  if (live->id == kLiveDetach) {
    return entityAvatarPinataEggNetSyncHandleDetach(egg, live->msg, live->offset);
  }
  if (live->id != kLiveMode && live->id != kLiveAttach) {
    return pinataavatar::_pinataavatarMessageHandler(egg, &live->head);
  }
  if (egg->scene.get() == nullptr) {
    return 0;
  }
  uint8_t* buffer = houseblock::UnpackLiveMsg(live->msg, live->offset);
  if (live->id == kLiveAttach) {
    obj::gameIdComplete_s parent{};
    net::netPackCommonAvatarFrom(buffer, &parent, kGameIdBits, 1u);
    houseblock::ReleaseDataBuffer(buffer);
    game::gameIdPatchupAddTask(&parent, nullptr, entityAvatarPinataEggNetSyncHandleAttach, egg);
    return 0;
  }
  uint32_t mode = 0;
  platform::online::netPackInstCompressFrom(platform::online::netPackPinataEggGetCreatePack(), buffer, &mode, 0u, kGameIdBits);
  SetMode(egg, static_cast<int32_t>(mode), 0u);
  houseblock::ReleaseDataBuffer(buffer);
  return 0;
}

// The egg begins: on the host a new egg (baby tag 1) takes its baby tag from its stats, unless two of its parents are
// not of a base kind, when it takes the second such parent's tag (natively a mod's species is no base kind either: its
// egg is its base's; an egg the stork brings has it from the delivery, for parents that are gone by now); its baby's
// bundles start loading, its fx starts, and it marks the diggable surface when it is down away from a home.
void BeginEgg(avatarInst_s* egg) {
  Egg* part = PartOf(egg);
  if (!IsClient() && part->babyTag == 1) {
    const int32_t parents = CountParents(egg);
    part->babyTag = EggStats(egg)->produceDb;
    if (parents > 0) {
      pinatajuice::pinatajuiceInst_s* juice = Juice(egg);
      int32_t special = 0;
      for (int32_t i = 0; i < parents; ++i) {
        avatarInst_s* parent = pinatajuice::pinatajuiceGetActorFromRelationship(juice, kRelationParent, i);
        const int32_t tag = parent->_pinata.tag;
        if (IsOwnKind(tag)) {
          ++special;
          if (special == 2) {
            part->babyTag = tag;
          }
        }
      }
    }
  }
  entityAvatarPinataEggShowPatternOf(egg, part->babyTag);
  entityAvatarPinataEgg_meLoadBundlesForBaby(egg, 0u);
  entityAvatarPinataEgg_meStartFx(egg);
  const uint32_t down = part->still != 0 && part->targetHome.get() == nullptr ? 1u : 0u;
  pinatajuice::pinatajuiceAffectDiggableSurface(Juice(egg), egg, down);
}

// An impact: the impact callout runs; unless it is breaking with twins, smashed or tough, it takes the hit's damage
// and, with no health left, a laid egg or one prehatching smashes while a prehatching egg that does not break at once
// breaks with twins when the chance roll comes up (always, at chance 1). It does not go on to the pinata avatar's
// handler. Returns the damage's answer; the original returns the mode's last ability call once the mode changes.
uint32_t HandleImpact(avatarInst_s* egg, ImpactMsg* msg) {
  const Stats* stats = EggStats(egg);
  Egg* part = PartOf(egg);
  uint32_t result = static_cast<uint32_t>(avatar::avatarCalloutExec(&egg->_callout, kCalloutImpact, nullptr, nullptr, egg, egg));
  const int32_t mode = part->mode;
  if (mode == kEggModeSmashed || mode == kEggModeBreakTwin || stats->hatch.cantBeSmashed != 0) {
    return result;
  }
  const uint32_t strength = pinataavatar::pinataavatarImpactGetHitStrength(egg, msg->kind);
  result = pinataavatar::pinataavatarImpactInflictDamage(egg, strength, 1u);
  if (static_cast<int32_t>(result) > 0) {
    return result;
  }
  const int32_t now = part->mode;
  if (now != kEggModeWobble) {
    if (now != kEggModePreHatch) {
      return result;
    }
    if (stats->specialProduceDb != 1 && ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), 1.0f)) {
      SetMode(egg, kEggModeBreakTwin, 1u);
      return 0;
    }
  }
  // The origin the original passes is the impact's +8, which the quiet explode never reads.
  entityAvatarPinataEgg_meExplode(egg, egg, reinterpret_cast<const ml::mlVec*>(msg->source.get()), 1u, 1);
  SetMode(egg, kEggModeSmashed, 1u);
  return 0;
}

// A baby's hatching told to an avatar (supportPinataMsg_Send_EggHatched, 825875C8, a per avatar callback: 627 with the
// baby at +4). The native support function types the baby as a word, which cannot hold a host pointer, so the message
// is built here as that function builds it.
void TellEggHatched(avatarInst_s* avatar, avatarInst_s* baby) {
  EggHatchedMsg msg{};
  obj::objMsgInit(&msg.head, kMsgEggHatched);
  msg.baby = baby;
  SendMsg(avatar, &msg.head);
}

}  // namespace

// entityAvatarPinataEgg_meInstMessage(egg, msg): an egg being eaten passes every message to its eat state first. Picked
// up by a stork it hangs from the stork's locator 2 and is carried; dropped it is laid; the live messages set its mode
// and attach it; a home or stork going away is forgotten (losing its home the egg explodes into parts and leaves); it
// begins, loads its baby, and leaves once its baby left (hatched callbacks run); picked up by the cursor it is hidden
// (13) or laid again; put down it falls again and splashes in water; impacts can smash it or hatch twins; it can be
// hidden and shown, broken and smashed, and answers whether it can be targeted or picked up. Then, for most, the
// pinata avatar's handler, whose result it returns.
uint32_t entityAvatarPinataEgg_meInstMessage(avatarInst_s* egg, obj::objMsg_s* msg) {
  Egg* part = PartOf(egg);
  const int32_t mode = part->mode;
  if (mode == kEggModeEaten) {
    support::supportPinataAvatarEatMessageHandler(egg, &part->eatData, part->foodSource, msg);
    return pinataavatar::_pinataavatarMessageHandler(egg, msg);
  }
  auto* avatarMsg = reinterpret_cast<AvatarMsg*>(msg);
  auto* words = reinterpret_cast<WordsMsg*>(msg);
  switch (msg->id) {
    case kMsgPickedUpBy: {
      avatarInst_s* carrier = avatarMsg->avatar;
      // The original asks for the locator before testing the carrier.
      const db::dbLocatorUnit_s* locator = carrier != nullptr ? avatar::avatarModelLocatorGetFirst(carrier, kLocatorCarry) : nullptr;
      if (carrier != nullptr && avatar::meAllocAttachStructure(egg) != nullptr) {
        avatar::avatarAttach_s* attach = egg->_attach;
        attach->wantedMode = avatar::kAttachModeParentLocator;
        attach->wantedParent = carrier;
        attach->flags = 0;
        attach->data.parentLocator = locator;
      }
      part->stork = avatarMsg->avatar;
      avatar::avatarDeflectAddIgnoreAvatar(egg, avatarMsg->avatar);
      SetMode(egg, kEggModeCarried, 0u);
      if (IsHosting()) {
        entityAvatarPinataEggNetSyncSendAttach(egg, part->stork);
      }
      break;
    }
    case kMsgDroppedBy:
      avatar::avatarDeflectRemoveIgnoreAvatar(egg, avatarMsg->avatar);
      avatar::avatarAttachDetachFromParent(egg);
      SetMode(egg, kEggModeWobble, 0u);
      if (IsHosting()) {
        entityAvatarPinataEggNetSyncSendDetach(egg);
      }
      break;
    case kMsgLive:
      return HandleLive(egg, reinterpret_cast<LiveMsg*>(msg));
    case kMsgForget: {
      avatarInst_s* avatar = avatarMsg->avatar;
      avatarInst_s* home = part->targetHome;
      if (home == avatar) {
        part->targetHome = nullptr;
        if (part->isDead == 0) {
          MakeExplodeParts(egg);
          scene::sceneAvatarRemoveInstX(egg);
        }
      } else if (avatar == egg) {
        LeaveHome(egg);
      } else if (avatar == part->stork.get()) {
        part->stork = nullptr;
      }
      break;
    }
    case kMsgBeginEgg:
      BeginEgg(egg);
      break;
    case kMsgRemovedEgg: {
      part->isDead = 1;
      if (part->fx == -1) {
        break;
      }
      fx::fxNextGenEmitter_s* emitter = FxEmitter(&egg->scene->fxNextGen, part->fx);
      if (emitter != nullptr) {
        emitter->spawnPeriod = -1.0f;
        emitter->flags |= 8u;
      }
      part->fx = -1;
      break;
    }
    case kMsgLoadBaby:
      entityAvatarPinataEggShowPatternOf(egg, part->babyTag);
      entityAvatarPinataEgg_meLoadBundlesForBaby(egg, 1u);
      break;
    case kMsgBabyLeft: {
      avatarInst_s* baby = avatarMsg->avatar;
      if (baby == part->actorBaby.get() || baby == part->secondBaby.get()) {
        scene::scenePinataForEachAvatarOfDefinition(0u, TellEggHatched, baby);
        entityAvatarPinataEgg_meAlertParent(egg, part->actorBaby, 2u);
        scene::sceneAvatarRemoveInstX(egg);
      }
      break;
    }
    case kMsgPickUpQuery: {
      const uint32_t how = words->word04;
      if (how == 0) {
        if (Juice(egg)->owner == kOwnerCursor) {
          part->prevMode = kEggModeWobble;
          SetMode(egg, kEggModeWobble, 1u);
        }
      } else if (how == 1 || how == 11 || how == 12 || how == 15) {
        SetMode(egg, kEggModeHiddenC, 1u);
      }
      break;
    }
    case kMsgEat:
      SetMode(egg, kEggModeEaten, 1u);
      break;
    case kMsgHatchNow:
      if (mode == kEggModeWobble) {
        SetMode(egg, kEggModeBreak, 1u);
        words->word08 = 1;
      }
      break;
    case kMsgGetFoodSource:
      reinterpret_cast<ReplyMsg<scene::scenePinataFoodSource_s>*>(msg)->reply = part->foodSource;
      break;
    case kMsgPickedUp: {
      if (part->targetHome.get() == nullptr) {
        pinatajuice::pinatajuiceAffectDiggableSurface(Juice(egg), egg, 0u);
      }
      part->held = 1;
      LeaveHome(egg);
      if (IsClient()) {
        break;
      }
      const int32_t now = part->mode;
      part->targetHome = nullptr;
      if (now != kEggModeHiddenB) {
        part->prevMode = now;
      }
      SetMode(egg, kEggModeOnStork, 1u);
      break;
    }
    case kMsgPutDown: {
      app::appScene_s* scene = egg->scene;
      part->held = 0;
      part->still = 0;
      if (part->targetHome.get() != nullptr) {
        part->targetHome = nullptr;
      }
      if (!IsClient()) {
        const bool fromCrate = (Juice(egg)->props & kJuicePropsFromCrate) != 0;
        SetMode(egg, fromCrate ? kEggModeHiddenB : part->prevMode, 1u);
      }
      if (scene == nullptr) {
        break;
      }
      ml::mlVec pos;
      avatar::avatarPosGet(egg, &pos);
      const uint32_t surface = support::supportPinataSurfaceGetDiggableSurfaceTypeAtPosition(scene, &pos, 0u) & 0xFFu;
      if (surface == kSurfaceWater || surface == kSurfaceDeepWater) {
        scene::scenePinataEffectCreateWaterSplash(scene, &pos, 1.0f);
        avatar::avatarCalloutExec(&egg->_callout, kCalloutSplash, nullptr, nullptr, egg, egg);
      }
      break;
    }
    case kMsgLeaveHome:
      if (avatarMsg->avatar.get() == egg && part->targetHome.get() != nullptr) {
        LeaveHome(egg);
      }
      break;
    case kMsgHide:
      if (avatarMsg->avatar.get() == egg) {
        part->prevMode = mode;
        SetMode(egg, kEggModeHiddenB, 1u);
        if (part->targetHome.get() != nullptr) {
          LeaveHome(egg);
        }
      }
      break;
    case kMsgShow:
    case kMsgShowAgain:
      if (avatarMsg->avatar.get() == egg) {
        SetMode(egg, part->prevMode, 1u);
      }
      break;
    case kMsgLifted:
      if (mode != kEggModeWobble && part->targetHome.get() == nullptr) {
        part->still = 0;
        pinatajuice::pinatajuiceAffectDiggableSurface(Juice(egg), egg, 0u);
      }
      break;
    case kMsgImpact:
      return HandleImpact(egg, reinterpret_cast<ImpactMsg*>(msg));
    case kMsgCanBeCursorTarget:
      if (egg->_attach.get() != nullptr) {
        words->word04 = 0;
      }
      break;
    case kMsgCanBePickedUp:
      words->word04 = mode != kEggModeCarried ? 1u : 0u;
      break;
    case kMsgBreak:
      SetMode(egg, kEggModeBreak, 1u);
      break;
    case kMsgSmash:
      if (words->word04 != 0) {
        return 0;  // the egg itself in the original
      }
      entityAvatarPinataEgg_meExplode(egg, egg, nullptr, 1u, 1);
      SetMode(egg, kEggModeSmashed, 1u);
      return 0;  // the mode's last ability call in the original
    case kMsgHideForCutscene:
      if (words->word04 != 0) {
        part->prevMode = mode;
        if (!IsClient()) {
          SetMode(egg, kEggModeHiddenA, 1u);
        }
      } else if (!IsClient()) {
        SetMode(egg, part->prevMode, 1u);
      }
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(egg, msg);
}
DETIP_NATIVE(sub_82336928, entityAvatarPinataEgg_meInstMessage);

// entityAvatarPinataEggInst_Serialise(stream, egg): the egg's fall, mode, timer, babies, scale, fx (cleared to none on a
// read), food source (made again on a read from the scene's food sources), target home, eat data, flags, stork,
// wildcard and variant, dino and dragon egg data and baby tag. Returns 1.
int32_t entityAvatarPinataEggInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* egg) {
  using namespace serialise;
  constexpr uint32_t kNodeEatData = 0xFFFFB3F9u;    // -19463
  constexpr uint32_t kNodeDinoEgg = 0xFFFFB3BDu;    // -19523
  constexpr uint32_t kNodeDragonEgg = 0xFFFFB3BEu;  // -19522
  Egg* part = PartOf(egg);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<Egg>());
  RWFloat(stream, &part->vy, "vy");
  RWBool(stream, &part->still, "still");
  RWInt(stream, &part->mode, "mode");
  RWInt(stream, &part->prevMode, "prevMode");
  RWFloat(stream, &part->timer, "timer");
  RWPointer(stream, &part->actorBaby, "actorBaby");
  RWPointer(stream, &part->secondBaby, "secondBaby");
  RWFloat(stream, &part->babyScale, "babyScale");
  part->fx = stream->streamType == kStreamRead ? -1 : part->fx;
  // Retail quirk: the food sources are found through the egg's scene before the stream type is known.
  app::appScene_s* scene = egg->scene;
  scene::scenePinataFoodSourceWorkspace_s* sources = scene != nullptr && scene->game.get() != nullptr ? &scene->game->foodSource : nullptr;
  food_serialise::SerialiseFoodSource(stream, &part->foodSource, sources, "foodSource");
  RWPointer(stream, &part->foodSource, "foodSource");
  RWPointer(stream, &part->targetHome, "targetHome");
  RWStructure(stream, &part->eatData, "eatData", kNodeEatData, 1u, support::supportPinataAvatarEatData_Serialise);
  RWBool(stream, &part->createdEgg, "createdEgg");
  RWBool(stream, &part->createdSpecialEgg, "createdSpecialEgg");
  RWBool(stream, &part->isDead, "isDead");
  RWPointer(stream, &part->stork, "stork");
  RWBool(stream, &part->isWildcard, "isWildcard");
  RWInt(stream, &part->wildcardId, "wildcardId");
  RWBool(stream, &part->isTwin, "isTwin");
  RWBool(stream, &part->isVariant, "isVariant");
  RWInt(stream, &part->variantIndex, "variantIndex");
  RWStructure(stream, &part->dinoEgg, "dinoEgg", kNodeDinoEgg, 1u, entityAvatarPinataEggDino_Serialise);
  RWStructure(stream, &part->dragonEgg, "dragonEgg", kNodeDragonEgg, 1u, entityAvatarPinataEggDragon_Serialise);
  // A mod's species is what the egg is as much as its own tag: without the mod the whole egg waits (tags_dormant.h).
  RWTagLeaveSuccess(stream, &part->babyTag, "babyTag", part->babyTag >= tags::kFirstModTag ? tags::TagRole::kIdentity : tags::TagRole::kReference);
  return 1;
}
DETIP_NATIVE(sub_82337C60, entityAvatarPinataEggInst_Serialise);

// entityAvatarPinataEggSpeciesOf(firstTag, secondTag), native only: the mod species the egg of two parents hatches, as
// BeginEgg takes it from them: the second's when it is a mod's and the first is not of a base kind either. The null tag
// for any other pair, whose egg settles it when it begins.
int32_t entityAvatarPinataEggSpeciesOf(int32_t firstTag, int32_t secondTag) {
  return secondTag >= tags::kFirstModTag && IsOwnKind(firstTag) ? secondTag : tags::kNullTag;
}

// The egg's fields other modules read and write inline (native only, unmarked).
entityAvatarPinataEggDino_s* entityAvatarPinataEggGetDino(avatarInst_s* egg) {
  return &PartOf(egg)->dinoEgg;
}

uint32_t* entityAvatarPinataEggIsWildcard(avatarInst_s* avatar) {
  return &PartOf(avatar)->isWildcard;
}

int32_t* entityAvatarPinataEggWildcardSwitchId(avatarInst_s* avatar) {
  return &PartOf(avatar)->wildcardId;
}

uint32_t* entityAvatarPinataEggIsTwin(avatarInst_s* avatar) {
  return &PartOf(avatar)->isTwin;
}

Ptr<avatarInst_s>* entityAvatarPinataEggGetHouse(avatarInst_s* egg) {
  return &PartOf(egg)->targetHome;
}

namespace {

// Whether the garden budget takes one more animal of the tag (the original inlines gardenBudgetGetIsTagAvailable's
// space check for supportPinataTag_Class_Animal, which no counted type limits, three times).
bool BudgetTakes(int32_t tag) {
  return garden::gardenBudgetGetIsTagAvailable(tag, kClassAnimal) != 0;
}

// A baby of the tag made at pos, unturned, at the egg's baby scale.
avatarInst_s* CreateBaby(avatarInst_s* egg, const ml::mlVec* pos, int32_t tag) {
  return spawn::spawn_supportPinataCreateGeneral(egg->scene, pos, &kRotZero, PartOf(egg)->babyScale, tag, 0.0f, 0u);
}

void SetValueMultiplier(avatarInst_s* actor, uint32_t type, float value) {
  pinatajuice::pinatajuiceSetValueMultiplier(Juice(actor), type, static_cast<double>(value));
}

// The egg came to nothing: it goes, and both parents are disappointed for 10 seconds. Returns 0.
int32_t AbandonHatch(avatarInst_s* egg) {
  SetMode(egg, kEggModeGone, 0u);
  for (int32_t i = 0; i < 2; ++i) {
    avatarInst_s* parent = pinatajuice::pinatajuiceGetActorFromRelationship(Juice(egg), kRelationParent, i);
    if (parent != nullptr) {
      DisappointedMsg msg{};
      obj::objMsgInit(&msg.head, kMsgSetDisappointed);
      msg.time = kDisappointedTime;
      SendMsg(parent, &msg.head);
    }
  }
  return 0;
}

// Where the babies hatch, around the origin avatar: one at its position, twins either side of it at the egg's bounding
// cylinder radius (scaled), along a random heading.
void PlaceBabies(avatarInst_s* egg, avatarInst_s* origin, uint32_t isTwin, ml::mlVec* pos, ml::mlVec* twinPos) {
  if (isTwin == 0) {
    avatar::avatarPosGet(origin, pos);
    return;
  }
  float radius = 0.0f;
  const db::dbModel_s* model = egg->_model.model;
  if (model != nullptr) {
    const float* bounds = db::dbModelGetBoundsRadius(model);
    if (bounds != nullptr) {
      const float scaled = egg->_model.scale.z * *bounds;
      radius = std::fabs(scaled * egg->scale.z);
    }
  }
  ml::mlVec middle;
  avatar::avatarPosGet(origin, &middle);
  ml::mlRot_s heading{};  // the original keeps it where pos goes
  heading.p = 0.0f;
  heading.y = ml::mlRndAngle(-ml::kPi, ml::kPi);
  heading.r = 0.0f;
  ml::mlVec offset{radius, 0.0f, 0.0f};
  ml::mlVecRotateByRotMtx(&offset, &heading, &offset);
  *pos = middle + offset;
  *twinPos = middle - offset;
}

// A dino egg's switches and colour default to 1 when unset, and the first switch becomes the player pinata's variant.
void DefaultDinoEgg(Egg* part) {
  for (uint8_t& value : part->dinoEgg.switches) {
    if (value == 0) {
      value = 1;
    }
  }
  if (part->dinoEgg.colour == 0) {
    part->dinoEgg.colour = 1;
  }
  *player::playerGetPlayerPinataVariant() = part->dinoEgg.switches[0];
}

// A dragon's switches as its egg holds them, or random ones with textures for the surface it hatched on; dedos tells
// of it.
void SetupDragon(avatarInst_s* egg) {
  Egg* part = PartOf(egg);
  avatarInst_s* baby = part->actorBaby;
  const entityAvatarPinataEggDragon_s& dragon = part->dragonEgg;
  if (dragon.set != 0) {
    support::supportPinataAnimalDragonSetSwitches(baby, dragon.switches[0], dragon.switches[1], dragon.switches[2], dragon.switches[3], dragon.switches[4]);
    entityBodyPinataAnimalDragonSetupTextures(part->actorBaby, dragon.surface);
  } else {
    support::supportPinataAnimalDragonRandomiseSwitches(baby);
    app::appScene_s* scene = egg->scene;
    avatarInst_s* hatched = part->actorBaby;
    ml::mlVec pos;
    avatar::avatarPosGet(hatched, &pos);
    avatarInst_s* paving = garden::gardenPavingIsPavingPresentAtPos(scene->game->garden, &pos);
    uint32_t surface = kSurfacePaving;
    if (paving == nullptr || paving->_pinata.tag != kPavingTagSpecial) {
      surface = scene::sceneAStarGetSurfaceTypeAtPosition(&scene->aStar, &pos);
    }
    entityBodyPinataAnimalDragonSetupTextures(hatched, surface);
  }
  game::gameEventSendCharacterFromTable(kTagHelperDedos, kLineDragon, part->actorBaby, nullptr, nullptr, 1u);
  game_event::gameEventNetSyncSendCharacterEvent(kNetSyncEveryone, kTagHelperDedos, kLineDragon, part->actorBaby, nullptr, nullptr);
}

// A wildcard baby: the player's wildcard count of the tag goes up (the first one counted), and the baby's body is told.
void SetupWildcard(avatarInst_s* egg, int32_t tag) {
  Egg* part = PartOf(egg);
  entityBodyPinataAnimalInst_s* body = AnimalBody(part->actorBaby);
  const uint32_t hadOne = support::supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatWildcards, tag, player::playerInstGetCurrentPlayer());
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(kAutoStatWildcards, tag, 1u);
  if (hadOne == 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatFirstWildcard);
  }
  entityBodyPinataAnimalSetIsWildcard(body, static_cast<uint32_t>(part->wildcardId));
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatWildcard);
}

// The twin made at its place and set up as the first baby was, the two related as twins, each worth 1.5 times.
void HatchTwin(avatarInst_s* egg, int32_t tag, const ml::mlVec* twinPos) {
  Egg* part = PartOf(egg);
  const uint32_t hadTwins = support::supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatTwins, tag, player::playerInstGetCurrentPlayer());
  support::supportPinataMsg_Send_IncDecAutoPlayerStat(kAutoStatTwins, tag, 1u);
  if (hadTwins == 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatFirstOfTwins);
  }
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatTwins);
  garden::gardenBudgetSetException(tag, kClassAnimal);
  part->secondBaby = CreateBaby(egg, twinPos, tag);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatHatched);
  ui::uiGameAvatarNewResident(part->secondBaby, kResidentMode);
  garden::gardenBudgetSetException(kExceptionNoneTag, kExceptionNoneClass);
  if (part->isWildcard != 0) {
    entityBodyPinataAnimalSetIsWildcard(AnimalBody(part->secondBaby), static_cast<uint32_t>(part->wildcardId));
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatWildcard);
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatWildcardTwins);
  }
  if (part->isVariant != 0) {
    entityBodyPinataAnimalSetVariantColour(AnimalBody(part->secondBaby), part->variantIndex);
  }
  support::supportPinataMsg_Send_SetResident(part->secondBaby, 1u, 1u);
  meSetupParents(egg, part->secondBaby);
  pinatajuice::pinatajuiceAddRelationship(Juice(part->actorBaby), kRelationTwin, nullptr, part->secondBaby);
  pinatajuice::pinatajuiceAddRelationship(Juice(part->secondBaby), kRelationTwin, nullptr, part->actorBaby);
  support::supportPinataLabelApplyPlayersLabel(part->secondBaby);
  SetValueMultiplier(part->secondBaby, kValueHatched, kHatchedValue);
  SetValueMultiplier(part->actorBaby, kValueTwin, kTwinValue);
  SetValueMultiplier(part->secondBaby, kValueTwin, kTwinValue);
}

// The hatching told as a game event, here and to the others: twins, a wildcard, or the baby by its tag's name (the
// last told about the origin avatar).
void AnnounceHatch(avatarInst_s* egg, avatarInst_s* origin, bool twins) {
  Egg* part = PartOf(egg);
  avatarInst_s* baby = part->actorBaby;
  if (baby == nullptr) {
    return;
  }
  const bool wildcard = part->isWildcard != 0;
  auto tell = [&](uint32_t character, uint32_t line) {
    game::gameEventSendCharacterFromTable(character, line, baby, nullptr, nullptr, 1u);
    game_event::gameEventNetSyncSendCharacterEvent(kNetSyncEveryone, character, line, part->actorBaby, nullptr, nullptr);
  };
  if (twins) {
    if (wildcard) {
      tell(kTagHelperDedos, kLineWildcardTwins);
    } else {
      tell(kTagHelperStork, kLineTwins);
    }
    return;
  }
  if (wildcard) {
    tell(kTagHelperDedos, kLineWildcard);
    return;
  }
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  ui::uiLocTextArgListAddTagNameArg(args, part->actorBaby->_pinata.tag);
  game::gameEventSendCharacterFromTableArgList(kTagHelperStork, kLineHatched, origin, nullptr, nullptr, args, 1u);
  game_event::gameEventNetSyncSendCharacterEvent(kNetSyncEveryone, kTagHelperStork, kLineHatched, origin, nullptr, part->actorBaby);
  ui::uiLocTextArgListRelease(args);
}

}  // namespace

// entityAvatarPinataEgg_meCreateBaby(egg, origin, special) (the beta's name; spawn_egg in the guest names): on the box
// that owns the egg, the baby (the stats' special produce when special is set, else the egg's baby tag) hatches at the
// origin avatar when the garden budget takes it; a dragon or dinosaur hatches even when it does not, with a budget
// exception. A twin egg hatches a second baby beside it if the budget takes that too. Otherwise the egg is gone and its
// parents are disappointed. Returns 1 when a baby hatched, else 0.
int32_t entityAvatarPinataEgg_meCreateBaby(avatarInst_s* egg, avatarInst_s* origin, int32_t special) {
  Egg* part = PartOf(egg);
  int32_t tag = part->babyTag;
  if (special != 0) {
    tag = EggStats(egg)->specialProduceDb;  // Retail quirk: without a stats unit, read at guest address 856
  }
  if (!avatar::IsLocal(egg)) {
    return AbandonHatch(egg);
  }
  const bool always = tag == kTagDragon || tag == kTagDinosaur;
  if (!BudgetTakes(tag) && !always) {
    return AbandonHatch(egg);
  }
  LeaveHome(egg);
  const uint32_t isTwin = always ? 0u : part->isTwin;
  ml::mlVec pos;
  ml::mlVec twinPos{};
  PlaceBabies(egg, origin, isTwin, &pos, &twinPos);
  bool exception = false;
  if (always && !BudgetTakes(tag)) {
    garden::gardenBudgetSetException(tag, kClassAnimal);
    exception = true;
  }
  if (tag == kTagDinosaur) {
    DefaultDinoEgg(part);
  }
  part->actorBaby = CreateBaby(egg, &pos, tag);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatHatched);
  ui::uiGameAvatarNewResident(part->actorBaby, kResidentMode);
  if (exception) {
    garden::gardenBudgetSetException(kExceptionNoneTag, kExceptionNoneClass);
  }
  if (special != 0) {
    part->createdSpecialEgg = 1;
  } else {
    part->createdEgg = 1;
  }
  const uint32_t isWildcard = part->isWildcard;
  if (isWildcard != 0 || isTwin != 0) {
    player::playerNetSyncSendEggStats(tag, isWildcard, isTwin);
  }
  if (tag == kTagDragon) {
    SetupDragon(egg);
  } else if (tag == kTagDinosaur) {
    support::supportPinataAnimalDinosaurSetSwitches(part->actorBaby, part->dinoEgg.switches[0], part->dinoEgg.switches[1], part->dinoEgg.switches[2]);
    avatarInst_s* dino = part->actorBaby;
    support::supportPinataAnimalDinosaurSetColour(dino, AnimalBody(dino), static_cast<uint32_t>(part->dinoEgg.colour));
  } else if (part->isWildcard != 0) {
    SetupWildcard(egg, tag);
  }
  meSetupParents(egg, part->actorBaby);
  support::supportPinataMsg_Send_JournalEntryUnlock(tag);
  support::supportPinataLabelApplyPlayersLabel(part->actorBaby);
  SetValueMultiplier(part->actorBaby, kValueHatched, kHatchedValue);
  if (part->targetHome.get() != nullptr) {
    ActorPart(part->actorBaby)->strategy->initialStrategyId = kStrategyAtHome;  // the strategy's +108
  }
  bool twins = false;
  avatarInst_s* baby = part->actorBaby;
  if (baby != nullptr) {
    if (part->isVariant != 0) {
      entityBodyPinataAnimalSetVariantColour(AnimalBody(baby), part->variantIndex);
    }
    support::supportPinataMsg_Send_SetResident(part->actorBaby, 1u, 1u);
    if (isTwin != 0 && BudgetTakes(tag)) {
      HatchTwin(egg, tag, &twinPos);
      twins = true;
    }
  }
  AnnounceHatch(egg, origin, twins);
  for (avatarInst_s* hatched : {part->actorBaby.get(), part->secondBaby.get()}) {
    if (hatched != nullptr) {
      Juice(hatched)->objToNotifyOnSceneInsert = egg;
    }
  }
  return 1;
}
DETIP_NATIVE(rex_spawn_egg_82334638, entityAvatarPinataEgg_meCreateBaby);

}  // namespace detip::native::entity
