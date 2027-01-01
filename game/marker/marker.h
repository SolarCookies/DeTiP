#pragma once

// marker, native: the functions of the marker code that have native versions, by the source file they mirror. Each is
// marked with its guest symbol where it is defined.
//
// The execute functions make what a marker stands for when a level is set up, in the scene the level loads into; each
// takes its own marker type.

#include <cstdint>

#include "game/loc/loc_types.h"
#include "game/marker/marker_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::marker {

// marker_execute.cpp: the marker type execute table (0x82BF1818), a handler per type, null for none, which
// supportMarkerListExecute runs each marker of the scene's list through; the pinata game sets five of its entries
// (meInitSundry). Native only, the guest reads and writes the table inline.
using markerExecuteFunc = void (*)(marker_Common_Structure_s* marker, app::appScene_s* scene);
markerExecuteFunc* markerGetExecuteTable();
markerExecuteFunc markerTypeGetExecuteHandler(uint32_t type);

// marker_list.cpp
markerList_s* markerListAlloc(const uint8_t* aid);
int32_t markerStreamSourceExecute(const marker_StreamSource_Structure_s* marker, app::appScene_s* scene);
marker_Common_Structure_s* markerListGet(markerList_s* list, uint32_t id);
marker_Common_Structure_s* markerListGetFirst(markerList_s* list);
marker_Common_Structure_s* markerListGetNextOfType(markerList_s* list, marker_Common_Structure_s* marker, uint32_t type);

// marker_region.cpp
int32_t markerRegionExecute(const marker_Region_Structure_s* marker, app::appScene_s* scene);
int32_t markerRegionBoxExecute(const marker_RegionBox_Structure_s* marker, app::appScene_s* scene);

// marker_soundsource.cpp
int32_t markerSoundSourceExecute(const marker_SoundSource_Structure_s* marker, app::appScene_s* scene);

// marker_pinataplacetag.cpp
avatar::avatarInst_s* markerPinataPlaceTagExecute(const marker_PinataPlaceTag_Structure_s* marker, app::appScene_s* scene);

// marker_avatar.cpp
avatar::avatarInst_s* markerAvatarExecute(const marker_Avatar_Structure_s* marker, app::appScene_s* scene);
obj::objInst_s* markerAvatarParamsExecute(const marker_AvatarParams_Structure_s* marker, app::appScene_s* scene);
int32_t markerObjExecute(const marker_Obj_Structure_s* marker, app::appScene_s* scene);
int32_t locTextGetText(const loc::locText_s* loctext, const char* tag, const char16_t** string);

}  // namespace detip::native::marker
