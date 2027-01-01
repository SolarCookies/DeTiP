// ui_xui_frontend_attractsequence, native: AttractSequence (scene 140), the front end's attract mode: a video nested in
// the shared video scene, picked at random from the attract videos not played yet unless the opener names one, which
// ends on a press, a pad message or the player skipping it once its time is up.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_frontend.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_support.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 140;
constexpr uint32_t kVideoSceneId = 0;          // the shared video scene nested in the "video" child
constexpr uint32_t kNotifySkipped = 6;         // what the front end is told when the sequence is skipped or ends
constexpr uint32_t kVideoNameChars = kAttractVideoChars;
constexpr uint32_t kVideoListGrow = 128;       // assetIdArrayAllocX's grow step for the video asset ids
constexpr float kStartTime = 0.0f;             // 0x8215C724
constexpr char kAidPrefix[] = "aid_";          // an init data video name starts with it (stage 1 tests the word 0x6169645F)
constexpr uint32_t kAidPrefixChars = 4;

constexpr const char* kParamsRef = "attractSequenceParams";  // 0x8214BD5C
constexpr const char* kVideosRef = "standardAttractVideos";  // 0x8214BD74

// The front end's statics: the parameters (0x83DC35A8), which of the two video lists holds the videos not played yet
// (0x83DC35B4), the two lists of video names (0x83DC35B8, 128 bytes a block) and a flag the skip clears (0x83DC35D0;
// nothing else in stage 1 names it).
uiAttractSequenceParams_s g_params = {};
uint32_t g_videoListIndex = 0;
Ptr<ds::dsList2_s> g_videoLists[2] = {};
uint32_t g_attractFlag = 0;

uiXuiClassStatics_s g_videoClass;  // CommonSharedVideo's class and its XuiScene base (0x83A560A4, 0x83A560A0)

uiXuiScene_s* SceneOf(uiAttractSequence_s* self) {
  return &self->base.scene;
}

// The video scene nested in the sequence.
CommonSharedVideo_s* NestedVideo(uiAttractSequence_s* self) {
  const uiXuiHandle handle = uiXuiHandleManagerGetObj(self->base.scene.system->handleManager, self->video);
  return CommonSharedVideo__GetObjectFromHandle(handle);
}

// A video list made (dsList2ConstructX of 128 byte blocks, `count` at a time).
ds::dsList2_s* NewVideoList(uint32_t count) {
  auto* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(ds::dsList2_s))));
  ds::dsList2ConstructX(list, static_cast<int32_t>(kVideoNameChars), static_cast<int32_t>(count), 0);
  return list;
}

// The video's end callback (the shared video scene's argument is the sequence).
void VideoFinished(void* context) {
  StarMenu___MeFrontendTransToFinished(static_cast<uiAttractSequence_s*>(context));
}

}  // namespace

// vtbl_AttractSequence (0x8214BD90): XuiClass_Scene_Pinata's with the sequence's init, destroy, tick, closing, key up
// (the press) and game message handler.
const uiXuiSceneFuncs_s* AttractSequenceGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = FrontendNewFuncs<uiXuiSceneFuncs_s>();
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return AttractSequence__OnInit(SceneAs<uiAttractSequence_s>(scene), static_cast<const uiAttractSequenceInit_s*>(init)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { AttractSequence__OnDestroy(SceneAs<uiAttractSequence_s>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { AttractSequence__OnTick(SceneAs<uiAttractSequence_s>(scene), seconds); };
    funcs->onCloseStart = +[](uiXuiScene_s* scene, [[maybe_unused]] uint32_t back) { AttractSequence__OnClosing(SceneAs<uiAttractSequence_s>(scene)); };
    funcs->onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) { return AttractSequence__OnPressing(SceneAs<uiAttractSequence_s>(scene), object, key); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { AttractSequence__GameMessageHandler(SceneAs<uiAttractSequence_s>(scene), msg); };
    return funcs;
  }();
  return table;
}

const uiAttractSequenceParams_s* AttractSequenceGetParams() {
  return &g_params;
}

// The attract sequence's video name lists (0x83DC35B8, the ui system instance's +24824 and +24828), which the front
// end classes' unregistration destroys. (Declared as in ui_xui_ingame_alert_classes_pending.h.) Native only.
Ptr<ds::dsList2_s>* uiSystemInstGetAttractVideoList(uint32_t index) {
  return &g_videoLists[index];
}

// AttractSequence::CreateInstance(hObj, out): a new attract sequence (scene 140). kXuiOk, or kXuiOutOfMemory.
int32_t AttractSequence__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiAttractSequence_s>(object, out, kSceneId, AttractSequenceGetFuncs());
}
DETIP_NATIVE(sub_825C6338, AttractSequence__CreateInstance);

// CommonSharedVideo::GetObjectFromHandle(hObj): the video scene object of the handle.
CommonSharedVideo_s* CommonSharedVideo__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<CommonSharedVideo_s*>(ObjectOfClass(handle, g_videoClass, u"CommonSharedVideo", u"XuiScene"));
}
DETIP_NATIVE(sub_825C63B0, CommonSharedVideo__GetObjectFromHandle);

// AttractSequence::OnDestroy(this): the button menus shown again.
void AttractSequence__OnDestroy([[maybe_unused]] uiAttractSequence_s* self) {
  FrontendShowButtonMenus(1);
}
DETIP_NATIVE(sub_825C6538, AttractSequence__OnDestroy);

// AttractSequence::OnClosing(this): its video's hold on the running scene let go and the button menus shown again.
void AttractSequence__OnClosing(uiAttractSequence_s* self) {
  CommonSharedVideo__ReleaseScenePause(NestedVideo(self));
  FrontendShowButtonMenus(1);
}
DETIP_NATIVE(sub_825C6588, AttractSequence__OnClosing);

// AttractSequence::OnTick(this, seconds): while running, the time counts up; once it passes the attract length (or is
// NaN) the sequence may end.
void AttractSequence__OnTick(uiAttractSequence_s* self, float seconds) {
  if (self->paused != 0 || self->timeUp != 0) {
    return;
  }
  self->time += seconds;
  if (!(self->time <= g_params.attractLength)) {
    self->timeUp = 1;
  }
}
DETIP_NATIVE(sub_825C65F0, AttractSequence__OnTick);

// AttractSequence::GameMessageHandler(this, msg): with a front end control, a press closes the sequence (telling the
// front end on a first press), a pad message with its word set closes it, and so does the pads changing for the signed
// in user. The pinata scene's handler is not called.
void AttractSequence__GameMessageHandler(uiAttractSequence_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kFrontendMsgPress) {
    if (self->control == nullptr) {
      return;
    }
    XuiClass_Scene__Close(SceneOf(self));
    if (reinterpret_cast<const uiFrontendMsgPress_s*>(msg)->first == 1) {
      entity::scenecontrol::entitySceneControlPinataFrontendNotifyEx(self->control, kNotifySkipped);
    }
  } else if (id == kFrontendMsgPad) {
    if (self->control != nullptr && reinterpret_cast<const uiFrontendMsgWord_s*>(msg)->value != 0) {
      XuiClass_Scene__Close(SceneOf(self));
    }
  } else if (id == kFrontendMsgUserPads) {
    if (self->control == nullptr) {
      return;
    }
    if (FrontendUserInMask(reinterpret_cast<const uiFrontendMsgWord_s*>(msg)->value)) {
      XuiClass_Scene__Close(SceneOf(self));
    }
  }
}
DETIP_NATIVE(sub_825C6638, AttractSequence__GameMessageHandler);

// AttractSequence::OnInit(this, init): the init data's flags and control kept, the video named there (a name starting
// "aid_") or a random one nested in the "video" child with the video's end callback, the time started and the button
// menus hidden; a paused sequence counts as timed up. Returns 1.
uint32_t AttractSequence__OnInit(uiAttractSequence_s* self, const uiAttractSequenceInit_s* init) {
  char path[kVideoNameChars];
  sharedVideoParams_s params;
  self->skippable = init->skippable;
  self->paused = init->paused;
  self->control = init->control;
  if (std::memcmp(init->aid, kAidPrefix, kAidPrefixChars) == 0) {
    libcmt::strncpy_s(path, kVideoNameChars, init->aid, kVideoNameChars - 1);
  } else {
    AttractSequence___MeSelectVideo(self, path);
  }
  libcmt::strncpy_s(params.aid, kSharedVideoAidSize, path, kSharedVideoAidSize - 1);
  params.callback = VideoFinished;
  params.argument = self;
  uiXuiScene_s* scene = SceneOf(self);
  XuiClass_Scene___MeNestScene(scene, u"video", kVideoSceneId, 1, &self->video, scene->user, scene->owner, &params);  // 0x8214BD50
  self->time = kStartTime;
  FrontendShowButtonMenus(0);
  self->timeUp = self->paused;
  return 1;
}
DETIP_NATIVE(sub_825C6428, AttractSequence__OnInit);

// AttractSequence::OnPressing(this, hObj, key): A or start on a skippable sequence that has timed up, whose video plays
// in an idle scene, skips it: the skipped flag cleared, the front end told (6), then the scene goes back to the scene it
// nests in, or closes without one. Returns 1.
uint32_t AttractSequence__OnPressing(uiAttractSequence_s* self, [[maybe_unused]] uiXuiHandle object, uint32_t key) {
  if (self->skippable == 0 || self->timeUp == 0) {
    return 1;
  }
  const CommonSharedVideo_s* video = NestedVideo(self);
  if (video->player == nullptr || self->base.scene.state != 0) {
    return 1;
  }
  if (key != kFrontendKeyA && key != kFrontendKeyStart) {
    return 1;
  }
  uiFrontendControl_s* control = self->control;
  g_attractFlag = 0;
  if (control != nullptr) {
    entity::scenecontrol::entitySceneControlPinataFrontendNotifyEx(control, kNotifySkipped);
  }
  FrontendBackOrClose(SceneOf(self));
  return 1;
}
DETIP_NATIVE(sub_825C6710, AttractSequence__OnPressing);

// AttractSequence::_MeSelectVideo(this, out): a random video of the list not played yet copied to out (128 bytes) and
// moved to the other list; once the list is empty the two swap.
void AttractSequence___MeSelectVideo([[maybe_unused]] uiAttractSequence_s* self, char* out) {
  const uint32_t index = g_videoListIndex;
  ds::dsList2_s* remaining = g_videoLists[index];
  ds::dsList2_s* played = g_videoLists[1 - index];
  const uint32_t count = remaining->listSize;
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const float range = static_cast<float>(static_cast<int32_t>(count));
  const float unit = ml::mlRndInstStepOneToTwo(seed) - 1.0f;
  const int32_t pick = ml::fpu::ConvertToInt32TowardZero(unit * range);
  const char* video = reinterpret_cast<const char*>(remaining->base.get() + pick * static_cast<int32_t>(remaining->blockSize));
  libcmt::strncpy_s(out, kVideoNameChars, video, kVideoNameChars - 1);
  ds::dsList2InsertAndSetBlock(played, video);
  ds::dsList2RemoveBlock(remaining, const_cast<char*>(video));
  if (remaining->top.get() == remaining->base.get()) {
    g_videoListIndex = 1 - g_videoListIndex;
  }
}
DETIP_NATIVE(sub_825C6800, AttractSequence___MeSelectVideo);

// AttractSequence::InitStaticData(): the parameters asset read, and outside the demo build the attract videos listed
// from the asset database into the first video list (the second made empty).
void AttractSequence__InitStaticData() {
  uint8_t aid[8];
  game::gameAssetRefGetAid(kParamsRef, aid);
  const auto* data = static_cast<const uiAttractSequenceParams_s*>(asset::assetManOpen_821D1CD0(aid));
  g_params = *data;
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
  g_videoListIndex = 0;
  if (app::appMainGetDemoMode() != 0) {
    return;
  }
  char pattern[kVideoNameChars];
  game::gameAssetRefGetAidString(kVideosRef, pattern);
  asset::assetIdArray_s* videos = asset::assetIdArrayAllocX(kVideoListGrow, 0);
  asset::assetDbGetList(videos, pattern);
  const uint32_t count = videos->aidList.listSize;
  g_videoLists[0] = NewVideoList(count);
  for (uint32_t i = 0; i < count; ++i) {
    // Stage 1 copies a whole 128 byte block from the asset id's string block (smaller than that), reading past it;
    // natively the string block is copied into a cleared name first.
    const uint8_t* block = videos->aidList.base.get() + static_cast<int32_t>(videos->aidList.blockSize) * static_cast<int32_t>(i);
    char name[kVideoNameChars] = {};
    std::memcpy(name, block, std::min<uint32_t>(videos->aidList.blockSize, kVideoNameChars));
    ds::dsList2InsertAndSetBlock(g_videoLists[0], name);
  }
  // Stage 1 frees the asset id array inline (its tree's node memory, node stack and aid list, then the array), as
  // assetIdArrayFree does.
  asset::assetIdArrayFree(videos);
  g_videoLists[1] = NewVideoList(count);
}
DETIP_NATIVE(sub_825C6910, AttractSequence__InitStaticData);

}  // namespace detip::native::ui
