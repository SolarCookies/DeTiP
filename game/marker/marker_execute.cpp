// marker_execute, native: the marker type execute table (0x82BF1818), a handler per marker type, which
// supportMarkerListExecute runs each marker of the scene's list through as the scene is set up. The guest table holds
// the execute functions of marker_avatar, marker_list, marker_region and marker_soundsource (each taking its own
// type's marker) and a function that does nothing (0x825CE718) for the camera start and camera move markers; the
// pinata game clears four entries and sets the place tag markers' (meInitSundry).

#include "game/marker/marker.h"
#include "game/modding/worlds/level_load.h"

namespace detip::native::marker {

namespace {

// The handlers as the table calls them: the marker and the scene, the execute function's answer dropped.
void AvatarExecute(marker_Common_Structure_s* marker, app::appScene_s* scene) {
  const marker_Avatar_Structure_s* const own = markerAs<marker_Avatar_Structure_s>(marker);
  const avatar::avatarInst_s* const made = markerAvatarExecute(own, scene);
  if (made != nullptr && own->dressedByEdit != 0) {
    modding::worlds::DressByEdit(*own, *made);  // native only
  }
}

void SoundSourceExecute(marker_Common_Structure_s* marker, app::appScene_s* scene) {
  markerSoundSourceExecute(markerAs<marker_SoundSource_Structure_s>(marker), scene);
}

void RegionExecute(marker_Common_Structure_s* marker, app::appScene_s* scene) {
  markerRegionExecute(markerAs<marker_Region_Structure_s>(marker), scene);
}

void ObjExecute(marker_Common_Structure_s* marker, app::appScene_s* scene) {
  markerObjExecute(markerAs<marker_Obj_Structure_s>(marker), scene);
}

void RegionBoxExecute(marker_Common_Structure_s* marker, app::appScene_s* scene) {
  markerRegionBoxExecute(markerAs<marker_RegionBox_Structure_s>(marker), scene);
}

void AvatarParamsExecute(marker_Common_Structure_s* marker, app::appScene_s* scene) {
  markerAvatarParamsExecute(markerAs<marker_AvatarParams_Structure_s>(marker), scene);
}

void StreamSourceExecute(marker_Common_Structure_s* marker, app::appScene_s* scene) {
  markerStreamSourceExecute(markerAs<marker_StreamSource_Structure_s>(marker), scene);
}

// The guest's rex_Null_825CE718: nothing.
void NullExecute(marker_Common_Structure_s* marker, app::appScene_s* scene) {
}

// The table as the image holds it, by marker type.
markerExecuteFunc g_executes[kMarkerTypeCount] = {
    nullptr,              // 0 Null
    nullptr,              // 1 Dummy
    nullptr,              // 2 Player
    AvatarExecute,        // 3 Avatar, markerAvatarExecute 0x82241130
    nullptr,              // 4 Actor
    nullptr,              // 5 Weapon
    SoundSourceExecute,   // 6 SoundSource, markerSoundSourceExecute 0x82241A88
    RegionExecute,        // 7 Region, markerRegionExecute 0x82241950
    ObjExecute,           // 8 Emitter, markerObjExecute 0x82241490
    nullptr,              // 9
    nullptr,              // 10
    NullExecute,          // 11 CameraStart
    RegionBoxExecute,     // 12 RegionBox, markerRegionBoxExecute 0x822419F8
    AvatarParamsExecute,  // 13 AvatarParams, markerAvatarParamsExecute 0x822413B0
    StreamSourceExecute,  // 14, markerStreamSourceExecute 0x822416A0
    nullptr, nullptr, nullptr, nullptr,
    NullExecute,          // 19 CameraMoveTo
};

}  // namespace

markerExecuteFunc* markerGetExecuteTable() {
  return g_executes;
}

markerExecuteFunc markerTypeGetExecuteHandler(uint32_t type) {
  return type < kMarkerTypeCount ? g_executes[type] : nullptr;
}

}  // namespace detip::native::marker
