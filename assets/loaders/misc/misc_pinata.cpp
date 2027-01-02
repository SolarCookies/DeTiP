// The misc loader's kinds of the speech phrases, speech events and juice params (misc_kinds.h): each fills the record its reader casts assetManOpen's pointer to,
// from the json's fields by name (docs/native_install.md 10.4, Misc as native records).

#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinatajuice/pinatajuice_types.h"

namespace detip::native::assets::misc {

namespace {

using records::BytesOf;
using records::Fields;

// The phrase's least and greatest player level, in the json under the name the converter gives bytes it has no name for.
// A mod's phrase may leave them out: it then suits every level.
constexpr const char* kSpeechPhraseLevels = "unknown_180+0x0";

bool SpeechPhrase(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  pinataactor::pinataactorSpeechPhraseAsset_s phrase;
  fields.Read("text", phrase.text);
  fields.Read("eventsTag", phrase.eventsTag);
  fields.Read("soundName", phrase.soundName);
  if (fields.Has(kSpeechPhraseLevels)) {
    int32_t levels[2] = {};
    fields.Read(kSpeechPhraseLevels, levels);
    phrase.minLevel = levels[0];
    phrase.maxLevel = levels[1];
  }
  fields.Read("shopTextName", phrase.shopTextName);
  return fields.Give(std::move(phrase), sizeof(phrase), out, problem);
}

bool SpeechEvents(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  pinatajuice::pinatajuiceSpeech_s speech;
  const uint32_t count = fields.Count("events");
  for (uint32_t i = 0; i < count; ++i) {
    pinatajuice::pinatajuiceSpeechEvent_s event{};
    fields.Read(Fields::Item("events", i, "type"), event.type);
    if (event.type == 0) {
      break;
    }
    fields.Read(Fields::Item("events", i, "from"), event.from);
    fields.Read(Fields::Item("events", i, "to"), event.to);
    fields.Read(Fields::Item("events", i, "anim"), event.anim);
    speech.events.push_back(event);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(speech)) + BytesOf(speech.events);
  return fields.Give(std::move(speech), bytes, out, problem);
}

bool JuiceParams(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  pinatajuice::pinatajuiceCommonParams_s params{};
  fields.Read("rotRate", params.rotRate);
  fields.Read("autoRotRate", params.autoRotRate);
  return fields.Give(std::move(params), sizeof(params), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"speech phrase", SpeechPhrase},
    {"speech events", SpeechEvents},
    {"juice params", JuiceParams},
};

}  // namespace

std::span<const MiscKind> MiscKindsPinata() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
