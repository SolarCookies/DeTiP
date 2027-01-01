#include "game/modding/things/thing_maker.h"

#include <algorithm>
#include <deque>
#include <format>
#include <map>
#include <optional>
#include <utility>

#include "assets/asset_made.h"
#include "fabric/content/content.h"
#include "fabric/content/localisation.h"
#include "fabric/fabric.h"
#include "game/asset/asset_pending.h"
#include "game/modding/modding_pictures.h"
#include "game/modding/things/thing_defaults.h"
#include "game/modding/things/thing_model.h"
#include "game/modding/things/thing_names.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::modding::things {

namespace {

constexpr std::string_view kTextType = "aid_loctext_";

// The mods as the registry names them: it keeps their addresses.
const tags::ModInfo* RegistryMod(const fabric::ModInfo& mod) {
  static std::deque<tags::ModInfo> mods;
  const auto found = std::ranges::find(mods, mod.name_space, &tags::ModInfo::name);
  return found != mods.end() ? &*found : &mods.emplace_back(tags::ModInfo{.name = mod.name_space, .version = mod.version});
}

}  // namespace

std::optional<tags::ModTag> TagFor(const Thing& thing) {
  static std::map<std::string, std::string> paths;  // the assets by the keys they took, lower case
  const fabric::ModInfo* const mod = fabric::FindLoadedMod(thing.mod);
  if (mod == nullptr || mod->name_space.empty()) {
    fabric::Error(thing.mod, thing.path, "it can't be made: its mod has no namespace to name it with");
    return std::nullopt;
  }
  const std::string key = std::format("{}:{}", mod->name_space, thing.tag);
  if (const auto [other, added] = paths.try_emplace(Lowered(key), thing.path); !added) {
    fabric::Error(thing.mod, thing.path, "tag \"{}\" is also in {}: a mod names each {} once", thing.tag, other->second, ClassOf(thing.tagClass).word);
    return std::nullopt;
  }
  return tags::ModTag{.key = key, .tagClass = thing.tagClass, .mod = RegistryMod(*mod), .base = thing.base, .groups = thing.groups};
}

std::vector<uint8_t> BytesOf(std::string_view text) {
  return {text.begin(), text.end()};
}

bool ThingMaker::ReadRecord(int32_t tag, StatsRecord& record) const {
  std::string why;
  if (!record.Read(assets::ReadAsset(StatsAssetOf(tag), &why).Text(), &why)) {
    Error("it can't be made: {}: {}", StatsAssetOf(tag), why);
    return false;
  }
  return true;
}

bool ThingMaker::StartRecord() {
  if (!HasBase()) {
    stats_ = ClassRecord(thing_.tagClass);
  } else if (!ReadRecord(thing_.base, stats_)) {
    return false;
  }
  body_ = thing_.base;
  if (thing_.model == tags::kNoTag) {
    return true;
  }
  StatsRecord body;
  if (!ReadRecord(thing_.model, body)) {
    return false;
  }
  stats_.TakeBody(body);
  body_ = thing_.model;
  return true;
}

void ThingMaker::MakeGroup(std::string_view group, std::string_view kind) const {
  const std::string name = std::format("{}{}", tags::kGroupPrefix, group);
  const nlohmann::json file = {{"asset", name}, {"tagNullIndex", 1}, {"items", {{{"typeId", kind}, {"tagDb", tag_}, {"mask", 0}}}}};
  MakeAsset(name, BytesOf(file.dump()));
}

void ThingMaker::CheckGroupNames() const {
  for (const std::vector<std::string>& names : {thing_.groups.add, thing_.groups.remove}) {
    for (const std::string& name : names) {
      if (TagGroupNamed(name).empty()) {
        Warn("groups: there is no tag group \"{}\"", name);
      }
    }
  }
}

void ThingMaker::TakeOwnModel() {
  if (!thing_.textures.empty()) {
    Warn("textures are left out: the pictures of {} are in its own \"materials\"", thing_.ownModel);
  }
  const std::string kind = "pinata_" + class_.kind;
  std::string why;
  if (const std::optional<models::MadeModel> made = models::MakeModelOf(thing_.ownModel, kind, &why)) {
    TakeBodyLike(*made);
    stats_.PutCommon(kName, made->name);
    stats_.PutCommon(kAssetModel, made->name);
    stats_.PutCommon(kDefaultModel, made->asset);
    stats_.PutCommon(kDrawnScale, made->scale);
    stats_.PutCommon(kAnimFilter, std::format("aid_anim_{}_{}_*", kind, made->name));
    stats_.PutCommon(kAnimEventsFilter, std::format("aid_animevents_{}_{}_*", kind, made->name));
    // A picture of the model, for one whose file gives no icon (MakeStats puts the file's over it).
    if (!made->icon.empty()) {
      stats_.PutCommon(kIcon, made->icon);
    }
    return;
  }
  if (HasBase()) {
    Error("model: it has its base's: {}", why);
    return;
  }
  if (const int32_t first = FirstOfClass(); TakeBodyOf(first)) {
    Error("model: it has that of {}: {}", support::supportPinataTagName(first), why);
  }
}

void ThingMaker::TakeBodyLike(const models::MadeModel& made) {
  int32_t like = made.like;
  if (like != tags::kNoTag && tags::Info(like).tagClass != thing_.tagClass) {
    Warn("model: its rig is like {}, which is no {}, so that is left out", support::supportPinataTagName(like), class_.word);
    like = tags::kNoTag;
  }
  if (like == tags::kNoTag && !HasBase()) {
    const bool fits = made.likeAlone != tags::kNoTag && tags::Info(made.likeAlone).tagClass == thing_.tagClass;
    like = fits ? made.likeAlone : FirstOfClass();
  }
  TakeBodyOf(like);
}

int32_t ThingMaker::FirstOfClass() const {
  const std::vector<int32_t> tags = GameTagsOf(thing_.tagClass);
  const auto first = std::ranges::find_if(tags, HasRecord);
  return first != tags.end() ? *first : tags::kNoTag;
}

bool ThingMaker::TakeBodyOf(int32_t tag) {
  StatsRecord body;
  if (tag == tags::kNoTag || !ReadRecord(tag, body)) {
    return false;
  }
  stats_.TakeBody(body);
  body_ = tag;
  return true;
}

void ThingMaker::MakeModel() {
  if (!thing_.ownModel.empty()) {
    TakeOwnModel();
    return;
  }
  if (thing_.textures.empty()) {
    return;
  }
  std::string why;
  const std::string gameModel = stats_.CommonText(kDefaultModel);
  const assets::ContentBytes file = assets::ReadAsset(gameModel, &why);
  const std::vector<std::string> slots = file ? TextureSlotsOf(file.Bytes(), &why) : std::vector<std::string>();
  if (slots.empty()) {
    Error("textures: it has its model's own: {}", why);
    return;
  }
  std::map<std::string, std::string> textures;
  for (const auto& [slot, picture] : thing_.textures) {
    if (std::ranges::find(slots, slot) == slots.end()) {
      Warn("textures \"{}\" is no texture slot of the model{}", slot, DidYouMean(slot, slots));
    } else if (std::string texture = GameTextureOf(picture, &why); texture.empty()) {
      Warn("textures \"{}\": {}", slot, why);
    } else {
      textures[slot] = std::move(texture);
    }
  }
  const std::string name = stats_.CommonText(kAssetModel);
  const std::string model = WithModelName(gameModel, name);
  if (textures.empty() || !MakeAsset(model, WithTextures(file.Bytes(), model, textures, &why))) {
    return;
  }
  NameModelAssets(name, gameModel);
  stats_.PutCommon(kName, token_);
  stats_.PutCommon(kAssetModel, token_);
  stats_.PutCommon(kDefaultModel, model);
}

std::string ThingMaker::WithModelName(std::string_view asset, std::string_view model) const {
  const std::string part = std::format("_{}_{}", class_.kind, model);
  const size_t at = asset.find(part);
  const size_t end = at + part.size();
  if (at == std::string_view::npos || (end != asset.size() && asset[end] != '_')) {
    return {};
  }
  return std::format("{}_{}_{}{}", asset.substr(0, at), class_.kind, token_, asset.substr(end));
}

void ThingMaker::NameModelAssets(std::string_view model, std::string_view modelAsset) const {
  std::vector<std::pair<std::string, std::string>> names;
  for (uint32_t i = 0; i < assets::IndexGetInstalledCount(); ++i) {
    const std::string_view name = assets::IndexGetName(i);
    if (name == modelAsset || name.starts_with(kTextType) || name.starts_with(tags::kGroupPrefix) || name.find('#') != std::string_view::npos) {
      continue;
    }
    if (std::string own = WithModelName(name, model); !own.empty()) {
      names.emplace_back(std::move(own), name);
    }
  }
  for (const auto& [own, installed] : names) {
    if (std::string why; !assets::MakeAlias(own, installed, &why)) {
      Warn("{}", why);
    }
  }
}

std::string ThingMaker::Origin() const {
  if (HasBase()) {
    return std::format("made from {} (tag {})", support::supportPinataTagName(thing_.base), thing_.base);
  }
  return std::format("with no base and the model {}", thing_.ownModel.empty() ? support::supportPinataTagName(thing_.model) : thing_.ownModel);
}

void ThingMaker::MakeTexts() const {
  struct Words {
    std::string line;
    std::string where;
    std::string text;
  };
  std::vector<Words> own;
  for (const auto& [field, text] : thing_.texts) {
    own.push_back({class_.textPrefix + field, fabric::content::FieldKey(fabric::content::TextKey(thing_.path, "texts"), field), text});
  }
  const auto fill = [own](std::string_view language, std::vector<assets::TextLine>& lines) {
    for (const Words& words : own) {
      auto line = std::ranges::find(lines, words.line, &assets::TextLine::key);
      if (line == lines.end()) {
        line = lines.insert(lines.end(), {.key = words.line, .text = {}});
      }
      line->text = fabric::content::TranslateTo(language, words.where, words.text);
    }
  };
  if (std::string why; !assets::MakeTexts(class_.TextsAsset(token_), HasBase() ? TextsAssetOf(thing_.base) : std::string(), fill, &why)) {
    Error("{}", why);
  }
}

bool ThingMaker::MakeStats() {
  stats_.PutCommon(kOwnTag, tag_);
  if (thing_.price) {
    stats_.PutCommon(kPrice, *thing_.price);
  }
  if (thing_.buyRate) {
    stats_.PutCommon(kBuyRate, *thing_.buyRate);
  }
  if (thing_.level) {
    stats_.PutCommon(kLevel, *thing_.level);
  }
  if (thing_.size != 1.0) {
    for (const std::string& scale : class_.scales) {
      stats_.Put(scale, stats_.Number(scale) * thing_.size);
    }
  }
  if (!thing_.icon.empty()) {
    std::string why;
    if (const std::string texture = GameTextureOf(thing_.icon, &why); !texture.empty()) {
      stats_.PutCommon(kIcon, texture);
    } else {
      Warn("icon is left out: {}", why);
    }
  }
  for (const auto& [path, value] : thing_.stats) {
    if (std::string why; !stats_.Set(path, value, &why)) {
      Warn("stats \"{}\" is left out{}", path, why);
    }
  }
  const std::string name = class_.StatsAsset(token_);
  return MakeAsset(name, BytesOf(stats_.File(name)));
}

bool ThingMaker::MakeAsset(const std::string& name, std::vector<uint8_t> file) const {
  std::string why;
  if (!assets::MakeAsset(name, std::move(file), &why)) {
    Error("{}", why);
    return false;
  }
  return true;
}

}  // namespace detip::native::modding::things
