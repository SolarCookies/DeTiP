// The callout loader: a callout asset (what an avatar does when its code calls a callout out by id: a sound, an
// emitter, a rumble, a camera shake), installed as content/callout/<name>.json by the installer's callout converter
// (install/converters/callout.cpp, docs/native_install.md 10.4, Callout), given to the game as its native records:
// one db::dbCallout_s a record (game/db/db_types.h) in one block, the Null record last. The type's init
// (dbCalloutAsset_meInitAsset) then opens the asset the Null record links to, and avatarCalloutExec walks the records.
//
// The json gives the records in order, each its type by name and its fields by the record's member names:
//
//   {"asset": "aid_callout_pinata_background", "aid": "...", "callouts": [
//     {"calloutDb": "AttachedEmitterLocator", "chainToParent": 0, "avCalloutId": "avatarCalloutId_...", "emitterAid": "aid_...", "locatorId": 3, "flags": 0},
//     ...,
//     {"calloutDb": "Null", "chainToParent": 0, "avCalloutId": "", "aidCalloutLink": "aid_callout_pinata_avatar_common"}]}
//
// "calloutDb" is one of db::kCalloutTypeNames; the last record must be the only Null one. Every field of the head and
// of the type is read by name at its own width: whole numbers in their member's range, floats numbers (or the bits of
// a value that is not a finite number as "0x7fc00000"), aids the name of an asset of the install (16 hex digits for one
// none has, empty for none), names and cues text shorter than their array. A json lacking fields is refused naming
// every one it lacks (with its record's place); a value its field cannot hold, or a type that is none, naming it.

#include <cstring>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "core/native_alloc.h"
#include "game/db/db_types.h"

namespace detip::native::assets {

namespace {

// Reads a record's fields from its json object by name, noting every name the object lacks and the first value that
// does not fit.
class Fill {
 public:
  Fill(const Index& index, std::vector<std::string>& missing, std::string& error) : index_(index), missing_(missing), error_(error) {}

  // The record the next reads are for: its json object and its place ("callouts[3] (Rumble)").
  void Begin(const nlohmann::json& object, std::string where) {
    object_ = &object;
    where_ = std::move(where);
  }

  void Read(std::string_view name, int32_t& out) { Whole(name, &out, INT32_MIN, INT32_MAX); }
  void Read(std::string_view name, uint32_t& out) { Whole(name, &out, 0, UINT32_MAX); }
  void Read(std::string_view name, uint16_t& out) { Whole(name, &out, 0, UINT16_MAX); }

  void Read(std::string_view name, float& out) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (value->is_number()) {
      out = value->get<float>();
    } else if (!value->is_string() || !records::ParseFloat(value->get_ref<const std::string&>(), &out)) {
      Bad(name, "not a number");
    }
  }

  // An asset id: the eight bytes native modules keep, zero for an empty name.
  void Read(std::string_view name, uint8_t (&out)[records::kAidBytes]) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    uint64_t aid = 0;
    const bool text = value->is_string();
    const bool empty = text && value->get_ref<const std::string&>().empty();
    if (!text || (!empty && !records::ParseAid(value->get_ref<const std::string&>(), index_, &aid))) {
      Bad(name, "not an asset of the install or 16 hex digits");
    }
    records::StoreAid(out, aid);
  }

  // A name or a cue: text of at most N - 1 characters, the rest of the array zero.
  template <size_t N>
  void Read(std::string_view name, char (&out)[N]) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (!value->is_string() || value->get_ref<const std::string&>().size() >= N) {
      Bad(name, std::format("not text of at most {} characters", N - 1));
      return;
    }
    const std::string& text = value->get_ref<const std::string&>();
    std::memset(out, 0, N);
    std::memcpy(out, text.data(), text.size());
  }

  void Bad(std::string_view name, std::string_view why) {
    if (error_.empty()) {
      error_ = std::format("{} \"{}\": {}", where_, name, why);
    }
  }

 private:
  const nlohmann::json* Need(std::string_view name) {
    const auto found = object_->find(std::string(name));
    if (found == object_->end()) {
      missing_.push_back(std::format("{} \"{}\"", where_, name));
      return nullptr;
    }
    return &*found;
  }

  template <typename T>
  void Whole(std::string_view name, T* out, int64_t low, int64_t high) {
    const nlohmann::json* value = Need(name);
    if (value == nullptr) {
      return;
    }
    if (!value->is_number_integer()) {
      Bad(name, "not a whole number");
      return;
    }
    const int64_t number = value->get<int64_t>();
    if (number < low || number > high) {
      Bad(name, std::format("{} is out of its range", number));
      return;
    }
    *out = static_cast<T>(number);
  }

  const Index& index_;
  std::vector<std::string>& missing_;
  std::string& error_;
  const nlohmann::json* object_ = nullptr;
  std::string where_;
};

// The fields of a record's type, by member name (the extras of game/db/db_types.h).
void FillExtra(Fill& f, db::dbCallout_s& r) {
  switch (r.common.calloutDb) {
    case db::kCalloutNull:
      f.Read("aidCalloutLink", r.extra.null.aidCalloutLink);
      break;
    case db::kCalloutSfxParticle:
      f.Read("audioCue", r.extra.sfxParticle.audioCue);
      f.Read("avSfxChannel", r.extra.sfxParticle.avSfxChannel);
      f.Read("aidOpCodeParticle", r.extra.sfxParticle.aidOpCodeParticle);
      break;
    case db::kCalloutSfxOnly:
      f.Read("channel", r.extra.sfxOnly.channel);
      f.Read("audioCue", r.extra.sfxOnly.audioCue);
      break;
    case db::kCalloutParticleOnly:
      f.Read("aidOpCodeParticle", r.extra.particleOnly.aidOpCodeParticle);
      break;
    case db::kCalloutAttachedEmitter:
      f.Read("emitterAid", r.extra.attachedEmitter.emitterAid);
      f.Read("attachToJoint", r.extra.attachedEmitter.attachToJoint);
      f.Read("jointRef", r.extra.attachedEmitter.jointRef);
      f.Read("flags", r.extra.attachedEmitter.flags);
      f.Read("scale", r.extra.attachedEmitter.scale);
      break;
    case db::kCalloutAttachedEmitterLocator:
      f.Read("emitterAid", r.extra.attachedEmitterLocator.emitterAid);
      f.Read("locatorId", r.extra.attachedEmitterLocator.locatorId);
      f.Read("flags", r.extra.attachedEmitterLocator.flags);
      break;
    case db::kCalloutAttachedEmitterVolumes:
      f.Read("emitterAid", r.extra.attachedEmitterVolumes.emitterAid);
      f.Read("useAllVolumes", r.extra.attachedEmitterVolumes.useAllVolumes);
      f.Read("volMask", r.extra.attachedEmitterVolumes.volMask);
      f.Read("flags", r.extra.attachedEmitterVolumes.flags);
      break;
    case db::kCalloutRumble:
      f.Read("rumbleAid", r.extra.rumble.rumbleAid);
      f.Read("privateFlag", r.extra.rumble.privateFlag);
      break;
    case db::kCalloutFxCustom:
      f.Read("fxcustomAid", r.extra.fxCustom.fxcustomAid);
      break;
    case db::kCalloutCamShake:
      f.Read("camShakeAid", r.extra.camShake.camShakeAid);
      break;
    case db::kCalloutOneShotTune:
      f.Read("audioCue", r.extra.oneShotTune.audioCue);
      break;
    default:
      break;
  }
}

// The type of a name, kCalloutTypeCount for none.
uint16_t TypeOf(const nlohmann::json& object) {
  const auto found = object.is_object() ? object.find("calloutDb") : object.end();
  if (found == object.end() || !found->is_string()) {
    return db::kCalloutTypeCount;
  }
  for (uint16_t type = 0; type < db::kCalloutTypeCount; ++type) {
    if (found->get_ref<const std::string&>() == db::kCalloutTypeNames[type]) {
      return type;
    }
  }
  return db::kCalloutTypeCount;
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("callouts") || !json["callouts"].is_array() || json["callouts"].empty()) {
    *problem = request.file.string() + " is not a callout json (callouts, with its Null record last)";
    return false;
  }
  const nlohmann::json& callouts = json["callouts"];
  const size_t bytes = callouts.size() * sizeof(db::dbCallout_s);
  auto* records = static_cast<db::dbCallout_s*>(AllocateCleared(bytes, alignof(db::dbCallout_s)));
  if (records == nullptr) {
    *problem = "out of memory";
    return false;
  }
  std::vector<std::string> missing;
  std::string error;
  Fill fill(request.index, missing, error);
  for (size_t i = 0; i < callouts.size(); ++i) {
    const uint16_t type = TypeOf(callouts[i]);
    const bool last = i + 1 == callouts.size();
    if (type == db::kCalloutTypeCount || (type == db::kCalloutNull) != last) {
      if (error.empty()) {
        error = type == db::kCalloutTypeCount ? std::format("callouts[{}] is no type (its \"calloutDb\" must be a callout type's name)", i) : std::format("callouts[{}]: the Null record must be the last and only the last", i);
      }
      continue;
    }
    db::dbCallout_s& record = records[i];
    record.common.calloutDb = type;
    fill.Begin(callouts[i], std::format("callouts[{}] ({})", i, db::kCalloutTypeNames[type]));
    fill.Read("chainToParent", record.common.chainToParent);
    fill.Read("avCalloutId", record.common.avCalloutId);
    FillExtra(fill, record);
  }
  if (!missing.empty()) {
    std::string names;
    for (const std::string& item : missing) {
      names += std::format("{}{}", names.empty() ? "" : ", ", item);
    }
    *problem = std::format("{} lacks the field{} {}", request.file.string(), missing.size() == 1 ? "" : "s", names);
  } else if (!error.empty()) {
    *problem = std::format("{}: {}", request.file.string(), error);
  }
  if (!problem->empty()) {
    Free(records);
    return false;
  }
  out.kind = kKindRecords;
  out.data = records;
  out.dataSize = static_cast<uint32_t>(bytes);
  out.release = nullptr;  // one block from the native allocator
  return true;
}

}  // namespace

extern const Loader kLoaderCallout;
const Loader kLoaderCallout{
    .type = "callout",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
