// game_asset_ref, native: tables that map a label to an asset id (stage 1 game/game/game_asset/game_asset_ref.cpp),
// loaded from the "aid_misc_<platform>_gameassetref_*" assets (their native record gameAssetRefTable_s, filled by the
// misc loader from the installed json) and searched by label.

#include <algorithm>
#include <cstdint>
#include <vector>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/game/game.h"
#include "game/game/game_pending.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"

namespace detip::native::game {

namespace {

constexpr const char* kPattern = "aid_misc_%s_gameassetref_*";  // 0x82119AC8
constexpr uint32_t kAidListAllocSize = 128;
constexpr uint32_t kPatternSize = 176;  // the original's frame room for the pattern

// The tables' order: by label (glStringCompare, 0x821D14F8, qsort's compare on the console). The labels of a table
// are distinct, so the order is the console's.
bool LabelBefore(const gameAssetRef_Link_Structure_s& a, const gameAssetRef_Link_Structure_s& b) {
  return gl::glStringCompare(a.aidLabel.c_str(), b.aidLabel.c_str()) < 0;
}

// The middle of a search range, as the original halves it (toward zero, with 32 bit wraparound in the sum).
int32_t Middle(int32_t low, int32_t high) {
  return static_cast<int32_t>(static_cast<uint32_t>(high) + static_cast<uint32_t>(low)) / 2;
}

}  // namespace

Ptr<gameAssetRef_s>* gameAssetRefGetFirst() {
  static Ptr<gameAssetRef_s>* first = New<Ptr<gameAssetRef_s>>();
  return first;
}

// gameAssetRefInit(): every asset reference table the asset database lists for this platform registered. The
// original frees the aid array inline (assetIdArrayFree's body).
void gameAssetRefInit() {
  char pattern[kPatternSize];
  asset::assetIdPrintf(pattern, kPattern, app::appMainGetAssetPrefix());
  asset::assetIdArray_s* array = asset::assetIdArrayAllocX(kAidListAllocSize, 0);
  asset::assetDbGetList(array, pattern);
  const ds::dsList2_s& aids = array->aidList;
  const uint32_t count = aids.listSize;
  for (uint32_t i = 0; i < count; ++i) {
    gameAssetRefRegisterNewAssetRef(reinterpret_cast<const char*>(aids.base.get() + static_cast<uint32_t>(aids.blockSize) * i));
  }
  asset::assetIdArrayFree(array);
}
DETIP_NATIVE(sub_82221358, gameAssetRefInit);

// gameAssetRefGetAidString(label, aidText): each table binary searched for the label, its aid's text (127 characters
// at most) copied to aidText. 0, with aidText empty, when no table has it.
int32_t gameAssetRefGetAidString(const char* label, char* aidText) {
  for (gameAssetRef_s* ref = *gameAssetRefGetFirst(); ref != nullptr; ref = reinterpret_cast<gameAssetRef_s*>(ref->listData.nextPtr.get())) {
    const int32_t count = ref->numEntries;
    const std::vector<gameAssetRef_Link_Structure_s>& links = ref->table->links;
    int32_t low = 0;
    int32_t high = static_cast<int32_t>(static_cast<uint32_t>(count) - 1);
    int32_t middle = high / 2;
    bool exhausted = count <= 0;
    if (count > 0) {
      int32_t state = 0;
      do {
        if (low > high) {
          exhausted = true;
          break;
        }
        const int32_t order = gl::glStringCompare(links[static_cast<uint32_t>(middle)].aidLabel.c_str(), label);
        if (order < 0) {
          state = 2;
          low = middle + 1;
        } else if (order > 0) {
          state = 1;
          high = middle - 1;
        } else {
          state = 0;
        }
        if (state > 0) {
          middle = Middle(low, high);
        }
      } while (state > 0);
    }
    if (exhausted) {
      continue;
    }
    libcmt::strncpy_s(aidText, kAssetRefAidSize, links[static_cast<uint32_t>(middle)].assetId.c_str(), kAssetRefAidSize - 1);
    return 1;
  }
  aidText[0] = 0;
  return 0;
}
DETIP_NATIVE(sub_822214B0, gameAssetRefGetAidString);

// gameAssetRefGetAid(label, aid): the aid the label stands for, or a cleared aid and 0 when no table has it.
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid) {
  char text[kAssetRefAidSize];
  if (gameAssetRefGetAidString(label, text) != 0) {
    asset::statsCommonGetStatsAidFromTag(text, aid);
    return 1;
  }
  for (uint32_t i = 0; i < asset::kAidSize; ++i) {
    aid[i] = 0;
  }
  return 0;
}
DETIP_NATIVE(rex_gameAssetRefGetAid_822215D8, gameAssetRefGetAid);

// gameAssetRefRegisterNewAssetRef(aid): the table asset the aid names opened and linked in after the first table (or
// as the first), its links sorted by label.
void gameAssetRefRegisterNewAssetRef(const char* aid) {
  auto* table = static_cast<gameAssetRefTable_s*>(asset::assetManOpen(aid));
  if (table == nullptr) {
    return;
  }
  auto* ref = static_cast<gameAssetRef_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(gameAssetRef_s))));
  ref->table = table;
  ref->listData.prevPtr = nullptr;
  gameAssetRef_s* first = *gameAssetRefGetFirst();
  ref->listData.nextPtr = nullptr;
  ref->numEntries = static_cast<int32_t>(table->links.size());
  if (first != nullptr) {
    ds::dsLinkedListNode_s* next = first->listData.nextPtr;
    first->listData.nextPtr = &ref->listData;
    ref->listData.prevPtr = &first->listData;
    ref->listData.nextPtr = next;
    if (next != nullptr) {
      next->prevPtr = &ref->listData;
    }
  } else {
    *gameAssetRefGetFirst() = ref;
  }
  std::sort(table->links.begin(), table->links.end(), LabelBefore);
}
DETIP_NATIVE(sub_82221640, gameAssetRefRegisterNewAssetRef);

}  // namespace detip::native::game
