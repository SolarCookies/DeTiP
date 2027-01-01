// marker_avatar, native: the markers that place an object when a level loads: an avatar (avatar params built from the
// marker), an avatar by its params asset, and an entitySceneControlFx (its params built from the marker). Each made
// object that the marker asks to create locally in a network game is flagged to sync.
//
// It also holds locTextGetText, which the source file map puts here (it belongs to the loc module).

#include <cstring>

#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/marker/marker.h"
#include "game/marker/marker_pending.h"
#include "game/marker/marker_support.h"
#include "game/obj/obj.h"
#include "core/native.h"

namespace detip::native::marker {

namespace {

// The classes the markers make (objDefId_e): an avatar and entitySceneControlFx.
constexpr int32_t kObjDefIdAvatar = obj::kDefIdAvatar;
constexpr int32_t kObjDefIdSceneControlFx = 17;

constexpr const char* kFormatObjDefId = "objDefId_%s";      // 0x82121C2C
constexpr const char* kEmptyString = "";                    // 0x820A0E08
constexpr const char* kTextBackgroundProp = "background_prop";  // 0x82119F64

// The bytes of an asset name.
constexpr uint32_t kAssetNameSize = 128;

// The class's definition id printed into the params' class id.
void PrintObjDefId(obj::objParams_s* params, int32_t defId) {
  libcmt::sprintf_s(params->classId, obj::kObjParamsTextSize, kFormatObjDefId, obj::objDefGetClassName(defId));
}

// The marker's placement (position, rotation and scale) into avatar params.
void PlaceAvatar(avatar::avatarParams_s* params, const marker_Common_Structure_s& marker) {
  params->position = marker.pos;
  params->rotation = marker.pyr;
  params->scale = marker.scale;
}

// avatarParams_s with the room avatarParamsInit fills in the original's frame.
struct AvatarParamsRoom {
  avatar::avatarParams_s params;
  uint8_t rest[avatar::kAvatarParamsRoom - sizeof(avatar::avatarParams_s)];
};

}  // namespace

// markerAvatarExecute(marker, scene): an avatar made from the marker: avatar params for the avatar class with the
// marker's placement and ids, its model aid when the asset exists (null when the marker names a model that does not),
// the model override, and the animation aids. The avatar is flagged as made from a marker, as a background prop (not
// added to the tick tree) when it has no animation and its model's name holds "background_prop", and with the two
// switches the marker asks for. The new avatar (or null).
avatar::avatarInst_s* markerAvatarExecute(const marker_Avatar_Structure_s* marker, app::appScene_s* scene) {
  AvatarParamsRoom room{};
  avatar::avatarParams_s* params = &room.params;
  avatar::avatarParamsInit(params);
  PrintObjDefId(&params->objParams, kObjDefIdAvatar);
  params->objParams.scene = scene;
  params->markerUniqueId = marker->common.uniqueId;
  params->markerChildId = marker->common.childId;
  PlaceAvatar(params, marker->common);
  if (AidSet(marker->modelAid)) {
    if (asset::assetDbExists(marker->modelAid) == 0) {
      return nullptr;
    }
    avatar::avatarParamsSetModelAid(params, marker->modelAid);
    if (marker->modelOverride != 0) {
      params->shadowType = static_cast<int32_t>(marker->modelOverride);
    }
  }
  if (AidSet(marker->animAid)) {
    CopyAid(params->animAid, marker->animAid);
  }
  if (AidSet(marker->animEventsAid) && asset::assetDbExists(marker->animEventsAid) != 0) {
    CopyAid(params->animName, marker->animEventsAid);
  }
  avatar::avatarInst_s* inst = reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(&params->objParams));
  if (inst == nullptr) {
    return nullptr;
  }
  *avatar::avatarInstGetCreatedFromMarker(inst) = 1;
  FlagNetSync(&marker->common, AsObjInst(inst));
  if (!AidSet(marker->animAid)) {
    char* buffer = asset::assetDbGetNameBuffer();
    const char* name = asset::assetDbFindByHash(buffer, marker->modelAid) != 0 ? buffer : kEmptyString;
    if (std::strstr(name, kTextBackgroundProp) != nullptr) {
      *avatar::avatarInstGetNotAddedToTickTree(inst) = 1;
    }
  }
  if (marker->alwaysVisible != 0) {
    *avatar::avatarInstGetDrawFlags(inst) = *avatar::avatarInstGetDrawFlags(inst) | avatar::kDrawFlagAlwaysVisible;
  }
  if (marker->dontAnimateWhenCulled != 0) {
    *avatar::avatarInstGetDontAnimateWhenCulled(inst) = 1;
  }
  return inst;
}
DETIP_NATIVE(sub_82241130, markerAvatarExecute);

// markerAvatarParamsExecute(marker, scene): an object made from a duplicate of the params asset the marker's aid names
// (by the stats aid of its name), with the marker's placement, scene and ids; the duplicate is freed after. The new
// object, or null when there is no such asset.
obj::objInst_s* markerAvatarParamsExecute(const marker_AvatarParams_Structure_s* marker, app::appScene_s* scene) {
  uint8_t statsAid[kAidSize];
  char name[kAssetNameSize];
  asset::assetIdGetNameCopy(name, marker->aid);
  asset::statsCommonGetStatsAidFromTag(name, statsAid);
  obj::objParams_s* duplicate = obj::objParamsAssetOpenDuplicate(statsAid);
  if (duplicate == nullptr) {
    return nullptr;
  }
  // A marker's params asset holds avatar params.
  avatar::avatarParams_s* params = reinterpret_cast<avatar::avatarParams_s*>(duplicate);
  PlaceAvatar(params, marker->common);
  params->objParams.scene = scene;
  params->markerUniqueId = marker->common.uniqueId;
  params->markerChildId = marker->common.childId;
  obj::objInst_s* inst = obj::objFactoryNewInstX(&params->objParams);
  FlagNetSync(&marker->common, inst);
  gl::glMemFree(params);
  return inst;
}
DETIP_NATIVE(sub_822413B0, markerAvatarParamsExecute);

// markerObjExecute(marker, scene): an entitySceneControlFx made from its params with the marker's two aids, placement
// and further values; nothing without the first aid. The params' bytes the marker does not set (but objParamsInit's) are
// left as the original's frame had them, natively cleared. Always 0.
int32_t markerObjExecute(const marker_Obj_Structure_s* marker, app::appScene_s* scene) {
  if (!AidSet(marker->aid)) {
    return 0;
  }
  entity::entitySceneControlFxParams_s params{};
  obj::objParamsInit(&params.objParams);
  params.objParams.size = static_cast<uint16_t>(sizeof(params));  // 304 on the guest
  PrintObjDefId(&params.objParams, kObjDefIdSceneControlFx);
  params.objParams.scene = scene;
  CopyAid(params.aid, marker->aid);
  CopyAid(params.secondAid, marker->secondAid);
  params.unknown_F0 = marker->unknown_50;
  params.unknown_BC[1] = 0;
  params.unknown_BC[0] = 0;
  params.unknown_BC[2] = 0;
  for (int i = 0; i < 4; ++i) {
    params.unknown_114[i] = marker->unknown_54[i];
  }
  params.position = marker->common.pos;
  params.rotation = marker->common.pyr;
  for (int i = 0; i < 3; ++i) {
    params.unknown_108[i] = marker->unknown_40[i];
  }
  params.unknown_EC = marker->unknown_4C;
  params.scale = marker->common.scale;
  for (int i = 0; i < 3; ++i) {
    params.unknown_124[i] = marker->unknown_64[i];
  }
  FlagNetSync(&marker->common, obj::objFactoryNewInstX(&params.objParams));
  return 0;
}
DETIP_NATIVE(sub_82241490, markerObjExecute);

// locTextGetText(loctext, tag, string): the string of a tag in an open loctext asset. A tag listed in the asset's
// collision table maps to its id, any other tag uses its hash as the id (locTextGetTagId); the line of that id is
// looked up (locStringGetString, which writes its text or the missing string to *string). The id when found, else -1.
// (The original returns the r4 locStringGetString leaves, which it never changes: the id passed.) On the console it
// also took the string blob meGetStringFromTagInOpenAsset set up; the record's lines are searched instead.
int32_t locTextGetText(const loc::locText_s* loctext, const char* tag, const char16_t** string) {
  const uint32_t id = loc::locTextGetTagId(loctext, tag);
  if (loc::locStringGetString(loctext, id, string) == 0) {
    return -1;
  }
  return static_cast<int32_t>(id);
}
DETIP_NATIVE(sub_82241050, locTextGetText);

}  // namespace detip::native::marker
