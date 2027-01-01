// misc_check's kind checks of Challenge (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/challenge/challenge_requirement_inst.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckChallengeRequirements(Check& c, const void* data) {
  const auto& r = *static_cast<const challenge::challengeRequirementList_s*>(data);
  // meInitReqsInst: records linked by their size (+0) up to one of kind 0 (+4).
  size_t n = 0;
  for (size_t at = 0; at + 8 <= c.Size() && c.Word(at + 4) != 0 && n < r.records.size(); ++n) {
    const challenge::challengeRequirementRecord_s& record = r.records[n];
    c.I32(at + 4, record.kind, "kind");
    if (record.kind == challenge::kChallengeRecordCountry) {
      c.U32(at + 8, record.country.country, "country");
      c.I32(at + 0xC, record.country.continent, "continent");
      c.T(at + 0x10, 128, record.country.aidsPattern, "aidsPattern");
      c.T(at + 0x90, 128, record.country.namesPattern, "namesPattern");
      c.U32(at + 0x110, record.country.value, "value");
    } else if (record.kind == challenge::kChallengeRecordTutorial) {
      const challenge::challengeRequirementTutorialRecord_s& t = record.tutorial;
      c.A(at + 8, t.aid, "aid");
      c.A(at + 0x10, t.aid10, "aid10");
      c.A(at + 0x18, t.aid18, "aid18");
      c.A(at + 0x20, t.aid20, "aid20");
      c.A(at + 0x28, t.aid28, "aid28");
      c.A(at + 0x30, t.aid30, "aid30");
      c.U32(at + 0x38, t.word38, "word38");
      c.A(at + 0x40, t.aid40, "aid40");
    }
    if (c.Word(at) == 0) { ++n; break; }
    at += c.Word(at);
  }
  c.Count("records", n, r.records.size());
}

constexpr KindCheck kChecks[] = {
    {"challenge requirements", CheckChallengeRequirements},
};

}  // namespace

std::span<const KindCheck> ChecksChallenge() {
  return kChecks;
}

}  // namespace detip::tests::misc
