// support_pinata_meet, native: how a pinata responds when it meets another: a response picked at random from the ones
// its aggression level allows for the kind of meeting.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_misc_types.h"
#include "game/avatar/avatar_types.h"
#include "game/pinataactor/pinataactor.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "game/support/support_pinata_msg_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace pinata_msg;

namespace {

constexpr const char* kMeetResponseRef = "meetresponse";  // 0x8213F080

// The meet response asset (aid_misc_pinata_meet_response, its record asset::assetMiscWords_s, the json's responses): a
// mask of responses (a word) per aggression level (from 1) and meeting kind (from 1), eight kinds a level.
constexpr uint32_t kKindsPerLevel = 8;

// Two pinatas of the same tag never take response 0; with nothing left they take response 6.
constexpr uint32_t kSameTagMask = ~1u;
constexpr uint32_t kFallbackMask = 64;

}  // namespace

// supportPinataMeetGetResponse(actor, kind, other): the response of actor meeting other in a meeting of `kind`.
uint32_t supportPinataMeetGetResponse(avatar::avatarInst_s* actor, uint32_t kind, avatar::avatarInst_s* other) {
  uint8_t aid[kAidSize];
  game::gameAssetRefGetAid(kMeetResponseRef, aid);
  const auto* const responses = static_cast<const asset::assetMiscWords_s*>(asset::assetManOpen_821D1CD0(aid));
  const uint32_t level = static_cast<uint32_t>(pinataactor::pinataactorStatsGetAggressionLevel(actor));
  uint32_t mask = responses->values[level * kKindsPerLevel + kind - kKindsPerLevel];
  if (actor->_pinata.tag == other->_pinata.tag) {
    mask &= kSameTagMask;
    if (mask == 0) {
      mask = kFallbackMask;
    }
  }
  const uint32_t response = supportPinataMeet_meExtractRandomIdFromMask(mask);
  asset::assetManCloseData(responses);
  return response;
}
DETIP_NATIVE(sub_82586B78, supportPinataMeetGetResponse);

// supportPinataMeet_meExtractRandomIdFromMask(mask): the index of one of the mask's set bits, chosen at random.
uint32_t supportPinataMeet_meExtractRandomIdFromMask(uint32_t mask) {
  uint32_t count = 0;
  for (uint32_t bits = mask; bits != 0; bits &= bits - 1) {
    ++count;
  }
  const uint32_t seed = NextRandomSeed();
  const float range = static_cast<float>(count);
  const float unit = RandomUnit(seed);
  int32_t left = ml::fpu::ConvertToInt32TowardZero(unit * range + 1.0f);
  uint32_t bit = 1;
  uint32_t index = 0;
  while (left != 0) {
    if ((bit & mask) != 0) {
      --left;
    }
    bit <<= 1;
    ++index;
  }
  return index - 1;
}
DETIP_NATIVE(sub_82586C08, supportPinataMeet_meExtractRandomIdFromMask);

}  // namespace detip::native::support
