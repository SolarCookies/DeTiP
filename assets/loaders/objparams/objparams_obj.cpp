// The objparams records' member tables, obj family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
#include "game/obj/obj_params_unbuilt_types.h"

namespace detip::native::assets::objparams {

// clang-format off
namespace part_entityAvatarTestMoveDataParams_s {
using P = ::detip::native::obj::entityAvatarTestMoveDataParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(aid, kAid, 1, 0),
};
}  // namespace part_entityAvatarTestMoveDataParams_s
extern const Part kPart_entityAvatarTestMoveDataParams_s{"entityAvatarTestMoveDataParams_s", sizeof(part_entityAvatarTestMoveDataParams_s::P), alignof(part_entityAvatarTestMoveDataParams_s::P), 8, 1, part_entityAvatarTestMoveDataParams_s::kMembers};

namespace part_entitySceneControlPinataGardenFeatureEditorParams_s {
using P = ::detip::native::obj::entitySceneControlPinataGardenFeatureEditorParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(base.netsync, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(base.disablePause, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(base.disableNoControllerTest, kU32, 1, 192),
    DETIP_OBJPARAMS_MEMBER(base.unknown_C4, kZero, 4, 196),
    DETIP_OBJPARAMS_MEMBER(base.disableScreenSaver, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(base.unknown_CC, kZero, 4, 204),
    DETIP_OBJPARAMS_MEMBER(values, kF32, 10, 208),
};
}  // namespace part_entitySceneControlPinataGardenFeatureEditorParams_s
extern const Part kPart_entitySceneControlPinataGardenFeatureEditorParams_s{"entitySceneControlPinataGardenFeatureEditorParams_s", sizeof(part_entitySceneControlPinataGardenFeatureEditorParams_s::P), alignof(part_entitySceneControlPinataGardenFeatureEditorParams_s::P), 248, 4, part_entitySceneControlPinataGardenFeatureEditorParams_s::kMembers};

namespace part_entitySceneControlPinataMateMiniGameEditorParams_s {
using P = ::detip::native::obj::entitySceneControlPinataMateMiniGameEditorParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.objParamsAid, kRuntime, 8, 0),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.size, kSize, 1, 8),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.tag, kChar, 64, 10),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.classId, kChar, 64, 74),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.unknown_8A, kZero, 2, 138),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.scene, kRuntime, 4, 140),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.useParams, kI32, 1, 144),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.createdLocally, kI32, 1, 148),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.id.id, kU16, 1, 152),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.id.key, kU8, 1, 154),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.id.unknown_03, kZero, 1, 155),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.id.save, kU8, 1, 156),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.id.unknown_05, kZero, 1, 157),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.idParams.unknown_0E, kZero, 2, 158),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.netSyncParams.properties, kU32, 1, 160),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.netSyncParams.dirtyFlags, kU32, 1, 164),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.netSyncParams.doProperties, kU32, 1, 168),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.netSyncParams.updateDelayTimerDefault, kF32, 1, 172),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.netSyncParams.updateForcedTimerDefault, kF32, 1, 176),
    DETIP_OBJPARAMS_MEMBER(base.__objParameters.unknown_B4, kZero, 4, 180),
    DETIP_OBJPARAMS_MEMBER(base.netsync, kU32, 1, 184),
    DETIP_OBJPARAMS_MEMBER(base.disablePause, kU32, 1, 188),
    DETIP_OBJPARAMS_MEMBER(base.disableNoControllerTest, kU32, 1, 192),
    DETIP_OBJPARAMS_MEMBER(base.unknown_C4, kHex, 4, 196),
    DETIP_OBJPARAMS_MEMBER(base.disableScreenSaver, kU32, 1, 200),
    DETIP_OBJPARAMS_MEMBER(base.unknown_CC, kZero, 4, 204),
    DETIP_OBJPARAMS_MEMBER(aid, kAid, 1, 208),
};
}  // namespace part_entitySceneControlPinataMateMiniGameEditorParams_s
extern const Part kPart_entitySceneControlPinataMateMiniGameEditorParams_s{"entitySceneControlPinataMateMiniGameEditorParams_s", sizeof(part_entitySceneControlPinataMateMiniGameEditorParams_s::P), alignof(part_entitySceneControlPinataMateMiniGameEditorParams_s::P), 216, 4, part_entitySceneControlPinataMateMiniGameEditorParams_s::kMembers};
// clang-format on

}  // namespace detip::native::assets::objparams
