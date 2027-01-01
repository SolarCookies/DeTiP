// The objparams records' member tables, scene family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::assets::objparams {

// clang-format off
namespace part_sceneControlObjParams_s {
using P = ::detip::native::scene::sceneControlObjParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(__objParameters.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(__objParameters.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(__objParameters.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(__objParameters.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(__objParameters.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(__objParameters.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(__objParameters.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(__objParameters.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(__objParameters.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(__objParameters.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(__objParameters.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(__objParameters.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(__objParameters.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(__objParameters.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(__objParameters.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(__objParameters.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(__objParameters.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(__objParameters.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(__objParameters.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(__objParameters.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(netsync, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(disablePause, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(disableNoControllerTest, kU32, 1, 192),
    DETIP_OBJPARAMS_MEMBER(unknown_C4, kHex, 4, 196),
    DETIP_OBJPARAMS_MEMBER(disableScreenSaver, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(unknown_CC, kZero, 4, 204),
};
}  // namespace part_sceneControlObjParams_s
extern const Part kPart_sceneControlObjParams_s{"sceneControlObjParams_s", sizeof(part_sceneControlObjParams_s::P), alignof(part_sceneControlObjParams_s::P), 208, 4, part_sceneControlObjParams_s::kMembers};
// clang-format on

}  // namespace detip::native::assets::objparams
