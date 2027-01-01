// The misc loader's kinds of the cursor (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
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

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

bool Appearance(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorAppearanceAsset_s look{};
  for (uint32_t t = 0; t < cursor::kCursorAppearanceTokens; ++t) {
    cursor::cursorAppearanceToken_s& token = look.tokens[t];
    for (uint32_t c = 0; c < cursor::kCursorAppearanceColours; ++c) {
      fields.Colour(Fields::Item("tokens", t, "colours"), token.colours[c], c);
    }
    fields.Read(Fields::Item("tokens", t, "goal"), token.goal);
    fields.Read(Fields::Item("tokens", t, "style"), token.style);
    fields.Read(Fields::Item("tokens", t, "oneColour"), token.oneColour);
  }
  fields.Read("ring", look.ring);
  return fields.Give(std::move(look), sizeof(look), out, problem);
}

bool Target(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorTargetParamsRecord_s target{};
  fields.Read("radius", target.radius);
  return fields.Give(std::move(target), sizeof(target), out, problem);
}

bool Marker(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorMarkerDesc_s desc{};
  fields.Read("helpMode", desc.helpMode);
  fields.Read("carryOffset", desc.carryOffset);
  fields.Read("tokenTags", desc.tokenTags);
  fields.Read("selectCue", desc.selectCue);
  fields.Read("putDownCue", desc.putDownCue);
  for (uint32_t t = 0; t < cursor::kMarkerTokens; ++t) {
    fields.Colour("colours", desc.colours[t], t);
  }
  for (uint32_t p = 0; p < 4; ++p) {
    fields.Colour("playerColours", desc.playerColours[p], p);
  }
  return fields.Give(std::move(desc), sizeof(desc), out, problem);
}

bool Camera(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorCameraParamsRecord_s camera{};
  fields.Read("avatarAid", camera.avatarAid);
  fields.Read("limitsAid", camera.limitsAid);
  fields.Read("tendScale", camera.tendScale);
  fields.Read("tendRate", camera.tendRate);
  fields.Read("paramsValue", camera.paramsValue);
  return fields.Give(std::move(camera), sizeof(camera), out, problem);
}

bool CameraLimits(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorCameraLimits_s limits{};
  fields.Read("distanceMin", limits.distanceMin);
  fields.Read("distanceDefault", limits.distanceDefault);
  fields.Read("distanceMax", limits.distanceMax);
  fields.Read("yawMin", limits.yawMin);
  fields.Read("yawDefault", limits.yawDefault);
  fields.Read("yawMax", limits.yawMax);
  fields.Read("heightMin", limits.heightMin);
  fields.Read("heightDefault", limits.heightDefault);
  fields.Read("heightMax", limits.heightMax);
  fields.Read("pitch", limits.pitch);
  return fields.Give(std::move(limits), sizeof(limits), out, problem);
}

bool Controls(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorControlsSchemeRecord_s scheme{};
  for (uint32_t i = 0; i < cursor::kCursorControlInputs; ++i) {
    cursor::cursorControlInput_s& input = scheme.inputs[i];
    fields.Read(Fields::Item("inputs", i, "kind"), input.kind);
    fields.Read(Fields::Item("inputs", i, "sensitivity"), input.sensitivity);
    fields.Read(Fields::Item("inputs", i, "inverted"), input.inverted);
    fields.Read(Fields::Item("inputs", i, "value"), input.value);
    fields.Read(Fields::Item("inputs", i, "scale"), input.scale);
  }
  return fields.Give(std::move(scheme), sizeof(scheme), out, problem);
}

bool ProjectedTexture(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorProjectedTextureParamsRecord_s params{};
  fields.Read("textureAid", params.textureAid);
  fields.Read("mode", params.mode);
  fields.Read("frames", params.frames);
  fields.Read("kind", params.kind);
  fields.Read("nearDistance", params.nearDistance);
  fields.Read("farDistance", params.farDistance);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool Shape(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorCookieCutterShape_s shape;
  const uint32_t count = fields.Count("records");
  for (uint32_t i = 0; i < count; ++i) {
    cursor::cursorCookieCutterShapeRecord_s record{};
    fields.Read(Fields::Item("records", i, "kind"), record.kind);
    if (record.kind == cursor::kCursorCookieCutterRecordEnd) {
      break;
    }
    fields.Read(Fields::Item("records", i, "x"), record.x);
    fields.Read(Fields::Item("records", i, "z"), record.z);
    shape.records.push_back(record);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(shape)) + BytesOf(shape.records);
  return fields.Give(std::move(shape), bytes, out, problem);
}

bool ToolClass(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorToolClassParamsRecord_s params{};
  fields.Read("targetMode", params.targetMode);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool ToolClassWateringCan(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorToolWateringCanClassParamsRecord_s params{};
  fields.Read("targetMode", params.targetMode);
  fields.Read("refillRateScale", params.refillRateScale);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool Tool(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorToolInstParamsRecord_s params{};
  fields.Read("skin", params.skin);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool ToolFertiliser(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorToolFertiliserInstParamsRecord_s params{};
  fields.Read("skin", params.skin);
  fields.Read("scale", params.scale);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool ToolPacket(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorToolPacketInstParamsRecord_s params{};
  fields.Read("skin", params.skin);
  fields.Read("smallScale", params.smallScale);
  fields.Read("smallGameScale", params.smallGameScale);
  fields.Read("bigScale", params.bigScale);
  fields.Read("bigGameScale", params.bigGameScale);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

bool ToolWateringCan(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cursor::cursorToolWateringCanInstParamsRecord_s params{};
  fields.Read("skin", params.skin);
  fields.Read("scale", params.scale);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"cursor appearance", Appearance},
    {"cursor target", Target},
    {"cursor marker", Marker},
    {"cursor camera", Camera},
    {"cursor camera limits", CameraLimits},
    {"cursor controls", Controls},
    {"cursor projected texture", ProjectedTexture},
    {"cursor shape", Shape},
    {"cursor tool class", ToolClass},
    {"cursor tool class watering can", ToolClassWateringCan},
    {"cursor tool", Tool},
    {"cursor tool fertiliser", ToolFertiliser},
    {"cursor tool packet", ToolPacket},
    {"cursor tool watering can", ToolWateringCan},
};

}  // namespace

std::span<const MiscKind> MiscKindsCursor() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
