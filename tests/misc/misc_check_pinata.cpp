// misc_check's kind checks of Pinata (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/pinataactor/pinataactor_accessory_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckSpeechPhrase(Check& c, const void* data) {
  const auto& r = *static_cast<const pinataactor::pinataactorSpeechPhraseAsset_s*>(data);
  c.T(0, 128, r.text, "text");
  c.T(128, 128, r.eventsTag, "eventsTag");
  c.T(256, 128, r.soundName, "soundName");
  c.I32(384, r.minLevel, "minLevel");
  c.I32(388, r.maxLevel, "maxLevel");
  c.T(392, 64, r.shopTextName, "shopTextName");
}

void CheckSpeechEvents(Check& c, const void* data) {
  const auto& r = *static_cast<const pinatajuice::pinatajuiceSpeech_s*>(data);
  // pinatajuiceSpeechEventsTick: events linked by their size (+12) up to one of type 0.
  size_t n = 0;
  for (size_t at = 0; at + 20 <= c.Size() && c.Word(at) != 0 && n < r.events.size(); ++n) {
    c.I32(at, r.events[n].type, "type");
    c.F32(at + 4, r.events[n].from, "from");
    c.F32(at + 8, r.events[n].to, "to");
    c.U32(at + 16, r.events[n].anim, "anim");
    if (c.Word(at + 12) == 0) break;
    at += c.Word(at + 12);
  }
  c.Count("events", n, r.events.size());
}

void CheckJuiceParams(Check& c, const void* data) {
  const auto& r = *static_cast<const pinatajuice::pinatajuiceCommonParams_s*>(data);
  c.F32(0, r.rotRate, "rotRate");
  c.F32(4, r.autoRotRate, "autoRotRate");
}

constexpr KindCheck kChecks[] = {
    {"speech phrase", CheckSpeechPhrase},
    {"speech events", CheckSpeechEvents},
    {"juice params", CheckJuiceParams},
};

}  // namespace

std::span<const KindCheck> ChecksPinata() {
  return kChecks;
}

}  // namespace detip::tests::misc
