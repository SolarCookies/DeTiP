// support_pinata_speechphraselist, native: the speech phrase lists of the characters who talk to the player: one list
// for the tags 1830 to 1839 and one shared by the two shopkeepers (398 and 399), each an asset id array of the
// character's phrases, opened on the first use and freed on the last. Placed here by the link order: the spade's
// queued actions.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

// The two lists (0x83D1DCF0 and the shopkeepers' after it at 0x83D1DCFC) and whether they were cleared once
// (0x83DC1FA4).
supportPinataSpeechPhraseList_s g_characterList = {};
supportPinataSpeechPhraseList_s g_shopkeeperList = {};
uint32_t g_listsInitialised = 0;

constexpr uint32_t kListAllocSize = 128;

constexpr int32_t kCharacterFirst = 1830;
constexpr int32_t kCharacterLast = 1839;
constexpr int32_t kShopkeeperFirst = 398;
constexpr int32_t kShopkeeperLast = 399;

bool IsShopkeeper(int32_t tag) {
  return tag >= kShopkeeperFirst && tag <= kShopkeeperLast;
}

// The list of a tag. Retail quirk: a tag of neither has no list, which the callers read through (address 0 on the
// guest; natively the program stops).
supportPinataSpeechPhraseList_s* ListOf(int32_t tag) {
  if (tag > kCharacterLast) {
    return nullptr;
  }
  if (tag >= kCharacterFirst) {
    return &g_characterList;
  }
  return IsShopkeeper(tag) ? &g_shopkeeperList : nullptr;
}

// The queued action kinds of the spade: a wait, a cursor glide and a dig; anything else ends the queue.
constexpr uint32_t kActionWait = 1;
constexpr uint32_t kActionGlide = 2;
constexpr uint32_t kActionDig = 3;

// The dig the spade sends (action 34, any trigger), the spade's idle mode and the dig animation's cycle time over its
// default.
constexpr uint32_t kDigAction = 34;
constexpr uint32_t kTriggerAny = 255;
constexpr uint32_t kSpadeModeIdle = 1;
constexpr float kCycleTimeScale = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720, 0.1

}  // namespace

// supportPinataSpeechphraseListInit(tag, pattern): the tag's phrase list opened on the assets matching pattern. A
// character's list replaces the one open; the shopkeepers' list is opened once and counted.
void supportPinataSpeechphraseListInit(int32_t tag, const char* pattern) {
  if (g_listsInitialised == 0) {
    g_shopkeeperList = {};
    g_characterList = {};
    g_listsInitialised = 1;
  }
  if (tag > kCharacterLast) {
    return;
  }
  if (tag >= kCharacterFirst) {
    if (g_characterList.array != nullptr) {
      supportPinataSpeechphraseListRelease(g_characterList.tag);
    }
    asset::assetIdArray_s* array = asset::assetIdArrayAllocX(kListAllocSize, 0);
    g_characterList.array = array;
    asset::assetDbGetList(array, pattern);
    g_characterList.tag = tag;
    g_characterList.uses = 1;
    return;
  }
  if (!IsShopkeeper(tag)) {
    return;
  }
  uint32_t uses = g_shopkeeperList.uses;
  if (g_shopkeeperList.array == nullptr) {
    asset::assetIdArray_s* array = asset::assetIdArrayAllocX(kListAllocSize, 0);
    g_shopkeeperList.array = array;
    asset::assetDbGetList(array, pattern);
    uses = 0;
    g_shopkeeperList.tag = tag;
  }
  g_shopkeeperList.uses = uses + 1;
}
DETIP_NATIVE(sub_8259E208, supportPinataSpeechphraseListInit);

// supportPinataSpeechphraseListRelease(tag): one use of the tag's list let go, the list freed on the last.
void supportPinataSpeechphraseListRelease(int32_t tag) {
  supportPinataSpeechPhraseList_s* list = ListOf(tag);
  --list->uses;
  if (list->uses != 0) {
    return;
  }
  asset::assetIdArrayFree(list->array);
  list->array = nullptr;
  list->tag = 0;
}
DETIP_NATIVE(sub_8259E308, supportPinataSpeechphraseListRelease);

// supportPinataSpeechphraseListInitShopkeeperList(tag): the shopkeeper's list opened on its stats' phrase pattern.
// Retail quirk: without a stats unit the stats are read from address 0 and the use count at 8 is lowered.
void supportPinataSpeechphraseListInitShopkeeperList(int32_t tag) {
  stats::statsManagerUnit_s* unit = StatsOpen(tag);
  supportPinataSpeechphraseListInit(tag, stats::statsShopkeeperGetSpeechPhrasePattern(StatsData(unit)));
  StatsClose(unit);
}
DETIP_NATIVE(sub_8259E398, supportPinataSpeechphraseListInitShopkeeperList);

// supportPinataSpeechphraseListGetPhrase(tag, index): the asset id string of phrase `index` of the tag's list (name
// guessed).
const char* supportPinataSpeechphraseListGetPhrase(int32_t tag, uint32_t index) {
  const asset::assetIdArray_s* array = ListOf(tag)->array;
  return reinterpret_cast<const char*>(array->aidList.base.get() + static_cast<uint32_t>(array->aidList.blockSize) * index);
}
DETIP_NATIVE(sub_8259E400, supportPinataSpeechphraseListGetPhrase);

// The two lists' asset id arrays, which the shops' controller reads inline (0x83D1DCF0 and 0x83D1DCFC, the first word
// of each list) as it looks up Lottie's phrases; null while a list is not open. Native only.
asset::assetIdArray_s* supportPinataSpeechphraseListGetShopkeeperList() {
  return g_characterList.array;
}

asset::assetIdArray_s* supportPinataSpeechphraseListGetHelperList() {
  return g_shopkeeperList.array;
}

// supportPinataSpeechphraseListGetPhraseId(tag, avoid): a random phrase of the shopkeepers' list other than avoid (the
// one said last); 0 when there is only one, -1 when there are none.
uint32_t supportPinataSpeechphraseListGetPhraseId([[maybe_unused]] int32_t tag, uint32_t avoid) {
  const uint32_t count = g_shopkeeperList.array->aidList.listSize;
  if (count == 0) {
    return 0xFFFFFFFFu;
  }
  if (count == 1) {
    return 0;
  }
  const float range = static_cast<float>(count);
  uint32_t phrase = 0;
  do {
    const uint32_t seed = NextRandomSeed();
    const float unit = std::bit_cast<float>((seed & ml::rnd::kMantissa) | ml::rnd::kOneExponent) - 1.0f;
    phrase = static_cast<uint32_t>(ml::ConvertToInt32TowardZero(unit * range));
  } while (phrase == avoid);
  return phrase;
}
DETIP_NATIVE(sub_8259E458, supportPinataSpeechphraseListGetPhraseId);

// supportPinataSpadeTickActionQueue(spade, queue): the spade's queued action ticked. A wait counts down by the tick and
// is removed when it runs out. A glide counts down too and moves the cursor from its start toward the cursor's own
// point by the share done, removed when it ends. A dig sends its action once (the pond hole set from the action and
// the marker's hole avatars given its depth) and sets the spade's dig animation cycle. Any other action ends the
// queue: the list is freed and the spade stops being used (its cursor's area cleared and it goes idle). Returns 1
// while the queue runs, 0 when it is empty or ended.
uint32_t supportPinataSpadeTickActionQueue(avatar::avatarInst_s* spade, Ptr<ds::dsList2_s>* queue) {
  ds::dsList2_s* list = *queue;
  if (list == nullptr) {
    return 0;
  }
  auto* action = reinterpret_cast<supportPinataSpadeAction_s*>(list->base.get());
  const uint32_t type = action->type;
  if (type == kActionWait) {
    const float left = action->left - spade->_timer.secs;
    action->left = left;
    if (left < 0.0f) {
      ds::dsList2RemoveBlock(list, action);
    }
    return 1;
  }
  if (type == kActionGlide) {
    const float left = action->left - spade->_timer.secs;
    action->left = left;
    if (left < 0.0f) {
      action->left = 0.0f;
    }
    const float share = action->left / action->length;
    cursor::cursorInst_s* cursor = entity::entityAvatarPinataSpadeGetCursor(spade);
    const ml::mlVec* to = cursor::cursorInstGetPos(cursor);
    const float rest = 1.0f - share;
    const float toX = to->x * share;
    const float fromY = action->from.y * rest;
    const float fromZ = action->from.z * rest;
    ml::mlVec pos{toX + action->from.x * rest, fromY + to->y * share, fromZ + to->z * share};
    cursor::cursorInstSetPosAndRot(cursor, &pos, nullptr, 0);
    if (action->left == 0.0f) {
      ds::dsList2RemoveBlock(list, action);
    }
    return 1;
  }
  if (type == kActionDig) {
    if (action->sent != 0) {
      return 1;
    }
    cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(entity::entityAvatarPinataSpadeGetCursor(spade));
    const float size = action->from.x;
    entity::CursorAvatarOf(marker->tokens[0].get())->size.target = size;
    entity::CursorAvatarOf(marker->tokens[1].get())->size.target = size;
    const float first = action->from.x;
    const float second = action->from.y;
    float* pondHole = entity::entityAvatarPinataSpadeGetPondHole(spade);
    supportPinataActionExec_s dig{};
    dig.unknown_04 = 0;
    pondHole[0] = second;
    dig.unknown_08 = 1;
    pondHole[1] = first;
    dig.action = kDigAction;
    pondHole[2] = 0.0f;
    dig.unknown_0C = 1;
    action->sent = meSendActionExecuteMessageWithTrigger(spade, &dig, nullptr, 0, kTriggerAny, 0);
    const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(spade);
    anim::animMixer_s* mixer = spade->_anim.mixer;
    const float time = cycle * kCycleTimeScale;
    if (mixer != nullptr) {
      avatar::animMixerSetStreamCycleTime(mixer, 0, time);
    }
    return 1;
  }
  ds::dsList2Destruct(list);
  gl::glMemFree(*queue);
  *queue = nullptr;
  // entityAvatarPinataSpadeStopUsing, inlined behind a test of its own address (never null, so always run).
  cursor::cursorAreaClear(cursor::cursorInstGetArea(entity::entityAvatarPinataSpadeGetCursor(spade)));
  entity::entityAvatarPinataSpade_meSetMode(spade, kSpadeModeIdle);
  return 0;
}
DETIP_NATIVE(sub_8259DFC0, supportPinataSpadeTickActionQueue);

}  // namespace detip::native::support
