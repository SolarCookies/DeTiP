#include "fabric/content/game_assets.h"

#include <algorithm>
#include <map>
#include <mutex>

#include "fabric/content/asset_registry.h"
#include "fabric/content/localisation.h"
#include "fabric/content/types.h"
#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric::content {
namespace {

constexpr std::string_view kTextureClass = "Texture";
constexpr std::string_view kAssetKey = "asset";
constexpr std::string_view kHelpKey = "help";  // a note for people, which every kind of asset takes

// An object's value under a key, ignoring case; null for none.
const nlohmann::json* FindKey(const nlohmann::json& object, std::string_view key) {
  if (!object.is_object()) return nullptr;
  for (const auto& [name, value] : object.items()) {
    if (Same(name, key)) return &value;
  }
  return nullptr;
}

nlohmann::json* FindKey(nlohmann::json& object, std::string_view key) { return const_cast<nlohmann::json*>(FindKey(std::as_const(object), key)); }

// A value as a condition compares it: an enum's or a string's text, a bool's "true" or "false", a number's digits.
std::string ConditionText(const nlohmann::json& value) {
  if (value.is_string()) return value.get<std::string>();
  if (value.is_boolean()) return value.get<bool>() ? "true" : "false";
  if (value.is_number_integer()) return std::to_string(value.get<int64_t>());
  return value.dump();
}

bool Holds(const AssetField& field, const nlohmann::json& value) {
  const std::string text = ConditionText(value);
  return std::any_of(field.when_values.begin(), field.when_values.end(), [&text](const std::string& wanted) { return Same(wanted, text); });
}

// Whether two fields of one name may both be declared: each shown only while the same field holds values the other's
// condition never does.
bool Exclusive(const std::vector<AssetField>& fields, const AssetField& a, const AssetField& b) {
  if (!a.when_field.empty() && Same(a.when_field, b.when_field)) {
    return std::none_of(a.when_values.begin(), a.when_values.end(), [&b](const std::string& value) { return std::any_of(b.when_values.begin(), b.when_values.end(), [&value](const std::string& other) { return Same(value, other); }); });
  }
  // A field shows only while the field its condition names does, so one whose condition names a field never shown with
  // the other is never shown with it either (an item for one choice, and one under a box shown only for the others).
  const auto never_with = [&fields](const AssetField& shown, const AssetField& dependent) {
    if (dependent.when_field.empty()) return false;
    const auto condition = std::find_if(fields.begin(), fields.end(), [&dependent](const AssetField& field) { return Same(field.name(), dependent.when_field); });
    return condition != fields.end() && &*condition != &dependent && Exclusive(fields, shown, *condition);
  };
  return never_with(a, b) || never_with(b, a);
}

// A mod's asset as it loaded: its fitted values, untranslated.
struct Loaded {
  std::string path;
  std::string mod;
  nlohmann::json values;
};

struct Registry {
  std::mutex mutex;
  std::vector<std::shared_ptr<const AssetType>> types;
  std::map<std::string, std::vector<Loaded>> loaded;  // by the type's lower case path, in the order GameAssets lists them
  std::map<std::string, uint64_t> revisions;          // the same
};

Registry& Get() {
  static auto* registry = new Registry();
  return *registry;
}

// An asset as the game reads it: its texts translated (but a game's own, which aren't a mod's texts) and its single
// fields as values.
GameAsset Present(const AssetType& type, std::string path, std::string mod, nlohmann::json values) {
  if (!mod.empty()) {
    const TypeLookup& types = LoadedTypes();
    ForEachShownValue(type, values, [&](const AssetField& field, nlohmann::json& value) { TranslateTexts(types, field.property.type, value, TextKey(path, field.name())); });
  }
  GameAsset asset{.path = std::move(path), .mod = std::move(mod)};
  for (const AssetField* field : ShownFields(type, values)) {
    if (field->property.type.container != Container::kSingle || field->property.type.type == PropertyType::kStruct) continue;
    if (const nlohmann::json* value = FindKey(values, field->name())) asset.values[field->name()] = ToPropertyValue(*value);
  }
  asset.json = values.dump();
  return asset;
}

// Why a field's declaration doesn't work beside the fields declared before it, or nothing.
std::string FieldProblem(const std::vector<AssetField>& before, const AssetField& field) {
  if (!field.when_field.empty()) {
    if (std::none_of(before.begin(), before.end(), [&field](const AssetField& earlier) { return Same(earlier.name(), field.when_field); })) return "its condition names " + field.when_field + ", which isn't a field declared before it";
    if (field.when_values.empty()) return "its condition on " + field.when_field + " names no values";
  }
  for (const AssetField& earlier : before) {
    if (Same(earlier.name(), field.name()) && !Exclusive(before, earlier, field)) return "it shares its name with another field shown at the same time";
  }
  return {};
}

// Whether a field is shown beside `shown`, the ones before it that are, for an asset holding `values`: the first of its
// name whose condition holds. A condition reads the field it names as `values` has it, or its default.
bool IsShown(const AssetField& field, const std::vector<const AssetField*>& shown, const nlohmann::json& values) {
  const auto shown_named = [&shown](std::string_view name) -> const AssetField* {
    const auto found = std::find_if(shown.begin(), shown.end(), [name](const AssetField* other) { return Same(other->name(), name); });
    return found != shown.end() ? *found : nullptr;
  };
  if (shown_named(field.name())) return false;
  if (field.when_field.empty()) return true;
  const AssetField* condition = shown_named(field.when_field);
  if (!condition) return false;
  const nlohmann::json* set = FindKey(values, condition->name());
  return Holds(field, set ? *set : condition->property.value);
}

// The fabric's thumbnail field, last in the table, empty by default.
AssetField ThumbnailField() {
  Property property{.name = std::string(kThumbnailField), .type = {.type = PropertyType::kAsset, .of = std::string(kTextureClass)}, .value = nullptr, .help = "A picture shown for it in a list of assets; none for the usual one"};
  return {.property = std::move(property), .label = "Thumbnail"};
}

}  // namespace

bool DeclareAssetType(AssetTypeDecl decl) {
  std::string why;
  const auto fail = [&decl](const std::string& reason) {
    GameError("the game's asset type {}: {}", decl.path, reason);
    return false;
  };
  if (!ValidPath(decl.path, &why)) return fail(why);
  if (!ValidName(decl.kind, &why)) return fail("its kind: " + why);
  if (BuiltInKind(decl.kind)) return fail("its kind \"" + decl.kind + "\" is one of the fabric's own");
  auto type = std::make_shared<AssetType>(AssetType{.path = decl.path, .kind = decl.kind, .label = decl.label.empty() ? std::string(NameOf(decl.path)) : decl.label, .help = decl.help, .check = decl.check, .warn = decl.warn, .events = decl.events, .simulation = decl.simulation, .affects_simulation = decl.affects_simulation});
  const auto anything = [](std::string_view, std::string*) { return true; };
  for (AssetFieldDecl& declared : decl.fields) {
    std::vector<Property> one{{.name = declared.name, .type = declared.type, .value = ToJson(declared.value), .help = declared.help}};
    // A container with no default starts empty rather than none, as files keep it.
    if (one[0].type.container != Container::kSingle && one[0].value.is_null()) one[0].value = nlohmann::json::array();
    if (!CheckDeclared(one, LoadedTypes(), anything, &why)) return fail("its field " + declared.name + ": " + why);
    AssetField field{.property = std::move(one[0]), .label = std::move(declared.label), .when_field = std::move(declared.when_field), .when_values = std::move(declared.when_values)};
    if (const std::string problem = FieldProblem(type->fields, field); !problem.empty()) return fail("its field " + field.name() + ": " + problem);
    type->fields.push_back(std::move(field));
  }
  const auto has_field = [&type](std::string_view name) { return std::any_of(type->fields.begin(), type->fields.end(), [name](const AssetField& field) { return Same(field.name(), name); }); };
  if (!has_field(kThumbnailField)) type->fields.push_back(ThumbnailField());
  for (GameAsset& asset : decl.built_in) {
    if (!ValidPath(asset.path, &why)) return fail("its asset " + asset.path + ": " + why);
    const nlohmann::json json = nlohmann::json::parse(asset.json.empty() ? std::string("{}") : asset.json, nullptr, false);
    if (!json.is_object()) return fail("its asset " + asset.path + " isn't a JSON object");
    std::vector<std::string> problems;
    nlohmann::json values = FittedValues(LoadedTypes(), *type, json, &problems);
    if (!problems.empty()) return fail("its asset " + asset.path + ": " + problems.front());
    type->built_in.push_back(Present(*type, asset.path, {}, std::move(values)));
  }
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    for (const auto& known : registry.types) {
      if (Same(known->path, type->path)) return fail("it's declared twice");
      if (Same(known->kind, type->kind)) return fail("its kind \"" + type->kind + "\" is " + known->path + "'s");
    }
  }
  // Its class, so an asset property of it picks one of its assets.
  if (!DeclareClass({.path = type->path, .parent = std::string(kObjectClass), .help = type->help})) return false;
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  registry.types.push_back(std::move(type));
  return true;
}

std::shared_ptr<const AssetType> FindAssetType(std::string_view path) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const auto found = std::find_if(registry.types.begin(), registry.types.end(), [path](const auto& known) { return Same(known->path, path); });
  return found != registry.types.end() ? *found : nullptr;
}

std::shared_ptr<const AssetType> FindAssetTypeByKind(std::string_view kind) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const auto found = std::find_if(registry.types.begin(), registry.types.end(), [kind](const auto& known) { return known->kind == kind; });
  return found != registry.types.end() ? *found : nullptr;
}

std::vector<std::shared_ptr<const AssetType>> AssetTypes() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  return registry.types;
}

std::vector<std::string> BuiltInAssetPaths(std::string_view type) {
  std::vector<std::string> paths;
  if (const std::shared_ptr<const AssetType> found = FindAssetType(type)) {
    for (const GameAsset& asset : found->built_in) paths.push_back(asset.path);
  }
  return paths;
}

std::vector<const AssetField*> ShownFields(const AssetType& type, const nlohmann::json& values) {
  std::vector<const AssetField*> shown;
  for (const AssetField& field : type.fields) {
    if (IsShown(field, shown, values)) shown.push_back(&field);
  }
  return shown;
}

nlohmann::json FittedValues(const TypeLookup& types, const AssetType& type, const nlohmann::json& values, std::vector<std::string>* problems, std::vector<std::string>* notes) {
  if (notes) {
    const auto known = [&type](std::string_view key) { return Same(key, kAssetKey) || Same(key, kHelpKey) || std::any_of(type.fields.begin(), type.fields.end(), [key](const AssetField& field) { return Same(field.name(), key); }); };
    for (const auto& [key, value] : values.items()) {
      if (!known(key)) notes->push_back("a " + type.kind + " has no field \"" + key + "\", so it does nothing");
    }
  }
  // Fitted in order, as a condition reads what the field it names was fitted to.
  nlohmann::json fitted = nlohmann::json::object();
  std::vector<const AssetField*> shown;
  for (const AssetField& field : type.fields) {
    if (!IsShown(field, shown, fitted)) continue;
    shown.push_back(&field);
    const nlohmann::json* set = FindKey(values, field.name());
    nlohmann::json value;
    std::string why;
    if (set && FitValue(types, field.property.type, *set, &value, &why, notes)) {
      fitted[field.name()] = std::move(value);
      continue;
    }
    if (set && problems) problems->push_back(field.Label() + ": " + why);
    fitted[field.name()] = field.property.value;
  }
  return fitted;
}

void ForEachShownValue(const AssetType& type, nlohmann::json& values, const std::function<void(const AssetField& field, nlohmann::json& value)>& visit) {
  for (const AssetField* field : ShownFields(type, values)) {
    if (nlohmann::json* value = FindKey(values, field->name())) visit(*field, *value);
  }
}

void LoadGameAssets() {
  std::map<std::string, std::vector<Loaded>> loaded;
  for (const Asset& asset : ReadableAssets(AssetKind::kGame)) {
    const std::shared_ptr<const AssetType> type = FindAssetType(asset.type);
    if (!type) continue;
    std::vector<std::string> problems;
    std::vector<std::string> notes;
    nlohmann::json values = FittedValues(LoadedTypes(), *type, *asset.json, &problems, &notes);
    for (const std::string& note : notes) Warn(asset.mod, asset.path, "{}", note);
    if (problems.empty() && type->check) problems = type->check(values.dump());
    if (!problems.empty()) {
      RefuseAsset(asset, problems.front());
      continue;
    }
    loaded[Lower(type->path)].push_back({.path = asset.path, .mod = asset.mod, .values = std::move(values)});
  }
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  registry.loaded = std::move(loaded);
  for (const auto& type : registry.types) ++registry.revisions[Lower(type->path)];
}

bool AffectsSimulation(std::string_view path) {
  for (const std::shared_ptr<const AssetType>& type : AssetTypes()) {
    std::optional<nlohmann::json> values;
    {
      Registry& registry = Get();
      std::lock_guard lock(registry.mutex);
      for (const Loaded& asset : registry.loaded[Lower(type->path)]) {
        if (Same(asset.path, path)) values = asset.values;
      }
    }
    if (values) return type->affects_simulation ? type->affects_simulation(values->dump()) : type->simulation;
  }
  return true;
}

void WarnOfGameAssets() {
  std::map<std::string, std::vector<Loaded>> loaded;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    loaded = registry.loaded;
  }
  for (const std::shared_ptr<const AssetType>& type : AssetTypes()) {
    if (!type->warn) continue;
    for (const Loaded& asset : loaded[Lower(type->path)]) {
      for (const std::string& doubt : type->warn(asset.values.dump())) Warn(asset.mod, asset.path, "{}", doubt);
    }
  }
}

std::vector<GameAsset> GameAssets(std::string_view type_path) {
  const std::shared_ptr<const AssetType> type = FindAssetType(type_path);
  if (!type) return {};
  std::vector<Loaded> mods;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    if (const auto found = registry.loaded.find(Lower(type->path)); found != registry.loaded.end()) mods = found->second;
  }
  // Outside the lock: a translation may read a string table.
  std::vector<GameAsset> assets = type->built_in;
  for (Loaded& asset : mods) assets.push_back(Present(*type, std::move(asset.path), std::move(asset.mod), std::move(asset.values)));
  return assets;
}

std::optional<GameAsset> FindGameAsset(std::string_view path) {
  for (const std::shared_ptr<const AssetType>& type : AssetTypes()) {
    for (const GameAsset& asset : type->built_in) {
      if (Same(asset.path, path)) return asset;
    }
    std::optional<Loaded> found;
    {
      Registry& registry = Get();
      std::lock_guard lock(registry.mutex);
      if (const auto assets = registry.loaded.find(Lower(type->path)); assets != registry.loaded.end()) {
        for (const Loaded& asset : assets->second) {
          if (Same(asset.path, path)) found = asset;
        }
      }
    }
    if (found) return Present(*type, std::move(found->path), std::move(found->mod), std::move(found->values));
  }
  return std::nullopt;
}

uint64_t GameAssetsRevision(std::string_view type) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  const auto found = registry.revisions.find(Lower(type));
  return found != registry.revisions.end() ? found->second : 0;
}

}  // namespace detip::native::fabric::content
