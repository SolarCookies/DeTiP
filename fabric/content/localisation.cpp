#include "fabric/content/localisation.h"

#include <algorithm>
#include <fstream>
#include <mutex>
#include <type_traits>

#include "fabric/content/content.h"
#include "fabric/json_read.h"
#include "fabric/names.h"
#include "fabric/report.h"

namespace detip::native::fabric::content {
namespace {

// How deep texts are looked for in structs inside structs.
constexpr int kMaxDepth = 16;

struct Registry {
  std::mutex mutex;
  std::vector<Language> languages;
  std::function<std::string()> current;
  std::map<std::string, ModInfo> mods;                                  // the loaded ones, by lower case folder
  std::map<std::string, std::map<std::string, StringTable>> tables;     // language, then lower case folder
};

Registry& Get() {
  static auto* registry = new Registry();
  return *registry;
}

std::filesystem::path TableFile(const ModInfo& mod, std::string_view language) {
  std::filesystem::path file = mod.dir / kLocalisationFolder / PathOf(language);
  file += ".json";
  return file;
}

// Each text in a value, with its key: `Json` is the value const to read texts and not to change them.
template <typename Json, typename Visit>
void Walk(const TypeLookup& types, const ValueType& type, Json& value, const std::string& key, const Visit& visit, int depth);

template <typename Json, typename Visit>
void WalkSingle(const TypeLookup& types, const ValueType& type, Json& value, const std::string& key, const Visit& visit, int depth) {
  if (type.type == PropertyType::kText && value.is_string()) {
    visit(key, value);
    return;
  }
  if (type.type != PropertyType::kStruct || !value.is_object() || depth >= kMaxDepth || !types.find_struct) return;
  const std::optional<Struct> found = types.find_struct(type.of);
  if (!found) return;
  for (const Property& field : found->fields) {
    const auto held = value.find(field.name);
    // A field the value lacks, or has as the struct has it, is the struct's default, which is the struct's own text.
    if (held != value.end() && *held != field.value) {
      Walk(types, field.type, *held, FieldKey(key, field.name), visit, depth + 1);
    } else if constexpr (std::is_const_v<Json>) {
      Walk(types, field.type, field.value, TextKey(found->path, field.name), visit, depth + 1);
    } else if (held != value.end()) {
      Walk(types, field.type, *held, TextKey(found->path, field.name), visit, depth + 1);
    }
  }
}

template <typename Json, typename Visit>
void Walk(const TypeLookup& types, const ValueType& type, Json& value, const std::string& key, const Visit& visit, int depth) {
  switch (type.container) {
    case Container::kSingle: WalkSingle(types, type, value, key, visit, depth); break;
    case Container::kArray:
      if (!value.is_array()) return;
      for (size_t i = 0; i < value.size(); ++i) WalkSingle(types, ElementType(type), value[i], ElementKey(key, i), visit, depth);
      break;
    case Container::kMap:
      if (!value.is_array()) return;
      for (auto& pair : value) {
        if (pair.is_array() && pair.size() == 2) WalkSingle(types, ElementType(type), pair[1], EntryKey(key, pair[0]), visit, depth);
      }
      break;
  }
}

}  // namespace

void DeclareLanguages(std::vector<LanguageDecl> languages, std::function<std::string()> current) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  registry.languages.clear();
  for (LanguageDecl& language : languages) registry.languages.push_back({std::move(language.code), std::move(language.name)});
  registry.current = std::move(current);
}

std::vector<Language> Languages() {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  return registry.languages;
}

std::string CurrentLanguage() {
  std::function<std::string()> current;
  {
    Registry& registry = Get();
    std::lock_guard lock(registry.mutex);
    current = registry.current;
  }
  return current ? current() : std::string();
}

std::string LanguageName(std::string_view code) {
  for (const Language& language : Languages()) {
    if (language.code == code) return language.name;
  }
  return std::string(code);
}

std::string OwnLanguage(const ModInfo& mod) {
  if (!mod.language.empty()) return mod.language;
  const std::vector<Language> languages = Languages();
  return languages.empty() ? std::string() : languages.front().code;
}

std::string TextKey(std::string_view asset, std::string_view where) { return std::string(asset) + ":" + std::string(where); }

std::string FieldKey(const std::string& key, std::string_view field) { return key + "." + std::string(field); }

std::string ElementKey(const std::string& key, size_t index) { return key + "[" + std::to_string(index + 1) + "]"; }

std::string EntryKey(const std::string& key, const nlohmann::json& map_key) { return key + "[" + (map_key.is_string() ? map_key.get<std::string>() : map_key.dump()) + "]"; }

void WalkTexts(const TypeLookup& types, const ValueType& type, const nlohmann::json& value, const std::string& key, const std::function<void(const std::string& key, const std::string& text)>& visit) {
  Walk(types, type, value, key, [&visit](const std::string& at, const nlohmann::json& text) { visit(at, text.get<std::string>()); }, 0);
}

void TranslateTexts(const TypeLookup& types, const ValueType& type, nlohmann::json& value, const std::string& key) {
  Walk(types, type, value, key, [](const std::string& at, nlohmann::json& text) { text = Translate(at, text.get<std::string>()); }, 0);
}

StringTable ReadTexts(const nlohmann::json& file) {
  StringTable texts;
  for (const auto& [key, entry] : Fields(file, "texts").items()) {
    if (entry.is_object()) texts[key] = {.source = Text(entry, "source"), .text = Text(entry, "text")};
  }
  return texts;
}

StringTable ReadStringTable(const ModInfo& mod, std::string_view language) {
  std::ifstream in(TableFile(mod, language), std::ios::binary);
  if (!in) return {};
  try {
    const nlohmann::json json = nlohmann::json::parse(in, nullptr, false);
    if (!json.is_object()) throw ReadError("it isn't a JSON object");
    return ReadTexts(json);
  } catch (const ReadError& error) {
    Error(mod.folder, {}, "{}/{}.json can't be read: {}", kLocalisationFolder, language, error.what());
    return {};
  }
}

void LoadTranslations(const std::vector<ModInfo>& mods) {
  Registry& registry = Get();
  std::lock_guard lock(registry.mutex);
  registry.mods.clear();
  registry.tables.clear();
  for (const ModInfo& mod : mods) registry.mods[Lower(mod.folder)] = mod;
}

std::string Translate(std::string_view key, std::string_view source) { return TranslateTo(CurrentLanguage(), key, source); }

std::string TranslateTo(std::string_view language, std::string_view key, std::string_view source) {
  if (language.empty()) return std::string(source);
  Registry& registry = Get();
  const std::string mod_key = Lower(ModOf(key));
  std::lock_guard lock(registry.mutex);
  const auto mod = registry.mods.find(mod_key);
  if (mod == registry.mods.end()) return std::string(source);
  // OwnLanguage reads the languages, which this lock guards: worked out here instead.
  const std::string own = !mod->second.language.empty() ? mod->second.language : registry.languages.empty() ? std::string() : registry.languages.front().code;
  if (own == language) return std::string(source);
  std::map<std::string, StringTable>& tables = registry.tables[std::string(language)];
  auto table = tables.find(mod_key);
  if (table == tables.end()) table = tables.emplace(mod_key, ReadStringTable(mod->second, language)).first;
  const auto found = table->second.find(std::string(key));
  return found != table->second.end() && !found->second.text.empty() ? found->second.text : std::string(source);
}

}  // namespace detip::native::fabric::content
