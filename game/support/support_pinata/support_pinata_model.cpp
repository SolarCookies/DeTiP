// support_pinata_model, native: the models an avatar shows: a random one of the alternatives matching a name, and the
// variant models of a default model ("<name>_default<suffix>"), set on the avatar when they exist.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/avatar/avatar.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "game/support/support_pinata_msg_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace pinata_msg;

namespace {

constexpr uint32_t kNameSize = 128;
constexpr const char* kSeparator = "_";         // 0x82113610
constexpr const char* kDefault = "default";     // 0x82115BCC
constexpr uint32_t kDefaultLength = 7;
constexpr const char* kFormatJoin = "%s_%s";    // 0x8212AEC0
constexpr const char* kFormatAppend = "%s%s";   // 0x82111144
constexpr const char* kFormatNumber = "%d";     // 0x82113F98

// The aid an avatar without a model compares with (0x8210A230, all zero).
constexpr uint8_t kNoModel[kAidSize] = {};

constexpr uint32_t kCaseMask = 0xDF;  // the letter case bit cleared, as the original compares

}  // namespace

// supportPinataModelSelectAlternativeModel(name): name (128 characters) replaced by one of the assets matching it,
// chosen at random. Retail quirk: when no array can be allocated the original writes 0 to guest address 0; natively it
// returns.
void supportPinataModelSelectAlternativeModel(char* name) {
  asset::assetIdArray_s* const array = asset::assetIdArrayAllocX(kNameSize, 0u);
  if (array == nullptr) {
    return;
  }
  asset::assetDbGetList(array, name);
  const int32_t count = static_cast<int32_t>(array->aidList.listSize);
  if (count > 0) {
    const uint32_t seed = NextRandomSeed();
    const float range = static_cast<float>(count);
    const float unit = RandomUnit(seed);
    const uint32_t index = static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(unit * range));
    const auto* const choice = reinterpret_cast<const char*>(array->aidList.base + array->aidList.blockSize * index);
    libcmt::strncpy_s(name, kNameSize, choice, kNameSize - 1);
  }
  asset::assetIdArrayFree(array);
}
DETIP_NATIVE(sub_82587198, supportPinataModelSelectAlternativeModel);

// supportPinataModelChangeModelSpecificById(avatar, id): the avatar's default model swapped for its variant `id`
// ("<name>_default<id>"; id 0 for the plain default).
void supportPinataModelChangeModelSpecificById(avatar::avatarInst_s* avatar, uint32_t id) {
  char converted[kNameSize];
  char suffixText[kNameSize];
  const char* suffix = nullptr;
  if (id != 0) {
    suffix = suffixText;
    libcmt::sprintf_s(suffixText, kNameSize, kFormatNumber, id);
  }
  const char* const name = avatar::avatarModelGetDbModelAid(avatar);
  if (meSupportPinataModelConvertToDefault(name, converted, suffix) != 0) {
    meSupportPinataModelSetNewAid(avatar, converted, 0u);
  }
}
DETIP_NATIVE(sub_82587288, supportPinataModelChangeModelSpecificById);

// meSupportPinataModelSetNewAid(avatar, name, unused): the avatar's model set to the model `name`, or to its default
// when that does not exist, unless the avatar shows it already; the juice's model version is cleared then.
void meSupportPinataModelSetNewAid(avatar::avatarInst_s* avatar, const char* name, uint32_t /*unused*/) {
  uint8_t aid[kAidSize];
  asset::statsCommonGetStatsAidFromTag(name, aid);
  if (asset::assetDbExists(aid) == 0) {
    char fallback[kNameSize];
    meSupportPinataModelConvertToDefault(name, fallback, nullptr);
    asset::statsCommonGetStatsAidFromTag(fallback, aid);
  }
  const model::modelInst_s* const draw = avatar->_model.draw;
  const uint8_t* const model = draw != nullptr ? gl::glModelGetAid(draw) : kNoModel;
  if (AidWord(model) == AidWord(aid)) {
    return;
  }
  pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(avatar);
  avatar::avatarModelSetDbModel(avatar, aid);
  juice->modelVersionId = 0;
}
DETIP_NATIVE(sub_825873E0, meSupportPinataModelSetNewAid);

// meSupportPinataModelConvertToDefault(name, out, suffix): for a name whose last part is "default" (compared without
// letter case), the name up to that part, then "_default" and the suffix, written to out (128 characters). Zero, with
// out emptied, for any other name. Retail quirks: a space compares equal to the end of the string, and the buffer is
// printed over itself.
uint32_t meSupportPinataModelConvertToDefault(const char* name, char* out, const char* suffix) {
  char buffer[kNameSize];
  out[0] = '\0';
  const char* const last = gl::glStringSearchForLastString(name, kSeparator);
  if (last == nullptr) {
    return 0;
  }
  for (uint32_t i = 0; i < kDefaultLength; ++i) {
    const uint32_t a = static_cast<uint8_t>(last[1 + i]) & kCaseMask;
    const uint32_t b = static_cast<uint8_t>(kDefault[i]) & kCaseMask;
    if (a != b) {
      return 0;
    }
    if (a == 0) {
      break;
    }
  }
  libcmt::strncpy_s(buffer, kNameSize, name, static_cast<uint32_t>(last - name));
  libcmt::sprintf_s(buffer, kNameSize, kFormatJoin, buffer, kDefault);
  if (suffix != nullptr) {
    uint32_t length = 0;
    while (suffix[length] != '\0') {
      ++length;
    }
    if (length != 0) {
      libcmt::sprintf_s(buffer, kNameSize, kFormatAppend, buffer, suffix);
    }
  }
  libcmt::strncpy_s(out, kNameSize, buffer, kNameSize - 1);
  return 1;
}
DETIP_NATIVE(sub_82587488, meSupportPinataModelConvertToDefault);

}  // namespace detip::native::support
