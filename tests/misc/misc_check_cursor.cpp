// misc_check's kind checks of Cursor (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_controls.h"
#include "game/cursor/cursor_cookiecutter_types.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_netsync_types.h"
#include "game/cursor/cursor_tool/cursor_tool_fertiliser_types.h"
#include "game/cursor/cursor_tool/cursor_tool_packet_types.h"
#include "game/cursor/cursor_tool/cursor_tool_wateringcan_types.h"
#include "game/cursor/cursor_tool_types.h"
#include "game/cursor/cursor_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckCursorAppearance(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorAppearanceAsset_s*>(data);
  for (uint32_t t = 0; t < cursor::kCursorAppearanceTokens; ++t) {
    for (uint32_t i = 0; i < cursor::kCursorAppearanceColours; ++i) c.C(t * 44 + i * 4, r.tokens[t].colours[i], "colours");
    c.F32(t * 44 + 32, r.tokens[t].goal, "goal");
    c.U32(t * 44 + 36, r.tokens[t].style, "style");
    c.I32(t * 44 + 40, r.tokens[t].oneColour, "oneColour");
  }
  c.U32(88, r.ring, "ring");
  // The cookie cutter's view: the record's words as the console's 23 words.
  for (uint32_t i = 0; i < 23; ++i) c.U32(i * 4, r.Word(i), "cell word");
}

void CheckCursorTarget(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorTargetParamsRecord_s*>(data);
  c.F32(0, r.radius, "radius");
}

void CheckCursorMarker(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorMarkerDesc_s*>(data);
  c.I32(0, r.helpMode, "helpMode");
  c.F32(8, r.carryOffset, "carryOffset");
  for (uint32_t i = 0; i < cursor::kMarkerTokens; ++i) c.I32(0xC + i * 4, r.tokenTags[i], "tokenTags");
  c.T(0x14, 128, r.selectCue, "selectCue");
  c.T(0x94, 128, r.putDownCue, "putDownCue");
  for (uint32_t i = 0; i < cursor::kMarkerTokens; ++i) c.C(0x114 + i * 4, r.colours[i], "colours");
  for (uint32_t i = 0; i < 4; ++i) c.C(0x11C + i * 4, r.playerColours[i], "playerColours");
}

void CheckCursorCamera(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorCameraParamsRecord_s*>(data);
  c.T(0, 128, r.avatarAid, "avatarAid");
  c.T(0x80, 128, r.limitsAid, "limitsAid");
  c.F32(0x100, r.tendScale, "tendScale");
  c.F32(0x104, r.tendRate, "tendRate");
  c.F32(0x108, r.paramsValue, "paramsValue");
}

void CheckCursorCameraLimits(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorCameraLimits_s*>(data);
  const float* values[] = {&r.distanceMin, &r.distanceDefault, &r.distanceMax, &r.yawMin, &r.yawDefault, &r.yawMax, &r.heightMin, &r.heightDefault, &r.heightMax, &r.pitch};
  for (uint32_t i = 0; i < 10; ++i) c.F32(i * 4, *values[i], "limit");
}

void CheckCursorControls(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorControlsSchemeRecord_s*>(data);
  for (uint32_t i = 0; i < cursor::kCursorControlInputs; ++i) {
    c.U32(i * 20, r.inputs[i].kind, "kind");
    c.F32(i * 20 + 4, r.inputs[i].sensitivity, "sensitivity");
    c.U32(i * 20 + 8, r.inputs[i].inverted, "inverted");
    c.F32(i * 20 + 12, r.inputs[i].value, "value");
    c.F32(i * 20 + 16, r.inputs[i].scale, "scale");
  }
}

void CheckCursorProjectedTexture(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorProjectedTextureParamsRecord_s*>(data);
  c.T(0, 128, r.textureAid, "textureAid");
  c.U32(0x80, r.mode, "mode");
  c.F32(0x84, r.frames, "frames");
  c.I32(0x88, r.kind, "kind");
  c.F32(0x8C, r.nearDistance, "nearDistance");
  c.F32(0x90, r.farDistance, "farDistance");
}

void CheckCursorShape(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorCookieCutterShape_s*>(data);
  // cursorCookieCutterSetShape: records linked by their size (+0) up to one of kind 0 (+4).
  size_t n = 0;
  for (size_t at = 0; at + 16 <= c.Size() && c.Word(at + 4) != 0 && n < r.records.size(); ++n) {
    c.I32(at + 4, r.records[n].kind, "kind");
    c.F32(at + 8, r.records[n].x, "x");
    c.F32(at + 12, r.records[n].z, "z");
    if (c.Word(at) == 0) { ++n; break; }
    at += c.Word(at);
  }
  c.Count("records", n, r.records.size());
}

void CheckCursorToolClass(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorToolClassParamsRecord_s*>(data);
  c.I32(0, r.targetMode, "targetMode");
}

void CheckCursorToolClassWateringCan(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorToolWateringCanClassParamsRecord_s*>(data);
  c.I32(0, r.targetMode, "targetMode");
  c.F32(4, r.refillRateScale, "refillRateScale");
}

void CheckCursorTool(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorToolInstParamsRecord_s*>(data);
  c.I32(0, r.skin, "skin");
}

void CheckCursorToolFertiliser(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorToolFertiliserInstParamsRecord_s*>(data);
  c.I32(0, r.skin, "skin");
  c.F32(4, r.scale, "scale");
}

void CheckCursorToolPacket(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorToolPacketInstParamsRecord_s*>(data);
  c.I32(0, r.skin, "skin");
  c.F32(4, r.smallScale, "smallScale");
  c.F32(8, r.smallGameScale, "smallGameScale");
  c.F32(12, r.bigScale, "bigScale");
  c.F32(16, r.bigGameScale, "bigGameScale");
}

void CheckCursorToolWateringCan(Check& c, const void* data) {
  const auto& r = *static_cast<const cursor::cursorToolWateringCanInstParamsRecord_s*>(data);
  c.I32(0, r.skin, "skin");
  c.F32(4, r.scale, "scale");
}

constexpr KindCheck kChecks[] = {
    {"cursor appearance", CheckCursorAppearance},
    {"cursor target", CheckCursorTarget},
    {"cursor marker", CheckCursorMarker},
    {"cursor camera", CheckCursorCamera},
    {"cursor camera limits", CheckCursorCameraLimits},
    {"cursor controls", CheckCursorControls},
    {"cursor projected texture", CheckCursorProjectedTexture},
    {"cursor shape", CheckCursorShape},
    {"cursor tool class", CheckCursorToolClass},
    {"cursor tool class watering can", CheckCursorToolClassWateringCan},
    {"cursor tool", CheckCursorTool},
    {"cursor tool fertiliser", CheckCursorToolFertiliser},
    {"cursor tool packet", CheckCursorToolPacket},
    {"cursor tool watering can", CheckCursorToolWateringCan},
};

}  // namespace

std::span<const KindCheck> ChecksCursor() {
  return kChecks;
}

}  // namespace detip::tests::misc
