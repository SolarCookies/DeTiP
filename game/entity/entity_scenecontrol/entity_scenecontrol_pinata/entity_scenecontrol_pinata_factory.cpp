// entity_scenecontrol_pinata_factory, native: the pinata factory scene controller: the garden's maker of the scene
// controllers of its activities (attacks, fights, meetings, matings, competitions), each kind up to its limit.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_factory.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgControllerRemoved = 164;
constexpr uint32_t kMsgSceneEnd = 167;

// The units the factory makes (the table at 0x82BD4550, 8 bytes each): the asset ref label of the unit's parameters
// and how many of it the factory makes at most (-1 for no limit).
struct FactoryUnit {
  const char* label;
  int32_t most;
};
constexpr FactoryUnit kUnits[] = {
    {"attackscenecontrol", 1},
    {"fightscenecontrol", 1},
    {"fightaudiencescenecontrol", 1},
    {"playscenecontrol", -1},
    {"meetscenecontrol", -1},
    {"matescenecontrol", -1},
    {"compmanagerscenecontrol", 1},
};

// meGetSize(sizeInfo): an instance and its parameters (184 and 208 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataFactoryInst_s, scene::sceneControlObjParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823C89F0, meGetSize);

// meInstConstruct(inst): the factory's list of units. Always 1.
int32_t meInstConstruct(entitySceneControlPinataFactoryInst_s* inst, [[maybe_unused]] const scene::sceneControlObjParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  ds::dsList2ConstructX(&inst->sceneControlList, static_cast<int32_t>(sizeof(entitySceneControlPinataFactoryUnit_s)), 1, 0);
  return 1;
}
DETIP_NATIVE(sub_823C8A90, meInstConstruct);

// meInstDestruct(inst): the factory's list destructed.
void meInstDestruct(entitySceneControlPinataFactoryInst_s* inst) {
  ds::dsList2Destruct(&inst->sceneControlList);
}
DETIP_NATIVE(sub_823C8AC8, meInstDestruct);

// entitySceneControlPinataFactory_meInstMessage(inst, msg): the factory becomes the garden's (163) and stops being it
// (167); a removed controller (164) leaves its list of made objects. Then the scene controller's handling.
void meInstMessage(entitySceneControlPinataFactoryInst_s* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgSceneBegin) {
    scene::scenePinataSetFactory(app::appSceneGetPinata(inst->base.scene), inst);
  } else if (id == kMsgControllerRemoved) {
    ds::dsList2_s* const list = &inst->sceneControlList;
    const void* const removed = AsMsg<scene::sceneMsgController_s>(msg)->controller.get();
    for (uint8_t* entry = list->base; entry < list->top.get(); entry += list->blockSize) {
      if (reinterpret_cast<entitySceneControlPinataFactoryUnit_s*>(entry)->control.get() == removed) {
        ds::dsList2RemoveBlock(list, entry);
        break;
      }
    }
  } else if (id == kMsgSceneEnd) {
    scene::scenePinataSetFactory(app::appSceneGetPinata(inst->base.scene), nullptr);
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823C8AD0, meInstMessage);

// A made object's entry as a member structure of the list: its object by pointer and its unit id (whose result the
// original drops).
int32_t FactoryUnitSerialise(serialise::serialiseStream_s* stream, entitySceneControlPinataFactoryUnit_s* unit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataFactoryUnit_s));
  serialise::RWPointer(stream, &unit->control, "control");
  serialise::RWIntLeaveSuccess(stream, &unit->id, "id");
  return 1;
}

}  // namespace

// entitySceneControlPinataFactoryClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataFactoryClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = NullTick;
  });
}
DETIP_NATIVE(sub_823C8A08, entitySceneControlPinataFactoryClassFuncGet);

// entitySceneControlPinataFactoryGetParams(inst, id): a copy of the object params of the factory's unit `id`, placed in
// the factory's scene.
obj::objParams_s* entitySceneControlPinataFactoryGetParams(entitySceneControlPinataFactoryInst_s* inst, uint32_t id) {
  char aidText[128];
  uint8_t aid[obj::kAidSize];
  game::gameAssetRefGetAidString(kUnits[id].label, aidText);
  asset::statsCommonGetStatsAidFromTag(aidText, aid);
  obj::objParams_s* const params = obj::objParamsAssetOpenDuplicate(aid);
  params->scene = inst->base.scene;
  return params;
}
DETIP_NATIVE(sub_823C8B90, entitySceneControlPinataFactoryGetParams);

// entitySceneControlPinataFactoryAddNewObject(factory, params, id): a new object of unit `id`, unless the factory
// already made as many as the unit allows; kept in the factory's list with its id. The object, or null.
obj::objInst_s* entitySceneControlPinataFactoryAddNewObject(entitySceneControlPinataFactoryInst_s* factory, obj::objParams_s* params, uint32_t id) {
  ds::dsList2_s* const list = &factory->sceneControlList;
  int32_t count = 0;
  for (uint8_t* block = list->base; block < list->top.get();) {
    const int32_t blockId = reinterpret_cast<entitySceneControlPinataFactoryUnit_s*>(block)->id;
    block += list->blockSize;
    count += static_cast<uint32_t>(blockId) == id ? 1 : 0;
  }
  if (count == kUnits[id].most) {
    return nullptr;
  }
  obj::objInst_s* const object = obj::objFactoryNewInstX(params);
  if (object != nullptr) {
    auto* const entry = static_cast<entitySceneControlPinataFactoryUnit_s*>(ds::dsList2Insert(list));
    entry->control = object;
    entry->id = static_cast<int32_t>(id);
  }
  return object;
}
DETIP_NATIVE(sub_823C8BF0, entitySceneControlPinataFactoryAddNewObject);

// entitySceneControlPinataFactoryInst_Serialise(stream, inst): the inst (184 bytes on the guest) and its list of made
// objects ("sceneControlList"). Returns 1.
int32_t entitySceneControlPinataFactoryInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataFactoryInst_s* inst) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataFactoryInst_s));
  ds::dsList2_s* const list = &inst->sceneControlList;
  for (uint8_t* unit = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(entitySceneControlPinataFactoryUnit_s)), "sceneControlList"); unit != nullptr; unit = ds::dsList2SerialiseLoopX(stream, list, unit)) {
    FactoryUnitSerialise(stream, reinterpret_cast<entitySceneControlPinataFactoryUnit_s*>(unit));
  }
  return 1;
}
DETIP_NATIVE(sub_823C8C98, entitySceneControlPinataFactoryInst_Serialise);

void entitySceneControlPinataFactoryInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataFactory, entitySceneControlPinataFactoryClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataFactory), serialise::SerialiseFuncOf<entitySceneControlPinataFactoryInst_s, entitySceneControlPinataFactoryInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
