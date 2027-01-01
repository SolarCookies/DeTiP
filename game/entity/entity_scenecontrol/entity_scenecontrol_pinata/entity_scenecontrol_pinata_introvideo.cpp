// entity_scenecontrol_pinata_introvideo, native: the pinata intro video scene controller: the intro, a cutscene or a
// video picked from the parameters' list, played until it ends or is skipped, then the scene after it.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/cam/cam.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_introvideo.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgSceneStart = 187;
constexpr uint32_t kCameraCutscene = 8;
constexpr uint32_t kCameraVideo = 1;
constexpr uint32_t kSkipButtons = 0x1010;
constexpr int32_t kStatusStopped = 1;
constexpr int32_t kStatusDone = 7;
constexpr uint32_t kXmvCallbackStatus = 2;
constexpr float kNormalSpeed = 1.0f;  // 0x8215C734
constexpr uint32_t kRegionJapan = 257;  // XGetGameRegion's answer in Japan
constexpr char kHedgehogLogo[] = "aid_movie_pinata_intro_rare_logohedgehog";  // 0x821316AC, 41 bytes with its end

// The intro's pad popped and released.
void ReleasePad(entitySceneControlPinataIntroVideoInst_s* inst) {
  if (inst->pad == nullptr) {
    return;
  }
  pad::padManagerPop(inst->pad);
  pad::padInfoRelease(inst->pad);
  inst->pad = nullptr;
}

// The intro's camera set up (camVirtInit of `kind`), connected and made the view.
void ConnectCamera(entitySceneControlPinataIntroVideoInst_s* inst, uint32_t kind) {
  constexpr char kNameCam[] = "Orson Intro-Video-Cam";
  cam::camVirtInit(&inst->cam, kNameCam, kind);
  cam::camManConnect(0, &inst->cam);
  cam::camManSetCameraViewX(0, kNameCam);
}

// The scene marked started (its +128, nextSceneMode). Retail quirk: with no such scene the original writes guest address
// 128; natively a missing scene is passed over.
void MarkSceneStarted(app::appScene_s* scene) {
  if (scene != nullptr) {
    app::appSceneSetNextSceneMode(scene, 1);
  }
}

// An asset id of the array (its list's blocks).
const char* ArrayEntry(const asset::assetIdArray_s* array, uint32_t index) {
  return reinterpret_cast<const char*>(array->aidList.base.get() + array->aidList.blockSize * index);
}

// The intro video picked from the parameters' list into the instance's aid. One video is taken; of two a coin decides,
// and in Japan the hedgehog logo gives way to the other; of any other count (none too) a random one.
void PickVideo(entitySceneControlPinataIntroVideoInst_s* inst, const entitySceneControlPinataIntroVideoParams_s* params) {
  asset::assetIdArray_s* const array = asset::assetIdArrayAllocX(kIntroVideoAidSize, 0);
  asset::assetDbGetList(array, params->videos);
  const uint32_t count = array->aidList.listSize;
  if (count == 1) {
    CopyString(inst->aid, kIntroVideoAidSize, ArrayEntry(array, 0));
  } else if (count == 2) {
    const uint32_t pick = static_cast<int32_t>(NextRandomSeed()) > 0 ? 1u : 0u;
    CopyString(inst->aid, kIntroVideoAidSize, ArrayEntry(array, pick));
    if (platform::GetGameRegion() == kRegionJapan) {
      char logo[kIntroVideoAidSize];
      std::memcpy(logo, kHedgehogLogo, sizeof(kHedgehogLogo));
      std::memset(logo + sizeof(kHedgehogLogo), 0, kIntroVideoAidSize - sizeof(kHedgehogLogo));
      if (asset::assetIdIsEqual(inst->aid, logo) != 0) {
        CopyString(inst->aid, kIntroVideoAidSize, ArrayEntry(array, 1 - pick));
      }
    }
  } else {
    const float scaled = RandomUnit() * static_cast<float>(static_cast<int32_t>(count));
    const uint32_t index = static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(scaled));
    CopyString(inst->aid, kIntroVideoAidSize, ArrayEntry(array, index));
  }
  asset::assetIdArrayFree(array);
}

// meGetSize(sizeInfo): an instance and its parameters (840 and 608 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataIntroVideoInst_s, entitySceneControlPinataIntroVideoParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823E3DB8, meGetSize);

// meInstPreTilingDraw(inst): while the intro plays, its scene's pre tiling draw.
void meInstPreTilingDraw(entitySceneControlPinataIntroVideoInst_s* inst) {
  if (inst->isCutscene == 0) {
    return;
  }
  scene::scenePinataLightingStandardPreTilingPass(inst->base.scene);
}
DETIP_NATIVE(sub_823E43C8, meInstPreTilingDraw);

// meDrawVideo(inst): while the video (not the cutscene) plays and a frame is waiting, the frame rendered and the
// device's state reset.
void meDrawVideo(entitySceneControlPinataIntroVideoInst_s* inst) {
  if (inst->isCutscene != 0 || inst->frameReady == 0) {
    return;
  }
  movie::moviePlayerWmvRenderFrame(inst->player);
  inst->frameReady = 0;
  render::drawCommonResetStateNoBlock(render::renderGetDevice());
}
DETIP_NATIVE(sub_823E43E0, meDrawVideo);

// meDrawCutscene(inst): while the intro is the cutscene, the cutscene drawn.
void meDrawCutscene(entitySceneControlPinataIntroVideoInst_s* inst, [[maybe_unused]] uint32_t drawParams) {
  if (inst->isCutscene == 0) {
    return;
  }
  cutscene::cutsceneInstDraw(inst->cutscene, 0);
}
DETIP_NATIVE(sub_823E4440, meDrawCutscene);

// meLoadNextScript(inst): the intro's scene popped and the scene after it switched to; that scene marks it started.
void meLoadNextScript(entitySceneControlPinataIntroVideoInst_s* inst) {
  inst->loadingNext = 1;
  const int32_t id = AppSceneIdOf(inst->base.scene);
  app::appScene_s* const next = appSceneGetSceneInState(inst->nextScene);
  app::appScenePopSceneId(id);
  app::appSceneSwitchToThread(static_cast<uint32_t>(inst->nextScene));
  MarkSceneStarted(next);
}
DETIP_NATIVE(sub_823E4608, meLoadNextScript);

// meMovieStatusCallback(inst): the video player's status callback: once the video stopped (status 1 or 7, or no player
// object) the next script loads.
void meMovieStatusCallback(void* context) {
  auto* const inst = static_cast<entitySceneControlPinataIntroVideoInst_s*>(context);
  movie::moviePlayerWmv_s* const player = inst->player;
  if (player == nullptr) {
    return;
  }
  movie::xmvPlayer_s* const xmv = movie::moviePlayerWmvGetXmv(player);
  if (xmv != nullptr) {
    int32_t status;
    movie::xmvPlayerGetStatus(xmv, &status);
    if (status != kStatusStopped && status != kStatusDone) {
      return;
    }
  }
  if (inst->loadingNext == 0) {
    meLoadNextScript(inst);
  }
}
DETIP_NATIVE(sub_823E46A8, meMovieStatusCallback);

// meInstDestruct(inst): the cutscene freed or the video stopped and freed, the camera and pad let go, the player's
// view given back, and the cutscene blend counts lowered (the last one blends out).
void meInstDestruct(entitySceneControlPinataIntroVideoInst_s* inst) {
  if (inst->isCutscene != 0) {
    cam::camManDisconnect(&inst->cam);
    cutscene::cutsceneInstFree(inst->cutscene, inst->cutsceneData);
    inst->cutscene = nullptr;
    inst->cutsceneData = nullptr;
  } else {
    movie::moviePlayerWmvStop(inst->player);
    movie::moviePlayerWmv_s* const player = inst->player;
    if (movie::moviePlayerWmvGetXmv(player) != nullptr) {
      movie::moviePlayerWmvRelease(player);
    }
    gl::glMemFree(player);
    inst->player = nullptr;
    cam::camManDisconnect(&inst->cam);
  }
  ReleasePad(inst);
  player::playerInst_s* const user = player::playerInstGetCurrentPlayer();
  if (user != nullptr) {
    player::playerInstGiveViewBack(user);
  }
  int32_t* const blends = game::gameCutsceneBlendCount();
  const int32_t left = *blends - 1;
  *blends = left;
  if (left == 0) {
    scene::sceneCutsceneBlendOut();
  }
  *game::gameCutsceneBlendCountMirror() = *game::gameCutsceneBlendCountMirror() - 1;
}
DETIP_NATIVE(sub_823E40E0, meInstDestruct);

// meInstIntroVideoTick(inst): a skip pressed on the intro's pad (buttons 0x1010 held) goes straight to the skip scene
// once its package loaded (the file system and package manager ticked until then); the cutscene ticks by the scene's
// step and loads the next script when it ends, a video marks its frame ready to draw.
void meInstIntroVideoTick(entitySceneControlPinataIntroVideoInst_s* inst) {
  pad::padInfo_s* const pad = inst->pad;
  if (pad != nullptr) {
    if ((pad::padInfoGetCurrentFrameButtons(pad) & kSkipButtons) != 0 && inst->skipScene != 0) {
      app::appScene_s* const skip = appSceneGetSceneInState(inst->skipScene);
      while (app::appSceneIsScenePackageLoaded(skip) == 0) {
        fs::fsTick();
        asset::assetDbPackageManagerTick();
      }
      const int32_t id = AppSceneIdOf(inst->base.scene);
      ReleasePad(inst);
      app::appScenePopSceneId(id);
      if (inst->skipScene != inst->nextScene) {
        app::appScenePopSceneId(inst->nextScene);
      }
      app::appSceneSwitchToThread(static_cast<uint32_t>(inst->skipScene));
      MarkSceneStarted(skip);
    }
  }
  if (inst->isCutscene == 0) {
    inst->frameReady = 1;
    return;
  }
  const float step = SceneStep(inst->base.scene);
  if (cutscene::cutsceneInstTick(inst->cutscene, &inst->cam, step) == 0) {
    return;
  }
  if (inst->loadingNext == 0) {
    meLoadNextScript(inst);
  }
}
DETIP_NATIVE(sub_823E4220, meInstIntroVideoTick);

// meInstMessage(inst, msg): on the scene start (187) the intro's pad is pushed, then the cutscene is created at normal
// speed (its flags from the asset's stats) or the video player made, given the status callback and started; either
// way the intro camera takes the view. Every message then goes to the scene controller's handler.
void meInstMessage(entitySceneControlPinataIntroVideoInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id != kMsgSceneStart) {
    scene::_sceneControlObjMessageHandler(&inst->base, msg);
    return;
  }
  inst->started = 1;
  pad::padInfoInit(&inst->pad, 4, 0);
  pad::padManagerPush(inst->pad, "introvideo");
  if (inst->isCutscene != 0) {
    inst->cutsceneData = app::appSceneGetCutscenes(AsMsg<scene::sceneMsgScene_s>(msg)->scene);
    ConnectCamera(inst, kCameraCutscene);
    uint8_t aid[obj::kAidSize];
    asset::statsCommonGetStatsAidFromTag(inst->aid, aid);
    const uint32_t flags = support::supportPinataCutsceneGetFlags(aid);
    cutscene::cutsceneMainWorkspace_s* const data = inst->cutsceneData;
    asset::statsCommonGetStatsAidFromTag(inst->aid, aid);
    // The original passes the camera in r7, no avatar in r8 and 1 in r9, with r6 left holding the high half of the
    // speed's address, which the callee does not read.
    inst->cutscene = cutscene::cutsceneInstCreate(data, aid, flags, kNormalSpeed, &inst->cam, nullptr, 1);
    inst->player = nullptr;
    scene::_sceneControlObjMessageHandler(&inst->base, msg);
    return;
  }
  inst->frameReady = 0;
  movie::moviePlayerWmv_s* const player = movie::moviePlayerWmvInit(0);
  inst->player = player;
  movie::xmvPlayer_s* const xmv = movie::moviePlayerWmvGetXmv(player);
  movie::moviePlayerWmvSetStatusCallback(player, meMovieStatusCallback, inst);
  if (xmv != nullptr) {
    movie::xmvPlayerSetCallback(xmv, kXmvCallbackStatus, meMovieStatusCallback, inst);
  }
  movie::moviePlayerWmvPlayFile(inst->player, inst->aid);
  ConnectCamera(inst, kCameraVideo);
  inst->cutscene = nullptr;
  inst->cutsceneData = nullptr;
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823E4460, meInstMessage);

// entitySceneControlPinataIntroVideo_meInstConstruct(inst, params): the intro's settings from the parameters, an app
// scene pushed when the parameters name one, the video picked, and a cutscene blend counted in (blending in when it
// is the first). 1.
int32_t entitySceneControlPinataIntroVideo_meInstConstruct(entitySceneControlPinataIntroVideoInst_s* inst, const entitySceneControlPinataIntroVideoParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  inst->loadingNext = 0;
  inst->isCutscene = params->isCutscene;
  CopyString(inst->script, kIntroVideoAidSize, params->script);
  inst->skipScene = params->skipScene;
  inst->nextScene = params->nextScene;
  if (IsAid(params->pushAid)) {
    app::appScenePush(nullptr, params->pushAid, params->pushNextScene, 0, 1, 0, 0);
  } else if (IsAid(params->script)) {
    app::appScenePush(nullptr, params->script, params->nextScene, 0, 1, 0, 0);
  }
  PickVideo(inst, params);
  inst->started = 0;
  int32_t* const blends = game::gameCutsceneBlendCount();
  const int32_t count = *blends;
  if (count == 0) {
    scene::sceneCutsceneBlendIn();
  }
  const int32_t second = *game::gameCutsceneBlendCountMirror();
  *blends = count + 1;
  *game::gameCutsceneBlendCountMirror() = second + 1;
  return 1;
}
DETIP_NATIVE(sub_823E3E80, entitySceneControlPinataIntroVideo_meInstConstruct);

}  // namespace

// entitySceneControlPinataIntroVideoClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own: its draw (the cutscene) and two scene passes (the video at 0xB8, the pre tiling
// draw at 0xB4).
obj::objFunc_s* entitySceneControlPinataIntroVideoClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<entitySceneControlPinataIntroVideo_meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstIntroVideoTick>;
    funcs.draw = DrawSlot<meDrawCutscene>;
    funcs.unknown_B8 = TickSlot<meDrawVideo>;
    funcs.unknown_B4 = TickSlot<meInstPreTilingDraw>;
  });
}
DETIP_NATIVE(sub_823E3DD0, entitySceneControlPinataIntroVideoClassFuncGet);

void entitySceneControlPinataIntroVideoInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataIntroVideo, entitySceneControlPinataIntroVideoClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
