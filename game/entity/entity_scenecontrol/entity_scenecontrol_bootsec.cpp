// entity_scenecontrol_bootsec, native: the boot sector scene controller: while its wait timer runs the player may
// enter a secret button combination, which opens a menu of four boot scenes picked with the pad.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_bootsec.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity::scenecontrol {

namespace {

// The 8 buttons of the combination (0x82BF20EC, a word each) and the seconds the player has to start it.
constexpr uint32_t kCombinationLength = 8;
constexpr uint32_t kCombination[kCombinationLength] = {0x00030000u, 0x00032000u, 0x00030000u, 0x00031000u, 0x00030000u, 0x00032000u, 0x00030000u, 0x00038000u};
constexpr float kWaitTime = 600.0f;  // 0x82161920

// A boot scene's aid string as a member structure: its one string.
int32_t BootSecSceneSerialise(serialise::serialiseStream_s* stream, entitySceneControlBootSecScene_s* scene) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlBootSecScene_s));
  serialise::RWString(stream, scene->text, kBootSecSceneSize, "text");
  return 1;
}

// meGetSize(sizeInfo): an instance and its parameters (816 and 848 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlBootSecInst_s, entitySceneControlBootSecParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_8220DD80, meGetSize);

// meInstConstruct(inst, params): the boot sector's camera and pad, the wait timer, the 4 boot scene names from the
// params and the logo texture when the params name one. Always 1.
int32_t meInstConstruct(entitySceneControlBootSecInst_s* inst, const entitySceneControlBootSecParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  cam::camVirtInit(&inst->camera, "BootSec camera", 8);
  cam::camManConnect(0, &inst->camera);
  pad::padInfoInit(&inst->pad, 4, 0);
  pad::padManagerPush(inst->pad, "BootSecPad");
  inst->mode = kBootSecModeWait;
  inst->selected = -1;
  inst->arrayIndex = 0;
  inst->waitTimer = kWaitTime;
  for (uint32_t i = 0; i < kBootSecScenes; ++i) {
    CopyString(inst->bootToScene[i].text, kBootSecSceneSize, params->bootToScene[i]);
  }
  if (IsAid(params->logoTexture)) {
    inst->logoTexture = asset::assetManOpen(params->logoTexture);
  } else {
    inst->logoTexture = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_8220DE30, meInstConstruct);

// meInstDestruct(inst): the pad and camera given back, the logo texture closed.
void meInstDestruct(entitySceneControlBootSecInst_s* inst) {
  pad::padManagerPop(inst->pad);
  pad::padInfoRelease(inst->pad);
  cam::camManDisconnect(&inst->camera);
  void* const logo = inst->logoTexture;
  if (logo != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(logo));
    inst->logoTexture = nullptr;
  }
}
DETIP_NATIVE(sub_8220DF18, meInstDestruct);

// meInstTick(inst): the boot sector's secret: while the wait timer runs the player may start the button combination;
// the whole combination opens the boot scene menu, where one of 4 buttons picks the scene to load. A wrong button
// ends it, and so does the timer.
void meInstTick(entitySceneControlBootSecInst_s* inst) {
  const uint32_t pressed = pad::padInfoGetCurrentFramePressed(inst->pad);
  switch (inst->mode) {
    case kBootSecModeWait: {
      // The wait timer stands still while the scene's time does (and for a NaN pause, unlike the clock).
      const float step = SceneStepWhileRunning(inst->base.scene);
      const float timer = inst->waitTimer - step;
      inst->waitTimer = timer;
      if (timer < 0.0f) {
        inst->mode = kBootSecModeTimedOut;
      } else if (pressed == kCombination[inst->arrayIndex]) {
        inst->mode = kBootSecModeCombo;
      }
      break;
    }
    case kBootSecModeCombo: {
      const int32_t index = inst->arrayIndex;
      if (pressed == kCombination[index]) {
        inst->arrayIndex = index + 1;
        inst->waitTimer = kWaitTime;
        if (static_cast<uint32_t>(index + 1) == kCombinationLength) {
          inst->mode = kBootSecModeSelect;
        }
      } else if (index > 0 && pressed != kCombination[index - 1]) {
        // still holding the previous button is fine, any other press fails
        inst->mode = kBootSecModeFailed;
      }
      break;
    }
    case kBootSecModeSelect: {
      int32_t selected;
      if (pressed == 1) {
        selected = 0;
      } else if (pressed == 2) {
        selected = 1;
      } else if (pressed == 4) {
        selected = 2;
      } else if (pressed == 8) {
        selected = 3;
      } else {
        break;
      }
      inst->selected = selected;
      inst->mode = kBootSecModeLoad;
      break;
    }
    case kBootSecModeLoad: {
      const char* const tag = inst->bootToScene[inst->selected].text;
      if (!IsAid(tag)) {
        inst->mode = kBootSecModeSelect;
        break;
      }
      uint8_t aid[obj::kAidSize];
      asset::statsCommonGetStatsAidFromTag(tag, aid);
      // The scene's label is its aid; r5 and r6 are left over.
      app::appSceneLoad(reinterpret_cast<const char*>(aid), 0);
      break;
    }
    default:
      break;
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_8220DF78, meInstTick);

}  // namespace

// entitySceneControlBootSecClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlBootSecClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = SceneControlMessageSlot;
    funcs.tick = TickSlot<meInstTick>;
    funcs.draw = NullDraw;
  });
}
DETIP_NATIVE(sub_8220DD98, entitySceneControlBootSecClassFuncGet);

// entitySceneControlBootSecInst_Serialise(stream, inst): the inst (816 bytes on the guest): waitTimer, arrayIndex,
// pad, camera, mode, selected, bootToScene (as a loop) and the logo texture.
int32_t entitySceneControlBootSecInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlBootSecInst_s* inst) {
  using namespace serialise;
  constexpr uint32_t kNodeCamera = 9027;
  constexpr uint32_t kNodeText = 1001;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlBootSecInst_s));
  RWFloat(stream, &inst->waitTimer, "waitTimer");
  RWInt(stream, &inst->arrayIndex, "arrayIndex");
  RWPointer(stream, &inst->pad, "pad");
  RWStructure(stream, &inst->camera, "camera", kNodeCamera, 1, cam::camVirt_Serialise);
  RWInt(stream, &inst->mode, "mode");
  RWInt(stream, &inst->selected, "selected");
  stream->isSerialisingLoop = 1;
  for (entitySceneControlBootSecScene_s& scene : inst->bootToScene) {
    RWStructure(stream, &scene, "bootToScene", kNodeText, 1, BootSecSceneSerialise);
  }
  stream->isSerialisingLoop = 0;
  RWAssetPointer(stream, &inst->logoTexture, "logoTexture");
  return 1;
}
DETIP_NATIVE(sub_8220E1C8, entitySceneControlBootSecInst_Serialise);

void entitySceneControlBootSecInstall() {
  obj::objDefSetClassFuncGet(kDefIdBootSec, entitySceneControlBootSecClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdBootSec), serialise::SerialiseFuncOf<entitySceneControlBootSecInst_s, entitySceneControlBootSecInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
