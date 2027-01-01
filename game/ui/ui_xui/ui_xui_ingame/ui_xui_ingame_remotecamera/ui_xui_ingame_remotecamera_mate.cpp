// ui_xui_ingame_remotecamera_mate, native: IngameRemoteCameraMate (scene 35), the remote view of two animals mating:
// the house's mating interior is loaded behind the scene's transitions, with the front buffer held and the loading
// screen music playing until the dance is loaded; the house tells the view through its mating callback once the mating
// is over, and the view plays its way out.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera_pending.h"
#include "lib/fwaudio/audiosystemwrapper.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneMate = 35;

constexpr uint32_t kAbilityBack = 81;
constexpr uint32_t kAbilityAccept = 82;
constexpr uint32_t kMsgAvatarRemoved = 160;

constexpr float kLoadingMusicVolume = 1.0f;  // 0x8215C734
constexpr const char* kLoadingMusic = "XACT_CUE_MUSLOADSCREEN_LOADSCREEN";  // 0x8214FD10

// The transitions of the scene's visual (start and end named frames).
constexpr const char16_t* kTransAppearStart = u"trans_appear_start";              // 0x8214FDB4
constexpr const char16_t* kTransAppearEnd = u"trans_appear_end";                  // 0x8214FD90
constexpr const char16_t* kTransLoopStart = u"trans_loop_start";                  // 0x8214FC70
constexpr const char16_t* kTransLoopEnd = u"trans_loop_end";                      // 0x8214FE68
constexpr const char16_t* kTransDisappearStart = u"trans_disappear_start";        // 0x8214FCCC
constexpr const char16_t* kTransDisappearEnd = u"trans_disappear_end";            // 0x8214FE10
constexpr const char16_t* kSceneEnd = u"scene_end";                               // 0x8214FCF8
constexpr const char16_t* kDanceAppearStart = u"mate_dance_appear_start";         // 0x8214FEB4
constexpr const char16_t* kDanceAppearEnd = u"mate_dance_appear_end";             // 0x8214FE88
constexpr const char16_t* kDanceDisappearStart = u"mate_dance_disappear_start";   // 0x8214FC94
constexpr const char16_t* kDanceDisappearEnd = u"mate_dance_disappear_end";       // 0x8214FDDC

// A removed avatar's message (160): the avatar after the id.
struct uiAvatarRemovedMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

uiIngameRemoteCameraMate_s* MateOf(uiIngameRemoteCamera_s* camera) {
  return reinterpret_cast<uiIngameRemoteCameraMate_s*>(camera);
}

// vtbl_IngameRemoteCameraMate (0x82157DD8): the remote camera's table with the mate view's OnInit, GameMessageHandler
// and named frame handler (+0x70), its back press handler and its auto view.
const uiIngameRemoteCameraFuncs_s* MateTable() {
  return ClassTable<uiIngameRemoteCameraFuncs_s>([](uiIngameRemoteCameraFuncs_s& table) {
    table = *IngameRemoteCameraGetFuncs();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameRemoteCameraMate__OnInit(SceneAs<uiIngameRemoteCameraMate_s>(scene), static_cast<const uiGameMateCameraInit_s*>(init)); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameRemoteCameraMate__GameMessageHandler(SceneAs<uiIngameRemoteCameraMate_s>(scene), msg); };
    table.scene.onNamedFrameStart = +[](uiXuiScene_s* scene, const char16_t* name) { return IngameRemoteCameraMate__OnTimelineEnd(SceneAs<uiIngameRemoteCameraMate_s>(scene), name); };
    table.handleBackPress = +[](uiIngameRemoteCamera_s* camera) { return IngameRemoteCameraMate___MeHandleBackPress(MateOf(camera)); };
    table.initAutoCameraView = +[](uiIngameRemoteCamera_s* camera, uint32_t) { IngameRemoteCameraMate__InitAutoCameraView(MateOf(camera)); };
    table.destroyAutoCameraView = +[](uiIngameRemoteCamera_s* camera) { IngameRemoteCameraMate__DestroyAutoCameraView(MateOf(camera)); };
    table.updateAutoCameraView = +[](uiIngameRemoteCamera_s* camera, float) { IngameRemoteCameraMate__UpdateAutoCameraView(MateOf(camera)); };
  });
}

void ModifyAbility(uiIngameRemoteCameraMate_s* self, uint32_t ability, uint32_t value) {
  XuiClass_Scene_Pinata__ModifyAbility(&self->base.scene, ability, value);
}

// A transition played on the scene's visual from `start` to `end`, its start kept as the one playing.
void PlayTransition(uiIngameRemoteCameraMate_s* self, const char16_t* start, const char16_t* end) {
  libcmt::wcsncpy_s(self->transition, kRemoteMateTransitionChars, start, kRemoteMateTransitionChars - 1);
  uiXuiControlPlayVisualRangeEx(self->base.scene.scene.handle, start, nullptr, end, 1);
}

// The front buffer and the loading music let go (the audio ticked once more; the cue word is kept, as the original).
void ReleaseLoading(uiIngameRemoteCameraMate_s* self) {
  if (self->holdsFrontBuffer != 0) {
    *render::renderGetFrontBufferUsers() -= 1;
    self->holdsFrontBuffer = 0;
  }
  const uint32_t cue = self->loadingCue;
  if (cue != 0) {
    audio::audioCueStop(cue, 0);
    audio::audioMainTick();
  }
}

// One of the house's mating avatars cleared when it is `avatar`.
void ClearHouseMate(const avatar::avatarInst_s* avatar) {
  support::supportPinataHouseMating_s* mating = support::supportPinataHouseGetMating();
  if (avatar == mating->a) {
    mating->a = nullptr;
  } else if (avatar == mating->b) {
    mating->b = nullptr;
  } else if (avatar == mating->house) {
    mating->house = nullptr;
  }
}

}  // namespace

// IngameRemoteCameraMate::CreateInstance(handle, out): a new mate view (scene 35), not counted, nothing playing.
// kXuiOk, or kXuiOutOfMemory.
int32_t IngameRemoteCameraMate__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiIngameRemoteCameraMate_s>(object, out, kSceneMate, &MateTable()->scene, [](uiIngameRemoteCameraMate_s* view) {
    view->base.counted = 0;
    view->dancing = 0;
    view->loadingCue = 0;
    view->holdsFrontBuffer = 0;
    view->startDance = 0;
  });
}
DETIP_NATIVE(sub_826300E0, IngameRemoteCameraMate__CreateInstance);

// IngameRemoteCameraMate::OnInit(this, initData): the mates, the house, the mate id, the tag and the viewing and alone
// flags taken from the init data, the active scene kept (the remote camera's init then clears it, as the original), the
// view counted, the remote camera's init, and the back and accept abilities taken away. Returns 1.
uint32_t IngameRemoteCameraMate__OnInit(uiIngameRemoteCameraMate_s* self, const uiGameMateCameraInit_s* initData) {
  self->mateA = initData->mateA;
  self->mateB = initData->mateB;
  self->house = initData->house;
  // The init data's +0x28 (uiGameMateCameraInit_s.unknown_28 and the half of unknown_2C after it) is the mate id.
  std::memcpy(&self->mateId, &initData->unknown_28, sizeof(obj::gameIdComplete_s));
  self->tag = initData->tag;
  self->base.viewScene = BorderActiveScene();
  self->viewing = initData->viewing;
  self->alone = initData->alone;
  self->base.counted = 1;
  IngameRemoteCamera__OnInit(&self->base, &initData->camera);
  ModifyAbility(self, kAbilityBack, 0);
  ModifyAbility(self, kAbilityAccept, 0);
  return 1;
}
DETIP_NATIVE(sub_82630168, IngameRemoteCameraMate__OnInit);

// IngameRemoteCameraMate::InitAutoCameraView(this): the visual attached and the appear transition played.
void IngameRemoteCameraMate__InitAutoCameraView(uiIngameRemoteCameraMate_s* self) {
  CXuiControl__AttachVisual(&self->base.scene.scene.handle);
  PlayTransition(self, kTransAppearStart, kTransAppearEnd);
}
DETIP_NATIVE(sub_82630290, IngameRemoteCameraMate__InitAutoCameraView);

// IngameRemoteCameraMate::_MeHandleBackPress(this): the house told the mating is over, the back and accept abilities
// taken away. Returns 1: the view goes on.
uint32_t IngameRemoteCameraMate___MeHandleBackPress(uiIngameRemoteCameraMate_s* self) {
  // Stage 1 also passes the mate id, which the native supportPinataHouseEndMating does not take.
  support::supportPinataHouseEndMating(self->base.scene.scene.system->scene);
  ModifyAbility(self, kAbilityBack, 0);
  ModifyAbility(self, kAbilityAccept, 0);
  return 1;
}
DETIP_NATIVE(sub_82630300, IngameRemoteCameraMate___MeHandleBackPress);

// IngameRemoteCameraMate::OnTimelineEnd(this, name): a named frame other than the playing transition's start: the loop
// start starts the dance; the disappear start plays the disappear, pops the scene's scene and forces the second auto
// save once the first is done; the scene end closes the scene. Returns 0.
uint32_t IngameRemoteCameraMate__OnTimelineEnd(uiIngameRemoteCameraMate_s* self, const char16_t* name) {
  if (libcmt::wcscoll(self->transition, name) == 0) {
    return 0;
  }
  if (libcmt::wcscoll(name, kTransLoopStart) == 0) {
    self->startDance = 1;
    return 0;
  }
  if (libcmt::wcscoll(name, kTransDisappearStart) == 0) {
    PlayTransition(self, kTransDisappearStart, kTransDisappearEnd);
    app::appScenePop(self->base.scene.scene.system->scene, 0);
    scene::scenePinataSavingForceSecondAutoSave();
    return 0;
  }
  if (libcmt::wcscoll(name, kSceneEnd) == 0) {
    XuiClass_Scene__Close(&self->base.scene.scene);
  }
  return 0;
}
DETIP_NATIVE(sub_82630360, IngameRemoteCameraMate__OnTimelineEnd);

// IngameRemoteCameraMate::UpdateAutoCameraView(this): once the loop transition began and nothing is being saved, the
// house starts the mating (the view as its callback's argument), the loop plays, the front buffer is held (the first
// user clearing its two words) and the loading music starts; while the dance runs it counts as loaded and its appear
// transition plays.
void IngameRemoteCameraMate__UpdateAutoCameraView(uiIngameRemoteCameraMate_s* self) {
  if (self->startDance == 0) {
    if (self->dancing == 0) {
      return;
    }
    IngameRemoteCameraMate___MeDanceLoaded(self);
    PlayTransition(self, kDanceAppearStart, kDanceAppearEnd);
    return;
  }
  if (scene::scenePinataSavingIsActive() != 0) {
    return;
  }
  support::supportPinataHouseMating_s* mating = support::supportPinataHouseGetMating();
  mating->active = 1;
  mating->callback = j_IngameRemoteCameraMate__NotifyMateFinished;
  mating->callbackArg = self;
  support::supportPinataHouseLoadInteriorForMatingEx(self->mateA, self->mateB, self->tag, self->house, self->viewing, self->alone);
  PlayTransition(self, kTransLoopStart, kTransLoopEnd);
  self->dancing = 1;
  if (self->holdsFrontBuffer == 0) {
    int32_t* users = render::renderGetFrontBufferUsers();
    const int32_t count = *users + 1;
    *users = count;
    if (count == 1) {
      *render::renderGetFrontBufferWord232() = 0;
      *render::renderGetFrontBufferWord236() = 0;
    }
    self->holdsFrontBuffer = 1;
  }
  uint32_t cue = audio::audioPrepare2d(audio::audioCueIdGetToken(kLoadingMusic), 0);
  if (cue != 0) {
    audio::audioCueSetVolume(cue, kLoadingMusicVolume);
    cue = audio::audioCuePlayPrepared(cue);
  }
  self->loadingCue = cue;
  audio::audioMainTick();
  self->startDance = 0;
}
DETIP_NATIVE(sub_82630460, IngameRemoteCameraMate__UpdateAutoCameraView);

// IngameRemoteCameraMate::_MeDanceLoaded(this): the front buffer and the loading music let go, the dance no longer
// pending, the back and accept abilities back as the view allows.
void IngameRemoteCameraMate___MeDanceLoaded(uiIngameRemoteCameraMate_s* self) {
  ReleaseLoading(self);
  self->dancing = 0;
  IngameRemoteCamera__SetMoveAbilities(&self->base, self->base.canLeave);
}
DETIP_NATIVE(sub_826305E8, IngameRemoteCameraMate___MeDanceLoaded);

// IngameRemoteCameraMate::DestroyAutoCameraView(this): the front buffer and the loading music let go.
void IngameRemoteCameraMate__DestroyAutoCameraView(uiIngameRemoteCameraMate_s* self) {
  ReleaseLoading(self);
}
DETIP_NATIVE(sub_82630668, IngameRemoteCameraMate__DestroyAutoCameraView);

// IngameRemoteCameraMate::NotifyMateFinished(this): a dance still pending counts as loaded, then its disappear
// transition plays.
void IngameRemoteCameraMate__NotifyMateFinished(uiIngameRemoteCameraMate_s* self) {
  if (self->dancing != 0) {
    IngameRemoteCameraMate___MeDanceLoaded(self);
  }
  PlayTransition(self, kDanceDisappearStart, kDanceDisappearEnd);
}
DETIP_NATIVE(sub_826306C8, IngameRemoteCameraMate__NotifyMateFinished);

// IngameRemoteCameraMate::GameMessageHandler(this, msg): after the remote camera's handling, a removed avatar is
// dropped: either mate (and the house's record of it) or the house.
void IngameRemoteCameraMate__GameMessageHandler(uiIngameRemoteCameraMate_s* self, obj::objMsg_s* msg) {
  IngameRemoteCamera__GameMessageHandler(&self->base, msg);
  if (msg->id != kMsgAvatarRemoved) {
    return;
  }
  const avatar::avatarInst_s* avatar = reinterpret_cast<const uiAvatarRemovedMsg_s*>(msg)->avatar;
  if (avatar == self->mateA) {
    self->mateA = nullptr;
    ClearHouseMate(avatar);
  } else if (avatar == self->mateB) {
    self->mateB = nullptr;
    ClearHouseMate(avatar);
  } else if (avatar == self->house) {
    self->house = nullptr;
  }
}
DETIP_NATIVE(sub_82630748, IngameRemoteCameraMate__GameMessageHandler);

// j_IngameRemoteCameraMate::NotifyMateFinished(scene): the thunk the house's mating callback holds, with the view as
// its argument.
void j_IngameRemoteCameraMate__NotifyMateFinished(void* self) {
  IngameRemoteCameraMate__NotifyMateFinished(static_cast<uiIngameRemoteCameraMate_s*>(self));
}
DETIP_NATIVE(sub_82630740, j_IngameRemoteCameraMate__NotifyMateFinished);

}  // namespace detip::native::ui
