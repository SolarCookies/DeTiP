// garden_feature, native: a garden's features (stage 1 game/garden/garden_feature.cpp): what a garden feature asset
// lists, copied out of the asset one by one, and the happy meter event the feature callbacks start and end.

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden.h"
#include "game/garden/garden_feature_types.h"
#include "game/garden/garden_items_pending.h"
#include "game/garden/garden_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"

namespace detip::native::garden {

using namespace support;

namespace {

// The blocks a feature list grows by.
constexpr int32_t kFeatureListGrowth = 20;

// The happy meter messages (objMsgId_PinataActor_HappyMeterEvent, 12 bytes, and
// objMsgId_PinataActor_HappyMeterRemoveAllEventsWithIdEarly, 8 bytes), with the feature's event id and value.
constexpr uint32_t kMsgHappyMeterEvent = 517;
constexpr uint32_t kMsgHappyMeterRemoveAllEventsWithIdEarly = 518;
constexpr uint32_t kHappyMeterEventFeature = 48;
constexpr int32_t kHappyMeterEventFeatureValue = 32000;

struct happyMeterEventMsg_s {
  obj::objMsg_s header;
  uint32_t event;
  int32_t value;
};

struct happyMeterRemoveMsg_s {
  obj::objMsg_s header;
  uint32_t event;
};

// Each pinata actor of the garden's scene (the scene's actor list, linked through each actor's node just past its
// avatar) handed to visit.
template <typename Visit>
void ForEachActor(const gardenMain_s* garden, Visit visit) {
  for (ds::dsLinkedListNode_s* node = garden->scene->obj.actorListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    visit(avatar::avatarInstFromSceneListNode(node));
  }
}

}  // namespace

// gardenFeatureInstAlloc(aid): the features of the garden feature asset aid, each copied into an allocation of its
// own, or an empty list without one. The asset is the loader's record (gardenFeatureAsset_s, garden_feature_types.h),
// its features before the Null one that ended them on the console, where the original stepped through the asset by each
// feature's sizeOf.
//
// Retail quirk: the original walks the asset's data without testing that it opened; natively a missing asset leaves
// the list empty.
gardenFeatureInst_s* gardenFeatureInstAlloc(const char* aid) {
  gardenFeatureInst_s* inst = static_cast<gardenFeatureInst_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(gardenFeatureInst_s))));
  inst->currentFeatureIndex = 0;
  ds::dsList2ConstructX(&inst->featureList, static_cast<int32_t>(sizeof(gardenFeatureListEntry_s)), kFeatureListGrowth, 0);
  if (aid == nullptr) {
    return inst;
  }
  const auto* asset = static_cast<const gardenFeatureAsset_s*>(asset::assetManOpen(aid));
  if (asset == nullptr) {
    return inst;
  }
  for (const gardenFeature_s& feature : asset->features) {
    gardenFeatureListEntry_s* entry = static_cast<gardenFeatureListEntry_s*>(ds::dsList2Insert(&inst->featureList));
    gardenFeature_s* copy = static_cast<gardenFeature_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(gardenFeature_s))));
    *copy = feature;
    entry->feature = copy;
    entry->userData = nullptr;
  }
  asset::assetManCloseData(asset);
  return inst;
}
DETIP_NATIVE(sub_824DE5A0, gardenFeatureInstAlloc);

// gardenFeatureInstFree(features): every feature copy freed from the last one down, then the list and the features.
void gardenFeatureInstFree(gardenFeatureInst_s* features) {
  ds::dsList2_s& list = features->featureList;
  while (list.top != list.base) {
    uint8_t* last = list.top.get() - list.blockSize;
    gardenFeatureListEntry_s* entry = reinterpret_cast<gardenFeatureListEntry_s*>(last);
    gl::glMemFree(entry->feature);
    entry->feature = nullptr;
    if (entry->userData != nullptr) {
      gl::glMemFree(entry->userData);
      entry->userData = nullptr;
    }
    ds::dsList2RemoveBlock(&list, last);
  }
  ds::dsList2Destruct(&list);
  gl::glMemFree(features);
}
DETIP_NATIVE(sub_824DE6A8, gardenFeatureInstFree);

// gardenFeatureHappyMeterEventStart(garden) (name proposed): every pinata actor of the garden's scene gets a happy
// meter event of the feature kind (48) with a value of 32000. A feature callback (the table at 820E6528).
void gardenFeatureHappyMeterEventStart(gardenMain_s* garden) {
  ForEachActor(garden, [](avatar::avatarInst_s* actor) {
    happyMeterEventMsg_s msg;
    obj::objMsgInit(&msg.header, kMsgHappyMeterEvent);
    msg.event = kHappyMeterEventFeature;
    msg.value = kHappyMeterEventFeatureValue;
    SendMessage(&actor->objectInstance, &msg.header);
  });
}
DETIP_NATIVE(sub_824DE778, gardenFeatureHappyMeterEventStart);

// gardenFeatureHappyMeterEventEnd(garden) (name proposed): every pinata actor of the garden's scene drops its happy
// meter events of the feature kind (48) early. The callback after gardenFeatureHappyMeterEventStart.
void gardenFeatureHappyMeterEventEnd(gardenMain_s* garden) {
  ForEachActor(garden, [](avatar::avatarInst_s* actor) {
    happyMeterRemoveMsg_s msg;
    obj::objMsgInit(&msg.header, kMsgHappyMeterRemoveAllEventsWithIdEarly);
    msg.event = kHappyMeterEventFeature;
    SendMessage(&actor->objectInstance, &msg.header);
  });
}
DETIP_NATIVE(sub_824DE7E0, gardenFeatureHappyMeterEventEnd);

}  // namespace detip::native::garden
