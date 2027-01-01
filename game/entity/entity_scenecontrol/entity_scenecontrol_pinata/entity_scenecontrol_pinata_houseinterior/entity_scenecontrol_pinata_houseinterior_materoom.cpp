// entity_scenecontrol_pinata_houseinterior_materoom, native: the pinata house interior mate room scene controller: the
// room the mating cutscene of two animals plays in, its actors dressed as the real animals, the romantic music and the
// romance dance tune while it plays.

#include <array>
#include <cstdint>
#include <cstring>
#include <utility>

#include "core/native.h"
#include "game/app/app.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cam/cam.h"
#include "game/cutscene/cutscene_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list_rest.h"
#include "game/entity/entity_body/entity_body_pinata_fields.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_houseinterior/entity_scenecontrol_pinata_houseinterior_materoom.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_houseinterior/entity_scenecontrol_pinata_houseinterior_lighting.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/ml/ml_serialise.h"
#include "game/modding/models/model_dance.h"
#include "game/modding/variants/variant_standins.h"
#include "game/modding/variants/variant_traits.h"
#include "game/scene/scene_control.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_label.h"
#include "game/tags/tags_save.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera.h"
#include "game/ui/ui_xui/ui_xui_pending.h"

namespace detip::native::entity::scenecontrol {

namespace {

// Whether the kiosk demo has been played and its screen saver waits.
bool DemoPlayedAndWaiting() {
  if (app::appMainGetDemoMode() == 0) {
    return false;
  }
  const app::demoLaunchData_s* const demo = app::appMainGetDemoLaunchData();
  return demo != nullptr && demo->state == app::kDemoStatePlayed && scene::sceneMainGetScreenSaver()->state == scene::kSceneScreenSaverWaiting;
}

using Inst = entitySceneControlPinataHouseInteriorMateRoomInst_s;
using Mate = entitySceneControlPinataHouseInteriorMateRoomInstMate_s;

constexpr int32_t kTagDragon = 32;

// The texture variants' aid formats, by supportPinataAnimalGetTextureVariantIndex (the table at 0x820D5F58, 8 bytes an
// entry, the name at +4).
constexpr const char* kTextureVariantNames[] = {
    "aid_texture_pinata_actor_animal_%s_default",  // 0x8213D690
    "aid_texture_pinata_actor_animal_%s_sand",     // 0x8213D668
    "aid_texture_pinata_actor_animal_%s_ice",      // 0x8213D640
};

// The 8 zero bytes a model without one compares as its aid (0x8210A230).
constexpr uint8_t kNullAssetId[obj::kAidSize] = {};

// The stats of a unit, null for no unit, and one use of the unit given back. Retail quirk: the original lowers the
// count with no test for a unit that did not open (guest address 8); natively nothing is written then.
stats::statsCommon_s* StatsData(stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? unit->common.get() : nullptr;
}

void StatsRelease(stats::statsManagerUnit_s* unit) {
  if (unit != nullptr) {
    --unit->refCount;
  }
}

// The scene's cutscene of a field of the instance freed.
void FreeCutscene(Inst* inst, Ptr<cutscene::cutsceneStackNode_s>* field) {
  cutscene::cutsceneInstFree(*field, app::appSceneGetCutscenes(inst->base.scene));
  *field = nullptr;
}

// The asset id of a model, or the null aid for none.
const uint8_t* ModelAid(const avatar::avatarInst_s* actor) {
  const model::modelInst_s* const model = actor->_model.draw;
  return model != nullptr ? model::glModelGetAid(model) : kNullAssetId;
}

bool SameAid(const uint8_t* a, const uint8_t* b) {
  return std::memcmp(a, b, obj::kAidSize) == 0;
}

void meSetupMatingCutscene(Inst* inst, const stats::statsActorAnimal_MateData_s* mate, uint32_t unused, app::appScene_s* avatar, float scale);
void meCopyRealOccupant(Inst* inst, avatar::avatarInst_s* source, avatar::avatarInst_s* target);
void meSetOccupantTextureVariant(Inst* inst, avatar::avatarInst_s* variant, int32_t tag);

// meGetSize(sizeInfo): an instance is 648 bytes on the guest, its parameters 208.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, scene::sceneControlObjParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823DCC58, meGetSize);

// meGetAnimalModelAid(tag, out): the default model aid of the animal of tag ("aid_model_pinata_actor_animal_%s_default"
// with the stats' name), then one use of the stats given back.
void meGetAnimalModelAid(int32_t tag, uint8_t* out) {
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  stats::statsCommonGetAidFromStats(StatsData(unit), out, "aid_model_pinata_actor_animal_%s_default");
  StatsRelease(unit);
}
DETIP_NATIVE(sub_823DE498, meGetAnimalModelAid);

// The remote mate camera's scene told the mating finished: the first scene of the xui handle manager's list, as the
// remote mate camera class (the original looks the class and the scene base class up once into two statics,
// 0x83D215F8 and the word before it, which uiXuiObjectFromHandleOfClass stands for).
void NotifyRemoteCameraMateFinished() {
  const uint32_t handle = ui::uiHandleManagerGetFirstListedHandle();
  if (handle == 0xFFFFFFFFu) {
    return;
  }
  const ui::uiXuiHandle object = ui::uiXuiHandleManagerGetObj(ui::uiSystemInstGetXuiSystem()->handleManager, handle);
  ui::IngameRemoteCameraMate__NotifyMateFinished(reinterpret_cast<ui::uiIngameRemoteCameraMate_s*>(ui::uiXuiObjectFromHandleOfClass(object, u"IngameRemoteCameraMate", u"XuiScene")));
}

// entitySceneControlPinataHouseInteriorMateRoom_meInstConstruct(inst, params, loading): the mate room set up from the
// mating asked for: the two tags, animals and mate controller copied in, the virtual camera connected and the mating
// cutscene started on the room's scene, the animals' wave bank kept loaded. Without both animals and no remote mate
// the remote camera's scene is told the mating finished, and 0 comes back. Nothing when loading.
int32_t meInstConstruct(Inst* inst, const scene::sceneControlObjParams_s* params, int32_t loading) {
  if (loading != 0) {
    return 1;
  }
  app::appScene_s* const avatar = params->__objParameters.scene;
  inst->animal0 = support::supportPinataHouseMatingGetTag(0);
  inst->streamWorkspace = app::appSceneGetStreams(avatar);
  inst->animal1 = support::supportPinataHouseMatingGetTag(1);
  const obj::gameIdComplete_s* const uid = support::supportPinataHouseMatingGetControllerUid();
  inst->mateControllerUid = *uid;
  avatar::avatarInst_s* const animal0 = support::supportPinataHouseMatingGetAnimal(0);
  inst->realAnimals[0] = animal0;
  inst->realAnimals[1] = support::supportPinataHouseMatingGetAnimal(1);
  if ((animal0 == nullptr || support::supportPinataHouseMatingGetAnimal(1) == nullptr) && support::supportPinataHouseMatingIsViewing() == 0) {
    NotifyRemoteCameraMateFinished();
    return 0;
  }
  inst->cutscenePlaying = 0;
  cam::camVirtInit(&inst->virtualCamera, "TestMate", 8);
  cam::camManConnect(0, &inst->virtualCamera);
  inst->cameraConnected = 1;
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(inst->animal0);
  stats::statsCommon_s* const data = StatsData(unit);
  const stats::statsActorAnimal_MateData_s* const mate = stats::statsActorAnimalGetMateData(stats::StatsAs<stats::statsActorAnimal_s>(data), inst->animal1);
  inst->mode = 0;
  inst->mate.stagePos = ml::mlVec{0.0f, 0.0f, 0.0f};
  inst->mate.stageRot = ml::mlRot_s{};
  inst->mate.matingCutscene = nullptr;
  inst->roomCutsceneProps = nullptr;
  inst->mate.romanceTuneStarted = 0;
  app::appScene_s* const active = app::appSceneGetActiveScene();
  const char* const activeName = active != nullptr ? app::appSceneGetName(active) : nullptr;
  const char* const tail = asset::assetIdGetTailString(activeName);
  char wavebankName[128];
  uint8_t wavebank[obj::kAidSize];
  asset::assetIdPrintf(wavebankName, "aid_xwavebank_pinata_%s", tail);
  asset::statsCommonGetStatsAidFromTag(wavebankName, wavebank);
  // The original passes the aid's 64 bits in r3; the wave bank manager reads the low word, the bank's id.
  audio::audioWavebankSetRequired(static_cast<uint32_t>(asset::LoadAid(wavebank)), 1, 0);
  // Retail quirk: with no stats the scale is read at guest address 652; natively it is 0.
  meSetupMatingCutscene(inst, mate, 0, avatar, data != nullptr ? stats::statsActorAnimalGetMateScale(data) : 0.0f);
  if (inst->mate.matingCutscene->cutscene->numCameras == 0) {
    // A mating cutscene without cameras of its own films from the room's: as the original, the props cutscene, cleared
    // above, is the one handed over.
    cutscene::cutsceneInstAdjustVirtualCam(inst->roomCutsceneProps, &inst->virtualCamera);
  }
  StatsRelease(unit);
  inst->labelOverrides[0] = nullptr;
  inst->labelOverrides[1] = nullptr;
  return 1;
}
DETIP_NATIVE(sub_823DCD08, meInstConstruct);

// entitySceneControlPinataHouseInteriorMateRoom_meInstDestruct(inst): the virtual camera disconnected, unused assets
// purged and the listener's distance scale put back; the label overrides and occupant overrides freed and the
// occupants' texture variant data closed.
void meInstDestruct(Inst* inst) {
  if (inst->cameraConnected != 0) {
    cam::camManDisconnect(&inst->virtualCamera);
    inst->cameraConnected = 0;
  }
  asset::assetManPurge();
  audio::audioWorkspaceSetDistanceScalar(0, audio::audioMainGetDistanceScalar());
  for (uint32_t i = 0; i < 2; ++i) {
    entityScenePinataTextureVariant_s* const occupant = &inst->occupantVariants[i];
    support::supportPinataLabelReleaseTextureOverride(&inst->labelOverrides[i]);
    support::supportPinataLabelReleaseTextureOverride(&occupant->textureOverride);
    void* const data = occupant->data;
    if (data != nullptr) {
      asset::assetManCloseData(data);
      occupant->data = nullptr;
    }
  }
}
DETIP_NATIVE(sub_823DCFB8, meInstDestruct);

// entitySceneControlPinataHouseInteriorMateRoom_meInstMessage(inst, msg): 163 (the scene started) finds the cutscene's
// two actors wearing the animals' default models, dresses them as the real animals (or gives them their texture
// variant), retextures the house and clears the darkness tint; 167 (the scene ending) takes the retexture off, stops
// the romance music, sends game event 9 and frees the cutscenes; 181 and 182 disconnect and connect the virtual
// camera; 330 is answered (1) and not passed on. Then the scene controller's handling.
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  constexpr uint32_t kGameEventMatingDone = 9;
  switch (msg->id) {
    case 163: {
      uint8_t aid0[obj::kAidSize];
      uint8_t aid1[obj::kAidSize];
      const int32_t count = cutscene::cutsceneInstGetActorCount(inst->mate.matingCutscene);
      meGetAnimalModelAid(inst->animal0, aid0);
      meGetAnimalModelAid(inst->animal1, aid1);
      avatar::avatarInst_s* first = nullptr;
      avatar::avatarInst_s* second = nullptr;
      for (int32_t i = 0; i < count; ++i) {
        avatar::avatarInst_s* const actor = cutscene::cutsceneInstGetActor(inst->mate.matingCutscene, static_cast<int8_t>(i));
        if (actor == nullptr) {
          continue;
        }
        const uint8_t* const modelAid = ModelAid(actor);
        if (first == nullptr && SameAid(modelAid, aid0)) {
          first = actor;
          if (second != nullptr) {
            break;
          }
          continue;
        }
        if (second == nullptr && SameAid(modelAid, aid1)) {
          second = actor;
          if (first != nullptr) {
            break;
          }
        }
      }
      std::array dancers = {first, second};
      modding::models::DanceBegins(inst->mate.matingCutscene, {aid0, aid1}, dancers);  // native only: those of a mod's own model
      const std::pair<avatar::avatarInst_s*, avatar::avatarInst_s*> pairs[] = {{inst->realAnimals[0], dancers[0]}, {inst->realAnimals[1], dancers[1]}};
      for (const auto& [animal, actor] : pairs) {
        if (actor == nullptr) {
          continue;
        }
        if (animal != nullptr) {
          meCopyRealOccupant(inst, animal, actor);
        } else {
          meSetOccupantTextureVariant(inst, actor, inst->animal0);
        }
      }
      support::supportPinataHouseRetextureApply(inst->base.scene);
      inst->cutscenePlaying = 1;
      post::postSetDarknessTint(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0);
      break;
    }
    case 167: {
      support::supportPinataHouseRetextureRemove();  // the original also leaves the scene in r3
      if (inst->cutscenePlaying != 0) {
        inst->cutscenePlaying = 0;
        audio::audioMusicPlayer_s* const player = audio::audioGetMusicPlayer();
        if (player != nullptr) {
          audio::audioCueStop(audio::audioMusicPlayerGetCue(player), 0);
          audio::audioMusicPlayerSetCue(player, 0);
        }
        // Only the event's type is set; the rest is a local the original never sets, natively zero.
        support::supportPinataGameEvent_s event{};
        event.type = kGameEventMatingDone;
        support::supportPinataMsg_Send_GameEvent(&event);
      }
      if (inst->mate.matingCutscene.get() != nullptr) {
        modding::models::DanceEnds(inst->mate.matingCutscene);  // native only
        FreeCutscene(inst, &inst->mate.matingCutscene);
        int32_t* const rooms = cutscene::cutsceneMainGetRoomCount();
        const int32_t running = *rooms - 1;
        *rooms = running;
        if (running == 0) {
          scene::sceneCutsceneBlendOut();
        }
      }
      if (inst->roomCutsceneProps.get() != nullptr) {
        FreeCutscene(inst, &inst->roomCutsceneProps);
      }
      break;
    }
    case 181:
      if (inst->cameraConnected != 0) {
        cam::camManDisconnect(&inst->virtualCamera);
        inst->cameraConnected = 0;
      }
      break;
    case 182:
      if (inst->cameraConnected == 0) {
        cam::camManConnect(0, &inst->virtualCamera);
        inst->cameraConnected = 1;
      }
      break;
    case 330:
      AsMsg<entitySceneControlPinataHouseInteriorMsgAnswer_s>(msg)->answer = 1;
      return;
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823DD120, meInstMessage);

// entitySceneControlPinataHouseInteriorMateRoom_meInstTick(inst): the clock steps on; until the mating ended the
// romantic music cue starts once and the romance dance tune follows the base tune's timer, the mating cutscene runs
// and, finished, ends the mating for the room's scene (when its app unit is in use) and starts the post cutscene
// delay. The room's props cutscene loops.
void meInstTick(Inst* inst) {
  const float step = SceneStepWhileRunning(inst->base.scene);
  SceneControlTick(&inst->base, SceneStepWhileRunning(inst->base.scene));
  if (inst->mode == 0) {
    uint32_t* const cue = &inst->mate.romanticMusicCue;
    if (inst->mate.romanceTuneStarted == 0 && *cue != 0) {
      entitySceneControlPinataAmbientTuneStartRomanceDanceTune(cue);  // f1 (1) is left over
      inst->mate.romanceTuneStarted = 1;
    }
    if (inst->mate.romanceTuneStarted != 0) {
      audio::audioMusicPlayer_s* const player = audio::audioGetMusicPlayer();
      if (player != nullptr) {
        if (audio::audioCueGetPlayingStatus(audio::audioMusicPlayerGetCue(player)) != 0) {
          *audio::audioMusicPlayerGetDanceTimer(player) = 0.0f;
        } else if (scene::sceneTimerCountDown(app::appSceneGetTime(audio::audioMusicPlayerGetScene(player)), audio::audioMusicPlayerGetDanceTimer(player)) != 0) {
          audio::audioMusicPlayer_s* const current = audio::audioGetMusicPlayer();
          if (current != nullptr) {
            audio::audioCueStop(audio::audioMusicPlayerGetCue(current), 0);
            audio::audioMusicPlayerSetCue(current, 0);
          }
          entitySceneControlPinataAmbientTuneStartRomanceDanceTune(audio::audioMusicPlayerGetDanceCue(player));  // f1 (1) is left over
        }
      }
    }
    if (cutscene::cutsceneInstTick(inst->mate.matingCutscene, &inst->virtualCamera, step) != 0) {
      app::appScene_s* const scene = inst->base.scene;
      inst->cutscenePlaying = 0;
      for (uint32_t unit = 0; unit < 5; ++unit) {
        if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
          if (app::appSceneWorkspaceGetUnitInUse(unit) != 0) {
            support::supportPinataHouseEndMating(scene);
            inst->mode = 1;
          }
          break;
        }
      }
      inst->mate.postCutsceneDelay = 0.5f;
    }
    modding::models::DanceGoesOn(inst->mate.matingCutscene, step);  // native only
  }
  cutscene::cutsceneStackNode_s* const props = inst->roomCutsceneProps;
  if (props != nullptr && cutscene::cutsceneInstTick(props, nullptr, step) != 0) {
    cutscene::cutsceneInstSetCycle(inst->roomCutsceneProps, 0.0f, 0.0f, 0);
  }
}
DETIP_NATIVE(sub_823DD698, meInstTick);

// entitySceneControlPinataHouseInteriorMateRoom_meSetupMatingCutscene(inst, mate, -, avatar, scale): the mating
// cutscene of the two tags created on the room scene's cutscenes at `scale` on the room's camera, its actors' models
// fully faded in, placed at the stage; the scene's cutscene blend switched on for the first cutscene of a two player
// split screen garden. The mate's romantic music cue is kept when it exists, the listener's distance scaled by the
// mate's and the post cutscene delay set to 0.5.
void meSetupMatingCutscene(Inst* inst, const stats::statsActorAnimal_MateData_s* mate, [[maybe_unused]] uint32_t unused, app::appScene_s* avatar, float scale) {
  constexpr int32_t kBlendStateOn = 2;
  uint8_t aid[obj::kAidSize];
  const int32_t tag = inst->animal1;
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(inst->animal0);
  stats::statsActorAnimalGetMateAid(stats::StatsAs<stats::statsActorAnimal_s>(StatsData(unit)), aid, tag);
  if (unit != nullptr) {
    --unit->refCount;
  }
  cutscene::cutsceneStackNode_s* const cutscene = cutscene::cutsceneInstCreate(app::appSceneGetCutscenes(avatar), aid, 1, scale, &inst->virtualCamera, nullptr, 1);
  inst->mate.matingCutscene = cutscene;
  for (int32_t i = 0; i < cutscene::cutsceneInstGetActorCount(inst->mate.matingCutscene); ++i) {
    avatar::avatarInst_s* const actor = cutscene::cutsceneInstGetActor(inst->mate.matingCutscene, static_cast<int8_t>(i));
    if (actor == nullptr) {
      continue;
    }
    model::modelInst_s* const model = actor->_model.draw;
    if (model != nullptr) {
      *model::glModelGetFadeAmount(model) = 1.0f;
      *model::glModelGetFadeOn(model) = 1;
    }
  }
  int32_t* const rooms = cutscene::cutsceneMainGetRoomCount();
  const int32_t running = *rooms;
  // The first room cutscene to open while a camera cutscene plays, with the screen saver's blend waiting, blends.
  if (running == 0 && DemoPlayedAndWaiting()) {
    scene::sceneCutsceneSetBlendState(kBlendStateOn);
  }
  *rooms = running + 1;
  cutscene::cutsceneInstSetWp(inst->mate.matingCutscene, &inst->mate.stagePos);
  cutscene::cutsceneInstSetPYR(inst->mate.matingCutscene, &inst->mate.stageRot);
  const uint32_t cue = mate != nullptr ? stats::statsActorAnimalMateDataGetRomanceCue(mate) : 0;
  if (cue != 0 && static_cast<uint8_t>(audio::audioCueExists(cue)) != 0) {
    inst->mate.romanticMusicCue = cue;
  } else {
    inst->mate.romanticMusicCue = 0;
  }
  // Retail quirk: with no mate data the scale is read at guest address 28; natively it is 0.
  audio::audioWorkspaceSetDistanceScalar(0, audio::audioMainGetDistanceScalar() * (mate != nullptr ? stats::statsActorAnimalMateDataGetDistanceScale(mate) : 0.0f));
  inst->mate.postCutsceneDelay = 0.5f;
}
DETIP_NATIVE(sub_823DE500, meSetupMatingCutscene);

// entitySceneControlPinataHouseInteriorMateRoom_meCopyRealOccupant(inst, source, target): a cutscene actor dressed as
// the real animal `source` (one of tag class 0 only): its colours and label texture (kept in the first free label
// override slot), a dragon's switches or the animal's own switch, and its texture variant in the first free occupant
// slot.
void meCopyRealOccupant(Inst* inst, avatar::avatarInst_s* source, avatar::avatarInst_s* target) {
  if (source->_pinata.tagClass != 0) {
    return;
  }
  avatar::avatarModelCopyColourDisplacements(source, target);
  modding::variants::StandInFor(target, source);  // native only: a mod's look and size
  modding::variants::VariantSizeLike(target, source);
  db::dbTexture_s* const label = support::supportPinataLabelGetCurrentTexture(source);
  gl::glModelTexOverride_s* const override = support::supportPinataLabelCreateTextureOverride(target, label);
  if (override != nullptr) {
    for (Ptr<void>& slot : inst->labelOverrides) {
      if (slot.get() == nullptr) {
        slot = override;
        break;
      }
    }
  }
  if (source->_pinata.tag == kTagDragon) {
    support::supportPinataAnimalDragonCopySwitches(target, source);
  } else if (source->_pinata.tagClass == 0) {
    const entity::entityBodyPinataAnimalInst_s* const body = EntityBodyOf(BodyOf(source));
    if (entity::entityBodyPinataAnimalGetIsWildcard(body) != 0) {
      avatar::avatarModelSetSwitchState(target, entity::entityBodyPinataAnimalGetSwitch(body) & 0xFFu, 1);
    }
  }
  if (support::supportPinataAnimalGetTextureVariant(source) == 0) {
    return;
  }
  for (entityScenePinataTextureVariant_s& variant : inst->occupantVariants) {
    if (variant.textureOverride.get() == nullptr) {
      const uint32_t index = support::supportPinataAnimalGetTextureVariantIndex(source);
      const stats::statsCommon_s* const stats = ActorStats(source);
      // Retail quirk: with no stats the name is read at guest address 36; natively it is empty.
      // The occupant's variant record has the layout of the animal body's dragon texture (136 bytes).
      support::meLoadTextureVariant(target, kTextureVariantNames[index], stats != nullptr ? stats->assetModel : "", reinterpret_cast<entity::entityBodyPinataAnimalDragonTexture_s*>(&variant));
      return;
    }
  }
}
DETIP_NATIVE(sub_823DE6E0, meCopyRealOccupant);

// meSetOccupantTextureVariant(inst, variant, tag): the first of the two occupant slots without a texture override
// gets the texture variant of the tag for the avatar; the stats loaded for it are let go again.
void meSetOccupantTextureVariant(Inst* inst, avatar::avatarInst_s* variant, int32_t tag) {
  uint32_t slot = 0;
  while (inst->occupantVariants[slot].textureOverride.get() != nullptr) {
    if (static_cast<int32_t>(++slot) >= 2) {
      return;
    }
  }
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  stats::statsCommon_s* const data = StatsData(unit);
  StatsRelease(unit);
  // Retail quirk: with no stats the variant is read at guest address 2640; natively there is none.
  support::supportPinataAnimalSetTextureVariantForTag(data != nullptr ? stats::statsActorAnimalGetTextureVariants(data) : 0u, variant, tag, reinterpret_cast<entity::entityBodyPinataAnimalDragonTexture_s*>(&inst->occupantVariants[slot]));
}
DETIP_NATIVE(sub_823DE838, meSetOccupantTextureVariant);

}  // namespace

// entitySceneControlPinataHouseInteriorMateRoomClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own (with its pre tiling draw pass slot).
obj::objFunc_s* entitySceneControlPinataHouseInteriorMateRoomClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
    funcs.unknown_B4 = entitySceneControlPinataHouseInteriorMateRoom_meInstPreTilingDraw;
  });
}
DETIP_NATIVE(sub_823DCC70, entitySceneControlPinataHouseInteriorMateRoomClassFuncGet);

// entitySceneControlPinataHouseInteriorMateRoomInstMate_Serialise(stream, mate): the mate (40 bytes on the guest):
// matingCutscene, stagePos, stageRot, romanticMusicCue, romanceTuneStarted, postCutsceneDelay.
int32_t entitySceneControlPinataHouseInteriorMateRoomInstMate_Serialise(serialise::serialiseStream_s* stream, Mate* mate) {
  using namespace serialise;
  constexpr uint32_t kNodeAudioCueId = 9013;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Mate));
  RWPointer(stream, &mate->matingCutscene, "matingCutscene");
  SerialiseMember(stream, &mate->stagePos, "stagePos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  SerialiseMember(stream, &mate->stageRot, "stageRot", ml::kTypeIdRot, 1, ml::mlRot_Serialise);
  SerialiseMember(stream, &mate->romanticMusicCue, "romanticMusicCue", kNodeAudioCueId, 1, audio::audioCueId_Serialise);
  RWBool(stream, &mate->romanceTuneStarted, "romanceTuneStarted");
  RWFloat(stream, &mate->postCutsceneDelay, "postCutsceneDelay");
  return 1;
}
DETIP_NATIVE(sub_823DE8D0, entitySceneControlPinataHouseInteriorMateRoomInstMate_Serialise);

// entitySceneControlPinataHouseInteriorMateRoomInst_Serialise(stream, inst): the inst (648 bytes on the guest):
// streamWorkspace, mode, animal0, animal1, virtualCamera, cameraConnected, roomCutsceneProps, mate, mateControllerUid,
// cutscenePlaying.
int32_t entitySceneControlPinataHouseInteriorMateRoomInst_Serialise(serialise::serialiseStream_s* stream, Inst* inst) {
  using namespace serialise;
  constexpr uint32_t kNodeCamera = 9027;
  constexpr uint32_t kNodeMate = 4294941783u;  // -25513
  constexpr uint32_t kNodeGameIdComplete = 6001;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  RWPointer(stream, &inst->streamWorkspace, "streamWorkspace");
  RWIntLeaveSuccess(stream, &inst->mode, "mode");
  RWTagLeaveSuccess(stream, &inst->animal0, "animal0");
  RWTagLeaveSuccess(stream, &inst->animal1, "animal1");
  SerialiseMember(stream, &inst->virtualCamera, "virtualCamera", kNodeCamera, 1, cam::camVirt_Serialise);
  RWBool(stream, &inst->cameraConnected, "cameraConnected");
  RWPointer(stream, &inst->roomCutsceneProps, "roomCutsceneProps");
  SerialiseMember(stream, &inst->mate, "mate", kNodeMate, 1, entitySceneControlPinataHouseInteriorMateRoomInstMate_Serialise);
  SerialiseMember(stream, &inst->mateControllerUid, "mateControllerUid", kNodeGameIdComplete, 1, game::gameIdComplete_Serialise);
  RWBool(stream, &inst->cutscenePlaying, "cutscenePlaying");
  return 1;
}
DETIP_NATIVE(sub_823DEB18, entitySceneControlPinataHouseInteriorMateRoomInst_Serialise);

// The mate room's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataHouseInteriorMateRoomInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataHouseInteriorMateRoom, entitySceneControlPinataHouseInteriorMateRoomClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataHouseInteriorMateRoom), serialise::SerialiseFuncOf<Inst, entitySceneControlPinataHouseInteriorMateRoomInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
