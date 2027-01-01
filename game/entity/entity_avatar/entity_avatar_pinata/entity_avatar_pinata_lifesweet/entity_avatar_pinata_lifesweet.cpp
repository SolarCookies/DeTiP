// entity_avatar_pinata_lifesweet, native: the life sweet, the sweet that gives the pinata that eats it a health bonus:
// its class (the pinata avatar's with the sweet's own slots and net syncs), its sweet part, its egg texture and its
// save.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_lifesweet/entity_avatar_pinata_lifesweet.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/scene/scene_control.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/tags/tags.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using avatar::avatarInst_s;

namespace {

constexpr int32_t kDefIdLifeSweet = 54;  // objDefId_e of the class
constexpr uint32_t kLifeSweetEatenAddress = 0x8234DAF0;  // entityAvatarPinataLifeSweetEaten, a save's function address

constexpr const char* kEggOverrideName = "Bee-Egg01-small";                          // 0x8212DEF4
constexpr const char* kEggTextureFormat = "aid_texture_pinata_avatar_egg_%s_light";  // 0x8212D68C
constexpr char kAssetIdTag[] = {'a', 'i', 'd', '_'};                                 // what an aid string starts with
constexpr uint32_t kAidTextSize = 128;   // the aid text the stats fill (the original's frame)

constexpr uint32_t kMsgInserted = 163;       // the object message of an avatar put in a scene
constexpr uint32_t kMsgSweetInserted = 253;  // what the scene's controllers are told
constexpr uint32_t kControllerType = 128;
constexpr int32_t kActiveSceneState = 1;
constexpr uint32_t kValueBonusLife = 3;

constexpr float kSecondsPerMinute = 60.0f;  // 0x821611C0

constexpr uint32_t kNodeSweet = 0xFFFFB401u;  // supportPinataAvatarSweet_s

// Message 253: a sweet put in the scene.
struct SweetInsertedMsg {
  obj::objMsg_s head;
  Ptr<avatarInst_s> sweet;
};

// A function answering 1, which the guest puts in the juice's can be eaten slot (0x8237ACF8). Native only: the slot's
// own stand in.
uint32_t ReturnOne([[maybe_unused]] avatarInst_s* avatar) {
  return 1;
}

void Tick(avatarInst_s* sweet) {
  entityAvatarPinataLifeSweet_meInstTick(sweet);
}

}  // namespace

// entityAvatarPinataLifeSweet_meGetSize(sizeInfo): a life sweet's instance and parameter sizes (4496 and 768 bytes on
// the guest).
void entityAvatarPinataLifeSweet_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataLifeSweetInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataSweetParams_s>();
}
DETIP_NATIVE(sub_8234D648, entityAvatarPinataLifeSweet_meGetSize);

// entityAvatarPinataLifeSweetClassFuncGet() (IDA: entityAvatarPinataLifeSweet_ClassFuncInit): the life sweet's function
// table, filled on the first call.
obj::objFunc_s* entityAvatarPinataLifeSweetClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataLifeSweetInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] { entityAvatarPinataLifeSweetClassFuncInit(table.funcs); });
}
DETIP_NATIVE(sub_8234D660, entityAvatarPinataLifeSweetClassFuncGet);

// entityAvatarPinataLifeSweetClassFuncInit(funcs): the pinata avatar's table with the life sweet's slots over it: its
// size, constructor, destructor and messages, its tick and draw, and the live create (0), version 1 (4) and version 2
// (5) net sync sets, the params sizes and some unpacks the sweet's. It always fills the life sweet's own table,
// whatever it is given.
void entityAvatarPinataLifeSweetClassFuncInit([[maybe_unused]] pinataavatar::pinataavatarFunc_s* funcs) {
  pinataavatar::pinataavatarFunc_s* table = avatar_support::ClassFuncs<entityAvatarPinataLifeSweetInst_s>().funcs;
  pinataavatar::pinataavatarClassFuncInit(table);
  obj::objFunc_s& objFuncs = table->avatar.objFunctions;
  objFuncs.getSize = entityAvatarPinataLifeSweet_meGetSize;
  objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataLifeSweet_meInstConstruct>;
  objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataLifeSweet_meInstDestruct>;
  objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataLifeSweet_meInstMessage>;
  table->avatar.tickX = Tick;
  table->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], _entityAvatarPinataLifeSweetNetSyncPackCreate, _entityAvatarPinataLifeSweetNetSyncUnpackCreate, _entityAvatarPinataLifeSweetNetSyncGetCreateSize, _entityAvatarPinataSweetNetSyncGetCreateParamsSize, _entityAvatarPinataLifeSweetNetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV1CreateSlave], _entityAvatarPinataLifeSweetDOV1NetSyncPackCreate, _entityAvatarPinataLifeSweetDOV1NetSyncUnpackCreate, _entityAvatarPinataLifeSweetDOV1NetSyncGetCreateSize, _entityAvatarPinataLifeSweetDOV1NetSyncGetCreateParamsSize, _entityAvatarPinataLifeSweetDOV1NetSyncCreateExecute);
  avatar_support::SetNetSync(objFuncs.netsync[obj::kSetDOV2Create], _entityAvatarPinataLifeSweetDOV2NetSyncPackCreate, _entityAvatarPinataLifeSweetDOV2NetSyncUnpackCreate, _entityAvatarPinataLifeSweetDOV2NetSyncGetCreateSize, _entityAvatarPinataLifeSweetDOV2NetSyncGetCreateParamsSize, _entityAvatarPinataLifeSweetDOV2NetSyncCreateExecute);
}
DETIP_NATIVE(sub_8234D6C0, entityAvatarPinataLifeSweetClassFuncInit);

// entityAvatarPinataLifeSweet_meInstConstruct(sweet, params, loading): the juice's callbacks, the egg texture of the
// sweet's stats tag on its model (when the model has the override), and the sweet part set up from its stats' times.
// The original reads the stats from guest address 0 on when there are none. Returns 1.
uint32_t entityAvatarPinataLifeSweet_meInstConstruct(avatarInst_s* sweet, const obj::objParams_s* params, int32_t loading) {
  entityAvatarPinataLifeSweetInst_s* part = LifeSweetOf(sweet);
  const stats::statsAvatarLifeSweet_s* stats = LifeSweetStats(sweet);
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(sweet);
  if (juice != nullptr) {
    pinatajuice::pinatajuiceSetCanBeEaten(juice, ReturnOne);
    pinatajuice::pinatajuiceSetRePos(juice, support::supportPinataAvatarPosRePosOnDiggSurfByVolume);
  }
  gl::glModelTexOverride_s* egg = gl::glModelTexOverrideAlloc(sweet->_model.draw, kEggOverrideName);
  part->eggOverride = egg;
  if (egg != nullptr) {
    char aid[kAidTextSize];
    stats::statsCommonGetAidFromTag(avatar_support::PinataAvatarOf(sweet)->juice.tag, aid, kEggTextureFormat);
    if (std::memcmp(aid, kAssetIdTag, sizeof(kAssetIdTag)) == 0) {
      void* texture = asset::assetManOpen(aid);
      part->eggTexture = texture;
      gl::glModelTexOverrideReplaceTexture(part->eggOverride, texture, 0u);
    }
  }
  const float time = stats->sweetStats.hiddenFromAiTime;
  const float size = stats->sweetStats.damping;
  const float timeSeconds = time * kSecondsPerMinute;
  const float rotting = support::supportPinataAvatarSweetCommonStatsGetRottingTime(&stats->sweetStats);
  const float healthy = support::supportPinataAvatarSweetCommonStatsGetHealthyTime(&stats->sweetStats);
  support::supportPinataAvatarSweetInit(sweet, &part->sweet, &SweetParamsOf(params)->init, healthy, rotting, size, timeSeconds, 0u, 0.0f, loading);
  part->sweet.eatenCallback = entityAvatarPinataLifeSweetEaten;
  return 1;
}
DETIP_NATIVE(sub_8234D7E0, entityAvatarPinataLifeSweet_meInstConstruct);

// entityAvatarPinataLifeSweet_meInstDestruct(sweet): the egg texture and its override let go, the sweet part destroyed.
void entityAvatarPinataLifeSweet_meInstDestruct(avatarInst_s* sweet) {
  entityAvatarPinataLifeSweetInst_s* part = LifeSweetOf(sweet);
  if (part->eggTexture != nullptr) {
    gl::glModelReleaseTextureOverides(sweet->_model.draw);
    part->eggTexture = nullptr;
  }
  gl::glModelTexOverride_s* egg = part->eggOverride;
  if (egg != nullptr) {
    gl::glModelTexOverrideReplaceTexture(egg, nullptr, 0u);
    gl::glMemFree(egg);
    part->eggOverride = nullptr;
  }
  support::supportPinataAvatarSweetDestruct(sweet, &part->sweet);
}
DETIP_NATIVE(sub_8234D940, entityAvatarPinataLifeSweet_meInstDestruct);

// entityAvatarPinataLifeSweet_meInstTick(sweet): the sweet part ticked, the egg override moved on to the avatar's step
// time, and the pinata avatar's tick.
void entityAvatarPinataLifeSweet_meInstTick(avatarInst_s* sweet) {
  entityAvatarPinataLifeSweetInst_s* part = LifeSweetOf(sweet);
  const float time = sweet->_timer.secs;
  support::supportPinataAvatarSweetTick(sweet, &part->sweet);
  gl::glModelTexOverride_s* egg = part->eggOverride;
  if (egg != nullptr) {
    gl::glModelTexOverrideUpdate(egg, time);
  }
  pinataavatar::pinataavatarInstTick(sweet);
}
DETIP_NATIVE(sub_8234D9B0, entityAvatarPinataLifeSweet_meInstTick);

// entityAvatarPinataLifeSweet_meInstMessage(sweet, msg): the message to the sweet part, then (unless it took it) to the
// pinata avatar. A sweet put in the active scene tells Dastardos (the garden's Dastardos controller's actor, +0x4B1C's
// +0xA0); one put in any scene tells the scene's sweet controllers (message 253 with the sweet). Returns the last
// handler's answer (0 after the controllers, whose send has no answer natively).
uint32_t entityAvatarPinataLifeSweet_meInstMessage(avatarInst_s* sweet, obj::objMsg_s* msg) {
  uint32_t result = support::supportPinataAvatarSweetMessage(sweet, &LifeSweetOf(sweet)->sweet, msg);
  if (result != 0) {
    result = pinataavatar::_pinataavatarMessageHandler(sweet, msg);
  }
  if (msg->id != kMsgInserted) {
    return result;
  }
  app::appScene_s* scene = sweet->scene;
  if (scene == app::appSceneGetSceneInState(kActiveSceneState)) {
    garden::gardenMain_s* garden = garden::gardenMainGetGarden();
    scene::sceneControlObjInst_s* const dastardos = entity::scenecontrol::entitySceneControlPinataDastardosWorkspaceGetController(&garden->dastardos);
    avatarInst_s* target = dastardos != nullptr ? entity::scenecontrol::entitySceneControlPinataDastardosGetActor(dastardos) : nullptr;
    if (target != nullptr) {
      support::supportMsg_Send_NotifyOfAvatarInserted(actor::AsObj(target), sweet);
    }
  }
  SweetInsertedMsg inserted{};
  obj::objMsgInit(&inserted.head, kMsgSweetInserted);
  inserted.sweet = sweet;
  scene::sceneControlSendMsgToAllControllersOfTypeInScene(scene, kControllerType, &inserted.head);
  return 0;
}
DETIP_NATIVE(sub_8234DA08, entityAvatarPinataLifeSweet_meInstMessage);

// entityAvatarPinataLifeSweetEaten(sweet, eater): the eater's life raised by the sweet's life bonus, when it has one,
// the eater is this box's, and it is not a pest (unless the sweet is for pests too). The original reads the stats from
// guest address 0 on when there are none.
void entityAvatarPinataLifeSweetEaten(avatarInst_s* sweet, avatarInst_s* eater) {
  const stats::statsAvatarLifeSweet_s* stats = LifeSweetStats(sweet);
  const int32_t tag = eater->_pinata.tag;
  bool pest = false;
  if (support::supportPinataTagClassify(tag) == 0) {
    pest = tags::IsSour(tag);
  }
  const int32_t forPests = stats->priceIncrease.effectPests;
  const float bonus = static_cast<float>(stats->priceIncrease.effectValue);
  const bool allowed = forPests != 0 || !pest;
  if (!(bonus > 0.0f) || !allowed || !avatar::IsLocal(eater)) {
    return;
  }
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(eater);
  const float life = static_cast<float>(pinatajuice::pinatajuiceGetCurrentValue(juice));
  const int32_t value = ml::fpu::ConvertToInt32TowardZero(static_cast<double>(life + bonus));
  pinatajuice::pinatajuiceSetValueBonus(juice, kValueBonusLife, value);
}
DETIP_NATIVE(sub_8234DAF0, entityAvatarPinataLifeSweetEaten);

// entityAvatarPinataLifeSweetInst_Serialise(stream, sweet): sweetData.
int32_t entityAvatarPinataLifeSweetInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* sweet) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataLifeSweetInst_s>());
  serialise::RWStructure(stream, &LifeSweetOf(sweet)->sweet, "sweetData", kNodeSweet, 1u, support::supportPinataAvatarSweet_Serialise);
  return 1;
}
DETIP_NATIVE(sub_8234DC08, entityAvatarPinataLifeSweetInst_Serialise);

// The life sweet's class getter put on the native object factory (native only: the guest's class table has it from the
// start) and its eaten callback on the save's function addresses. Runs once before the first life sweet is made.
void entityAvatarPinataLifeSweetInstall() {
  obj::objDefSetClassFuncGet(kDefIdLifeSweet, entityAvatarPinataLifeSweetClassFuncGet);
  serialise::serialiseFunctionAddressInstall(kLifeSweetEatenAddress, reinterpret_cast<serialise::serialiseAnyFunction>(&entityAvatarPinataLifeSweetEaten));
}

}  // namespace detip::native::entity
