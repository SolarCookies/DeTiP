// marker_pinataplacetag, native: the marker that places a pinata (or other tagged object) by its tag when a level
// loads, at the marker's position and rotation, with the tag's garden budget lifted for the placement.

#include "game/loc/loc.h"
#include "game/marker/marker.h"
#include "game/marker/marker_pending.h"
#include "game/marker/marker_support.h"
#include "game/modding/worlds/level_load.h"
#include "game/tags/tags.h"
#include "core/native.h"

namespace detip::native::marker {

namespace {

// The serialise manager's stage from which a save is being loaded.
constexpr int32_t kStageLoadingSave = 2;

// gardenBudgetSetException(1, 46) clears the exception.
constexpr int32_t kBudgetNoneTag = 1;
constexpr int32_t kBudgetNoneClass = 46;

// Two unusable tags the marker places a stand in for, and the stand ins.
constexpr int32_t kTagReplaced1027 = 1027;
constexpr int32_t kTagStandIn1013 = 1013;
constexpr int32_t kTagReplaced1073 = 1073;
constexpr int32_t kTagStandIn1071 = 1071;

// The tags particular gardens leave out: the tutorial's two, one of the just for fun gardens', and one placed only in
// the first two languages.
constexpr int32_t kTagTutorialFirst = 2168;
constexpr int32_t kTagTutorialLast = 2169;
constexpr int32_t kTagJustForFun = 859;
constexpr int32_t kTagLanguageLimited = 2172;
constexpr uint32_t kLanguagesWithLimitedTag = 2;

// The tag the marker places into tag: a usable one as it is, two unusable ones as a stand in; false for none.
bool PlaceableTag(int32_t& tag) {
  if (support::supportPinataTagIsUsable(tag) != 0) {
    return true;
  }
  if (tag == kTagReplaced1027) {
    tag = kTagStandIn1013;
    return true;
  }
  if (tag == kTagReplaced1073) {
    tag = kTagStandIn1071;
    return true;
  }
  return false;
}

// Whether the garden being loaded leaves the tag out: every tag in a load from a save (the save has it already), the
// tutorial's tags in the tutorial garden, its tag in a just for fun garden, and the language limited tag unless the
// language is 0 or 1.
bool IsLeftOut(bool fromSave, int32_t tag) {
  if (fromSave) {
    return true;
  }
  if (player::playerInstGetTutorialFlag() != 0 && !(tags::BehaviourTag(tag) < kTagTutorialFirst) && !(tags::BehaviourTag(tag) > kTagTutorialLast)) {
    return true;
  }
  if (player::playerInstGetJustForFunFlag() != 0 && tag == kTagJustForFun) {
    return true;
  }
  return tag == kTagLanguageLimited && !(loc::locMainGetWorkspace().language < kLanguagesWithLimitedTag);
}

}  // namespace

// markerPinataPlaceTagExecute(marker, scene): the marker's tag placed at its position and rotation; the placed avatar,
// flagged for network sync when the marker asks, or null when nothing was placed.
//
// Natively a mod's marker (docs/native_fabric_worlds.md 2.2) places its object in a loaded garden too, and flags it as
// made from a marker, as the avatar markers do theirs, so no save has it.
avatar::avatarInst_s* markerPinataPlaceTagExecute(const marker_PinataPlaceTag_Structure_s* marker, app::appScene_s* scene) {
  const bool ofMod = marker->common.addedByMod != 0;
  const bool fromSave = !ofMod && !(serialise::serialiseManagerGetStage() < kStageLoadingSave);
  int32_t tag = marker->tag;
  const mlVec pos = marker->common.pos;
  const mlRot_s rot = marker->common.pyr;
  if (!PlaceableTag(tag) || IsLeftOut(fromSave, tag)) {
    return nullptr;
  }
  garden::gardenBudgetSetException(tag, support::supportPinataTagClassify(tag));
  avatar::avatarInst_s* avatar = spawn::spawn_supportPinataCreateGeneral(scene, &pos, &rot, marker->common.scale, tag, 1.0f, 0u);
  garden::gardenBudgetSetException(kBudgetNoneTag, kBudgetNoneClass);
  FlagNetSync(&marker->common, AsObjInst(avatar));
  if (ofMod && avatar != nullptr) {
    *avatar::avatarInstGetCreatedFromMarker(avatar) = 1;
    modding::worlds::DressByEdit(*marker, *avatar);
  }
  return avatar;
}
DETIP_NATIVE(sub_824F9188, markerPinataPlaceTagExecute);

}  // namespace detip::native::marker
