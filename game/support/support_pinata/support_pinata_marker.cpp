// support_pinata_marker, native: the markers a scene's layout data places (starting points, background props and their
// random variants, the dry grass moulds and objects of a garden, the animals of a cut scene). The layout is a marker
// list: a count, then the marker records one after another (game/marker/marker_types.h).

#include <bit>
#include <cstdint>
#include <cstdio>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/db/db_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/marker/marker.h"
#include "game/ml/ml_vec/ml_vec_rnd.h"
#include "game/obj/obj.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata/support_pinata_create_ida.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_mtx_b1.h"

namespace detip::native::support {

using namespace pinata_garden;

namespace {

constexpr uint32_t kMaxChildren = 10;
constexpr float kPercent = 100.0f;  // 0x8215C72C
constexpr float kVariants = 3.0f;   // 0x8212B3DC

// The dry grass moulds: their scale (0.1 to 0.5), the share of the surface one covers, and the cover they stop at.
constexpr float kMoldScaleRange = std::bit_cast<float>(0x3ECCCCCDu);  // 0x820C9F6C, 0.4
constexpr float kMoldScaleMin = std::bit_cast<float>(0x3DCCCCCDu);    // 0x8215C720, 0.1
constexpr float kMoldCoverage = std::bit_cast<float>(0x387C0BE0u);  // 0x821611FC
constexpr uint32_t kMoldArraySize = 3500;
constexpr uint32_t kAidTextSize = 128;

// A whole number converted to float through fcfid, as the original converts one it stored as a doubleword.
float FloatFromGuestInt(int64_t value) {
  return static_cast<float>(static_cast<double>(value));
}

// The first marker of a type in a layout, null for none (or an empty layout).
marker::marker_Common_Structure_s* FirstOfType(marker::markerList_s* layout, uint16_t type) {
  if (layout->numMarkers == 0) {
    return nullptr;
  }
  marker::marker_Common_Structure_s* const first = marker::markerListFirstRecord(layout);
  if (first->markerId == type) {
    return first;
  }
  return marker::markerListGetNextOfType(layout, first, type);
}

// Whether any marker of the layout names the marker as its parent.
bool HasChildren(marker::markerList_s* layout, const marker::marker_Common_Structure_s* node) {
  const uint32_t count = layout->numMarkers;
  const marker::marker_Common_Structure_s* marker = marker::markerListFirstRecord(layout);
  for (uint32_t i = 0; i < count; ++i) {
    if (marker->childId == node->uniqueId) {
      return true;
    }
    marker = marker::markerNextRecord(marker);
  }
  return false;
}

}  // namespace

// supportPinataMarkerAddBackgroundProps(scene, layout, most): each background prop marker that is no other's parent
// added to the scene (a marker with a parent replaced by a random one of its chain first), until most were added (no
// limit for a negative most).
void supportPinataMarkerAddBackgroundProps(app::appScene_s* scene, marker::markerList_s* layout, int32_t most) {
  int32_t added = 0;
  for (marker::marker_Common_Structure_s* node = FirstOfType(layout, kMarkerTypeBackgroundProp); node != nullptr; node = marker::markerListGetNextOfType(layout, node, kMarkerTypeBackgroundProp)) {
    if (HasChildren(layout, node)) {
      continue;
    }
    marker::marker_Common_Structure_s* const prop = node->childId != 0 ? meSelectRandomChild(node, layout) : node;
    if (meAddBackgroundProp(scene, reinterpret_cast<const supportPinataMarkerBackgroundProp_s*>(prop)) == 0 || most < 0) {
      continue;
    }
    if (!(most > ++added)) {
      return;
    }
  }
}
DETIP_NATIVE(sub_82583268, supportPinataMarkerAddBackgroundProps);

// supportPinataMarkerGetStartingPoint(unused, layout, group, pos, rot): the position and rotation of the starting point
// of the group (the position 0 when there is none). Whether one was found.
uint32_t supportPinataMarkerGetStartingPoint([[maybe_unused]] uint32_t unused, marker::markerList_s* layout, uint32_t group, ml::mlVec* pos, ml::mlRot_s* rot) {
  *pos = {};
  uint32_t found = 0;
  for (marker::marker_Common_Structure_s* node = FirstOfType(layout, kMarkerTypeStart); node != nullptr;) {
    const supportPinataMarkerStart_s* const start = reinterpret_cast<const supportPinataMarkerStart_s*>(node);
    if (start->group == static_cast<int8_t>(group)) {
      found = 1;
      *pos = start->common.pos;
      *rot = start->common.pyr;
    }
    node = marker::markerListGetNextOfType(layout, node, kMarkerTypeStart);
    if (found != 0) {
      break;
    }
  }
  return found;
}
DETIP_NATIVE(sub_82583388, supportPinataMarkerGetStartingPoint);

// meSelectRandomChild(node, layout): the marker or one of the markers up its chain of parents (at most ten in all),
// picked at random. (The original reads past a missing parent from guest address 4 on; natively the chain stops there.)
marker::marker_Common_Structure_s* meSelectRandomChild(marker::marker_Common_Structure_s* node, marker::markerList_s* layout) {
  marker::marker_Common_Structure_s* chain[kMaxChildren] = {};
  chain[0] = node;
  int32_t count = 1;
  marker::marker_Common_Structure_s* link = node;
  for (uint32_t i = 1; i < kMaxChildren; ++i) {
    const uint16_t parent = link->childId;
    if (parent == 0) {
      break;
    }
    link = marker::markerListGet(layout, parent);
    chain[i] = link;
    ++count;
    if (link == nullptr) {
      break;
    }
  }
  const float pick = RandomUnit() * static_cast<float>(count);
  const int32_t index = static_cast<int32_t>(pick);
  return chain[index];
}
DETIP_NATIVE(sub_82583470, meSelectRandomChild);

// meAddBackgroundProp(scene, prop): the prop placed by its chance: a roll of 1 to 100 at most its chance, then one of
// its three variants at random (a variant with a tag of 1 or less places nothing). Returns 1 when placed.
uint32_t meAddBackgroundProp(app::appScene_s* scene, const supportPinataMarkerBackgroundProp_s* prop) {
  const float roll = RandomUnit() * kPercent + 1.0f;
  const uint32_t rolled = static_cast<uint32_t>(static_cast<int32_t>(roll));
  if (prop->chance < rolled) {
    return 0;
  }
  const ml::mlVec pos = prop->common.pos;
  const ml::mlRot_s rot = prop->common.pyr;
  const uint32_t variant = static_cast<uint32_t>(static_cast<int32_t>(RandomUnit() * kVariants));
  if (variant >= marker::kBackgroundPropVariants) {
    return 0;
  }
  const int32_t tag = prop->tags[variant];
  if (tag <= 1) {
    return 0;
  }
  spawn::spawn_supportPinataCreateGeneral(scene, &pos, &rot, prop->common.scale, tag, 1.0f, nullptr);
  return 1;
}
DETIP_NATIVE(sub_82583998, meAddBackgroundProp);

// supportPinataMarkerAddMarkerObjects(scene, layout): dry grass moulds (random assets of the garden surface's pattern,
// at random places, turns and sizes) pressed into the diggable surface until it is half covered, then an object placed
// at each object marker of the layout.
void supportPinataMarkerAddMarkerObjects(app::appScene_s* scene, marker::markerList_s* layout) {
  marker::marker_Common_Structure_s* marker = FirstOfType(layout, kMarkerTypeMoldObject);
  garden::gardenMain_s* const garden = scene->game->garden;
  const float size = FloatFromGuestInt(garden::gardenMainGetExtent(garden));
  diggablesurface::diggablesurfaceInst_s* const surface = SceneDiggableSurface(garden::gardenMainGetScene(garden));
  asset::assetIdArray_s* const molds = asset::assetIdArrayAllocX(kMoldArraySize, 0);
  // The original reads the pattern from guest address 1096404 without a surface; natively there must be one.
  char pattern[kAidTextSize];
  libcmt::strncpy_s(pattern, kAidTextSize, surface->dryGrassModelFilter, kAidTextSize - 1);
  asset::assetDbGetList(molds, pattern);
  const float low = -size;
  const float span = size - low;
  const float count = FloatFromGuestInt(molds->aidList.listSize);
  do {
    const float pick = RandomUnit();
    const float z = RandomUnit();
    const float x = RandomUnit();
    ml::mlVec trans{low + x * span, 0.0f, low + (size - low) * z};
    ml::mlRot_s rot;
    rot.p = 0.0f;
    rot.r = 0.0f;
    rot.y = RandomUnit() * ml::kTwoPi - ml::kPi;
    const float index = pick * count;
    const float grow = RandomUnit();
    const char* const aid = asset::assetIdArrayGetString(molds, static_cast<uint32_t>(static_cast<int32_t>(index)));
    const float factor = grow * kMoldScaleRange + kMoldScaleMin;
    const ml::mlVec scale{factor, factor, factor};
    const db::dbModel_s* const model = static_cast<const db::dbModel_s*>(asset::assetManOpen(aid));
    const db::dbMoldGeometry_s* const geometry = static_cast<const db::dbMoldGeometry_s*>(model->runtime->unit19.get());
    ml::mlMtx44 mtx;
    ml::mlMtxFromTransRotScale(&mtx, nullptr, &trans, &rot, &scale);
    diggablesurface::diggablesurfaceInstApplyMoldGeometry(surface, geometry, &mtx, nullptr, 1);
    asset::assetManCloseData(model);
  } while (FloatFromGuestInt(static_cast<int32_t>(surface->numVerticesWithGrass)) * kMoldCoverage < 0.5f);
  asset::assetIdArrayFree(molds);
  for (; marker != nullptr; marker = marker::markerListGetNextOfType(layout, marker, kMarkerTypeMoldObject)) {
    mePlaceObjectAtMarker(scene, reinterpret_cast<const supportPinataMarkerObject_s*>(marker));
  }
}
DETIP_NATIVE(sub_82582F00, supportPinataMarkerAddMarkerObjects);

// mePlaceObjectAtMarker(scene, marker): a usable tag of the marker's tag group (tag 1 when it is usable, else one picked
// at random until usable) created at a random point within the marker's radius, turned at random, with its bundles
// loaded for the time it is made.
void mePlaceObjectAtMarker(app::appScene_s* scene, const supportPinataMarkerObject_s* marker) {
  const ml::mlVec pos = marker->common.pos;
  const float radius = marker->radius;
  ml::mlVec center = pos;
  char name[kAidTextSize];
  uint8_t groupAid[obj::kAidSize];
  asset::assetIdGetNameCopy(name, marker->groupAid);
  asset::statsCommonGetStatsAidFromTag(name, groupAid);
  supportPinataTagGroup_Unit_s* const group = supportPinataTagGroupOpenAssetEx(groupAid, 1);
  if (group == nullptr) {
    return;
  }
  const uint32_t count = group->tagGroup.listSize;
  const ds::dsList2_s* const tags = &group->tagGroup;
  if (count != 0) {
    int32_t tag = 1;
    const float choices = FloatFromGuestInt(static_cast<int32_t>(count));
    while (supportPinataTagIsUsable(tag) == 0) {
      const int32_t index = static_cast<int32_t>(RandomUnit() * choices);
      tag = reinterpret_cast<const supportPinataTagGroupEntry_s*>(tags->base + static_cast<uint32_t>(index) * tags->blockSize)->value;
    }
    center = pos;
    ml::mlRot_s rot;
    rot.p = 0.0f;
    rot.r = 0.0f;
    rot.y = RandomUnit() * ml::kTwoPi;
    // The original steps the seed once more here without using it.
    RandomUnit();
    ml::mlVec point;
    ml::mlVecRndInXZCircle(&point, &center, 0.0f, radius);
    char tagName[kAidTextSize];
    uint8_t tagAid[obj::kAidSize];
    stats::statsCommonGetStatsAidFromTag(tag, tagName);
    asset::statsCommonGetStatsAidFromTag(tagName, tagAid);
    asset::assetDbPackageManagerLoadUnit_s* const unit = static_cast<asset::assetDbPackageManagerLoadUnit_s*>(gl::glMemAllocCleared(asset::assetDbPackageManagerLoadUnitSize()));
    asset::assetDbPackageManagerInitLoadUnit(unit);
    asset::assetDbPackageManagerLoadBundlesX(tagAid, unit, 1, 0);
    avatar::avatarInst_s* const avatar = meCreateNewInstFromTag(tag, 0, 0, &point, &rot, 0, scene);  // the guest also hands 1.0 twice in f1 and f2, which the callee never reads
    if (avatar != nullptr) {
      supportPinataAvatarPlaceApplyDefaults(avatar, scene);
    }
    asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(unit);
    gl::glMemFree(unit);
  }
  group->referenceCount -= 1;
}
DETIP_NATIVE(sub_82583560, mePlaceObjectAtMarker);

// meAddCutsceneAnimal(scene, marker): an avatar made from the marker for a cut scene: the avatar class, the marker's
// ids, its transform and its three asset ids; the marker keeps the instance.
void meAddCutsceneAnimal(app::appScene_s* scene, supportPinataMarkerCutsceneAnimal_s* marker) {
  avatar::avatarParams_s* const params = static_cast<avatar::avatarParams_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(sizeof(avatar::avatarParams_s))));
  avatar::avatarParamsInit(params);
  libcmt::sprintf_s(params->objParams.classId, obj::kObjParamsTextSize, "objDefId_%s", obj::objDefGetClassName(obj::kDefIdAvatar));
  params->markerUniqueId = marker->common.uniqueId;
  params->markerChildId = marker->common.childId;
  params->objParams.scene = scene;
  params->position = marker->common.pos;
  params->rotation = marker->common.pyr;
  params->scale = marker->common.scale;
  const uint8_t* const sources[] = {marker->modelAid, marker->animAid, marker->animName};
  uint8_t* const targets[] = {params->modelAid, params->animAid, params->animName};
  for (uint32_t i = 0; i < 3; ++i) {
    if (*reinterpret_cast<const uint64_t*>(sources[i]) != 0) {
      for (uint32_t b = 0; b < obj::kAidSize; ++b) {
        targets[i][b] = sources[i][b];
      }
    }
  }
  marker->inst = obj::objFactoryNewInstX(&params->objParams);
  gl::glMemFree(params);
}
DETIP_NATIVE(sub_825837B0, meAddCutsceneAnimal);

}  // namespace detip::native::support
