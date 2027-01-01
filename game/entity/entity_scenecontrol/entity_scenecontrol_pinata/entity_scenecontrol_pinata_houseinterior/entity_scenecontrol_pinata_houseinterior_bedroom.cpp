// entity_scenecontrol_pinata_houseinterior_bedroom, native: the pinata house interior bedroom scene controller.
//
// The bedroom is the inside of a pinata house. Its tag (from the scene's script name) picks the room: 381 is the
// helpers' home interior, 131 the butterfly house, any other an animal's house. On entry the room's occupants are the
// bedroom markers' avatars, each made a copy of a real resident of the house (its model, colours, texture and anim
// time); the house's lullaby tune plays while the room is open.

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "game/anim/anim_types.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cam/cam.h"
#include "game/entity/entity_body/entity_body_pinata_fields.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_houseinterior/entity_scenecontrol_pinata_houseinterior_bedroom.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_houseinterior/entity_scenecontrol_pinata_houseinterior_lighting.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/marker/marker.h"
#include "game/marker/marker_types.h"
#include "game/modding/variants/variant_standins.h"
#include "game/modding/variants/variant_traits.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_sfx_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_label.h"
#include "game/tags/tags_save.h"
#include "lib/anim/anim.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataHouseInteriorBedroomInst_s;

constexpr int32_t kTagButterfly = 131;   // the butterfly house
constexpr int32_t kTagHelperHome = 381;  // the helpers' home interior

constexpr float kDistanceScale = 1.875f;  // 0x82161D50
constexpr float kAnimRange = 0.999f;     // 0x821618F8

constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgSceneEnd = 167;
constexpr uint32_t kMsgSceneInsert = 187;

// Where the stream's animation name starts past the name avatarAnimGetAnimationNameForStream gives (a guarded static
// the original sets to 47 on first use).
constexpr uint32_t kAnimNameOffset = 47;

// The texture variants' aid formats, by supportPinataAnimalGetTextureVariantIndex (the table at 0x820D5F58, 8 bytes an
// entry, the name at +4).
constexpr const char* kTextureVariantNames[] = {
    "aid_texture_pinata_actor_animal_%s_default",  // 0x8213D690
    "aid_texture_pinata_actor_animal_%s_sand",     // 0x8213D668
    "aid_texture_pinata_actor_animal_%s_ice",      // 0x8213D640
};

// The 8 zero bytes an avatar without a model is given as its model's aid (0x8210A230).
constexpr uint8_t kNullAssetId[obj::kAidSize] = {};

// The can do set counts of the ui's current set, when it is set 0 or 1.
bool HasCanDoSet() {
  const int32_t set = ui::uiGameCanDoGetCurrentSet();
  return set == 0 || set == 1;
}

int32_t* CanDoSetCount(uint32_t offset) {
  return ui::uiGameCanDoGetCount(ui::uiGameCanDoGetCurrentSet(), offset);
}

// The avatar whose marker id is `id` among those the scene made and has not inserted yet (the room's markers made
// them just before the scene insert message), null when none has it.
avatar::avatarInst_s* FindAvatarOfMarker(const app::appScene_s* scene, uint16_t id) {
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstWaitingAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const avatar = avatar::avatarInstFromListNode(node);
    if (avatar->_marker.uniqueId == id) {
      return avatar;
    }
  }
  return nullptr;
}

void meSetupBedroomProps(Inst* inst, const uint8_t* aid, app::appScene_s* room);
int32_t meGetTagFromScriptAndFixUpScene();
void meInstallOccupants(Inst* inst, app::appScene_s* scene);
void meSetupAnimalOccupants(Inst* inst, avatar::avatarInst_s** occupants, int32_t count);
void meCopyRealOccupant(Inst* inst, avatar::avatarInst_s* source, avatar::avatarInst_s* target);

// meGetSize(sizeInfo): an instance is 1136 bytes on the guest, its parameters 208.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, scene::sceneControlObjParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823DAFB8, meGetSize);

// entitySceneControlPinataHouseInteriorBedroom_meInstConstruct(inst, params, isSerialising): the room's tag from the
// script, its camera connected, its props cutscene set up (the helpers' home interior's own, else the one in the
// owner's stats, whose default model aid is kept), the audio distance scaled up by 1.875, no texture overrides.
int32_t meInstConstruct(Inst* inst, const scene::sceneControlObjParams_s* params, int32_t isSerialising) {
  if (isSerialising != 0) {
    return 1;
  }
  app::appScene_s* const room = params->__objParameters.scene;
  const int32_t tag = meGetTagFromScriptAndFixUpScene();
  inst->currentAnimal = tag;
  cam::camVirtInit(&inst->virtualCamera, "TestMate", 8);
  cam::camManConnect(0, &inst->virtualCamera);
  uint8_t aid[obj::kAidSize] = {};
  if (tag == kTagHelperHome) {
    inst->roomCutsceneProps = nullptr;
    char name[128] = {};
    std::memcpy(name, "aid_cutscene_pinata_actor_helper_helperhomeinterior", 52);
    asset::statsCommonGetStatsAidFromTag(name, aid);
    meSetupBedroomProps(inst, aid, room);
  } else {
    stats::statsManagerUnit_s* const unit = stats::meLoadStats(inst->currentAnimal);
    stats::statsCommon_s* const stats = unit != nullptr ? unit->common.get() : nullptr;
    inst->roomCutsceneProps = nullptr;
    // Retail quirk: with no stats the aid is read at guest address 2272; natively there is none.
    if (stats != nullptr) {
      CopyAssetId(aid, stats::statsActorAnimalGetRoomPropsAid(stats));
    }
    meSetupBedroomProps(inst, aid, room);
    stats::statsCommonGetAid(stats, inst->modelAid, "aid_model_pinata_actor_animal_%s_default");
    // Retail quirk: the unit's use is given back with no test for a unit that did not open.
    if (unit != nullptr) {
      --unit->refCount;
    }
  }
  audio::audioWorkspaceSetDistanceScalar(0, audio::audioMainGetDistanceScalar() * kDistanceScale);
  for (Ptr<void>& override : inst->textureOverrides) {
    override = nullptr;
  }
  return 1;
}
DETIP_NATIVE(sub_823DB070, meInstConstruct);

// entitySceneControlPinataHouseInteriorBedroom_meInstDestruct(inst): the camera disconnected, the assets purged, the
// audio distance back to normal, and every occupant's texture override and texture variant let go.
void meInstDestruct(Inst* inst) {
  cam::camManDisconnect(&inst->virtualCamera);
  asset::assetManPurge();
  audio::audioWorkspaceSetDistanceScalar(0, audio::audioMainGetDistanceScalar());
  for (uint32_t i = 0; i < kBedroomOccupants; ++i) {
    entityScenePinataTextureVariant_s* const variant = &inst->textureVariants[i];
    support::supportPinataLabelReleaseTextureOverride(&inst->textureOverrides[i]);
    support::supportPinataLabelReleaseTextureOverride(&variant->textureOverride);
    void* const data = variant->data;
    if (data != nullptr) {
      asset::assetManCloseData(data);
      variant->data = nullptr;
    }
  }
}
DETIP_NATIVE(sub_823DB220, meInstDestruct);

// The scene begins: the room's pad pushed for the signed in user, the house retextured, the can do set counted in, and
// the house's lullaby pushed on the scene's stream stack when the house avatar is in the scene and not being removed.
void meBeginBedroom(Inst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  pad::padInfoInit(&inst->pad, 3, 0);
  pad::padInfoSetUser(inst->pad, live::liveUiSystemGetUser());
  pad::padManagerPush(inst->pad, "HouseInteriorGym");
  support::supportPinataHouseRetextureApply(scene);
  if (HasCanDoSet()) {
    *CanDoSetCount(120) = *CanDoSetCount(120) + 1;
    *CanDoSetCount(244) = *CanDoSetCount(244) + 1;
  }
  inst->houseAvatar = support::supportPinataHouseMatingGetHouse();
  avatar::avatarInst_s* const house = support::supportPinataHouseMatingGetHouse();
  if (house == nullptr || house->scene.get() == nullptr || house->deleteListNode.prevPtr.get() != nullptr) {
    return;
  }
  stats::statsManagerUnit_s* const unit = entity::entityAvatarPinataHomeGetStatsUnit(house);
  stats::statsCommon_s* const stats = unit != nullptr ? unit->common.get() : nullptr;
  // Retail quirk: with no stats the tune is read at guest address 896; natively there is none.
  uint32_t* const tune = stats != nullptr ? stats::statsAvatarHomeGetLullabyCue(stats) : nullptr;
  inst->lullabyCue = tune;
  inst->lullabyStreamRef = scene::sceneStreamStackPushTune(app::appSceneGetStreams(scene), tune, 1.0f, 0);
}

// The scene ends: the retexture removed, the lullaby popped, the pad popped and released, the props cutscene freed
// (the last bedroom closing blends cutscenes out), the house avatar forgotten when this scene's app unit is in use,
// and the can do set counted out.
void meEndBedroom(Inst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  support::supportPinataHouseRetextureRemove();  // the original also leaves the scene in r3
  scene::sceneStreamWorkspace_s* const streams = app::appSceneGetStreams(scene);
  if (inst->houseAvatar.get() != nullptr && scene::sceneStreamGetTuneCount(streams) != 0) {
    scene::mePopRefAtHeadOfStack(streams, scene::sceneStreamGetTuneStack(streams));
  }
  pad::padManagerPop(inst->pad);
  pad::padInfoRelease(inst->pad);
  cutscene::cutsceneStackNode_s* const cutscene = inst->roomCutsceneProps;
  inst->pad = nullptr;
  if (cutscene != nullptr) {
    cutscene::cutsceneInstFree(cutscene, app::appSceneGetCutscenes(inst->base.scene));
    inst->roomCutsceneProps = nullptr;
    int32_t* const rooms = cutscene::cutsceneMainGetRoomCount();
    const int32_t open = *rooms - 1;
    *rooms = open;
    if (open == 0) {
      scene::sceneCutsceneBlendOut();
    }
  }
  for (uint32_t unit = 0; unit < 5; ++unit) {
    if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
      if (app::appSceneWorkspaceGetUnitInUse(unit) != 0 && support::supportPinataHouseMatingGetHouse() != nullptr) {
        support::supportPinataHouseMatingClearHouse();
      }
      break;
    }
  }
  if (HasCanDoSet()) {
    if (*CanDoSetCount(120) > 0) {
      *CanDoSetCount(120) = *CanDoSetCount(120) - 1;
    }
    if (*CanDoSetCount(244) > 0) {
      *CanDoSetCount(244) = *CanDoSetCount(244) - 1;
    }
  }
}

// entitySceneControlPinataHouseInteriorBedroom_meInstMessage(inst, msg): the scene inserted (187) installs the
// occupants, its begin (163) and end (167) set the room up and take it down; every message then goes on to the scene
// controller's handler.
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgSceneInsert:
      meInstallOccupants(inst, AsMsg<scene::sceneMsgScene_s>(msg)->scene);
      break;
    case kMsgSceneBegin:
      meBeginBedroom(inst);
      break;
    case kMsgSceneEnd:
      meEndBedroom(inst);
      break;
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823DB378, meInstMessage);

// entitySceneControlPinataHouseInteriorBedroom_meInstTick(inst): the props cutscene ticks (rewound when it ends), the
// lullaby's stream restarts when it stopped, and the controller's clock steps on.
void meInstTick(Inst* inst) {
  app::appScene_s* const scene = inst->base.scene;
  const float step = SceneStep(scene);
  cutscene::cutsceneStackNode_s* const cutscene = inst->roomCutsceneProps;
  if (cutscene != nullptr && cutscene::cutsceneInstTick(cutscene, &inst->virtualCamera, step) != 0) {
    cutscene::cutsceneInstSetCycle(inst->roomCutsceneProps, 0.0f, 0.0f, 0);
  }
  if (inst->houseAvatar.get() != nullptr) {
    scene::sceneStreamWorkspace_s* const streams = app::appSceneGetStreams(scene);
    const int32_t ref = inst->lullabyStreamRef;
    const int32_t top = scene::sceneStreamGetTopTuneRef(streams);
    if ((ref == -1 || streams->streams[ref].playing == 0) && top != -1) {  // with no tune pushed the original reads a stream off the stack's count
      audio::audioMainRestartAudioRef(&streams->streams[top].cue);
      streams->streams[top].playing = 1;
    }
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823DB620, meInstTick);

// meSetupBedroomProps(inst, aid, room): with a props cutscene asset, the room's props cutscene created on the room's
// cutscenes at full speed on the room's camera; the first bedroom open blends cutscenes in.
void meSetupBedroomProps(Inst* inst, const uint8_t* aid, app::appScene_s* room) {
  uint64_t value;
  std::memcpy(&value, aid, sizeof(value));
  if (value == 0) {
    return;
  }
  inst->roomCutsceneProps = cutscene::cutsceneInstCreate(app::appSceneGetCutscenes(room), aid, 0, 1.0f, &inst->virtualCamera, nullptr, 1);
  int32_t* const rooms = cutscene::cutsceneMainGetRoomCount();
  const int32_t count = *rooms;
  if (count == 0) {
    scene::sceneCutsceneBlendIn();
  }
  *rooms = count + 1;
}
DETIP_NATIVE(sub_823DC170, meSetupBedroomProps);

// entitySceneControlPinataHouseInteriorBedroom_meGetTagFromScriptAndFixUpScene(): the room's pinata tag from the
// active scene's script name: past its 42 character prefix, less a "new" ending, from the "animal" in it as
// "supportPinataTag_<name>". The unknown tag (1) of "animal_butterfly" is the butterfly house (131), of
// "helper_helperhomeone" the helpers' home (381).
int32_t meGetTagFromScriptAndFixUpScene() {
  app::appScene_s* const active = app::appSceneGetActiveScene();
  const char* const name = active != nullptr ? app::appSceneGetName(active) : "";
  char script[128] = {};
  CopyName(script, name);
  const char* const room = script + 42;  // the script name past its prefix
  const uint32_t length = static_cast<uint32_t>(std::strlen(room));
  const bool isNew = gl::glStringCompareMaxLengthWildCards(room, "*new", length, 4, '*') == 0;
  const uint32_t kept = isNew ? static_cast<uint32_t>(std::strlen(room)) - 3 : static_cast<uint32_t>(std::strlen(room));
  char* const copy = static_cast<char*>(gl::glMemAlloc(kept + 2));
  std::memcpy(copy, room, kept);
  copy[kept] = '\0';
  const char* const animal = std::strstr(copy, "animal");
  char tagName[256];
  std::snprintf(tagName, sizeof(tagName), "supportPinataTag_%s", animal != nullptr ? animal : "(null)");
  gl::glMemFree(copy);
  const int32_t tag = support::supportPinataTagGetFromName(tagName);
  if (tag != 1) {
    return tag;
  }
  if (gl::glStringCompare(room, "animal_butterfly") == 0) {
    return kTagButterfly;
  }
  if (gl::glStringCompare(room, "helper_helperhomeone") == 0) {
    return kTagHelperHome;
  }
  return tag;
}
DETIP_NATIVE(sub_823DC1E8, meGetTagFromScriptAndFixUpScene);

// The bed of the helpers' home a resident sleeps in, by its tag: beds 1 to 6; -1 for none.
int32_t HelperHomeBed(const avatar::avatarInst_s* resident) {
  switch (resident->_pinata.tag) {
    case 382: return 1;
    case 397: return 2;
    case 398: return 3;
    case 386: return 4;
    case 389: return 5;
    case 399: return 6;
    default: return -1;
  }
}

// entitySceneControlPinataHouseInteriorBedroom_meInstallOccupants(inst, scene): in the helpers' home each of the five
// residents has six bed markers (ids 11 + resident + 10 per bed); the marked avatar of the resident's own bed becomes
// a copy of it and the others go. Elsewhere the avatars of the room's type 3 markers whose aid is the owner's model
// are collected (up to ten) and handed to meSetupAnimalOccupants.
void meInstallOccupants(Inst* inst, app::appScene_s* scene) {
  constexpr uint32_t kMaxOccupants = 10;
  marker::markerList_s* const markers = scene::sceneMarkerWorkspaceGetList(app::appSceneGetMarkers(scene));
  avatar::avatarInst_s* const house = support::supportPinataHouseMatingGetHouse();
  if (inst->currentAnimal == kTagHelperHome) {
    for (uint32_t resident = 0; resident < kBedroomOccupants; ++resident) {
      avatar::avatarInst_s* occupant = nullptr;
      int32_t bed = -1;
      if (house != nullptr) {
        occupant = entity::entityAvatarPinataHomeGetResident(house, resident);
        if (occupant != nullptr) {
          bed = HelperHomeBed(occupant);
        }
      }
      uint32_t id = resident + 11;
      for (int32_t marked = 1; marked <= 6; ++marked, id += 10) {
        marker::marker_Common_Structure_s* const marker = marker::markerListGet(markers, id & 0xFFFFu);
        if (marker == nullptr || marker->uniqueId == 0) {
          continue;
        }
        avatar::avatarInst_s* const avatar = FindAvatarOfMarker(scene, marker->uniqueId);
        if (avatar == nullptr) {
          continue;
        }
        if (bed == marked) {
          meCopyRealOccupant(inst, occupant, avatar);
        } else {
          RemoveAvatar(avatar);
        }
      }
    }
    return;
  }
  marker::marker_Common_Structure_s* marker = nullptr;
  if (markers->numMarkers != 0) {
    auto* const first = marker::markerListFirstRecord(markers);
    marker = first->markerId == 3 ? first : marker::markerListGetNextOfType(markers, first, 3);
  }
  avatar::avatarInst_s* occupants[kMaxOccupants] = {};
  int32_t count = 0;
  while (marker != nullptr) {
    char aid[128];
    asset::assetIdGetNameCopy(aid, reinterpret_cast<const marker::marker_Avatar_Structure_s*>(marker)->modelAid);
    // Retail quirk: the original has no bound on the ten slots; natively the eleventh match on is not kept.
    if (asset::assetIdIsEqual(aid, inst->modelAid) != 0 && count < static_cast<int32_t>(kMaxOccupants)) {
      occupants[count] = marker->uniqueId != 0 ? FindAvatarOfMarker(scene, marker->uniqueId) : nullptr;
      ++count;
    }
    marker = marker::markerListGetNextOfType(markers, marker, 3);
  }
  meSetupAnimalOccupants(inst, occupants, count);
}
DETIP_NATIVE(sub_823DC380, meInstallOccupants);

// entitySceneControlPinataHouseInteriorBedroom_meSetupAnimalOccupants(inst, occupants, count): the room's occupants
// in a random order, each a copy of the house's resident of its turn (the first five) or removed when there is none.
void meSetupAnimalOccupants(Inst* inst, avatar::avatarInst_s** occupants, int32_t count) {
  avatar::avatarInst_s* const house = support::supportPinataHouseMatingGetHouse();
  avatar::avatarInst_s** last = occupants + count - 1;
  int32_t left = count;
  for (int32_t turn = 0; turn < count; ++turn, --left, --last) {
    const int32_t pick = static_cast<int32_t>(actor::RandomUnit() * static_cast<float>(left));
    avatar::avatarInst_s** const picked = occupants + pick;
    avatar::avatarInst_s* const target = *picked;
    avatar::avatarInst_s* const source = turn < 5 && house != nullptr ? entity::entityAvatarPinataHomeGetResident(house, static_cast<uint32_t>(turn)) : nullptr;
    meCopyRealOccupant(inst, source, target);
    *picked = *last;
    *last = nullptr;
  }
}
DETIP_NATIVE(sub_823DC628, meSetupAnimalOccupants);

// entitySceneControlPinataHouseInteriorBedroom_meCopyRealOccupant(inst, source, target): the room's avatar made a copy
// of the house's resident: in the butterfly house its model and stream animation, then (for a resident of tag class
// 0) its colour displacements, label texture, switches and texture variant; its animation then starts at a random
// point. Without a resident the avatar goes.
void meCopyRealOccupant(Inst* inst, avatar::avatarInst_s* source, avatar::avatarInst_s* target) {
  if (source == nullptr) {
    RemoveAvatar(target);
    return;
  }
  if (inst->currentAnimal == kTagButterfly) {
    model::modelInst_s* const model = source->_model.draw;
    avatar::avatarModelSetDbModel(target, model != nullptr ? model::glModelGetAid(model) : kNullAssetId);
    const char* const name = avatar::avatarAnimGetAnimationNameForStream(target, 0);
    avatar::avatarAnimTableSetAnim(target, name + kAnimNameOffset, "");
  }
  if (source->_pinata.tagClass == 0) {
    const int32_t tag = source->_pinata.tag;
    avatar::avatarModelCopyColourDisplacements(source, target);
    modding::variants::StandInFor(target, source);  // native only: a mod's look and size
    modding::variants::VariantSizeLike(target, source);
    if (tag == 69) {
      model::modelInst_s* const model = target->_model.draw;
      if (model != nullptr) {
        gl::glModelSetColourDisplacementBlendByName(model, "default", 0.0f);
      }
      const int32_t variant = entity::entityBodyPinataAnimalGetColourVariant(EntityBodyOf(BodyOf(source)));
      if (variant > -1) {
        avatar::avatarModelSetColourDisplacementForVariant(target, variant, 1.0f);
      }
    }
    void* const override = support::supportPinataLabelCreateTextureOverride(target, support::supportPinataLabelGetCurrentTexture(source));
    if (override != nullptr) {
      for (Ptr<void>& slot : inst->textureOverrides) {
        if (slot.get() == nullptr) {
          slot = override;
          break;
        }
      }
    }
    if (tag == 32) {
      support::supportPinataAnimalDragonCopySwitches(target, source);
    } else if (source->_pinata.tagClass == 0) {
      const entity::entityBodyPinataAnimalInst_s* const body = EntityBodyOf(BodyOf(source));
      if (entity::entityBodyPinataAnimalGetIsWildcard(body) != 0) {
        avatar::avatarModelSetSwitchState(target, entity::entityBodyPinataAnimalGetSwitch(body) & 0xFFu, 1);
      }
    }
    if (support::supportPinataAnimalGetTextureVariant(source) != 0) {
      for (entityScenePinataTextureVariant_s& variant : inst->textureVariants) {
        if (variant.textureOverride.get() == nullptr) {
          const uint32_t index = support::supportPinataAnimalGetTextureVariantIndex(source);
          const stats::statsCommon_s* const stats = ActorStats(source);
          // Retail quirk: with no stats the name is read at guest address 36; natively it is empty.
          // The occupant's variant record has the layout of the animal body's dragon texture (136 bytes).
          support::meLoadTextureVariant(target, kTextureVariantNames[index], stats != nullptr ? stats->assetModel : "", reinterpret_cast<entity::entityBodyPinataAnimalDragonTexture_s*>(&variant));
          break;
        }
      }
    }
  }
  const float position = actor::RandomUnit() * kAnimRange;
  anim::animMixer_s* const mixer = target->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  anim::animCtrl_s* const player = mixer->streamUnits->anCtrl;
  if (player != nullptr) {
    anim::animSetPosition(&player->state.header, position);
    player->lastCycle = position;
  }
  mixer->dirty = 1;
}
DETIP_NATIVE(sub_823DC748, meCopyRealOccupant);

}  // namespace

// entitySceneControlPinataHouseInteriorBedroomClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own (its tick, its pre tiling draw pass slot and an empty draw).
obj::objFunc_s* entitySceneControlPinataHouseInteriorBedroomClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
    funcs.unknown_B4 = entitySceneControlPinataHouseInteriorBedroom_meInstPreTilingDraw;
    funcs.draw = NullDraw;
  });
}
DETIP_NATIVE(sub_823DAFD0, entitySceneControlPinataHouseInteriorBedroomClassFuncGet);

// entitySceneControlPinataHouseInteriorBedroomInst_Serialise(stream, inst): the inst (1136 bytes on the guest):
// currentAnimal, virtualCamera, roomCutsceneProps, modelAid, houseAvatar, pad, lullabyCue, lullabyStreamRef.
int32_t entitySceneControlPinataHouseInteriorBedroomInst_Serialise(serialise::serialiseStream_s* stream, Inst* inst) {
  using namespace serialise;
  constexpr uint32_t kNodeCamera = 9027;
  constexpr uint32_t kNodeAidText = 1001;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  RWTagLeaveSuccess(stream, &inst->currentAnimal, "currentAnimal");
  SerialiseMember(stream, &inst->virtualCamera, "virtualCamera", kNodeCamera, 1, cam::camVirt_Serialise);
  RWPointer(stream, &inst->roomCutsceneProps, "roomCutsceneProps");
  if (serialiseStreamRW_BeginStructureX(stream, inst->modelAid, "modelAid", kNodeAidText, 1) != 0) {
    audio::assetIdText_Serialise(stream, inst->modelAid);
    if (serialiseStreamRW_EndStructureX2(stream) == 0) {
      serialiseStreamRW_Failed(stream, inst->modelAid, sizeof(inst->modelAid));
    }
  } else {
    serialiseStreamRW_Failed(stream, inst->modelAid, sizeof(inst->modelAid));
  }
  RWPointer(stream, &inst->houseAvatar, "houseAvatar");
  RWPointer(stream, &inst->pad, "pad");
  RWPointer(stream, &inst->lullabyCue, "lullabyCue");
  RWInt(stream, &inst->lullabyStreamRef, "lullabyStreamRef");
  return 1;
}
DETIP_NATIVE(sub_823DCA28, entitySceneControlPinataHouseInteriorBedroomInst_Serialise);

// The bedroom's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataHouseInteriorBedroomInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataHouseInteriorBedroom, entitySceneControlPinataHouseInteriorBedroomClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataHouseInteriorBedroom), serialise::SerialiseFuncOf<Inst, entitySceneControlPinataHouseInteriorBedroomInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
