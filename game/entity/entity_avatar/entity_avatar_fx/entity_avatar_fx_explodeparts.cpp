// entity_avatar_fx_explodeparts, native: an avatar that is the exploding copy of another one: a clone of its model
// whose parts fly apart (supportAvatarExplode), with a callout played when it begins.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_pending.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/tags/sweet_tags.h"

namespace detip::native::entity {

namespace {

constexpr int32_t kClassId = 12;  // objDefId_e of the class
constexpr uint32_t kTag = 7;      // objTag_e of the parameters
constexpr char kClassIdFormat[] = "objDefId_%s";  // 0x82121C2C

constexpr uint32_t kMsgSetScene = 44;  // objMsg_e: the avatar is put in a scene
constexpr uint32_t kMsgBegin = 163;

constexpr float kDefaultSpeed = 12.0f;                              // 0x821613F4
constexpr float kDefaultSpread = 3.0f;                              // 0x8212B3DC
constexpr float kDefaultSpin = std::bit_cast<float>(0x3E4CCCCDu);  // 0.2, 0x820C92DC
constexpr float kDefaultLife = 1.0f;                                // 0x8215C734
constexpr ml::mlColour_s kWhite = {0xFF, 0xFF, 0xFF, 0xFF};         // 0x820E8FF8

constexpr int32_t kCalloutBegin = 23;  // the callout every explosion plays when it begins
constexpr int32_t kCalloutFirst = 2;   // its own callout is played when it is one of 2 to 171
constexpr int32_t kCalloutEnd = 172;

constexpr uint32_t kNodeExplode = 9058;  // supportAvatarExplode_s

// The class's function table (0x83EDF020 on the guest, its ready byte at 0x83EDF0E0): the avatar's.
struct ExplodePartsTag {};

void Tick(avatar::avatarInst_s* inst) {
  entityAvatarFxExplodeParts_meInstTick(inst);
}

// avatarCalloutExec(inst + callout, id, 0, 0, inst, inst): the avatar runs one of its callouts on itself.
int32_t CalloutExec(avatar::avatarInst_s* inst, int32_t id) {
  return avatar::avatarCalloutExec(&inst->_callout, id, nullptr, nullptr, inst, inst);
}

}  // namespace

// entityAvatarFxExplodeParts_meGetSize(sizeInfo): the avatar with its part, and its parameters (2464 and 496 bytes on
// the guest).
void entityAvatarFxExplodeParts_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::AvatarPartOffset<entityAvatarFxExplodePartsInst_s>() + static_cast<uint32_t>(sizeof(entityAvatarFxExplodePartsInst_s));
  sizeInfo->parameters = static_cast<uint32_t>(sizeof(entityAvatarFxExplodePartsParams_s));
}
DETIP_NATIVE(sub_8220D2E8, entityAvatarFxExplodeParts_meGetSize);

// entityAvatarFxExplodePartsClassFuncGet(): the class's function table, the avatar's with its own slots over it.
obj::objFunc_s* entityAvatarFxExplodePartsClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<ExplodePartsTag, avatar::avatarFunc_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    avatar::avatarFunc_s* funcs = table.funcs;
    avatar::avatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->objFunctions;
    objFuncs.getSize = entityAvatarFxExplodeParts_meGetSize;
    objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarFxExplodeParts_meInstConstruct>;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarFxExplodeParts_meInstDestruct>;
    objFuncs.message = avatar_support::MessageSlot<entityAvatarFxExplodeParts_meInstMessage>;
    funcs->tickX = Tick;
  });
}
DETIP_NATIVE(sub_8220D300, entityAvatarFxExplodePartsClassFuncGet);

// entityAvatarFxExplodePartsParamsInit(params, source): the parameters of an explosion of source (null for none): its
// position and rotation (zero without a source), its scene, and the explosion's defaults. (The original's frame left 12
// bytes of stack in the id parameters through objParamsDisableIdParams; natively objParamsInit decides them.)
void entityAvatarFxExplodePartsParamsInit(entityAvatarFxExplodePartsParams_s* params, avatar::avatarInst_s* source) {
  avatar::avatarParamsInit(&params->avatar);
  obj::objParams_s& objParams = params->avatar.objParams;
  objParams.size = static_cast<uint16_t>(sizeof(entityAvatarFxExplodePartsParams_s));  // 496 on the guest
  libcmt::strncpy_s(objParams.tag, obj::kObjParamsTextSize, obj::objTagGetName(kTag), obj::kObjParamsTextSize - 1);
  libcmt::sprintf_s(objParams.classId, obj::kObjParamsTextSize, kClassIdFormat, obj::objDefGetClassName(kClassId));
  ml::mlVec position = {0.0f, 0.0f, 0.0f};
  ml::mlRot_s rotation = {0.0f, 0.0f, 0.0f};
  if (source != nullptr) {
    avatar::avatarPosGet(source, &position);
    avatar::avatarRotGetPYR(source, &rotation);
  }
  params->avatar.position = position;
  params->avatar.rotation = rotation;
  params->avatar.shadowType = 1;  // +0x11C: stage 1 names it "the rotation is set"; the avatar module reads it as the shadow type
  if (source != nullptr) {
    objParams.scene = source->scene;
  }
  params->gravity = 0.0f;
  params->source = source;
  params->calloutId = 0;
  params->count = 0u;
  params->speed = kDefaultSpeed;
  params->spread = kDefaultSpread;
  params->spin = kDefaultSpin;
  params->life = kDefaultLife;
  // The clone aid cleared (the original's std of a zero doubleword): a stale one would make supportAvatarCloneAll copy
  // the source into a garbage model.
  for (uint8_t& byte : params->cloneModelAid) {
    byte = 0;
  }
}
DETIP_NATIVE(sub_8220D388, entityAvatarFxExplodePartsParamsInit);

uint32_t entityAvatarFxExplodePartsParamsSize() {
  return static_cast<uint32_t>(sizeof(entityAvatarFxExplodePartsParams_s));
}

uint32_t* entityAvatarFxExplodePartsParamsGetKind(entityAvatarFxExplodePartsParams_s* params) {
  return reinterpret_cast<uint32_t*>(&params->calloutId);
}

float* entityAvatarFxExplodePartsParamsGetSpeed(entityAvatarFxExplodePartsParams_s* params) {
  return &params->speed;
}

float* entityAvatarFxExplodePartsParamsGetUnit(entityAvatarFxExplodePartsParams_s* params) {
  return &params->spread;
}

uint32_t* entityAvatarFxExplodePartsParamsGetWord472(entityAvatarFxExplodePartsParams_s* params) {
  return &params->count;
}

float* entityAvatarFxExplodePartsParamsGetSpin(entityAvatarFxExplodePartsParams_s* params) {
  return &params->gravity;
}

float* entityAvatarFxExplodePartsParamsGetSpread(entityAvatarFxExplodePartsParams_s* params) {
  return &params->spin;
}

float* entityAvatarFxExplodePartsParamsGetScale(entityAvatarFxExplodePartsParams_s* params) {
  return &params->avatar.modelScale;
}

// entityAvatarFxExplodeParts_meInstConstruct(inst, params, fromStream): a new explosion (nothing to do when built from a
// stream): the source's model cloned and drawn white without blend, the explosion set up, the source's sounds taken
// over; some sources' explosions are always visible.
uint32_t entityAvatarFxExplodeParts_meInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  if (fromStream != 0) {
    return 1;
  }
  const auto* params = reinterpret_cast<const entityAvatarFxExplodePartsParams_s*>(objParams);
  entityAvatarFxExplodePartsInst_s* part = ExplodePartsOf(inst);
  avatar::avatarInst_s* source = params->source;
  if (source != nullptr) {
    support::supportAvatarCloneAll(inst, source, params->cloneModelAid);
    inst->_draw.blend.r = 0;
    inst->_draw.blend.g = 0;
    inst->_draw.blend.b = 0;
    inst->_draw.colour = kWhite;
  }
  avatar::avatarMtxBuild(inst);
  // IDA (0x8220D538): the count goes in r9 (pauseLifetime) and spread, speed, life, gravity and spin in f1 to f5 (fadetime,
  // lifetime, effectScale, minSpeed, maxSpeed); the parameters keep stage 1's names.
  support::supportAvatarExplodeInit(&part->explode, params->avatar.objParams.scene, inst, params->count, params->spread, params->speed, params->life, params->gravity, params->spin);
  part->calloutId = params->calloutId;
  avatar::avatarInst_s* from = params->source;
  if (from == nullptr) {
    return 1;
  }
  if (tags::IsBadSweet(from->_pinata.tag)) {
    inst->_draw.flags |= avatar::kDrawFlagAlwaysVisible;
  }
  avatar::avatarSfxTransferSounds(inst, params->source);
  return 1;
}
DETIP_NATIVE(sub_8220D4D8, entityAvatarFxExplodeParts_meInstConstruct);

// entityAvatarFxExplodeParts_meInstDestruct(inst): the model's texture overrides and the explosion let go.
void entityAvatarFxExplodeParts_meInstDestruct(avatar::avatarInst_s* inst) {
  model::modelInst_s* model = inst->_model.draw;
  if (model != nullptr) {
    gl::glModelReleaseTextureOverides(model);
  }
  support::supportAvatarExplodeRelease(&ExplodePartsOf(inst)->explode);
}
DETIP_NATIVE(sub_8220D5A8, entityAvatarFxExplodeParts_meInstDestruct);

// entityAvatarFxExplodeParts_meInstTick(inst): the avatar's tick, then the explosion's.
void entityAvatarFxExplodeParts_meInstTick(avatar::avatarInst_s* inst) {
  avatar::_avatarTickInst(inst);
  support::supportAvatarExplodeTick(&ExplodePartsOf(inst)->explode, 1u);
}
DETIP_NATIVE(sub_8220D5E8, entityAvatarFxExplodeParts_meInstTick);

// entityAvatarFxExplodeParts_meInstMessage(inst, msg): the avatar's handler, then: in a scene the explosion stops
// colliding and drops its look ats; on begin it plays the begin callout and its own one (ids 2 to 171). Returns what
// the original leaves in r3: the last callout's answer on begin, the avatar handler's otherwise.
uint32_t entityAvatarFxExplodeParts_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg) {
  uint32_t result = avatar::_avatarMessageHandler(inst, msg);
  const uint32_t id = msg->id;
  if (id == kMsgSetScene) {
    inst->_hit.hitMask = 0u;
    inst->_deflect.surfaceMask = 0u;
    avatar::avatarLookAtRemoveAll(inst);
    return result;
  }
  if (id != kMsgBegin) {
    return result;
  }
  result = static_cast<uint32_t>(CalloutExec(inst, kCalloutBegin));
  const int32_t callout = ExplodePartsOf(inst)->calloutId;
  if (callout >= kCalloutFirst && callout < kCalloutEnd) {
    result = static_cast<uint32_t>(CalloutExec(inst, callout));
  }
  return result;
}
DETIP_NATIVE(sub_8220D620, entityAvatarFxExplodeParts_meInstMessage);

// entityAvatarFxExplodePartsInst_Serialise(stream, inst): the explosion as a sub structure, then the callout id.
int32_t entityAvatarFxExplodePartsInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst) {
  entityAvatarFxExplodePartsInst_s* part = ExplodePartsOf(inst);
  obj::objSizeInfo_s sizes{};
  entityAvatarFxExplodeParts_meGetSize(&sizes);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizes.instance);
  serialise::RWStructure(stream, &part->explode, "explode", kNodeExplode, 1u, support::supportAvatarExplode_Serialise);
  serialise::RWIntLeaveSuccess(stream, &part->calloutId, "calloutId");
  return 1;
}
DETIP_NATIVE(sub_8220D6D0, entityAvatarFxExplodePartsInst_Serialise);

// The explode parts class getter put on the native object factory (native only: the guest's class table has it from the
// start). Runs once before the first explode parts is made.
void entityAvatarFxExplodePartsInstall() {
  obj::objDefSetClassFuncGet(12, entityAvatarFxExplodePartsClassFuncGet);
}

}  // namespace detip::native::entity
