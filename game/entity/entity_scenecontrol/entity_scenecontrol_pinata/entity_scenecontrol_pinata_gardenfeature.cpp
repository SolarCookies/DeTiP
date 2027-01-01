// entity_scenecontrol_pinata_gardenfeature, native: the pinata garden feature scene controller: when its scene starts
// it places the garden's features (areas of a cursor action, tags and random tags of tag groups) at random markers of
// each feature class and at every feature asset marker, then removes itself.

#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenfeature.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/garden/garden_access.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/marker/marker.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rotate.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataGardenFeatureInst_s;
using Params = entitySceneControlPinataGardenFeatureParams_s;
using FeatureClass = entitySceneControlPinataGardenFeatureClass_s;
using Marker = marker::marker_Common_Structure_s;
using MarkerPtr = Ptr<Marker>;

constexpr uint32_t kMsgSceneStarted = 163;
constexpr uint32_t kMsgFullyGrown = 253;

constexpr uint32_t kClassJustForFun = 5;   // the only class added in just for fun mode
constexpr uint32_t kClassTagUnusable = 6;  // the only class added while tag 27 is not usable yet
constexpr int32_t kTagFeaturesUsable = 27;

constexpr uint32_t kMarkerFeatureAsset = 38;  // a marker placing the feature asset it names
constexpr uint32_t kMarkerTag = 40;           // a marker placing its own tag

// A message carrying an avatar (the fully grown message).
struct MsgAvatar {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

int32_t meAddFeature(Inst* inst, app::appScene_s* scene, const char* aid, Marker* marker, uint32_t markerType, uint32_t snap);
void meAddTagGroupFeature(Inst* inst, const garden::gardenFeature_TagGroup_Structure_s* feature, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot);
void meAddTag(Inst* inst, int32_t tag, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* relPos, const ml::mlRot_s* relRot);

// The marker type of a feature class.
uint32_t MarkerTypeOfClass(uint32_t featureClass) {
  switch (featureClass) {
    case 1:
      return 35;
    case 2:
      return 34;
    case 3:
      return 36;
    case 4:
      return kMarkerTag;
    case 5:
      return 43;
    case 6:
      return 44;
    default:
      return 0;
  }
}

// The scene's marker list.
marker::markerList_s* SceneMarkers(app::appScene_s* scene) {
  return scene::sceneMarkerWorkspaceGetList(app::appSceneGetMarkers(scene));
}

// The first marker of `type` (the first one itself when it is of the type), or null. Nothing without markers.
Marker* FirstMarkerOfType(marker::markerList_s* markers, uint32_t type) {
  if (markers == nullptr || markers->numMarkers == 0) {
    return nullptr;
  }
  auto* const first = marker::markerListFirstRecord(markers);
  if (first->markerId == (type & 0xFFFFu)) {
    return first;
  }
  return marker::markerListGetNextOfType(markers, first, type);
}

// The cursor action a surface feature applies, by its surface tag (664 to 675).
uint32_t AreaAction(uint32_t tag) {
  switch (tag) {
    case 664:
      return 75;
    case 665:
    case 666:
    case 667:
      return 27;
    case 668:
      return 120;
    case 669:
      return 29;
    case 675:
      return 76;
    default:
      return 0;
  }
}

// The tag placed instead of one that is not usable yet, or 0 when there is none.
int32_t StandInTag(int32_t tag) {
  switch (tag) {
    case 1016:
    case 1027:
      return 1013;
    case 980:
      return 973;
    case 635:
      return 588;
    case 1073:
      return 1071;
    case 1617:
      return 1615;
    case 1618:
      return 1616;
    default:
      return 0;
  }
}

// A whole number by fctiwz, as the original converts a float.
uint32_t ToIndex(float value) {
  return static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(static_cast<double>(value)));
}

// A count as the float the original converts it to (through the sign extended word).
float CountToFloat(uint32_t count) {
  return static_cast<float>(static_cast<int32_t>(count));
}

// A random block of a list: (count + 0.5) * unit - 0.5, toward zero, times the block size, from its first block.
uint8_t* RandomRoundedBlock(ds::dsList2_s* list) {
  const uint32_t count = list->listSize;
  const float unit = actor::RandomUnit();
  const float scaled = CountToFloat(count) - -0.5f;
  const uint32_t index = ToIndex(scaled * unit - 0.5f);
  return list->base.get() + index * list->blockSize;
}

// The marker a block of the marker list holds.
Marker* MarkerOf(uint8_t* block) {
  return *reinterpret_cast<MarkerPtr*>(block);
}

// meGetSize(sizeInfo): an instance and its parameters (1168 and 1216 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, Params>(sizeInfo);
}
DETIP_NATIVE(sub_823D7538, meGetSize);

// meInstConstruct(inst, params): the feature classes copied from the params. Always 1.
int32_t meInstConstruct(Inst* inst, const Params* params, [[maybe_unused]] int32_t isSerialising) {
  if (+inst->classes != +params->classes) {
    std::memcpy(inst->classes, params->classes, sizeof(inst->classes));
  }
  return 1;
}
DETIP_NATIVE(sub_823D75D0, meInstConstruct);

// meAddFeatureClass(inst, featureClass, kind): a random number of features (the class's least to most) placed at
// random markers of the class's type. Tag markers (class 4) are all placed in a random order; the other classes pick
// a random asset of the class's pattern for each of that many random markers, each asset only once when the class
// says so. The thread's random seed is reseeded from random bytes (or the clock when they give 0) before.
void meAddFeatureClass(Inst* inst, FeatureClass* featureClass, uint32_t kind) {
  const uint32_t low = featureClass->minCount;
  const float range = CountToFloat(featureClass->maxCount + 1 - low);
  const float unit = actor::RandomUnit();
  const uint32_t count = ToIndex(range * unit + CountToFloat(low));
  if (count == 0) {
    return;
  }
  const uint32_t type = MarkerTypeOfClass(kind);
  app::appScene_s* const scene = inst->base.scene;
  auto* const markerList = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(markerList, sizeof(MarkerPtr), 10, 0);
  marker::markerList_s* const markers = SceneMarkers(scene);
  for (Marker* marker = FirstMarkerOfType(markers, type); marker != nullptr; marker = marker::markerListGetNextOfType(markers, marker, type)) {
    const MarkerPtr local = marker;
    ds::dsList2InsertAndSetBlock(markerList, &local);
  }
  if (markerList->top.get() != markerList->base.get()) {
    if ((type & 0xFFFFu) == kMarkerTag) {
      do {
        const uint32_t blocks = markerList->listSize;
        const float pick = actor::RandomUnit();
        const uint32_t index = ToIndex(pick * CountToFloat(blocks));
        uint8_t* const block = markerList->base.get() + index * markerList->blockSize;
        meAddFeature(inst, scene, nullptr, MarkerOf(block), type, featureClass->snap);
        ds::dsList2RemoveBlock(markerList, block);
      } while (markerList->top.get() != markerList->base.get());
    } else {
      asset::assetIdArray_s* const aidArray = asset::assetIdArrayAllocX(128, 0);
      asset::assetDbGetList(aidArray, featureClass->pattern);
      ds::dsList2_s* const aids = ds::dsList2Dupe(&aidArray->aidList, 1);
      asset::assetIdArrayFree(aidArray);
      uint32_t random = 0;
      xnet::XNetRandom(reinterpret_cast<uint8_t*>(&random), sizeof(random));
      uint32_t* const seed = ml::mlRndGetGlobalPtr();
      if (random != 0) {
        *seed = random;
      } else {
        ml::mlRndInstSeed(seed);
      }
      for (uint32_t placed = 0; placed < count; ++placed) {
        if (aids->top.get() == aids->base.get() || markerList->top.get() == markerList->base.get()) {
          break;
        }
        uint8_t* const aid = RandomRoundedBlock(aids);
        uint8_t* const block = RandomRoundedBlock(markerList);
        meAddFeature(inst, scene, reinterpret_cast<const char*>(aid), MarkerOf(block), type, featureClass->snap);
        if (featureClass->pickOnce != 0) {
          ds::dsList2RemoveBlock(aids, aid);
        }
        ds::dsList2RemoveBlock(markerList, block);
      }
      ds::dsList2Destruct(aids);
      gl::glMemFree(aids);
    }
  }
  ds::dsList2Destruct(markerList);
  gl::glMemFree(markerList);
}
DETIP_NATIVE(sub_823D77A8, meAddFeatureClass);

// entitySceneControlPinataGardenFeature_meInstMessage(inst, msg): on the scene's start (163) the garden's features
// are placed: classes 1 to 4 once tag 27 is usable (class 5 alone in just for fun mode, class 6 alone before), then
// every feature asset marker (38) of the scene, and the controller removes itself. A fully grown message (253) is sent
// on for the avatar. Then the scene controller's handling.
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgFullyGrown) {
    support::supportPinataMsg_Send_SetFullyGrown(AsMsg<MsgAvatar>(msg)->avatar, 1);
    scene::j__sceneControlObjMessageHandler(&inst->base, msg);
    return;
  }
  if (id != kMsgSceneStarted) {
    scene::j__sceneControlObjMessageHandler(&inst->base, msg);
    return;
  }
  if (support::supportPinataTagIsUsable(kTagFeaturesUsable) == 0) {
    meAddFeatureClass(inst, &inst->classes[kClassTagUnusable], kClassTagUnusable);
  } else if (player::playerInstGetJustForFunFlag() != 0) {
    meAddFeatureClass(inst, &inst->classes[kClassJustForFun], kClassJustForFun);
  } else {
    for (uint32_t kind = 1; kind < kGardenFeatureClasses; ++kind) {
      if (kind != kClassJustForFun && kind != kClassTagUnusable) {
        meAddFeatureClass(inst, &inst->classes[kind], kind);
      }
    }
  }
  app::appScene_s* const scene = inst->base.scene;
  marker::markerList_s* const markers = SceneMarkers(scene);
  char name[128];
  for (Marker* marker = FirstMarkerOfType(markers, kMarkerFeatureAsset); marker != nullptr; marker = marker::markerListGetNextOfType(markers, marker, kMarkerFeatureAsset)) {
    const auto* const feature = reinterpret_cast<const entityScenePinataFeatureMarker_s*>(marker);
    asset::assetIdGetNameCopy(name, feature->aid);
    meAddFeature(inst, scene, name, marker, kMarkerFeatureAsset, feature->snap);
  }
  scene::sceneControlRemoveInst(&inst->base);
  scene::j__sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823D7630, meInstMessage);

// meAddFeature(inst, scene, aid, marker, markerType, snap): the features of the garden feature asset `aid` (an "aid_"
// id) placed at the marker's position and rotation, snapped to the grid's corners first when asked: surfaces (the
// area rasterized with its tag's cursor action), single tags and tag groups (garden_feature_types.h). Without an asset
// a tag marker (40) places its own tag. Always 1.
int32_t meAddFeature(Inst* inst, app::appScene_s* scene, const char* aid, Marker* marker, uint32_t markerType, uint32_t snap) {
  using garden::gardenFeatureType_e;
  constexpr uint32_t kUser = 1;
  ml::mlVec pos = marker->pos;
  ml::mlRot_s rot = marker->pyr;
  if (snap != 0) {
    support::supportPinataSurfaceSnapToGridCorner(SceneGarden(scene), &pos);
  }
  if (aid == nullptr || !IsAid(aid)) {
    if ((markerType & 0xFFFFu) == kMarkerTag) {
      meAddTag(inst, reinterpret_cast<const marker::marker_PinataPlaceTag_Structure_s*>(marker)->tag, scene, &pos, &rot, &pos, &rot);
    }
    return 1;
  }
  garden::gardenFeatureInst_s* const features = garden::gardenFeatureInstAlloc(aid);
  auto featureAt = [features](uint32_t index) -> const garden::gardenFeature_s* {
    const ds::dsList2_s& list = features->featureList;
    if (list.listSize > index) {
      return reinterpret_cast<const garden::gardenFeatureListEntry_s*>(list.base.get() + list.blockSize * index)->feature;
    }
    return nullptr;
  };
  const garden::gardenFeature_s* feature = featureAt(features->currentFeatureIndex);
  while (feature != nullptr) {
    switch (feature->head.common.opCodeEnum) {
      case gardenFeatureType_e::gardenFeature_Surface: {
        const garden::gardenFeature_Surface_Structure_s& surface = feature->surface;
        const uint32_t tag = static_cast<uint32_t>(surface.tag);
        cursor::cursorAreaRasterizeAndApplyAction(&surface.area, scene, surface.rasterStep, AreaAction(tag), &pos, &rot, 1.0f, tag, kUser);
        break;
      }
      case gardenFeatureType_e::gardenFeature_Tag:
        meAddTag(inst, feature->tag.tag, scene, &pos, &rot, &feature->tag.pos, &feature->tag.pyr);
        break;
      case gardenFeatureType_e::gardenFeature_TagGroup:
        meAddTagGroupFeature(inst, &feature->tagGroup, scene, &pos, &rot);
        break;
      default:
        break;
    }
    const uint32_t next = features->currentFeatureIndex + 1;
    features->currentFeatureIndex = next;
    feature = featureAt(next);
  }
  garden::gardenFeatureInstFree(features);
  return 1;
}
DETIP_NATIVE(sub_823D7C38, meAddFeature);

// meAddTagGroupFeature(inst, feature, scene, pos, rot): a random tag of the feature's tag group placed at the
// feature's offset. When the feature asks, the pick steps on past tags the player has not unlocked (classified tags
// always count), and nothing is placed when none is. Tag 1 is never placed. The group's use count drops either way.
void meAddTagGroupFeature(Inst* inst, const garden::gardenFeature_TagGroup_Structure_s* feature, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  constexpr uint32_t kStatTagUnlocked = 28;
  constexpr int32_t kNoTag = 1;
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(feature->tagGroupAid, aid);
  support::supportPinataTagGroup_Unit_s* const group = support::supportPinataTagGroupOpenAssetEx(aid, 1);
  const uint32_t count = support::supportPinataTagGroupGetTagCount(group);
  auto tagAt = [group](uint32_t index) {
    int32_t tag = 0;
    std::memcpy(&tag, support::supportPinataTagGroupGetTags(group) + support::supportPinataTagGroupGetTagSize(group) * index + 4, sizeof(tag));
    return tag;
  };
  if (count != 0) {
    const float unit = actor::RandomUnit();
    uint32_t index = ToIndex(unit * CountToFloat(count));
    int32_t tag = 0;
    if (feature->onlyAddTagsNotAlreadyPresent == 0) {
      tag = tagAt(index);
    } else {
      for (uint32_t tries = 0;;) {
        tag = tagAt(index);
        if (support::supportPinataTagClassify(tag) != 0) {
          break;
        }
        if (support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatTagUnlocked, tag, player::playerInstGetCurrentPlayer()) == 0) {
          break;
        }
        index = (index + 1) % count;
        if (++tries >= count) {
          uint32_t* const uses = support::supportPinataTagGroupGetUses(group);
          --*uses;
          return;
        }
      }
    }
    if (tag != kNoTag) {
      meAddTag(inst, tag, scene, pos, rot, &feature->pos, &feature->pyr);
    }
  }
  uint32_t* const uses = support::supportPinataTagGroupGetUses(group);
  --*uses;
}
DETIP_NATIVE(sub_823D7E90, meAddTagGroupFeature);

// entitySceneControlPinataGardenFeature_meAddTag(inst, tag, scene, pos, rot, relPos, relRot): the tag spawned at
// relPos and relRot moved by pos and rot, when the garden's budget allows it, it lands inside the garden at its
// largest size (its max half width, +0x24) and off its paving. A tag not usable yet stands in for a few (1013 for 1016
// and 1027, 973 for 980, 588 for 635, 1071 for 1073, 1615 and 1616 for 1617 and 1618); any other is not placed.
// Animals (class 0) become residents; plants and trees (classes 5 and 6) get a random heading and remember the
// controller, which passes their fully grown message on, and a tree is inserted grown (its wanted mode, +0xEF0, set to
// 2). Its journal entry unlocks unless the tutorial holds the happy meter events. The bundles are loaded into a load
// unit the original keeps uninitialised in its frame; natively a fresh allocation.
void meAddTag(Inst* inst, int32_t tag, app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, const ml::mlVec* relPos, const ml::mlRot_s* relRot) {
  constexpr int32_t kClassResident = 0;
  constexpr int32_t kClassBifPlant = 5;
  constexpr int32_t kClassBifTree = 6;
  constexpr uint32_t kPropertyPlacing = 0x20;
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  if (garden::gardenBudgetGetIsTagAvailable(tag, tagClass) == 0) {
    return;
  }
  if (support::supportPinataTagIsUsable(tag) == 0) {
    const int32_t standIn = StandInTag(tag);
    if (standIn == 0) {
      return;
    }
    tag = standIn;
  }
  ml::mlVec placedPos;
  ml::mlRot_s placedRot;
  ml::mlVecMovePosAndRotRelativeToPoint(&placedPos, &placedRot, relPos, relRot, pos, rot);
  garden::gardenMain_s* const garden = SceneGarden(scene);
  const float halfSize = CountToFloat(static_cast<uint32_t>(garden::gardenMainGetMaxHalfSize(garden)));
  if (!(std::fabs(placedPos.x) < halfSize) || !(std::fabs(placedPos.z) < halfSize)) {
    return;
  }
  if (garden::gardenPavingIsPavingPresentAtPos(garden, &placedPos) != 0) {
    return;
  }
  if (tagClass >= kClassBifPlant && tagClass <= kClassBifTree) {
    const float heading = actor::RandomUnit();
    placedRot.y = heading * ml::kTwoPi - ml::kPi;
  }
  char name[128];
  uint8_t aid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(tag, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  auto* const unit = New<asset::assetDbPackageManagerLoadUnit_s>();
  asset::assetDbPackageManagerLoadBundlesX(aid, unit, 1, 0);
  avatar::avatarInst_s* const avatar = spawn::spawn_supportPinataCreateGeneral(scene, &placedPos, &placedRot, 1.0f, tag, 1.0f, 0u);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(unit);
  Delete(unit);
  auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  juice->garden = SceneGarden(scene);
  if (tagClass == kClassResident) {
    support::supportPinataMsg_Send_SetResident(avatar, 1, 1);
    ui::uiGameAvatarNewResident(avatar, 8);
  } else if (tagClass == kClassBifPlant || tagClass == kClassBifTree) {
    if (tagClass == kClassBifTree) {
      entity::BifTreeOf(avatar)->wantedMode = entity::kBifTreeModeGrown;
    }
    // The original stores the controller in the juice's object to notify on insert.
    static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get())->objToNotifyOnSceneInsert = reinterpret_cast<avatar::avatarInst_s*>(inst);
  }
  if (ui::uiTutorialGetReleased() == 0 && ui::uiTutorialGetFrozen() == 0) {
    support::supportPinataMsg_Send_JournalEntryUnlock(tag);
  }
  support::supportPinataAvatarPlaceApplyDefaults(avatar, scene);
  const pinatajuice::pinatajuicePlaceCheckFunc placeCheck = pinatajuice::pinatajuiceGetPlaceCheck(juice);
  if (placeCheck == nullptr || placeCheck(juice->avatar, &placedPos, &placedRot) != 0) {
    pinataobj::pinataobjAffectAStar(juice->avatar, 1);
  }
  avatar->objectInstance._netsync.properties &= ~kPropertyPlacing;
}
DETIP_NATIVE(sub_823D8050, meAddTag);

}  // namespace

// entitySceneControlPinataGardenFeatureClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataGardenFeatureClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
  });
}
DETIP_NATIVE(sub_823D7550, entitySceneControlPinataGardenFeatureClassFuncGet);

// The class's getter handed to the class table (native only, unmarked).
void entitySceneControlPinataGardenFeatureInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataGardenFeature, entitySceneControlPinataGardenFeatureClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
