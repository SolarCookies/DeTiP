// entity_scenecontrol_pinata_generator2, native: the pinata generator scene controller: the garden's visitor
// generator, ticked in the garden, and the generator unlocks the player's level reaches, looked at every 10 seconds.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_generator2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/generator2/generator2.h"
#include "game/scene/scene_control.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgInit = 163;
constexpr float kUnlockSeconds = 10.0f;  // 0x8210A9F4, the unlocks are looked at every 10 seconds
constexpr int32_t kTagGenerator = 23;

// The generator's unlocks (0x820E7234, five of 8 bytes): a tag, and the player level it needs. Auto player stat 48 of
// the tag is set once the player reaches the level, and Leafos tells of it (character 383, line 237 for the first
// "zz1" tag, 238 for the first other).
struct GeneratorUnlock {
  int32_t tag;
  int32_t level;
};
constexpr GeneratorUnlock kUnlocks[] = {{0x81, 12}, {0x17, 15}, {0x59, 2}, {0x88, 15}, {0x86, 31}};
constexpr uint32_t kStatUnlocked = 48;
constexpr uint32_t kCharacterLeafos = 383;
constexpr uint32_t kLineUnlockedZz1 = 237;
constexpr uint32_t kLineUnlocked = 238;

// The unlocks the player's level reached, each told of once per kind of line.
void UnlockGenerators() {
  const int32_t level = player::playerWorkspaceGetLevel();
  bool toldZz1 = false;
  bool told = false;
  for (const GeneratorUnlock& unlock : kUnlocks) {
    if (level < unlock.level) {
      continue;
    }
    const int32_t tag = unlock.tag;
    if (support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatUnlocked, tag, player::playerInstGetCurrentPlayer()) != 0) {
      continue;
    }
    support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatUnlocked, tag, 1);
    if (tags::RegionOf(tag) == tags::Region::kPinarctic) {
      if (!toldZz1) {
        game::gameEventSendCharacterFromTable(kCharacterLeafos, kLineUnlockedZz1, nullptr, nullptr, nullptr, 1);
        toldZz1 = true;
      }
    } else if (!told) {
      game::gameEventSendCharacterFromTable(kCharacterLeafos, kLineUnlocked, nullptr, nullptr, nullptr, 1);
      told = true;
    }
  }
}

// meGetSize(sizeInfo): an instance and its parameters (168 and 920 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataGenerator2Inst_s, entitySceneControlPinataGenerator2Params_s>(sizeInfo);
}
DETIP_NATIVE(sub_823D8350, meGetSize);

// meInstConstruct(inst, params): the controller's generator made for its scene's app scene id from the params, the
// unlock timer at 10 seconds. A client makes none for the garden (0).
int32_t meInstConstruct(entitySceneControlPinataGenerator2Inst_s* inst, const entitySceneControlPinataGenerator2Params_s* params, [[maybe_unused]] int32_t isSerialising) {
  app::appScene_s* const scene = params->base.__objParameters.scene;
  if (IsClient() && scene == appSceneGetSceneInState(1)) {
    return 0;
  }
  const int32_t sceneId = AppSceneIdOf(scene);
  inst->generator = generator2::generator2GeneratorCreate(sceneId, &params->settings, &params->slotSettings, &params->peekSettings, &params->historySettings, &params->visitSettings);
  inst->unlockTimer = kUnlockSeconds;
  return 1;
}
DETIP_NATIVE(sub_823D83F0, meInstConstruct);

// meInstTick(inst): while generators are usable (tag 23) outside just for fun mode, every 10 seconds of scene time the
// unlocks are looked at; then the generator ticks in the garden.
void meInstTick(entitySceneControlPinataGenerator2Inst_s* inst) {
  garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
  if (support::supportPinataTagIsUsable(kTagGenerator) != 0 && player::playerInstGetJustForFunFlag() == 0) {
    scene::sceneTimerCountDown(app::appSceneGetTime(inst->base.scene), &inst->unlockTimer);
    if (!(inst->unlockTimer > 0.0f)) {
      UnlockGenerators();
      inst->unlockTimer = kUnlockSeconds;
    }
  }
  generator2::generator2Generator_s* const generator = inst->generator;
  if (generator != nullptr) {
    generator2::generator2GeneratorTick(garden, generator);
  }
}
DETIP_NATIVE(sub_823D8518, meInstTick);

// meInstDestruct(inst): the generator destructed.
void meInstDestruct(entitySceneControlPinataGenerator2Inst_s* inst) {
  generator2::generator2GeneratorDelete(&inst->generator);
}
DETIP_NATIVE(sub_823D84D0, meInstDestruct);

// meInstMessage(inst, msg): on init the controller's generator (when set) becomes the garden's and the scene's; then
// the scene controller's handling.
void meInstMessage(entitySceneControlPinataGenerator2Inst_s* inst, obj::objMsg_s* msg) {
  if (msg->id == kMsgInit && inst->generator != nullptr) {
    generator2::generator2Generator_s* const generator = inst->generator;
    garden::gardenMainSetGenerator(ControllerGarden(&inst->base), generator);
    scene::scenePinataSetGenerator(app::appSceneGetPinata(inst->base.scene), inst->generator);
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823D84D8, meInstMessage);

}  // namespace

// entitySceneControlPinataGenerator2ClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataGenerator2ClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_823D8368, entitySceneControlPinataGenerator2ClassFuncGet);

// entitySceneControlPinataGenerator2Inst_Serialise(stream, inst): the inst (168 bytes on the guest): its generator as a
// structure of its own; a read stream whose begin fails loses the generator. Always 1.
int32_t entitySceneControlPinataGenerator2Inst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataGenerator2Inst_s* inst) {
  using namespace serialise;
  constexpr uint32_t kNodeGenerator = 0xFFFFB79Du;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataGenerator2Inst_s));
  if (serialiseStreamRW_BeginStructureX(stream, inst->generator, "generator", kNodeGenerator, 1) != 0) {
    generator2::generator2Generator_Serialise(stream, inst->generator);
    serialiseStreamRW_EndStructureX2(stream);
    return 1;
  }
  if (stream->streamType == kStreamRead) {
    inst->generator = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_823D86A0, entitySceneControlPinataGenerator2Inst_Serialise);

void entitySceneControlPinataGenerator2Install() {
  obj::objDefSetClassFuncGet(kDefIdPinataGenerator2, entitySceneControlPinataGenerator2ClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataGenerator2), serialise::SerialiseFuncOf<entitySceneControlPinataGenerator2Inst_s, entitySceneControlPinataGenerator2Inst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
