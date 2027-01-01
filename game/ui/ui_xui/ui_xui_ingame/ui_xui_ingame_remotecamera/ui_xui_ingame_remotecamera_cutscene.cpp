// ui_xui_ingame_remotecamera_cutscene, native: IngameRemoteCameraCutscene (scene 33), the remote view of a cutscene: its
// own virtual camera started where the garden cursor's pincam stands, the cutscene with the animals of one kind cast
// into it (their texture variant applied), an XACT cue played through the music player's scene, and a pinata tag and a
// marker's avatar kept hidden while it plays.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam.h"
#include "game/cheats/cheats_cutscenes.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_model.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneCutscene = 33;

constexpr const char* kXactCue = "XACT_CUE_";              // 0x82113EB4
constexpr uint32_t kXactCueLength = 9;
constexpr const char* kXactSoundbank = "XACT_SOUNDBANK_";  // 0x82113EC0
constexpr uint32_t kXactSoundbankLength = 15;
constexpr const char* kCameraName = "cutscene";              // 0x82116428
constexpr const char* kDefaultCamera = "Barry the WonderCam";  // 0x8212F5B8
constexpr uint32_t kCameraFlags = 8;

// The cannon cutscene holds the cannon's marker (747) while it plays.
constexpr const char* kCannonCutscene = "aid_cutscene_pinata_background_cannonpinatafire";  // 0x82157BB8
constexpr uint32_t kMarkerCannon = 747;
constexpr uint32_t kMarkerIdMask = 0xFFFFu;

// The pinata tag and cast kind that stand for none.
constexpr int32_t kNoTag = 1;

// The ambient tune events the cue plays between: the tune made quiet (6) and back (7).
constexpr uint32_t kTuneEventCutscene = 6;
constexpr uint32_t kTuneEventCutsceneEnd = 7;

constexpr uint32_t kMsgAvatarRemoved = 160;

// The empty asset id an actor without a model compares by (0x8210A230).
constexpr uint8_t kNoAid[8] = {};

// The default search flags (0x820DA08C, all zero) the held tag is found with.
constexpr scene::scenePinataSearchFlags_s kTagSearch{0, 0, 0};

// A removed avatar's message (160): the avatar after the id.
struct uiAvatarRemovedMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

uiIngameRemoteCameraCutscene_s* CutsceneOf(uiIngameRemoteCamera_s* camera) {
  return reinterpret_cast<uiIngameRemoteCameraCutscene_s*>(camera);
}

// vtbl_IngameRemoteCameraCutscene (0x82157C20): the remote camera's table with the cutscene view's OnInit, OnDraw and
// GameMessageHandler and its auto view.
const uiIngameRemoteCameraFuncs_s* CutsceneTable() {
  return ClassTable<uiIngameRemoteCameraFuncs_s>([](uiIngameRemoteCameraFuncs_s& table) {
    table = *IngameRemoteCameraGetFuncs();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return IngameRemoteCameraCutscene__OnInit(SceneAs<uiIngameRemoteCameraCutscene_s>(scene), static_cast<const uiGameCutsceneCameraInit_s*>(init)); };
    table.scene.onRender = +[](uiXuiScene_s* scene) { IngameRemoteCameraCutscene__OnDraw(SceneAs<uiIngameRemoteCameraCutscene_s>(scene)); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { IngameRemoteCameraCutscene__GameMessageHandler(SceneAs<uiIngameRemoteCameraCutscene_s>(scene), msg); };
    table.initAutoCameraView = +[](uiIngameRemoteCamera_s* camera, uint32_t) { IngameRemoteCameraCutscene__InitAutoCameraView(CutsceneOf(camera)); };
    table.destroyAutoCameraView = +[](uiIngameRemoteCamera_s* camera) { IngameRemoteCameraCutscene__DestroyAutoCameraView(CutsceneOf(camera)); };
    table.updateAutoCameraView = +[](uiIngameRemoteCamera_s* camera, float seconds) { IngameRemoteCameraCutscene__UpdateAutoCameraView(CutsceneOf(camera), seconds); };
  });
}

// The music player whose scene's sounds play the cue: the tune pushed over the base one, else the base one, else null.
entity::scenecontrol::entitySceneControlPinataAmbientTuneInst_s* MusicPlayer() {
  const entity::scenecontrol::entitySceneControlPinataAmbientTuneMusicPlayer_s& player = entity::scenecontrol::entitySceneControlPinataAmbientTuneGetMusicPlayer();
  if (player.pushed != nullptr) {
    return player.pushed;
  }
  return player.base;
}

// The sounds of a music player's scene.
scene::sceneSfxWorkspace_s* MusicPlayerSfx(entity::scenecontrol::entitySceneControlPinataAmbientTuneInst_s* player) {
  return &player->base.scene->sfx;
}

// The pinata tag the view holds: the closest of its kind to the origin in the garden's scene, null for none.
avatar::avatarInst_s* HeldTag(int32_t kind) {
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  const ml::mlVec origin = {0.0f, 0.0f, 0.0f};  // mlVecConstOrigin, 0x820EB760
  return scene::scenePinataSearchFindClosestPinataTag(garden->scene, nullptr, &origin, kind, 0, nullptr, &kTagSearch, 0, 0.0f);
}

}  // namespace

// IngameRemoteCameraCutscene::CreateInstance(handle, out): a new cutscene view (scene 33), not counted. kXuiOk, or
// kXuiOutOfMemory.
int32_t IngameRemoteCameraCutscene__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiIngameRemoteCameraCutscene_s>(object, out, kSceneCutscene, &CutsceneTable()->scene, [](uiIngameRemoteCameraCutscene_s* view) { view->base.counted = 0; });
}
DETIP_NATIVE(sub_8262F038, IngameRemoteCameraCutscene__CreateInstance);

// IngameRemoteCameraCutscene::OnInit(this, initData): the cutscene and the scene it plays in taken, an XACT cue (a
// name starting XACT_CUE_ or XACT_SOUNDBANK_) with its volume and a new sound unit for it, the binoculars shown and the
// border hidden or the other way round, the overlay text shown (hidden without one), the tag kind and cast kind taken;
// the cannon cutscene holds the cannon's marker. Then the remote camera's init. Returns 1.
uint32_t IngameRemoteCameraCutscene__OnInit(uiIngameRemoteCameraCutscene_s* self, const uiGameCutsceneCameraInit_s* initData) {
  uiXuiHandle overlay = 0;
  uiXuiHandle binoculars = 0;
  uiXuiHandle border = 0;
  char cannonName[128] = {};
  std::memcpy(cannonName, kCannonCutscene, std::strlen(kCannonCutscene) + 1);
  const uint8_t* aid = initData->cutscene;
  if (self->aid != aid) {
    std::memcpy(self->aid, aid, sizeof(self->aid));
  }
  self->inst = nullptr;
  self->sfxUnit = nullptr;
  self->manager = app::appSceneGetCutscenes(initData->scene);
  const char* cue = cheats::cheatsCutsceneViewInit(self) ? nullptr : initData->cue;  // native only: No Cutscenes (game/cheats)
  if (cue != nullptr && (std::strncmp(cue, kXactCue, kXactCueLength) == 0 || std::strncmp(cue, kXactSoundbank, kXactSoundbankLength) == 0)) {
    libcmt::strncpy_s(self->cue, kRemoteCutsceneCueChars, initData->cue, kRemoteCutsceneCueChars - 1);
    self->cueVolume = initData->volume;
    auto* unit = static_cast<scene::sceneSfxUnit_s*>(gl::glMemAlloc(sizeof(scene::sceneSfxUnit_s)));
    self->sfxUnit = unit;
    scene::sceneSfxUnitInit(unit);
  } else {
    self->cue[0] = 0;
  }
  const uiXuiHandle handle = self->base.scene.scene.handle;
  uiXuiElementGetChildById(handle, u"binoculars", &binoculars);  // 0x82157BE8
  uiXuiElementGetChildById(handle, u"border", &border);          // 0x82157530
  XuiElementSetShow(binoculars, initData->binoculars);
  XuiElementSetShow(border, initData->binoculars == 0 ? 1u : 0u);
  uiXuiElementGetChildById(handle, u"text_overlay", &overlay);  // 0x82157C00
  if (initData->text != nullptr) {
    XuiElementSetShow(overlay, 1);
    uiSetText(overlay, initData->text);
  } else {
    XuiElementSetShow(overlay, 0);
  }
  self->tagKind = initData->tagKind;
  self->castTag = initData->castTag;
  uint8_t cannonAid[8] = {};
  asset::statsCommonGetStatsAidFromTag(cannonName, cannonAid);
  self->marker = std::memcmp(self->aid, cannonAid, sizeof(cannonAid)) == 0 ? kMarkerCannon : 0u;
  IngameRemoteCamera__OnInit(&self->base, &initData->camera);
  return 1;
}
DETIP_NATIVE(sub_8262F0B0, IngameRemoteCameraCutscene__OnInit);

// IngameRemoteCameraCutscene::InitAutoCameraView(this): once, and only in the scene the view was opened for: the top
// garden's cursor camera held for the cutscene views (its lock +3796), the view's camera made current and started where
// the cursor's pincam stands (looking at the pincam's look at point, marked valid), the cutscene created on the view's
// camera, the animals of the cast kind given its texture variant, the open cutscenes counted (the blend in started for
// the first), the cue played, and the pinata tag and the marker's avatar hidden (the avatar's time stopped).
void IngameRemoteCameraCutscene__InitAutoCameraView(uiIngameRemoteCameraCutscene_s* self) {
  if (self->inst != nullptr) {
    return;
  }
  if (cutscene::cutsceneWorkspaceGetScene(self->manager) != self->base.scene.scene.system->scene) {
    return;
  }
  app::appScene_s* top = garden::gardenMainGetTopMostGardenScene();
  if (top != nullptr) {
    // The original reads through null when the top garden has no cursor; natively the hold is skipped.
    cursor::cursorInst_s* held = IngameRemoteCameraGardenCursor(top);
    if (held != nullptr) {
      IngameRemoteCameraHoldCursorView(held, &cursor::cursorLocks_s::unknown_3796);
    }
  }
  cam::camVirtInit(&self->camera, kCameraName, kCameraFlags);
  cam::camManConnect(0, &self->camera);
  cam::camManSetCameraViewX(0, kCameraName);
  cursor::cursorInst_s* cursor = IngameRemoteCameraGardenCursor(garden::gardenMainGetTopMostGardenScene());
  if (cursor != nullptr) {
    ml::mlVec lookAt = {0.0f, 0.0f, 0.0f};
    ml::mlVec pos = {0.0f, 0.0f, 0.0f};
    ml::mlRot_s rot = {0.0f, 0.0f, 0.0f};
    avatar::avatarInst_s* pincam = IngameRemoteCameraCameraCursor(cursor)->camera->avatar;
    avatar::avatarPosGet(pincam, &pos);
    avatar::avatarRotGetPYR(pincam, &rot);
    actor::actorBodyLookAt_s& look = actor::ActorOf(pincam)->body->_lookAt;
    look.isValid = 1;
    lookAt = look.position;
    self->camera.pos = pos;
    self->camera.rot = rot;
    cam::camVirtSetLookAt(&self->camera, &lookAt);
  }
  const uint32_t flags = support::supportPinataCutsceneGetFlags(self->aid);
  // The guest constructor reads the camera from r7 and its avatar and use camera words from r8 and r9; r6 is unused.
  cutscene::cutsceneStackNode_s* inst = cutscene::cutsceneInstCreate(self->manager, self->aid, flags, 1.0f, &self->camera, nullptr, 0);
  self->inst = inst;
  cutscene::cutsceneInstSetUseLastTime(inst, 1);
  self->castCount = 0;
  for (entity::entityBodyPinataAnimalDragonTexture_s& entry : self->cast) {
    entry.data = nullptr;
    entry.texOverride = nullptr;
  }
  const int32_t castTag = self->castTag;
  if (castTag != kNoTag && support::supportPinataTagClassify(castTag) == 0) {
    stats::statsManagerUnit_s* stats = stats::meLoadStats(castTag);
    const stats::statsCommon_s* data = stats != nullptr ? stats->common.get() : nullptr;
    // The original reads the variant through null without stats; natively there is none then.
    const uint32_t variant = data != nullptr ? stats::statsAnimalGetTextureVariant(data) : 0u;
    if (variant != 0) {
      const int32_t actors = cutscene::cutsceneInstGetActorCount(self->inst);
      char name[128];
      uint8_t model[8] = {};
      asset::assetIdPrintf(name, "aid_model_pinata_actor_animal_%s_default", data->assetModel);  // 0x8212ED7C
      asset::statsCommonGetStatsAidFromTag(name, model);
      for (int32_t i = 0; i < actors; ++i) {
        const int32_t index = static_cast<int8_t>(static_cast<uint8_t>(i));
        avatar::avatarInst_s* actor = cutscene::cutsceneInstGetActor(self->inst, index);
        if (actor == nullptr) {
          continue;
        }
        model::modelInst_s* drawn = actor->_model.draw;
        const uint8_t* actorAid = drawn != nullptr ? gl::glModelGetAid(drawn) : kNoAid;
        if (std::memcmp(actorAid, model, sizeof(model)) != 0) {
          continue;
        }
        support::supportPinataAnimalSetTextureVariantForTag(variant, actor, self->castTag, &self->cast[self->castCount]);
        self->castCount += 1;
      }
    }
    if (stats != nullptr) {
      stats->refCount -= 1;
    }
  }
  int32_t* open = uiGameGetHoldCount();
  const int32_t opened = *open;
  if (opened == 0) {
    scene::sceneCutsceneBlendIn();
  }
  *open = opened + 1;
  if (self->cue[0] != 0) {
    entity::scenecontrol::entitySceneControlPinataAmbientTuneInst_s* player = MusicPlayer();
    if (player != nullptr) {
      entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kTuneEventCutscene);
      // The original reads the music player's scene through null when there is none; natively the cue is not asked for.
      const float volume = self->cueVolume;
      const uint32_t token = audio::audioCueIdGetToken(self->cue);
      scene::sceneSfxUnitRequestHash(MusicPlayerSfx(player), self->sfxUnit, 0, nullptr, &token, 0, nullptr, 0, volume);
    }
  }
  if (static_cast<int32_t>(self->tagKind) != kNoTag) {
    avatar::avatarInst_s* tag = HeldTag(static_cast<int32_t>(self->tagKind));
    if (tag != nullptr) {
      tag->_draw.hide += 1;
    }
  }
  const uint32_t marker = self->marker;
  if (marker != 0) {
    avatar::avatarInst_s* avatar = scene::sceneSearchFindAvatarFromMarkerId(self->base.scene.scene.system->scene, marker & kMarkerIdMask);
    if (avatar != nullptr) {
      avatar->_draw.hide += 1;
      avatar->_timer.scalar = 0.0f;
    }
  }
}
DETIP_NATIVE(sub_8262F2E0, IngameRemoteCameraCutscene__InitAutoCameraView);

// IngameRemoteCameraCutscene::DestroyAutoCameraView(this): with a cutscene: the cue's sound unit released and freed
// (the ambient tune back), the view's camera disconnected, the top garden's cursor camera given back and reset, the
// default camera made current, the cast's texture swaps undone and freed and their textures closed, the cutscene freed,
// the open cutscenes counted down (the blend out started at none), and the pinata tag and the marker's avatar shown
// again (the avatar's time running).
void IngameRemoteCameraCutscene__DestroyAutoCameraView(uiIngameRemoteCameraCutscene_s* self) {
  if (self->inst == nullptr) {
    return;
  }
  if (self->cue[0] != 0) {
    entity::scenecontrol::entitySceneControlPinataAmbientTuneInst_s* player = MusicPlayer();
    if (player != nullptr) {
      scene::sceneSfxUnitRelease(MusicPlayerSfx(player), self->sfxUnit);
    }
    gl::glMemFree(self->sfxUnit);
    self->sfxUnit = nullptr;
    if (player != nullptr) {
      entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kTuneEventCutsceneEnd);
    }
  }
  cam::camManDisconnect(&self->camera);
  cursor::cursorInst_s* cursor = IngameRemoteCameraGardenCursor(garden::gardenMainGetTopMostGardenScene());
  if (cursor != nullptr) {
    cursor::cursorCamera_s* camera = cursor->couch != 0 ? cursor::cursorInstGetPartnerCursor(cursor)->camera.get() : cursor->camera.get();
    IngameRemoteCameraReleaseCursorView(cursor, &cursor::cursorLocks_s::unknown_3796);
    cursor::cursorCameraResetDefaultCamera(camera, 0, 0);
  }
  cam::camManSetCameraViewX(0, kDefaultCamera);
  for (entity::entityBodyPinataAnimalDragonTexture_s& entry : self->cast) {
    gl::glModelTexOverride_s* swap = entry.texOverride;
    if (swap != nullptr) {
      gl::glModelTexOverrideRestore(swap);
      gl::glMemFree(swap);
      entry.texOverride = nullptr;
    }
    const void* texture = entry.data;
    if (texture != nullptr) {
      asset::assetManCloseUnitX(asset::meFindUnitByData(texture));
      entry.data = nullptr;
    }
  }
  cutscene::cutsceneInstFree(self->inst, self->manager);
  int32_t* open = uiGameGetHoldCount();
  const int32_t remaining = *open - 1;
  *open = remaining;
  if (remaining == 0) {
    scene::sceneCutsceneBlendOut();
  }
  if (static_cast<int32_t>(self->tagKind) != kNoTag) {
    avatar::avatarInst_s* tag = HeldTag(static_cast<int32_t>(self->tagKind));
    if (tag != nullptr && tag->_draw.hide > 0) {
      tag->_draw.hide -= 1;
    }
  }
  const uint32_t marker = self->marker;
  if (marker != 0) {
    avatar::avatarInst_s* avatar = scene::sceneSearchFindAvatarFromMarkerId(self->base.scene.scene.system->scene, marker & kMarkerIdMask);
    if (avatar != nullptr) {
      if (avatar->_draw.hide > 0) {
        avatar->_draw.hide -= 1;
      }
      avatar->_timer.scalar = 1.0f;
    }
  }
  self->inst = nullptr;
}
DETIP_NATIVE(sub_8262F728, IngameRemoteCameraCutscene__DestroyAutoCameraView);

// IngameRemoteCameraCutscene::UpdateAutoCameraView(this, seconds): the auto view started when there is no cutscene
// yet; then the cutscene ticks on the view's camera, and the scene closes once it is over.
void IngameRemoteCameraCutscene__UpdateAutoCameraView(uiIngameRemoteCameraCutscene_s* self, float seconds) {
  if (self->inst == nullptr) {
    IngameRemoteCameraFuncsOf(&self->base)->initAutoCameraView(&self->base, 1);
  }
  cutscene::cutsceneStackNode_s* inst = self->inst;
  if (inst == nullptr) {
    return;
  }
  cheats::cheatsCutsceneViewTick(self);  // native only: the cheat No Cutscenes (game/cheats)
  if (cutscene::cutsceneInstTick(inst, &self->camera, seconds) != 0) {
    XuiClass_Scene__Close(&self->base.scene.scene);
  }
}
DETIP_NATIVE(sub_8262F9B8, IngameRemoteCameraCutscene__UpdateAutoCameraView);

// IngameRemoteCameraCutscene::OnDraw(this): the cutscene drawn when there is one.
void IngameRemoteCameraCutscene__OnDraw(uiIngameRemoteCameraCutscene_s* self) {
  cutscene::cutsceneStackNode_s* inst = self->inst;
  if (inst == nullptr) {
    return;
  }
  cutscene::cutsceneInstDraw(inst, 0);
}
DETIP_NATIVE(sub_8262FA38, IngameRemoteCameraCutscene__OnDraw);

// IngameRemoteCameraCutscene::GameMessageHandler(this, msg) (name proposed): a removed avatar that is one of the
// cutscene's actors closes the scene; then the remote camera's handling.
void IngameRemoteCameraCutscene__GameMessageHandler(uiIngameRemoteCameraCutscene_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgAvatarRemoved) {
    cutscene::cutsceneStackNode_s* inst = self->inst;
    if (inst != nullptr) {
      const uint32_t actors = static_cast<uint32_t>(cutscene::cutsceneInstGetActorCount(inst));
      const avatar::avatarInst_s* removed = reinterpret_cast<const uiAvatarRemovedMsg_s*>(msg)->avatar;
      for (uint32_t i = 0; i < actors; ++i) {
        const int32_t index = static_cast<int8_t>(static_cast<uint8_t>(i));
        if (removed == cutscene::cutsceneInstGetActor(inst, index)) {
          XuiClass_Scene__Close(&self->base.scene.scene);
          break;
        }
      }
    }
  }
  IngameRemoteCamera__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_8262FA50, IngameRemoteCameraCutscene__GameMessageHandler);

}  // namespace detip::native::ui
