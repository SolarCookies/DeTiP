// ui_xui_common_shared_video, native: CommonSharedVideo, the shared video scene (scene 0): the video started once no
// loading border is up, with the running scene paused and its sounds paused around it; its subtitles shown frame by
// frame; its first draw calls the opener back; and the registration of the shared loading and video scenes.
//
// The video plays through the movie player (installed mp4, docs/native_install.md), declared pending in the movie
// namespace. The video asset and its subtitles are read raw by stage 1; natively they sit behind sharedVideoAsset_s and
// sharedVideoSubtitleAsset_s, which the loader fills from the installed json.

#include <cstring>

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_main.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/ui/ui_xui/ui_xui_system_pending.h"
#include "lib/fwaudio/audiosystemwrapper.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneVideo = 0;
constexpr uint32_t kSceneLoadingBorder = 141;   // the video waits while one is up
constexpr int32_t kLanguageLeftSubtitles = 11;  // the game mode that shows the subtitles on the left
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;
constexpr uint32_t kMangledSize = 256;

// The XMV player's statuses the destroy waits on, and the most frames it renders while waiting for the stop.
constexpr int32_t kXmvStatusUninitialised = 1;
constexpr int32_t kXmvStatusStopped = 7;
constexpr int32_t kStopFrames = 1000;

// The video player's two callbacks.
constexpr uint32_t kCallbackFrame = 1;
constexpr uint32_t kCallbackStatus = 2;

CommonSharedVideo_s* VideoOf(uiXuiScene_s* scene) {
  return reinterpret_cast<CommonSharedVideo_s*>(scene);
}

// Whether the first of the app's scene units holding a scene is the ui master's; false when none holds it.
bool SceneIsUiMaster(const app::appScene_s* scene) {
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.scene == scene) {
      return unit.id == app::kAppSceneIdUIMaster;
    }
  }
  return false;
}

// The XMV player's status (uninitialised when the video player has none).
int32_t PlayerStatus(movie::moviePlayerWmv_s* player) {
  movie::xmvPlayer_s* xmv = movie::moviePlayerWmvGetXmv(player);
  int32_t status = kXmvStatusUninitialised;
  if (xmv != nullptr) {
    movie::xmvPlayerGetStatus(xmv, &status);
  }
  return status;
}

// One of the video player's callbacks set: kept in the video player and handed to the XMV player when there is one.
void SetPlayerCallback(movie::moviePlayerWmv_s* player, uint32_t kind, void (*callback)(void* context), void* context) {
  movie::xmvPlayer_s* xmv = movie::moviePlayerWmvGetXmv(player);
  if (kind == kCallbackFrame) {
    movie::moviePlayerWmvSetFrameCallback(player, callback, context);
  } else {
    movie::moviePlayerWmvSetStatusCallback(player, callback, context);
  }
  if (xmv != nullptr) {
    movie::xmvPlayerSetCallback(xmv, kind, callback, context);
  }
}

// A mode pushed on the scene's queue of wanted modes unless it is already the one on top (or, with none queued, its
// mode).
void PushWantedModeUnlessOnTop(app::appScene_s* scene, int32_t mode) {
  const int32_t depth = scene->numModeChanges;
  bool push = true;
  if (depth == 0) {
    push = scene->mode != mode;
  } else if (depth > 0) {
    push = scene->wantedMode[depth - 1] != mode;
  }
  if (push) {
    scene->wantedMode[depth] = mode;
    ++scene->numModeChanges;
  }
}

// The movie player's two callbacks, given the callback block as their context.
void FrameCallback(void* context) {
  sharedVideoFrameCallback(static_cast<uiSharedVideo_s*>(context));
}

void StatusCallback(void* context) {
  sharedVideoStatusCallback(static_cast<uiSharedVideo_s*>(context));
}

// The table's slots whose native types differ from CommonSharedVideo's own functions.
uiXuiScene_s* DeletingDestructorSlot(uiXuiScene_s* self, uint32_t flags) {
  return &CommonSharedVideo__scalar_deleting_dtor(VideoOf(self), flags)->scene;
}

uint32_t OnInitSlot(uiXuiScene_s* self, void* initValue) {
  return CommonSharedVideo__OnInit(VideoOf(self), static_cast<const sharedVideoParams_s*>(initValue));
}

void OnDestroySlot(uiXuiScene_s* self) {
  CommonSharedVideo__OnDestroy(VideoOf(self));
}

void OnTickSlot(uiXuiScene_s* self, [[maybe_unused]] float seconds) {
  CommonSharedVideo__OnTick(VideoOf(self));
}

void OnDrawSlot(uiXuiScene_s* self) {
  CommonSharedVideo__OnDraw(VideoOf(self));
}

// One class of the shared scenes registered on XuiScene with the object procedure every game class has, its
// CreateInstance and the shared DestroyInstance. The original then looks the class and its base class up into their
// statics; natively nothing reads those, so the lookups are made and their answers dropped.
void RegisterSharedScene(const char16_t* name, uiXuiCreateInstanceFunc create) {
  uiXuiClassInfo_s info = {};
  info.name = name;
  info.baseName = u"XuiScene";  // 0x82127A3C
  info.objectProc = CXuiElementImplBase___ObjectProc;
  info.createInstance = create;
  info.destroyInstance = XuiShared_XuiClassDestroyInstance;
  uiXuiClass_s* xuiClass = nullptr;
  uiXuiRegisterClass(&info, &xuiClass);
  uiXuiFindClass(name);
  uiXuiFindClass(info.baseName);
}

}  // namespace

const uiXuiSceneFuncs_s* CommonSharedVideoGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = uiXuiSceneFuncsDerive(XuiClass_SceneGetFuncs());
    funcs->deletingDestructor = DeletingDestructorSlot;
    funcs->onInit = OnInitSlot;
    funcs->onDestroy = OnDestroySlot;
    funcs->onTick = OnTickSlot;
    funcs->onRender = OnDrawSlot;
    return funcs;
  }();
  return table;
}

// CommonSharedVideo::CreateInstance(hObj, out): a new video scene (scene 0) without its video element or subtitle
// elements. S_OK, or E_OUTOFMEMORY.
int32_t CommonSharedVideo__CreateInstance(uiXuiHandle object, void** out) {
  *out = nullptr;
  // Cleared, as every XUI class instance is natively (AllocInstance in ui_xui_ingame_avatar_support.h).
  CommonSharedVideo_s* video = static_cast<CommonSharedVideo_s*>(gl::glMemAllocCleared(sizeof(CommonSharedVideo_s)));
  gl::glMemGetAllocSize(video);
  if (video == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene__XuiClass_Scene(&video->scene, kSceneVideo);
  video->scene.vtable = CommonSharedVideoGetFuncs();
  video->videoElement = 0;
  video->subtitlesLeft = 0;
  video->subtitlesCentre = 0;
  video->scene.handle = object;
  *out = video;
  return kXuiOk;
}
DETIP_NATIVE(sub_822956C8, CommonSharedVideo__CreateInstance);

// CommonSharedVideo::scalar_deleting_dtor(this, flags): the scene destroyed, and freed when bit 0 of flags is set.
// Returns this.
CommonSharedVideo_s* CommonSharedVideo__scalar_deleting_dtor(CommonSharedVideo_s* self, uint32_t flags) {
  self->scene.vtable = CommonSharedVideoGetFuncs();
  XuiClass_Scene__dtor(&self->scene);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_82295748, CommonSharedVideo__scalar_deleting_dtor);

// CommonSharedVideo::OnInit(this, params): the video's parameters kept, no player, the focus not taken, not playing or
// pausing; both subtitle elements found, emptied and hidden, the left one used for game mode 11. Returns 1.
uint32_t CommonSharedVideo__OnInit(CommonSharedVideo_s* self, const sharedVideoParams_s* params) {
  if (&self->params != params) {
    self->params = *params;
  }
  self->player = nullptr;
  self->scene.takesFocus = 0;
  self->playing = 0;
  self->scenePaused = 0;
  uiXuiElementGetChildById(self->scene.handle, u"subtitlesLeft", &self->subtitlesLeft);
  XuiTextElementSetText(&self->subtitlesLeft, u"");
  XuiElementSetShow(self->subtitlesLeft, 0);
  uiXuiElementGetChildById(self->scene.handle, u"subtitlesCentre", &self->subtitlesCentre);
  XuiTextElementSetText(&self->subtitlesCentre, u"");
  XuiElementSetShow(self->subtitlesCentre, 0);
  self->subtitleElement = loc::locGetLanguage() == kLanguageLeftSubtitles ? &self->subtitlesLeft : &self->subtitlesCentre;
  self->subtitles = nullptr;
  return 1;
}
DETIP_NATIVE(sub_822957A8, CommonSharedVideo__OnInit);

// CommonSharedVideo::OnDraw(this): the first draw of a playing video in an idle scene clears the player's timer wanted
// and playing words, calls the opener's callback and marks the video drawn and the main draw passes on.
void CommonSharedVideo__OnDraw(CommonSharedVideo_s* self) {
  if (self->playing == 0 || self->drawn != 0 || self->scene.state != 0) {
    return;
  }
  *movie::moviePlayerWmvGetTimerWanted(self->callbacks.player) = 0;
  *movie::moviePlayerWmvGetPlaying(self->callbacks.player) = 0;
  if (self->callbacks.drawCallback != nullptr) {
    self->callbacks.drawCallback(self->callbacks.drawArgument);
  }
  self->drawn = 1;
  app::appSceneGetWorkspace()->mainDrawPassesEnabled = 1;
}
DETIP_NATIVE(sub_82295B78, CommonSharedVideo__OnDraw);

// CommonSharedVideo::_MeUpdateSubtitle(this): when the video reaches the next subtitle's frame, its text is shown (the
// element hidden for an empty one) and the next subtitle waits.
void CommonSharedVideo___MeUpdateSubtitle(CommonSharedVideo_s* self) {
  const sharedVideoSubtitles_s* subtitles = self->subtitles;
  if (subtitles == nullptr) {
    return;
  }
  const uint32_t next = self->subtitleNext;
  if (next >= subtitles->count) {
    return;
  }
  const sharedVideoSubtitleEntry_s* entry = &subtitles->entries[next];
  if (self->callbacks.frame != entry->frame) {
    return;
  }
  char mangled[kMangledSize];
  char16_t* text = uiTextBuffer();
  loc::meMangleTagName("subtitle", entry->tag.c_str(), mangled, kMangledSize);
  loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(subtitles->text.get()), mangled, text, kUiTextBufferSize, 0);
  XuiTextElementSetText(self->subtitleElement, text);
  XuiElementSetShow(*self->subtitleElement, text[0] != 0 ? 1u : 0u);
  ++self->subtitleNext;
}
DETIP_NATIVE(sub_82295D58, CommonSharedVideo___MeUpdateSubtitle);

// CommonSharedVideo::_MePauseSceneAudio(this, pause) (name proposed): the ui master's scene has its sound effects, one
// shots and top tune paused or resumed, and the top stream of its ambient stack as well.
void CommonSharedVideo___MePauseSceneAudio([[maybe_unused]] CommonSharedVideo_s* self, uint32_t pause) {
  app::appScene_s* scene = app::appSceneGetSceneById(app::kAppSceneIdUIMaster);
  if (scene == nullptr) {
    return;
  }
  const int32_t paused = static_cast<int32_t>(pause);
  scene::sceneSfxPause(&scene->sfx, paused);
  scene::sceneSfxOneShotPause(&scene->sfxOneShot, paused);
  scene::sceneStreamWorkspace_s* streams = &scene->stream;
  scene::sceneStreamStackPauseTune(streams, paused);
  const int32_t depth = streams->ambientStack.count;
  if (depth == 0) {
    return;
  }
  scene::sceneStreamStackPauseStream(streams, streams->ambientStack.refs[depth - 1], paused);
}
DETIP_NATIVE(sub_82296010, CommonSharedVideo___MePauseSceneAudio);

// XuiTextElementSetText(element, text): the text element of the handle at `element` shows the text; nothing without a
// text element. (The original answers the copy's result or kXuiNoElement, which no caller reads; natively it answers
// nothing, as every caller declares it.)
void XuiTextElementSetText(uiXuiHandle* element, const char16_t* text) {
  const uiXuiHandle handle = *element;
  if (handle == 0) {
    return;
  }
  const uiXuiClass_s* textClass = uiXuiTextElementClass();
  if (textClass == nullptr) {
    return;
  }
  const uiXuiHandle cast = uiXuiDynamicCast(handle, textClass);
  if (cast == 0) {
    return;
  }
  void* object = nullptr;
  if (uiXuiObjectFromHandle(cast, &object) < 0 || object == nullptr) {
    return;
  }
  uiXuiTextElementSetText(cast, text);
}
DETIP_NATIVE(sub_82296100, XuiTextElementSetText);

// CommonSharedVideo::Register(): the shared loading and video scenes registered with the UI.
void CommonSharedVideo__Register() {
  RegisterSharedScene(u"Common_Shared_Loading", Common_Shared_Loading__CreateInstance);  // 0x82128020
  RegisterSharedScene(u"CommonSharedVideo", CommonSharedVideo__CreateInstance);          // 0x821280D8
}
DETIP_NATIVE(sub_82296190, CommonSharedVideo__Register);

// CommonSharedVideo::OnDestroy(this): a playing video stopped (frames rendered until the player stops, at most 1000),
// its callbacks cleared and the player released and freed; the subtitles closed; the cutscene blend count dropped (the
// blend out at none) and the scene's pause released.
void CommonSharedVideo__OnDestroy(CommonSharedVideo_s* self) {
  movie::moviePlayerWmv_s* running = self->player;
  if (running != nullptr && movie::moviePlayerWmvGetXmv(running) != nullptr) {
    movie::moviePlayerWmvStop(running);
    *movie::moviePlayerWmvUnknown08(self->player) = 0;
    int32_t status = PlayerStatus(self->player);
    int32_t frames = kStopFrames;
    if (status != kXmvStatusStopped) {
      while (status != kXmvStatusUninitialised && frames != 0) {
        movie::moviePlayerWmvRenderFrame(self->player);
        status = PlayerStatus(self->player);
        --frames;
        if (status == kXmvStatusStopped) {
          break;
        }
      }
    }
    SetPlayerCallback(self->player, kCallbackFrame, nullptr, nullptr);
    SetPlayerCallback(self->player, kCallbackStatus, nullptr, nullptr);
    movie::moviePlayerWmv_s* player = self->player;
    if (movie::moviePlayerWmvGetXmv(player) != nullptr) {
      movie::moviePlayerWmvRelease(player);
    }
    gl::glMemFree(player);
    self->callbacks.player = nullptr;
    self->player = nullptr;
  }
  sharedVideoSubtitles_s* subtitles = self->subtitles;
  if (subtitles != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(subtitles->data));
    subtitles->data = nullptr;
    asset::assetManCloseUnitX(asset::meFindUnitByData(subtitles->text));
    subtitles->text = nullptr;
    gl::glMemFree(subtitles);
    self->subtitles = nullptr;
  }
  int32_t* blends = game::gameCutsceneBlendCount();
  const int32_t count = *blends - 1;
  *blends = count;
  if (count == 0) {
    scene::sceneCutsceneBlendOut();
  }
  CommonSharedVideo__ReleaseScenePause(self);
}
DETIP_NATIVE(sub_822958A0, CommonSharedVideo__OnDestroy);

// CommonSharedVideo::ReleaseScenePause(this): when the video paused the running scene, its system pause cleared (unless
// it is held by the ui master's unit) and, unless the system holds it, play queued on its wanted modes (a pause on top
// taken off instead, nothing when play is on top or, with none queued, it plays); the main draw passes on and the
// scene sounds resumed. Stage 1 writes and reads guest address 0 without a running scene; natively the scene is
// skipped then.
void CommonSharedVideo__ReleaseScenePause(CommonSharedVideo_s* self) {
  if (self->scenePaused == 0) {
    return;
  }
  app::appScene_s* scene = app::appSceneGetSceneById(app::kAppSceneIdGarden);
  if (scene != nullptr) {
    if (!SceneIsUiMaster(scene)) {
      scene->pausedBySystem = 0;
    }
    if (scene::sceneMainIsPausedBySystem(scene) == 0) {
      const int32_t depth = scene->numModeChanges;
      bool push = true;
      if (depth == 0) {
        push = scene->mode != scene::kSceneModePlay;
      } else if (depth > 0) {
        const int32_t top = scene->wantedMode[depth - 1];
        if (top == scene::kSceneModePlay) {
          push = false;
        } else if (top == scene::kSceneModePause) {
          scene->numModeChanges = depth - 1;
          push = false;
        }
      }
      if (push) {
        scene->wantedMode[depth] = scene::kSceneModePlay;
        ++scene->numModeChanges;
      }
    }
  }
  app::appSceneGetWorkspace()->mainDrawPassesEnabled = 1;
  CommonSharedVideo___MePauseSceneAudio(self, 0);
  self->scenePaused = 0;
}
DETIP_NATIVE(sub_82295A40, CommonSharedVideo__ReleaseScenePause);

// CommonSharedVideo::OnTick(this): once no loading border is up, the video starts: the running scene gets a pause
// queued (unless one is on top), its system pause set (unless the ui master's unit holds it), the main draw passes
// off and the scene sounds paused. While playing, the subtitle follows the video. (Stage 1 writes through guest
// address 0 without a running scene; natively the scene is skipped then.)
void CommonSharedVideo__OnTick(CommonSharedVideo_s* self) {
  app::appScene_s* scene = app::appSceneGetSceneById(app::kAppSceneIdGarden);
  if (self->playing == 0) {
    bool start = true;
    const uiXuiHandleList_s* borders = self->scene.system->handleManager->lists[kSceneLoadingBorder];
    if (borders != nullptr) {
      const ds::dsList_s* nodes = borders->list;
      if (nodes != nullptr && nodes->listSize > 0 && reinterpret_cast<const uiXuiHandleNode_s*>(nodes->base.get())->handle != kNoHandle) {
        start = false;
      }
    }
    if (start) {
      sharedVideoSceneStart(self);
      if (scene != nullptr) {
        PushWantedModeUnlessOnTop(scene, scene::kSceneModePause);
        if (!SceneIsUiMaster(scene)) {
          scene->pausedBySystem = 1;
        }
      }
      app::appSceneGetWorkspace()->mainDrawPassesEnabled = 0;
      CommonSharedVideo___MePauseSceneAudio(self, 1);
      self->scenePaused = 1;
    }
  }
  if (self->playing != 0) {
    CommonSharedVideo___MeUpdateSubtitle(self);
  }
}
DETIP_NATIVE(sub_82295C00, CommonSharedVideo__OnTick);

// sharedVideoSceneStart(this): the video element found, a video player made with the opener's callback and both player
// callbacks, the video asset opened (its subtitles too, counted up to the first empty entry), the movie played (on the
// video element, at the asset's volume times the sound effects volume, the sound muted), the asset closed and the
// cutscene blend count raised (the blend in at the first). Returns 1.
uint32_t sharedVideoSceneStart(CommonSharedVideo_s* self) {
  uiXuiElementGetChildById(self->scene.handle, u"Video", &self->videoElement);
  movie::moviePlayerWmv_s* player = movie::moviePlayerWmvInit(1);
  self->callbacks.owner = &self->videoElement;
  self->player = player;
  self->callbacks.player = player;
  self->callbacks.drawCallback = self->params.callback;
  self->callbacks.drawArgument = self->params.argument;
  self->callbacks.frame = 0;
  SetPlayerCallback(player, kCallbackFrame, FrameCallback, &self->callbacks);
  SetPlayerCallback(self->player, kCallbackStatus, StatusCallback, &self->callbacks);
  const sharedVideoAsset_s* data = static_cast<const sharedVideoAsset_s*>(asset::assetManOpen(self->params.aid));
  uint64_t subtitlesAid = 0;
  static_assert(sizeof(subtitlesAid) == sizeof(data->subtitles));
  std::memcpy(&subtitlesAid, data->subtitles, sizeof(subtitlesAid));
  if (subtitlesAid != 0) {
    sharedVideoSubtitles_s* subtitles = static_cast<sharedVideoSubtitles_s*>(gl::glMemAlloc(sizeof(sharedVideoSubtitles_s)));
    self->subtitles = subtitles;
    const sharedVideoSubtitleAsset_s* subtitleAsset = static_cast<const sharedVideoSubtitleAsset_s*>(asset::assetManOpen_821D1CD0(data->subtitles));
    subtitles->data = subtitleAsset;
    subtitles->text = asset::assetManOpen_821D1CD0(subtitleAsset->textAid);
    const std::vector<sharedVideoSubtitleEntry_s>& entries = subtitles->data->entries;
    subtitles->entries = entries.data();
    uint32_t count = 0;
    while (count < entries.size() && entries[count].frame != 0 && !entries[count].tag.empty()) {
      ++count;
    }
    subtitles->count = count;
  } else {
    self->subtitles = nullptr;
  }
  self->subtitleNext = 0;
  movie::xmvPlayer_s* playing = movie::moviePlayerWmvPlayFile(self->player, data->movie.c_str());
  if (playing != nullptr) {
    uiXuiVideoSetPlayer(self->videoElement, playing);
    self->drawn = 1;
    const float volume = data->volume * desc::descAudioVolumesGet()[0];
    movie::moviePlayerWmv_s* moviePlayer = self->player;
    *movie::moviePlayerWmvVolume(moviePlayer) = volume;
    movie::xmvPlayerSetVolume(movie::moviePlayerWmvGetXmv(moviePlayer), *movie::moviePlayerWmvVolume(moviePlayer));
    audio::audioVolumeSetMute(1);
  } else {
    self->drawn = 0;
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
  int32_t* blends = game::gameCutsceneBlendCount();
  const int32_t count = *blends;
  if (count == 0) {
    scene::sceneCutsceneBlendIn();
  }
  *blends = count + 1;
  self->playing = 1;
  return 1;
}
DETIP_NATIVE(sub_82295E20, sharedVideoSceneStart);

}  // namespace detip::native::ui
