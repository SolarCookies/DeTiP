// pinataactor_stats, native: a pinata's fighting stats: its fight ability and its aggression, from its stats, its
// garden, its accessories and its happy meter.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_pending.h"
#include "game/pinataactor/pinataactor_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::pinataactor {

namespace {

constexpr uint32_t kBonusFight = 0;
constexpr uint32_t kBonusAggression = 4;
constexpr uint8_t kFightAbilityMin = 1;
constexpr uint8_t kFightAbilityMax = 20;
constexpr int32_t kAngryModeFirst = 5;  // the happy meter modes that lower the aggression
constexpr int32_t kAngryModeLast = 6;

constexpr float kMaxAggression = 10.0f;  // 0x8210A9F4

}  // namespace

// pinataactorStatsGetFightAbility(actor, fightAbility): the stats' fight ability plus the accessories' fight bonus, as
// a byte clamped to 1..20.
void pinataactorStatsGetFightAbility(avatar::avatarInst_s* actor, uint8_t* fightAbility) {
  const stats::statsCommon_s* stats = OwnJuiceStats(actor);
  const uint8_t base = stats::statsCommonGetFightAbility(stats);
  *fightAbility = base;
  const uint8_t ability = static_cast<uint8_t>(base + pinataactorAccessoryGetBonus(actor, kBonusFight));
  *fightAbility = ability;
  if (ability < kFightAbilityMin) {
    *fightAbility = kFightAbilityMin;
  } else {
    *fightAbility = std::min(ability, kFightAbilityMax);
  }
}
DETIP_NATIVE(sub_82511440, pinataactorStatsGetFightAbility);

// pinataactorStatsGetAggressionLevel(actor): the stats' aggression (scaled by the garden when it says so) plus the
// accessories' bonus, 2 less (but at least 1) in happy meter modes 5 and 6, clamped to 1..10 with fsel.
int32_t pinataactorStatsGetAggressionLevel(avatar::avatarInst_s* actor) {
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
  const stats::statsCommon_s* stats = OwnJuiceStats(actor);
  const int32_t scaled = garden::gardenMainGetAggressionScaled(garden);
  const float scale = garden::gardenMainGetAggressionScale(garden);
  int32_t aggression = stats::statsCommonGetAggression(stats);
  if (scaled > 0) {
    const float base = static_cast<float>(aggression);
    aggression = ml::fpu::ConvertToInt32TowardZero(base * scale);
  }
  int32_t level = static_cast<int32_t>(pinataactorAccessoryGetBonus(actor, kBonusAggression)) + aggression;
  const int32_t mode = entity::entityBodyPinataHappyMeterGetMode(EntityBodyOf(actor::ActorOf(actor)->body));
  if (mode >= kAngryModeFirst && mode <= kAngryModeLast) {
    level -= 2;
    level = std::max(level, 1);
  }
  const float value = static_cast<float>(level);
  return ml::fpu::ConvertToInt32TowardZero(std::min(std::max(1.0f, value), kMaxAggression));
}
DETIP_NATIVE(sub_825114C8, pinataactorStatsGetAggressionLevel);

}  // namespace detip::native::pinataactor
