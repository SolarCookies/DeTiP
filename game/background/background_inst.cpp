// background_inst, native: a background instance: its construct and destruct (on and off the scene's background
// list), the test that makes it the background that turns the frame buffer clear off, the scene's extents it sets,
// and its serialiser.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/background/background.h"
#include "game/background/background_pending.h"
#include "game/db/db_types.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::background {

namespace {

constexpr float kPadding = 25.0f;  // 0x8212D030: the extents' box reaches this far past the model's

// One axis of a box grown by a value, with fsel as the original does it.
float GrowMin(float min, float value) {
  return std::min(min, value);
}

float GrowMax(float max, float value) {
  return std::max(value, max);
}

// The unit a triangle walk gets every triangle with (the original's ~0, 0, 0).
constexpr uint32_t kAllSurfaces = 0xFFFFFFFFu;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(avatar::avatarInst_s, _partition.instance.staticObject) == 856 && offsetof(avatar::avatarInst_s, _partition.spatiallyIrrelevant) == 872);
#endif

}  // namespace

// meCheckForBackgroundFrameBufferClearDisabling(modelAid, listAid): whether the aid of the model's name is in the list
// of aids (8 bytes each, ended by 0) the asset listAid holds. 0 when there is no list aid. Retail quirk: the list's
// first entry is compared before the end test, so a list that is only its terminator matches an aid of 0.
uint32_t meCheckForBackgroundFrameBufferClearDisabling(const char* modelAid, const uint8_t* listAid) {
  static constexpr uint8_t kNoAid[asset::kAidSize] = {};
  if (listAid == nullptr || std::memcmp(listAid, kNoAid, asset::kAidSize) == 0) {
    return 0;
  }
  uint8_t wanted[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(modelAid, wanted);
  const auto* list = static_cast<const uint8_t*>(asset::assetManOpen_821D1CD0(listAid));
  uint32_t found = 0;
  if (list != nullptr) {
    const uint8_t* entry = list;
    while (entry != nullptr) {
      if (std::memcmp(entry, wanted, asset::kAidSize) == 0) {
        found = 1;
        break;
      }
      entry += asset::kAidSize;
      if (std::memcmp(entry, kNoAid, asset::kAidSize) == 0) {
        entry = nullptr;
      }
    }
    asset::assetManCloseData(list);
  }
  return found;
}
DETIP_NATIVE(sub_821EFAB8, meCheckForBackgroundFrameBufferClearDisabling);

// _backgroundInstConstruct(inst, params, fromStream): the instance put on its scene's background list (after the node
// the walk back from the sentinel ends at) and its extents set. An instance with a model is shown (+856 and +872 set)
// and, when its model is one of the params' frame buffer clear disablers, turns the clear off. 1 for an instance with
// a model, else 0. Retail quirk: the app's flag is set to 1, not to the instance.
int32_t _backgroundInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  backgroundInst_s* part = BackgroundOf(inst);
  app::appScene_s* scene = params->scene;
  ds::dsLinkedListNode_s* node = &part->node;
  ds::dsLinkedListNode_s* last = &scene->obj.backgroundListSentinel;
  while (last->prevPtr != nullptr) {
    last = last->prevPtr;
  }
  ds::dsLinkedListNode_s* after = last->nextPtr;
  last->nextPtr = node;
  node->prevPtr = last;
  node->nextPtr = after;
  if (after != nullptr) {
    after->prevPtr = node;
  }
  backgroundInstUpdateExtents(inst, scene);
  if (inst->_model.model == nullptr) {
    return 0;
  }
  const char* modelAid = avatar::avatarModelGetDbModelAid(inst);
  if (meCheckForBackgroundFrameBufferClearDisabling(modelAid, BackgroundParamsOf(params)->clearDisablersAid) != 0) {
    part->framebufferClearDisabled = 1;
    app::appMainGetWorkspace()->disableFramebufferClear = 1;
  }
  // +872 and +856: the partition counts the background as spatially irrelevant and static.
  inst->_partition.spatiallyIrrelevant = 1;
  inst->_partition.instance.staticObject = 1;
  return 1;
}
DETIP_NATIVE(sub_821EF6C0, _backgroundInstConstruct);

// _backgroundInstDestruct(inst): the instance unlinked from the backgrounds, and no longer turning the clear off.
void _backgroundInstDestruct(avatar::avatarInst_s* inst) {
  backgroundInst_s* part = BackgroundOf(inst);
  ds::dsLinkedListNode_s* node = &part->node;
  if (node->prevPtr != nullptr) {
    node->prevPtr->nextPtr = node->nextPtr;
  }
  if (node->nextPtr != nullptr) {
    node->nextPtr->prevPtr = node->prevPtr;
  }
  node->prevPtr = nullptr;
  node->nextPtr = nullptr;
  if (part->framebufferClearDisabled == 0) {
    return;
  }
  part->framebufferClearDisabled = 0;
  app::appMainGetWorkspace()->disableFramebufferClear = 0;
}
DETIP_NATIVE(sub_821EF798, _backgroundInstDestruct);

// backgroundInstUpdateExtents(inst, scene): for an instance with a model, the scene's background bounds: the box of
// the model's scaled bounds (0 for a model without them) widened by 25 units every way, its corners, the net position
// code told of the new background, and the box of every used triangle hit unit of the instance.
void backgroundInstUpdateExtents(avatar::avatarInst_s* inst, app::appScene_s* scene) {
  const db::dbModel_s* model = inst->_model.model;
  if (model == nullptr) {
    return;
  }
  const db::dbExtent_s* bounds = model->runtime->unit5;
  ml::mlVec low{};
  ml::mlVec high{};
  if (bounds != nullptr) {
    const float scaleX = inst->_model.scale.x * inst->scale.x;
    const float scaleY = inst->_model.scale.y * inst->scale.y;
    const float scaleZ = inst->_model.scale.z * inst->scale.z;
    low = {bounds->boundingBoxMin.x * scaleX, bounds->boundingBoxMin.y * scaleY, bounds->boundingBoxMin.z * scaleZ};
    high = {bounds->boundingBoxMax.x * scaleX, bounds->boundingBoxMax.y * scaleY, bounds->boundingBoxMax.z * scaleZ};
  }
  scene::sceneExtentBounds_s& box = scene->extent.bgBound;
  const ml::mlVec padding{kPadding, kPadding, kPadding};
  box.min = low - padding;
  box.max = high + padding;
  box.isValid = 1;
  // The corners are of the model's box, without the padding.
  box.corner[0] = low;
  box.corner[1] = {high.x, low.y, low.z};
  box.corner[2] = {low.x, high.y, low.z};
  box.corner[3] = {high.x, high.y, low.z};
  box.corner[4] = {low.x, low.y, high.z};
  box.corner[5] = {high.x, low.y, high.z};
  box.corner[6] = {low.x, high.y, high.z};
  box.corner[7] = high;
  const ml::mlVec paddedMin = box.min;
  const ml::mlVec paddedMax = box.max;
  ml::mlNetPosAlertOfNewBackground(&paddedMin, &paddedMax, scene);

  const db::dbTriHit_s* hits = avatar::avatarHitGetTriHits(inst);
  if (hits == nullptr) {
    return;
  }
  backgroundHitsBox_s hitsBox;
  hitsBox.min = {0.0f, 0.0f, 0.0f};
  hitsBox.max = {0.0f, 0.0f, 0.0f};
  hitsBox.vertices = hits->posArray.positions.get();
  const uint8_t* unit = reinterpret_cast<const uint8_t*>(hits) + sizeof(db::dbTriHit_s);
  for (int32_t index = 0; index < hits->numUnits; ++index) {
    const auto* head = reinterpret_cast<const db::dbTriHitUnit_s*>(unit);
    if (head->surfaceMask != 0) {
      const db::dbTriHitForEachTriangleFunc forEachTriangle = db::dbTriHitGetForEachTriangle(head->type);
      if (forEachTriangle != nullptr && forEachTriangle(head, kAllSurfaces, 0, 0, meHitsExtentsCallback, &hitsBox) == 0) {
        break;
      }
    }
    unit += head->size;
  }
  box.hitsValid = 1;
  box.hitsMin = hitsBox.min;
  box.hitsMax = hitsBox.max;
}
DETIP_NATIVE(sub_821EF7F8, backgroundInstUpdateExtents);

// meHitsExtentsCallback(triangle, box): the box grown by the triangle's three vertices (indices into the box's
// vertices). Returns 1 to go on.
int32_t meHitsExtentsCallback(const uint32_t* triangle, void* box) {
  auto* grown = static_cast<backgroundHitsBox_s*>(box);
  const ml::mlVec* vertices = grown->vertices;
  for (uint32_t corner = 0; corner < 3; ++corner) {
    const ml::mlVec& vertex = vertices[triangle[corner]];
    grown->min.x = GrowMin(grown->min.x, vertex.x);
    grown->min.y = GrowMin(grown->min.y, vertex.y);
    grown->min.z = GrowMin(grown->min.z, vertex.z);
    grown->max.x = GrowMax(grown->max.x, vertex.x);
    grown->max.y = GrowMax(grown->max.y, vertex.y);
    grown->max.z = GrowMax(grown->max.z, vertex.z);
  }
  return 1;
}
DETIP_NATIVE(sub_821EFB90, meHitsExtentsCallback);

// backgroundInst_Serialise(stream, inst): the frame buffer clear flag as one bool (the instance's size set when
// unset). Always 1.
// Not in the original: a garden saved while the background's collision triangles were not installed holds an empty hit
// mask, which would keep every test off the triangles for good. A background with none gets its model's on the read.
int32_t backgroundInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst) {
  obj::objSizeInfo_s sizes{};
  background_meGetSize(&sizes);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizes.instance);
  serialise::RWBool(stream, &BackgroundOf(inst)->framebufferClearDisabled, "framebufferClearDisabled");
  if (stream->streamType == serialise::kStreamRead && inst->_hit.hitMask == 0) {
    avatar::avatarHit_meInitialiseHits(inst);
  }
  return 1;
}
DETIP_NATIVE(sub_821EFE58, backgroundInst_Serialise);

}  // namespace detip::native::background
