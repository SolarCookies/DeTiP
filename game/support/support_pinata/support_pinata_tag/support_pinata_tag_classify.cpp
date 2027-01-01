// support_pinata_tag_classify, native: the tag classes. Every supportPinataTag_e falls in one of 46 classes (animals,
// produce, sweets, accessories and so on), each a run of tags between a first and a last marker tag; the class data
// keeps the classes sorted by their last tag so a tag's class is found by a binary search. The tables are in
// support_pinata_tag_names.cpp.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/bif/bif_types.h"
#include "game/ds/ds_list2.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_pending.h"
#include "game/tags/tags.h"

namespace detip::native::support {

namespace {

constexpr const char* kNameUnknown = "Unknown";        // 0x8213F5FC
constexpr const char* kNameActor = "Actor";            // 0x8213F84C
constexpr const char* kNameBackground = "Background";  // 0x82123928
constexpr const char* kNameAvatar = "Avatar";          // 0x82123920
constexpr const char* kLocTextRef = "pinataClassesLoctext";  // 0x8213F854
constexpr const char* kLocTextKey = "class";           // 0x8213F86C
constexpr const char* kNameText = "text";              // 0x8210B468

// The object types of the classes (supportPinataTagClassObjType).
constexpr int32_t kObjTypeActor = 1;
constexpr int32_t kObjTypeBackground = 2;
constexpr int32_t kObjTypeAvatar = 3;

// The binary search runs over the class data's entries 0 to 45.
constexpr int32_t kClassSearchLast = 45;

constexpr uint32_t kClassDbTextSize = 256;
constexpr uint32_t kAidSize = 8;

// A class's first and last marker tags (both the null tag for no class).
int32_t FirstTag(int32_t tagClass) {
  return tagClass == kTagClassNone ? kTagNull : supportPinataTagClassFirstTag(tagClass);
}

int32_t LastTag(int32_t tagClass) {
  return tagClass == kTagClassNone ? kTagNull : supportPinataTagClassLastTag(tagClass);
}

// The produce tag of a bif spec's fruit point template (its typeDb).
int32_t ItemProduceTag(const bif::dbBifSpecItem_s* item) {
  return item->fruitPointTemplate.typeDb;
}

}  // namespace

// supportPinataTagClassifyGetClassNameEx(tagClass, inlineName): the class's name, from the inline copy when asked.
const char* supportPinataTagClassifyGetClassNameEx(int32_t tagClass, uint32_t inlineName) {
  if (tagClass == kTagClassNone) {
    return kNameUnknown;
  }
  if (inlineName != 0) {
    return supportPinataTagClassGetTables()->inlineNames[tagClass];
  }
  return supportPinataTagClassName(tagClass);
}
DETIP_NATIVE(sub_825A0770, supportPinataTagClassifyGetClassNameEx);

// supportPinataTagClassifyGetClassObjType(tagClass): the name of the object type the class's tags are made as.
const char* supportPinataTagClassifyGetClassObjType(int32_t tagClass) {
  if (tagClass == kTagClassNone) {
    return kNameUnknown;
  }
  switch (supportPinataTagClassObjType(static_cast<uint32_t>(tagClass))) {
    case kObjTypeActor:
      return kNameActor;
    case kObjTypeBackground:
      return kNameBackground;
    case kObjTypeAvatar:
      return kNameAvatar;
    default:
      return kNameUnknown;
  }
}
DETIP_NATIVE(sub_825A07B8, supportPinataTagClassifyGetClassObjType);

// supportPinataTagClassify(tag): the class of a tag, by a binary search of the class data on the classes' last tags.
// The null tag and the marker tags themselves (an exact match) are of no class. Mod tags are past every class's tags, so
// theirs comes from the registry; an id past the tags of the game that is no mod tag still falls off the search's end,
// as in the original.
int32_t supportPinataTagClassify(int32_t tag) {
  if (tag >= tags::kFirstModTag && tags::IsTag(tag)) {
    return tags::Info(tag).tagClass;
  }
  if (tag == kTagNull) {
    return kTagClassNone;
  }
  const supportPinataTagClassData_s* const data = supportPinataTagClassGetTables()->data;
  int32_t low = 0;
  int32_t high = kClassSearchLast;
  do {
    const int32_t middle = (high + low) >> 1;
    const int32_t lastTag = data[middle].lastTag;
    if (lastTag < tag) {
      low = middle + 1;
    } else if (lastTag > tag) {
      high = middle - 1;
    } else {
      return kTagClassNone;
    }
  } while (low <= high);
  return data[low].tagClass;
}
DETIP_NATIVE(sub_825A0818, supportPinataTagClassify);

// supportPinataTagClassifyGetLastTag(tagClass): the class's last marker tag (the null tag for no class).
int32_t supportPinataTagClassifyGetLastTag(int32_t tagClass) {
  return LastTag(tagClass);
}
DETIP_NATIVE(sub_825A0878, supportPinataTagClassifyGetLastTag);

// supportPinataTagClassifyGetOffsetFromStartOfClass(tag): the tag's index in its class (the first tag after the
// class's first marker is 0), as a 16 bit value. Its callers look a kind of ground or tag up in a table of the game's by
// it, so a mod tag gives the index of the tag it is modelled on.
uint32_t supportPinataTagClassifyGetOffsetFromStartOfClass(int32_t tag) {
  const int32_t gameTag = tags::BehaviourTag(tag);
  const int32_t first = FirstTag(supportPinataTagClassify(gameTag));
  return (static_cast<uint32_t>(gameTag) - static_cast<uint32_t>(first) + 0xFFFFu) & 0xFFFFu;
}
DETIP_NATIVE(sub_825A08A0, supportPinataTagClassifyGetOffsetFromStartOfClass);

// meQuickSortTagClassData(data, first, last): a quick sort of the class data's entries first to last by their last
// tag. The entry at `first` is the pivot; each smaller entry found after it takes the pivot's place, the pivot moves up
// one and the entry it displaced goes where the smaller one was.
void meQuickSortTagClassData(supportPinataTagClassData_s* data, int32_t first, int32_t last) {
  while (last > first) {
    int32_t pivot = first;
    for (int32_t i = first + 1; i <= last; ++i) {
      supportPinataTagClassData_s& entry = data[i];
      supportPinataTagClassData_s& pivotEntry = data[pivot];
      supportPinataTagClassData_s& nextEntry = data[pivot + 1];
      const int32_t key = entry.lastTag;
      if (!(key < pivotEntry.lastTag)) {
        continue;
      }
      const int32_t entryClass = entry.tagClass;
      entry = nextEntry;
      nextEntry = pivotEntry;
      pivotEntry.tagClass = entryClass;
      pivotEntry.lastTag = key;
      ++pivot;
    }
    meQuickSortTagClassData(data, first, pivot - 1);
    first = pivot + 1;
  }
}
DETIP_NATIVE(sub_825A08F8, meQuickSortTagClassData);

// supportPinataTagClassifyGetFirstUsableTag(tagClass): the class's first real tag, or the null tag when the class has
// none between its markers.
int32_t supportPinataTagClassifyGetFirstUsableTag(int32_t tagClass) {
  const uint32_t first = static_cast<uint32_t>(FirstTag(tagClass));
  const uint32_t last = static_cast<uint32_t>(LastTag(tagClass));
  if (((last - first + 0xFFFFu) & 0xFFFFu) == 0) {
    return kTagNull;
  }
  return FirstTag(tagClass) + 1;
}
DETIP_NATIVE(sub_825A09B8, supportPinataTagClassifyGetFirstUsableTag);

// supportPinataTagClassifyGetLocName(tagClass): the class's name in the player's language.
const char16_t* supportPinataTagClassifyGetLocName(int32_t tagClass) {
  uint8_t aid[kAidSize];
  game::gameAssetRefGetAid(kLocTextRef, aid);
  const char* const name = tagClass == kTagClassNone ? kNameUnknown : supportPinataTagClassName(tagClass);
  return ui::uiLocTextGetTextById(aid, kLocTextKey, name);
}
DETIP_NATIVE(sub_825A0A28, supportPinataTagClassifyGetLocName);

// supportPinataTagClassify_meAddClassData(spec, item, done): the bif spec item handler meEatTagProduce installs for
// produce items: the produce tag (the fruit point template's typeDb) collected unless it is there already. The spec and the journal are not
// used.
void supportPinataTagClassify_meAddClassData(bif::bifSpecInst_s* /*spec*/, const bif::dbBifSpecItem_s* item, supportPinataBifJournalData_s* /*done*/) {
  ds::dsList2_s* const list = supportPinataTagClassifyGetClassDataTags();
  const int32_t tag = ItemProduceTag(item);
  const uint8_t* const top = list->top;
  for (const uint8_t* entry = list->base; entry < top; entry += list->blockSize) {
    int32_t collected = 0;
    std::memcpy(&collected, entry, sizeof(collected));
    if (tag == collected) {
      return;
    }
  }
  if (list->top == list->max) {
    ds::meRealloc(list, list->allocSize);
  }
  uint8_t* const slot = list->top;
  list->top = slot + list->blockSize;
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  std::memcpy(slot, &tag, sizeof(tag));
}
DETIP_NATIVE(sub_825A0A98, supportPinataTagClassify_meAddClassData);

// supportPinataTagClassDb_Serialise(stream, text): the class database's text, a string of 256 characters.
int32_t supportPinataTagClassDb_Serialise(serialise::serialiseStream_s* stream, char* text) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, kClassDbTextSize);
  serialise::RWString(stream, text, kClassDbTextSize, kNameText);
  return 1;
}
DETIP_NATIVE(sub_825A2D38, supportPinataTagClassDb_Serialise);

}  // namespace detip::native::support
