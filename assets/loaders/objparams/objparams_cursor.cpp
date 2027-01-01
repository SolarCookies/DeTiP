// The objparams records' member tables, cursor family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
#include "game/cursor/cursor_types.h"

namespace detip::native::assets::objparams {

// clang-format off
namespace part_cursorParams_s {
using P = ::detip::native::cursor::cursorParams_s;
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
    DETIP_OBJPARAMS_MEMBER(controlsType, kU32, 1, 208),
    DETIP_OBJPARAMS_MEMBER(stickCurves, kF32, 20, 212),
    DETIP_OBJPARAMS_MEMBER(unknown_124, kHex, 52, 292),
    DETIP_OBJPARAMS_MEMBER(cameraAid, kChar, 128, 344),
    DETIP_OBJPARAMS_MEMBER(targetParams, kChar, 128, 472),
    DETIP_OBJPARAMS_MEMBER(markerParams, kChar, 128, 600),
    DETIP_OBJPARAMS_MEMBER(suck, kF32, 1, 728),
    DETIP_OBJPARAMS_MEMBER(snapAngle, kF32, 1, 732),
    DETIP_OBJPARAMS_MEMBER(suckDistance, kF32, 1, 736),
    DETIP_OBJPARAMS_MEMBER(speed, kF32, 1, 740),
    DETIP_OBJPARAMS_MEMBER(boostScale, kF32, 1, 744),
    DETIP_OBJPARAMS_MEMBER(turboRingScale, kF32, 1, 748),
    DETIP_OBJPARAMS_MEMBER(defaultTool, kU32, 1, 752),
    DETIP_OBJPARAMS_MEMBER(defaultToolSub, kU32, 1, 756),
    DETIP_OBJPARAMS_MEMBER(toolCurve, kF32, 10, 760),
    DETIP_OBJPARAMS_MEMBER(toolOpenTime, kF32, 1, 800),
    DETIP_OBJPARAMS_MEMBER(offsetMin, kF32, 1, 804),
    DETIP_OBJPARAMS_MEMBER(offsetHeight, kF32, 1, 808),
    DETIP_OBJPARAMS_MEMBER(offsetDistance, kF32, 1, 812),
    DETIP_OBJPARAMS_MEMBER(unknown_330, kHex, 8, 816),
    DETIP_OBJPARAMS_MEMBER(repeatDelay, kF32, 1, 824),
    DETIP_OBJPARAMS_MEMBER(tutorialSpeed, kF32, 1, 828),
    DETIP_OBJPARAMS_MEMBER(tether, kF32, 1, 832),
    DETIP_OBJPARAMS_MEMBER(couch, kU32, 1, 836),
    DETIP_OBJPARAMS_MEMBER(user, kI8, 1, 840),
    DETIP_OBJPARAMS_MEMBER(unknown_349, kZero, 3, 841),
    DETIP_OBJPARAMS_MEMBER(userData, kI32, 1, 844),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.shapeAid, kChar, 128, 848),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.outlineAid, kChar, 128, 976),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.blendColour, kU32, 1, 1104),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.cellCount, kI32, 1, 1108),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.unknown_108, kHex, 24, 1112),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.flightReach, kF32, 1, 1136),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.flightClose, kF32, 1, 1140),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.risingKeys, kF32, 10, 1144),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.risingTime.least, kF32, 1, 1184),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.risingTime.offset, kF32, 1, 1188),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.risingTime.end, kF32, 1, 1192),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.flyingKeys, kF32, 10, 1196),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.flyingTime.least, kF32, 1, 1236),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.flyingTime.offset, kF32, 1, 1240),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.flyingTime.end, kF32, 1, 1244),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.landingKeys, kF32, 10, 1248),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.landingTime.least, kF32, 1, 1288),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.landingTime.offset, kF32, 1, 1292),
    DETIP_OBJPARAMS_MEMBER(cookieCutter.landingTime.end, kF32, 1, 1296),
    DETIP_OBJPARAMS_MEMBER(playerSlot, kU32, 1, 1300),
    DETIP_OBJPARAMS_MEMBER(inGarden, kU32, 1, 1304),
    DETIP_OBJPARAMS_MEMBER(unknown_51C, kZero, 4, 1308),
};
}  // namespace part_cursorParams_s
extern const Part kPart_cursorParams_s{"cursorParams_s", sizeof(part_cursorParams_s::P), alignof(part_cursorParams_s::P), 1312, 4, part_cursorParams_s::kMembers};
// clang-format on

}  // namespace detip::native::assets::objparams
