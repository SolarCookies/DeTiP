// pinatajuice_expression, native: a pinata kind's expression parameters (the asset its stats name at +616, the record
// pinatajuiceExpressionParams_s): opened, and their nine expressions copied to an avatar.

#include <cstring>

#include "game/asset/asset.h"
#include "game/pinatajuice/pinatajuice_support.h"
#include "game/stats/stats.h"
#include "core/native.h"

namespace detip::native::pinatajuice {

// pinatajuiceExpressionGetParams(owner, tag): the expression params of the tag's pinata kind opened, or null without
// stats or without an expression aid.
const pinatajuiceExpressionParams_s* pinatajuiceExpressionGetParams([[maybe_unused]] int32_t owner, int32_t tag) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  if (unit == nullptr) {
    return nullptr;
  }
  uint8_t aid[kAidSize];
  std::memcpy(aid, stats::statsCommonGetExpressionAid(unit->common), kAidSize);
  StatsClose(unit);
  if (!IsAidSet(aid)) {
    return nullptr;
  }
  return static_cast<const pinatajuiceExpressionParams_s*>(asset::assetManOpen_821D1CD0(aid));
}
DETIP_NATIVE(sub_82518120, pinatajuiceExpressionGetParams);

// pinatajuiceExpressionSetupParams(params, owner, tag): each of the tag's params' nine expressions that names a database
// asset copied into the avatar parameters (its aid and blend time, 16 bytes each, from the second expression on: the
// first is the avatar's own), and the params closed. Stage 1 names the first argument the avatar; its callers pass the
// parameters a pinata avatar is about to be made from (+312 is expressions[1] of avatarParams_s).
void pinatajuiceExpressionSetupParams(avatar::avatarParams_s* params, int32_t owner, int32_t tag) {
  const pinatajuiceExpressionParams_s* expressions = pinatajuiceExpressionGetParams(owner, tag);
  if (expressions == nullptr) {
    return;
  }
  for (uint32_t anim = 0; anim < kExpressionAnimCount; ++anim) {
    const avatar::avatarExpressionParams_s& expression = expressions->*kExpressionParams[anim];
    if (!IsAidSet(expression.aid)) {
      continue;
    }
    params->expressions[kFirstJuiceExpression + anim] = expression;
  }
  asset::assetManCloseData(expressions);
}
DETIP_NATIVE(sub_825181F0, pinatajuiceExpressionSetupParams);

}  // namespace detip::native::pinatajuice
