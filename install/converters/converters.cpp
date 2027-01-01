// The converter registry (converter.h): every converter, one line each, in the order they run. A converter lives in its
// own file, <converter name>.cpp, which defines the Converter declared here with extern.

#include "install/converters/converter.h"

#include <algorithm>
#include <set>

#include "install/write_file.h"

namespace detip::install {

extern const Converter kTextureConverter;    // texture.cpp
extern const Converter kModelConverter;      // model.cpp
extern const Converter kAnimationConverter;  // animation.cpp
extern const Converter kAudioConverter;      // audio.cpp
extern const Converter kTextConverter;       // text.cpp
extern const Converter kMiscConverter;       // misc.cpp
extern const Converter kXuiCacheFileConverter;  // xuicachefile.cpp
extern const Converter kXlsDataConverter;       // xlsdata.cpp
extern const Converter kAidListConverter;       // aidlist.cpp
extern const Converter kStatsPinataConverter;   // statspinata.cpp
extern const Converter kReqsPinataConverter;    // reqspinata.cpp
extern const Converter kObjParamsConverter;     // objparams.cpp
extern const Converter kScriptConverter;        // script.cpp
extern const Converter kMarkerConverter;        // marker.cpp
extern const Converter kInterruptMethodsConverter;  // interruptmethods.cpp
extern const Converter kCalloutConverter;           // callout.cpp
extern const Converter kActionConverter;            // action.cpp
extern const Converter kXuiPackageConverter;        // xuipackage.cpp
extern const Converter kXuiLoadListConverter;       // xuiloadlist.cpp
extern const Converter kUIMenuItemsConverter;       // uimenuitems.cpp
extern const Converter kFontConverter;              // font.cpp
extern const Converter kFontCacheAbcConverter;      // fontcacheabc.cpp
extern const Converter kFontCacheSbmConverter;      // fontcachesbm.cpp
extern const Converter kSkeletonConverter;          // skeleton.cpp
extern const Converter kAnimTableConverter;         // animtable.cpp
extern const Converter kAnimEventsConverter;        // animevents.cpp
extern const Converter kTurningCircleConverter;     // turningcircle.cpp
extern const Converter kExpressionConverter;        // expression.cpp
extern const Converter kFxEmitterConverter;         // fxemitter.cpp
extern const Converter kFxParticleConverter;        // fxparticle.cpp
extern const Converter kFxRumbleConverter;          // fxrumble.cpp
extern const Converter kFxCamShakeConverter;        // fxcamshake.cpp
extern const Converter kGardenFeatureConverter;     // gardenfeature.cpp
extern const Converter kBifSpecPinataConverter;     // bifspecpinata.cpp
extern const Converter kScriptTableConverter;       // scripttable.cpp
extern const Converter kStateTableConverter;        // statetable.cpp
extern const Converter kTagGroupConverter;          // taggroup.cpp
extern const Converter kPipConverter;               // pip.cpp
extern const Converter kMovieConverter;             // movie.cpp
extern const Converter kCutsceneConverter;          // cutscene.cpp
extern const Converter kCutsceneEventsConverter;    // cutsceneevents.cpp
extern const Converter kVinceDataConverter;         // vincedata.cpp
extern const Converter kXenonTvConverter;           // xenontv.cpp
extern const Converter kEntrypointConverter;        // entrypoint.cpp
extern const Converter kScriptPinataConverter;      // scriptpinata.cpp
extern const Converter kActorGoalsConverter;        // actorgoals.cpp
extern const Converter kSpaConverter;               // spa.cpp

std::span<const Converter* const> Converters() {
  static const Converter* const converters[] = {
      &kTextureConverter,
      &kModelConverter,
      &kAnimationConverter,
      &kAudioConverter,
      &kTextConverter,
      &kMiscConverter,
      &kXuiCacheFileConverter,
      &kXlsDataConverter,
      &kAidListConverter,
      &kStatsPinataConverter,
      &kReqsPinataConverter,
      &kObjParamsConverter,
      &kScriptConverter,
      &kMarkerConverter,
      &kInterruptMethodsConverter,
      &kCalloutConverter,
      &kActionConverter,
      &kXuiPackageConverter,
      &kXuiLoadListConverter,
      &kUIMenuItemsConverter,
      &kFontConverter,
      &kFontCacheAbcConverter,
      &kFontCacheSbmConverter,
      &kSkeletonConverter,
      &kAnimTableConverter,
      &kAnimEventsConverter,
      &kTurningCircleConverter,
      &kExpressionConverter,
      &kFxEmitterConverter,
      &kFxParticleConverter,
      &kFxRumbleConverter,
      &kFxCamShakeConverter,
      &kGardenFeatureConverter,
      &kBifSpecPinataConverter,
      &kScriptTableConverter,
      &kStateTableConverter,
      &kTagGroupConverter,
      &kPipConverter,
      &kMovieConverter,
      &kCutsceneConverter,
      &kCutsceneEventsConverter,
      &kVinceDataConverter,
      &kXenonTvConverter,
      &kEntrypointConverter,
      &kScriptPinataConverter,
      &kActorGoalsConverter,
      &kSpaConverter,
  };
  return converters;
}

const Converter* FindConverter(std::string_view name) {
  for (const Converter* converter : Converters()) {
    if (converter->name == name) return converter;
  }
  return nullptr;
}

const Converter* FindConverterOption(std::string_view option) {
  for (const Converter* converter : Converters()) {
    if (converter->option == option) return converter;
  }
  return nullptr;
}

std::string ConverterOptions() {
  std::string options;
  for (const Converter* converter : Converters()) {
    if (!options.empty()) options += ", ";
    options += converter->option;
  }
  return options;
}

nlohmann::json ConverterVersionsJson() {
  nlohmann::json versions = nlohmann::json::object();
  for (const Converter* converter : Converters()) versions[std::string(converter->name)] = converter->version;
  return versions;
}

nlohmann::json ConverterTypesJson() {
  nlohmann::json types = nlohmann::json::object();
  for (const Converter* converter : Converters()) {
    for (const std::string_view type : converter->types) types[std::string(type)] = converter->name;
  }
  return types;
}

nlohmann::json ConverterLanguagesJson(const std::map<std::string, OutputRecord>& outputs) {
  std::map<std::string, std::set<std::string>> languages;
  for (const auto& [path, record] : outputs) {
    const Converter* converter = FindConverter(record.converter);
    if (converter == nullptr || converter->languages.empty() || !record.facts.contains("language")) continue;
    languages[std::string(converter->languages)].insert(record.facts["language"].get<std::string>());
  }
  nlohmann::json json = nlohmann::json::object();
  for (const auto& [kind, names] : languages) json[kind] = names;
  return json;
}

bool WholeOutputCurrent(const WholeWork& work, const Converter& converter, const OutputRecord& wanted) {
  const auto found = work.previous.find(wanted.path);
  if (found == work.previous.end()) return false;
  const OutputRecord& record = found->second;
  if (record.converter != converter.name || record.version != converter.version) return false;
  return record.input_file == wanted.input_file && record.input_offset == wanted.input_offset && record.input_size == wanted.input_size && record.input_hash == wanted.input_hash;
}

std::map<std::string, OutputRecord> WholeOutputsInPlace(const WholeWork& work, const Converter& converter) {
  std::map<std::string, OutputRecord> kept;
  for (const auto& [path, record] : work.previous) {
    if (record.converter == converter.name) kept[path] = record;
  }
  return kept;
}

bool WriteWholeOutput(const WholeWork& work, const Converter& converter, OutputRecord& record, std::span<const uint8_t> bytes, Journal& journal, std::string* why, std::span<const CompanionFile> companions) {
  record.companions.clear();
  for (const CompanionFile& companion : companions) {
    if (!WriteFileInPlace(ContentPath(work.content, companion.file), companion.bytes, why)) return false;
    record.companions.push_back({companion.file, companion.bytes.size(), HashText(companion.bytes.data(), companion.bytes.size())});
  }
  if (!WriteFileInPlace(ContentPath(work.content, record.path), bytes, why)) return false;
  record.converter = std::string(converter.name);
  record.version = converter.version;
  record.size = bytes.size();
  record.hash = HashText(bytes.data(), bytes.size());
  journal.Append(record);
  return true;
}

}  // namespace detip::install
