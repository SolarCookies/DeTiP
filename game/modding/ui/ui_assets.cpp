#include "game/modding/ui/ui_assets.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "fabric/content/components.h"
#include "fabric/names.h"
#include "game/modding/modding_species.h"
#include "game/modding/models/models.h"
#include "game/modding/things/thing_names.h"
#include "game/modding/variants/variant_assets.h"

namespace detip::native::modding::ui {

namespace {

using fabric::Same;
using fabric::ui::FindMember;
using fabric::ui::Json;
using fabric::ui::StagePiece;
using fabric::ui::TextMember;

// The classes of the game a mod's avatars are of, and the fabric's own kinds of asset, as this program names them
// (game/modding/names).
constexpr std::string_view kAvatarClass = "TiP/Avatar";
constexpr std::string_view kItemClass = "TiP/Item";
constexpr std::string_view kSignpostClass = "TiP/Signpost";
constexpr std::string_view kPatchClass = "AvatarPatch";
constexpr std::string_view kTagTarget = "tag";
constexpr std::string_view kPatternTarget = "pattern";

constexpr std::string_view kEmitter = "TiP/FxEmitter";
constexpr std::string_view kBone = "TiP/Bone";
constexpr std::string_view kLight = "TiP/Light";
constexpr std::string_view kModel = "TiP/Model";

constexpr const char* kAsItStarted = "Its colours and pictures are those the game started with: a change is seen after the next start.";

bool FlagMember(const Json& values, std::string_view name) {
  const Json* const value = FindMember(values, name);
  return value != nullptr && value->is_boolean() && value->get<bool>();
}

float NumberMember(const Json& values, std::string_view name) {
  const Json* const value = FindMember(values, name);
  return value != nullptr && value->is_number() ? value->get<float>() : 0.0f;
}

// One of the game's assets as a component names it, whole or without what the names of its type begin with.
std::string AssetNamed(const std::string& name, std::string_view prefix) { return name.empty() || name.starts_with("aid_") ? name : std::string(prefix) + name; }

fabric::ui::Vec3 ColourNamed(const std::string& text) {
  if (text.size() != 7 || text.front() != '#') {
    return {1.0f, 1.0f, 1.0f};
  }
  const unsigned long value = std::strtoul(text.c_str() + 1, nullptr, 16);
  const auto channel = [value](int shift) { return static_cast<float>(value >> shift & 0xFF) / 255.0f; };
  return {channel(16), channel(8), channel(0)};
}

const variants::Requirement* RequirementWith(std::string_view path, std::string variants::Requirement::*of) {
  const std::vector<variants::Requirement>& requirements = variants::LoadedVariantAssets().requirements;
  const auto found = std::ranges::find_if(requirements, [&](const variants::Requirement& one) { return Same(one.*of, path); });
  return found != requirements.end() ? &*found : nullptr;
}

SeenAsset SeenInLook(const variants::Requirement& requirement) { return {.seen = true, .tag = SpeciesTagOf(requirement.pinata), .look = requirement.path, .note = kAsItStarted}; }

// The pinata of the first requirement that has a pattern, else only the model the pattern is drawn over.
SeenAsset SeenInPattern(std::string_view path, const std::string& model) {
  if (const variants::Requirement* const worn = RequirementWith(path, &variants::Requirement::pattern)) {
    return SeenInLook(*worn);
  }
  return {.seen = true, .model = AssetNamed(model, "aid_model_"), .note = model.empty() ? "The game started without a Variant Requirement that has this pattern, so the pinata it is for isn't known." : "The game started without a Variant Requirement that has this pattern, so only the model it is for is seen."};
}

SeenAsset SeenPatched(const Json& values) {
  const std::string target = TextMember(values, "target");
  const Json* const keys = FindMember(values, "keys");
  const std::string key = keys != nullptr && keys->is_array() && !keys->empty() && keys->front().is_string() ? keys->front().get<std::string>() : std::string();
  SeenAsset seen = Same(target, kPatternTarget) ? SeenInPattern(key, {}) : SeenAsset{.seen = true, .tag = TagOfKey(target, key)};
  seen.seen = true;
  if (seen.tag != tags::kNoTag) {
    seen.note.clear();
  } else if (seen.note.empty()) {
    seen.note = key.empty() ? "It is put on nothing yet: give it a key." : "The game has nothing that is " + key + ".";
  }
  if (seen.tag != tags::kNoTag && keys != nullptr && keys->size() > 1) {
    seen.note = "It is seen on the first of what it is put on: " + key + ".";
  }
  return seen;
}

StagePiece EffectPiece(const Json& values) {
  const std::string name = TextMember(values, "emitter");
  if (name.contains('/')) {
    return {.note = name + " is an effect of a mod's, which the game can't play yet."};
  }
  if (!FlagMember(values, "active") || name.empty()) {
    return {.note = "It isn't active, so it plays nothing until something sets it to be."};
  }
  return {.kind = StagePiece::Kind::kEffect, .item = AssetNamed(name, "aid_fxemitter_")};
}

StagePiece ModelPiece(const Json& values) {
  const std::string model = TextMember(values, "model");
  if (model.empty()) {
    return {.note = "It names no model."};
  }
  return {.kind = StagePiece::Kind::kModel, .item = AssetNamed(model, "aid_model_"), .clip = AssetNamed(TextMember(values, "animation"), "aid_anim_"), .material = TextMember(values, "material")};
}

}  // namespace

SeenAsset SeenAs(std::string_view path, std::string_view type, const Json& values) {
  if (Same(type, kPatchClass)) {
    return SeenPatched(values);
  }
  if (Same(type, kItemClass)) {
    if (FlagMember(values, "hide_item")) {
      return {.seen = true, .alone = true};
    }
    return {.seen = true, .tag = things::TagNamed(TextMember(values, "tag"))};
  }
  if (Same(type, kSignpostClass)) {
    return {.seen = true, .note = "The game makes no signpost for it yet: only what is on it is seen."};
  }
  if (Same(type, kAvatarClass)) {
    return {.seen = true};
  }
  if (Same(type, variants::kRequirementType)) {
    const variants::Requirement* const loaded = variants::LoadedVariantAssets().FindRequirement(path);
    return loaded != nullptr ? SeenInLook(*loaded) : SeenAsset{.seen = true, .tag = SpeciesTagOf(TextMember(values, "pinata")), .note = "The game started without it, so its look is seen after the next start."};
  }
  if (Same(type, variants::kPaletteType)) {
    const variants::Requirement* const worn = RequirementWith(path, &variants::Requirement::palette);
    return worn != nullptr ? SeenInLook(*worn) : SeenAsset{.note = "No Variant Requirement the game started with has this palette."};
  }
  if (Same(type, variants::kPatternType)) {
    return SeenInPattern(path, TextMember(values, "model"));
  }
  if (Same(type, models::kModelType)) {
    const std::vector<models::MadeModel> made = models::ModelsMadeOf(path);
    return made.empty() ? SeenAsset{} : SeenAsset{.seen = true, .model = made.front().asset, .note = "It is as it was when the game started."};
  }
  return {};
}

StagePiece PieceOfComponent(std::string_view type, const Json& values) {
  if (Same(type, kEmitter)) {
    return EffectPiece(values);
  }
  if (Same(type, kModel)) {
    return ModelPiece(values);
  }
  if (Same(type, kBone)) {
    return {.kind = StagePiece::Kind::kBone, .item = TextMember(values, "bone"), .turns = FlagMember(values, "turns")};
  }
  if (Same(type, kLight)) {
    return {.kind = StagePiece::Kind::kLight, .colour = ColourNamed(TextMember(values, "colour")), .range = NumberMember(values, "range")};
  }
  const auto declared = fabric::content::FindComponentType(type);
  if (declared != nullptr && !declared->attach) {
    return {.note = std::string(type) + " is loaded, but the game doesn't show it yet."};
  }
  return {};
}

int32_t TagOfKey(std::string_view target, std::string_view key) { return Same(target, kTagTarget) ? things::TagNamed(key) : tags::kNoTag; }

bool PatternOf(std::string_view look, std::string_view target, std::string_view key) {
  const variants::Requirement* const worn = look.empty() || !Same(target, kPatternTarget) ? nullptr : variants::LoadedVariantAssets().FindRequirement(look);
  return worn != nullptr && Same(worn->pattern, key);
}

}  // namespace detip::native::modding::ui
