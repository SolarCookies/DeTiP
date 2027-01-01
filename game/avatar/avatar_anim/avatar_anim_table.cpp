// avatar_anim_table, native: animations played by their label in the avatar's anim table: variants ("label_[variant]"),
// numbered alternatives ("label?" picks one of label1, label2, ... at random) and the stream parameters an entry sets.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/anim/anim.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "lib/anim/anim.h"
#include "ml/ml_fpu.h"

namespace detip::native::avatar {

namespace {

constexpr const char* kFormatVariant = "%s_[%s]";  // 0x82113FA4
constexpr const char* kFormatNumber = "%d";        // 0x82113F98
constexpr const char* kFormatNumbered = "%s%d%s";  // 0x82113F9C
constexpr const char* kFormatPlain = "%s%s";       // 0x82111144
constexpr const char* kEmptySuffix = "";           // 0x820A0E08

constexpr uint32_t kLabelBufferSize = 128;
constexpr uint32_t kLabelSize = 32;  // avatarAnimTableGetLabel's out

constexpr char kRandomMark = '?';

constexpr float kTweenTimeDefault = 0.5f;  // 0x820CC70C: the tween a table entry leaves as it is
constexpr float kTweenTimeMoving = 0.2f;   // 0x820C92DC: the longest tween into forward motion

// The static buffer the entry's label is built in (0x83EB08B8).
char gLabel[kLabelBufferSize];

const anim::animTableEntry_s* FindEntry(const avatarInst_s* inst, const char* label) {
  return anim::animTableFindEntry(inst->_anim.table, label);
}

// n appended to the string at `at` in decimal (glStringSupportCatInt, which the native program cannot call: it copies
// its digits from the guest stack below its caller). n is never 0 or below here.
void CatInt(int32_t n, char* at) {
  char digits[12];
  int32_t count = 0;
  uint32_t value = static_cast<uint32_t>(n);
  while (value != 0) {
    digits[count++] = static_cast<char>('0' + value % 10);
    value /= 10;
  }
  while (count > 0) {
    *at++ = digits[--count];
  }
  *at = 0;
}

// The number n written at the end of the label being built: as digits, or "0" for n == 0.
void AppendNumber(char* at, int32_t n) {
  char* end = at + std::strlen(at);
  if (n == 0) {
    end[0] = '0';
    end[1] = 0;
  } else {
    CatInt(n, end);
  }
}

// The entry of label (its variant, else the label itself), or null.
const anim::animTableEntry_s* EntryOrPlain(avatarInst_s* inst, const char* label, const char* variant) {
  const anim::animTableEntry_s* entry = avatarAnimTableGetAnimTableEntry(inst, label, variant);
  if (entry == nullptr) {
    if (variant == nullptr) {
      return nullptr;
    }
    entry = avatarAnimTableGetAnimTableEntry(inst, label, nullptr);
  }
  return entry;
}

}  // namespace

// avatarAnimTableSetAnim(inst, label, variant): the table entry of label (its variant, else the label itself) played.
// Returns the entry, or null when the avatar has no table or no such entry.
const anim::animTableEntry_s* avatarAnimTableSetAnim(avatarInst_s* inst, const char* label, const char* variant) {
  if (inst->_anim.table == nullptr) {
    return nullptr;
  }
  const anim::animTableEntry_s* entry = EntryOrPlain(inst, label, variant);
  if (entry == nullptr) {
    return nullptr;
  }
  avatarAnimTableSetAnimFromExternTableEntry(inst, inst->_anim.table, entry);
  return entry;
}
DETIP_NATIVE(sub_821DD6D0, avatarAnimTableSetAnim);

// avatarAnimTableSetAnimSafe(inst, label, variant): as avatarAnimTableSetAnim, but only when the entry's animation
// asset exists.
const anim::animTableEntry_s* avatarAnimTableSetAnimSafe(avatarInst_s* inst, const char* label, const char* variant) {
  if (inst->_anim.table == nullptr) {
    return nullptr;
  }
  const anim::animTableEntry_s* entry = EntryOrPlain(inst, label, variant);
  if (entry == nullptr) {
    return nullptr;
  }
  if (asset::assetDbExists(entry->animName) == 0) {
    return nullptr;
  }
  avatarAnimTableSetAnimFromExternTableEntry(inst, inst->_anim.table, entry);
  return entry;
}
DETIP_NATIVE(sub_821DD760, avatarAnimTableSetAnimSafe);

// avatarAnimTableSetAnimFromExternTableEntry(inst, table, entry): entry of any table played on its stream. Tweening
// from another table entry takes the shorter of the two tweens, where either differs from the default 0.5; an entry
// moving the avatar forward tweens 0.2 at most. The forceKeepCycle and forceNoTween requests are used up. Returns
// avatarAnimSetAnim's result.
uint32_t avatarAnimTableSetAnimFromExternTableEntry(avatarInst_s* inst, anim::animTable_s* table, const anim::animTableEntry_s* entry) {
  anim::animMixerStreamParams_s params{};
  avatarAnim_s& anim = inst->_anim;
  anim::animTableEntryInitialiseStreamParams(table, entry, &params, anim.forceKeepCycle, anim.forceNoTween);
  const anim::animMixer_s* mixer = anim.mixer;
  const int32_t stream = entry->stream;
  if (mixer != nullptr) {
    const anim::animMixerStreamUnit_s* unit = &mixer->streamUnits[stream];
    const anim::animCtrl_s* ctrl = unit->anCtrl;
    if (ctrl != nullptr && asset::LoadAid(ctrl->state.animAid) != 0 && anim.forceNoTween == 0) {
      const anim::animTableEntry_s* previous = unit->anCtrl != nullptr ? unit->dataPtr.get() : nullptr;
      if (previous != nullptr) {
        const float wanted = params.tweenTime;
        float tween = previous->tweenTime;
        const bool wantedSet = !(wanted == kTweenTimeDefault);
        const bool previousSet = !(tween == kTweenTimeDefault);
        if (wantedSet) {
          if (previousSet) {
            const float difference = wanted - tween;
            tween = difference >= 0.0f ? tween : wanted;
          } else {
            tween = wanted;
          }
        } else if (!previousSet) {
          tween = kTweenTimeDefault;
        }
        params.tweenTime = tween;
      }
    }
  }
  if (avatarAnimIsMoveDataPresentInStream(inst, static_cast<uint32_t>(stream)) != 0) {
    anim::animCtrl_s* ctrl = anim.mixer->streamUnits[stream].anCtrl;
    float moveX;
    float moveY;
    float forward;
    anim::animGetMoveDataTranslationRelative(&ctrl->state.header, &moveX, &moveY, &forward);
    if (forward > 0.0f && params.tweenTime > kTweenTimeMoving) {
      params.tweenTime = kTweenTimeMoving;
    }
  }
  const uint32_t started = avatarAnimSetAnim(inst, static_cast<uint32_t>(stream), &params, entry->animName);
  anim.forceKeepCycle = 0;
  anim.forceNoTween = 0;
  return started;
}
DETIP_NATIVE(sub_821DD800, avatarAnimTableSetAnimFromExternTableEntry);

// avatarAnimTableGetAnimCount(inst, label): how many numbered alternatives label1, label2, ... the table has: 0 when
// label itself is an entry, -1 when there are none.
int32_t avatarAnimTableGetAnimCount(avatarInst_s* inst, const char* label) {
  const anim::animTable_s* table = inst->_anim.table;
  char buffer[kLabelSize];
  avatarAnimTableGetLabel(label, 0, kEmptySuffix, buffer);
  if (anim::animTableFindEntry(table, buffer) != nullptr) {
    return 0;
  }
  const uint32_t length = static_cast<uint32_t>(std::strlen(buffer));
  const uint32_t room = kLabelSize - length;
  char* number = buffer + length;
  int32_t count = 0;
  libcmt::sprintf_s(number, room, kFormatNumber, 1);
  if (anim::animTableFindEntry(table, buffer) == nullptr) {
    return -1;
  }
  do {
    ++count;
    libcmt::sprintf_s(number, room, kFormatNumber, count + 1);
  } while (anim::animTableFindEntry(table, buffer) != nullptr);
  return count;
}
DETIP_NATIVE(sub_821DD9A0, avatarAnimTableGetAnimCount);

// avatarAnimTableGetLabel(label, number, suffix, out): out = label, number (when positive) and suffix, 32 bytes at most.
char* avatarAnimTableGetLabel(const char* label, int32_t number, const char* suffix, char* out) {
  if (number > 0) {
    libcmt::sprintf_s(out, kLabelSize, kFormatNumbered, label, number, suffix);
  } else {
    libcmt::sprintf_s(out, kLabelSize, kFormatPlain, label, suffix);
  }
  return out;
}
DETIP_NATIVE(sub_821DDAA0, avatarAnimTableGetLabel);

// avatarAnimTableGetAnimTableEntry(inst, label, variant): the table entry of "label_[variant]" with a variant, else of
// label; a label with '?' stands for one of its numbered alternatives (the text before the '?' and 1..n), picked with
// the global random generator. Null when there is none.
const anim::animTableEntry_s* avatarAnimTableGetAnimTableEntry(avatarInst_s* inst, const char* label, const char* variant) {
  if (inst->_anim.table == nullptr || label == nullptr) {
    return nullptr;
  }
  if (variant != nullptr) {
    libcmt::sprintf_s(gLabel, kLabelBufferSize, kFormatVariant, label, variant);
    return FindEntry(inst, gLabel);
  }
  const char* mark = std::strchr(label, kRandomMark);
  if (mark == nullptr) {
    return FindEntry(inst, label);
  }
  const uint32_t prefix = static_cast<uint32_t>(mark - label);
  libcmt::strncpy_s(gLabel, kLabelBufferSize, label, prefix);
  char* number = gLabel + prefix;
  int32_t found = 0;
  for (;;) {
    *number = 0;
    AppendNumber(number, found == -1 ? 0 : found + 1);
    if (FindEntry(inst, gLabel) == nullptr) {
      break;
    }
    ++found;
  }
  if (found == 0) {
    return nullptr;
  }
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const uint32_t next = *seed * ml::rnd::kMultiplier + ml::rnd::kIncrement;
  *seed = next;
  *number = 0;
  const float oneToTwo = std::bit_cast<float>((next & ml::rnd::kMantissa) | ml::rnd::kOneExponent);
  const float count = static_cast<float>(found);
  const float pick = (oneToTwo - 1.0f) * count;
  const int32_t choice = ml::fpu::ConvertToInt32TowardZero(pick) + 1;
  AppendNumber(number, choice);
  return FindEntry(inst, gLabel);
}
DETIP_NATIVE(sub_821DDB10, avatarAnimTableGetAnimTableEntry);

}  // namespace detip::native::avatar
