// entity mind pinata animal imap cellformat, native (stage 1 game/entity/entity_mind/entity_mind_pinata/
// entity_mind_pinata_animal/entity_mind_pinata_animal_imap/entity_mind_pinata_animal_imap_cellformat.cpp): the animal
// cell format, the influence map cell layout with the food and friend or foe influences.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_imap/entity_mind_pinata_animal_imap_cellformat.h"

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_imap.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_pending.h"
#include "game/entity/entity_mind_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/imap/imap.h"
#include "game/obj/obj.h"

namespace detip::native::entity {

namespace {

constexpr char kClassIdFormat[] = "objDefId_%s";
constexpr uint32_t kAnimalCellFormatTag = 112;  // objTag_e (the beta's Pinata_Scene_CellFormat)

// The influences (imapInfluenceCommon_s): kept as 16 bit values (the beta's imapInfluenceType_F16), from the avatars
// the animal sees (food also from the scene's objects).
constexpr uint32_t kInfluenceTypeF16 = 1;
constexpr uint32_t kInfluenceStorageF16 = 1;
constexpr uint32_t kInfluenceSizeF16 = 2;
constexpr uint32_t kSourcesFood = 3;
constexpr uint32_t kSourcesFriendFoe = 1;

// The pinata animal imap cell format's function table (0x83EDCC48) and whether it is filled (the byte at 0x83EDCCF0).
imap::imapCellFormatFunc_s* CellFormatFuncs() {
  static imap::imapCellFormatFunc_s* const funcs = New<imap::imapCellFormatFunc_s>();
  return funcs;
}

bool g_cellFormatFuncsReady = false;

// The table's size slot: the guest's points at a getter the linker shares with the actor state (sub_821BE468, 128 and
// 200 bytes), which are this class's sizes on the guest. Natively the sizes are this class's own.
void CellFormatGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(imap::imapCellFormatInst_s);
  sizeInfo->parameters = sizeof(entityMindPinataAnimalIMapCellFormatParams_s);
}

// The perception slot of both influences: a shared function that returns 1 (ReturnOne, 0x8237ACF8), so every source
// is perceived.
int32_t PerceiveAlways([[maybe_unused]] avatar::avatarInst_s* actor, [[maybe_unused]] avatar::avatarInst_s* source) {
  return 1;
}

// meCreateInfluences(cellFormat, params): the animal cell format's two influences (imapInfluenceCreate, inlined), food
// and friend or foe, both 16 bit, falling off linearly by the parameters' constants, added to the format.
void meCreateInfluences(imap::imapCellFormatInst_s* cellFormat, const entityMindPinataAnimalIMapCellFormatParams_s* params) {
  const float foodConstant = params->falloffConstantFood;
  imap::imapInfluenceCommon_s* const food = static_cast<imap::imapInfluenceCommon_s*>(gl::glMemAlloc(sizeof(imap::imapInfluenceCommon_s)));
  food->falloffConstant = foodConstant;
  food->storageType = kInfluenceStorageF16;
  food->type = kInfluenceTypeF16;
  food->falloffFn = imap::imapInfluenceFalloffLinear;
  food->perceptionFn = PerceiveAlways;
  food->evaluateFn = entityMindPinataAnimalIMapEvaluateInfluence_Food;
  food->size = kInfluenceSizeF16;
  food->candidateSourceSceneList = kSourcesFood;
  const float friendFoeConstant = params->falloffConstantFriendFoe;
  imap::imapInfluenceCommon_s* const friendFoe = static_cast<imap::imapInfluenceCommon_s*>(gl::glMemAlloc(sizeof(imap::imapInfluenceCommon_s)));
  friendFoe->falloffConstant = friendFoeConstant;
  friendFoe->storageType = kInfluenceStorageF16;
  friendFoe->size = kInfluenceSizeF16;
  friendFoe->type = kInfluenceTypeF16;
  friendFoe->falloffFn = imap::imapInfluenceFalloffLinear;
  friendFoe->perceptionFn = PerceiveAlways;
  friendFoe->evaluateFn = entityMindPinataAnimalIMapEvaluateInfluence_FriendFoe;
  friendFoe->candidateSourceSceneList = kSourcesFriendFoe;
  imap::imapCellFormatInstAddInfluence(cellFormat, food);
  imap::imapCellFormatInstAddInfluence(cellFormat, friendFoe);
}
DETIP_NATIVE(sub_82395200, meCreateInfluences);

// meInstConstruct(cellFormat, params, fromStream): the cell format's influences, made from its parameters. Always
// succeeds.
int32_t meInstConstruct(obj::objInst_s* cellFormat, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  meCreateInfluences(reinterpret_cast<imap::imapCellFormatInst_s*>(cellFormat), reinterpret_cast<const entityMindPinataAnimalIMapCellFormatParams_s*>(params));
  return 1;
}
DETIP_NATIVE(sub_82395188, meInstConstruct);

// meCopyConstruct(cellFormat): a new animal cell format made from default parameters, a copy of cellFormat.
imap::imapCellFormatInst_s* meCopyConstruct(const imap::imapCellFormatInst_s* cellFormat) {
  entityMindPinataAnimalIMapCellFormatParams_s params;
  entityMindPinataAnimalIMapCellFormatParamsInit(&params);
  imap::imapCellFormatInst_s* const copy = reinterpret_cast<imap::imapCellFormatInst_s*>(obj::objFactoryNewInstX(&params.cellFormat.__objParameters));
  imap::imapCellFormatInstCopy(copy, cellFormat);
  return copy;
}
DETIP_NATIVE(sub_823951B0, meCopyConstruct);

}  // namespace

// entityMindPinataAnimalIMapCellFormatClassFuncGet(): the pinata animal imap cell format's function table, filled on
// the first call: imapCellFormatClassFuncInit's, with its own slots. On the first call the original returns what the
// base init leaves in r3 rather than the table; natively the table is returned every time.
obj::objFunc_s* entityMindPinataAnimalIMapCellFormatClassFuncGet() {
  imap::imapCellFormatFunc_s* const funcs = CellFormatFuncs();
  if (g_cellFormatFuncsReady) {
    return &funcs->__objFunc;
  }
  imap::imapCellFormatClassFuncInit(funcs);
  funcs->__objFunc.getSize = CellFormatGetSize;
  funcs->__objFunc.constructor = meInstConstruct;
  funcs->__objFunc.destructor = obj::objNullDestructor;
  funcs->__objFunc.message = obj::objNullMessage;
  funcs->copyConstruct = meCopyConstruct;
  g_cellFormatFuncsReady = true;
  return &funcs->__objFunc;
}
DETIP_NATIVE(sub_82395068, entityMindPinataAnimalIMapCellFormatClassFuncGet);

// entityMindPinataAnimalIMapCellFormatParamsInit(params): a cell format's parameters with the animal cell format's
// size, class and tag names (objParamsSetSize, SetObjDefId and SetTag, inlined), and both falloff constants 1
// (entityMindPinataAnimalIMapCellFormatParamsSetFalloffConstants, inlined).
void entityMindPinataAnimalIMapCellFormatParamsInit(entityMindPinataAnimalIMapCellFormatParams_s* params) {
  imap::imapCellFormatParamsInit(&params->cellFormat);
  obj::objParams_s* const objParams = &params->cellFormat.__objParameters;
  objParams->size = static_cast<uint16_t>(sizeof(entityMindPinataAnimalIMapCellFormatParams_s));
  libcmt::sprintf_s(objParams->classId, obj::kObjParamsTextSize, kClassIdFormat, obj::objDefGetClassName(kDefIdEntityMindPinataAnimalIMapCellFormat));
  libcmt::strncpy_s(objParams->tag, obj::kObjParamsTextSize, obj::objTagGetName(kAnimalCellFormatTag), obj::kObjParamsTextSize - 1);
  params->falloffConstantFood = 1.0f;
  params->falloffConstantFriendFoe = 1.0f;
}
DETIP_NATIVE(sub_823950F0, entityMindPinataAnimalIMapCellFormatParamsInit);

}  // namespace detip::native::entity
