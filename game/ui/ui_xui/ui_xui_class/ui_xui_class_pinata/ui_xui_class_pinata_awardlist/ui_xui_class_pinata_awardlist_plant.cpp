// ui_xui_class_pinata_awardlist_plant, native: AwardListPlant, the journal's award list of the plants (the BifPlant tags
// and then the BifTree tags), with four award columns.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/player/player.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kColumns = 4;
constexpr uint32_t kRows = 5;

// The column stats of a BifPlant tag (0x82BA1548, also the table the can do test reads) and of a BifTree tag
// (0x82BA1558), and the asset name of each column's icon (0x820D3438).
constexpr uint32_t kColumnStatsBifPlant[kColumns] = {13, 14, 15, 16};
constexpr uint32_t kColumnStatsBifTree[kColumns] = {17, 18, 19, 20};
constexpr const char* kColumnIcons[kColumns] = {"awardIconTreeGrownToMaturity", "tickIcon", "tickIcon", "awardIconTreeCatalysedThrice"};

constexpr int32_t kClassBifPlant = 5;
constexpr int32_t kClassBifTree = 6;
constexpr int32_t kClassNotAnAward = 26;
constexpr uint32_t kStatSeen = 21;
constexpr int32_t kStatAlways = 13;
constexpr int32_t kStatLast = 16;
constexpr uint32_t kFlagNotEveryAward = 8;

// The tags the list walks: the BifPlant tags 1060 to 1105, then the BifTree tags 1012 to 1041.
constexpr int32_t kBifPlantFirst = 1060;
constexpr int32_t kBifPlantEnd = 1106;
constexpr int32_t kBifTreeFirst = 1012;
constexpr int32_t kBifTreeEnd = 1042;

uiAwardList_s* Award(void* self) {
  return static_cast<uiAwardList_s*>(self);
}

}  // namespace

// A constant of the plant award list (name proposed by stage 1: AwardListPlant::_MeGetRowCount)(this): 5.
uint32_t AwardListPlant___MeGetRowCount(void* self) {
  return kRows;
}
DETIP_NATIVE(sub_82523D10, AwardListPlant___MeGetRowCount);

// AwardListPlant::_MeGetColumnCount(this): four columns.
uint32_t AwardListPlant___MeGetColumnCount(void* self) {
  return kColumns;
}
DETIP_NATIVE(sub_82523D18, AwardListPlant___MeGetColumnCount);

// AwardListPlant::vector_deleting_dtor(this, flags): its textures released, the award list destroyed, and freed when
// bit 0 of flags is set. Returns this.
void* AwardListPlant__vector_deleting_dtor(void* instance, uint32_t flags) {
  uiAwardList_s* self = Award(instance);
  self->hyper.list.vtable = &AwardListPlantGetFuncs()->hyper.list;
  AwardList___MeReleaseTextures(self);
  AwardList__dtor(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825BA718, AwardListPlant__vector_deleting_dtor);

// AwardListPlant::_MeFillList(this): the BifPlant tags and then the BifTree tags added, a row counted for each added.
void AwardListPlant___MeFillList(void* instance) {
  uiAwardList_s* self = Award(instance);
  for (int32_t tag = kBifPlantFirst; tag < kBifPlantEnd; ++tag) {
    if (AwardListPlant___MeAddTag(self, tag) != 0) {
      ++self->rowCount;
    }
  }
  for (int32_t tag = kBifTreeFirst; tag < kBifTreeEnd; ++tag) {
    if (AwardListPlant___MeAddTag(self, tag) != 0) {
      ++self->rowCount;
    }
  }
}
DETIP_NATIVE(sub_825BA780, AwardListPlant___MeFillList);

// AwardListPlant::_MeGetColumnEnabled(this, tag, column): whether the current player has the column's stat for the
// plant (the BifPlant or BifTree column by the tag's class); 0 for a tag of another class.
uint32_t AwardListPlant___MeGetColumnEnabled(void* self, int32_t tag, uint32_t column) {
  const int32_t kind = support::supportPinataTagClassify(tag);
  uint32_t result = 0;
  if (kind == kClassBifPlant || kind == kClassBifTree) {
    const uint32_t* table = kind == kClassBifPlant ? kColumnStatsBifPlant : kColumnStatsBifTree;
    result = support::supportPinataMsg_Send_QueryAutoPlayerStat(table[column], tag, player::playerInstGetCurrentPlayer());
  }
  return result != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825BA908, AwardListPlant___MeGetColumnEnabled);

// AwardListPlant::_MeGetCanDoColumn(this, tag, column): whether the column can be earned for the plant: always for
// stat 13, never below it or above 16; for stats 14 to 16 always for a BifTree, else when its stats do not have flag 8.
// Stage 1 counts the stats unit down and reads the stats without testing for none; natively a tag without stats reads
// no flags.
uint32_t AwardListPlant___MeGetCanDoColumn(void* self, int32_t tag, uint32_t column) {
  const int32_t stat = static_cast<int32_t>(kColumnStatsBifPlant[column]);
  if (stat == kStatAlways) {
    return 1;
  }
  if (stat < kStatAlways || stat > kStatLast) {
    return 0;
  }
  if (support::supportPinataTagClassify(tag) == kClassBifTree) {
    return 1;
  }
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  const uint32_t flags = stats != nullptr ? stats::statsCommonGetBifFlags(stats) : 0u;
  if (unit != nullptr) {
    --unit->refCount;  // statsManagerClose, inlined
  }
  return (flags & kFlagNotEveryAward) == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825BA9B0, AwardListPlant___MeGetCanDoColumn);

// AwardListPlant::_MeGetColumnIconGameAssetRef(this, column): the asset name of the column's icon.
const char* AwardListPlant___MeGetColumnIconGameAssetRef(void* self, uint32_t column) {
  return kColumnIcons[column];
}
DETIP_NATIVE(sub_825BAA50, AwardListPlant___MeGetColumnIconGameAssetRef);

// AwardListPlant::_MeAddTag(this, tag): a plant tag the current player has seen (stat 21) gets a list entry with its
// order key (the low half of its stat value) and name, unless its stats leave it out (class 26, or left out of the
// journal). Returns 1 when added, else 0. Stage 1 counts the stats unit down and reads the stats without testing for
// none; natively a tag without stats is not added.
uint32_t AwardListPlant___MeAddTag(uiAwardList_s* self, int32_t tag) {
  if (support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatSeen, tag, player::playerInstGetCurrentPlayer()) == 0) {
    return 0;
  }
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  uint32_t added = 0;
  if (stats != nullptr && support::supportPinataTagClassify(stats->ownTag) != kClassNotAnAward && stats->excludeFromJournal == 0) {
    uiAwardListEntry_s* entry = static_cast<uiAwardListEntry_s*>(ds::dsList2Insert(self->entries));
    entry->tag = tag;
    entry->level = stats::statsCommonGetStatValue(stats) & 0xFFFF;
    libcmt::wcsncpy_s(entry->name, kAwardEntryNameChars, pinataobj::pinataobjGetLocNameOfStats(stats), kAwardEntryNameChars - 1);
    added = 1;
  }
  if (unit != nullptr) {
    --unit->refCount;  // statsManagerClose, inlined
  }
  return added;
}
DETIP_NATIVE(sub_825BA810, AwardListPlant___MeAddTag);

// vtbl_AwardListPlant (0x8214A938): the award list's with the award lists' message map and the plant list's
// destructor, fill, columns and icons.
const uiAwardListFuncs_s* AwardListPlantGetFuncs() {
  static const uiAwardListFuncs_s* const table = [] {
    uiAwardListFuncs_s* funcs = New<uiAwardListFuncs_s>();
    *funcs = *AwardListGetFuncs();
    funcs->hyper.list.impl.dispatchMessageMap = AwardListPlant__DispatchMessageMap;
    funcs->hyper.list.deletingDestructor = AwardListPlant__vector_deleting_dtor;
    funcs->fillList = AwardListPlant___MeFillList;
    funcs->getCanDoColumn = AwardListPlant___MeGetCanDoColumn;
    funcs->getColumnEnabled = AwardListPlant___MeGetColumnEnabled;
    funcs->getColumnCount = AwardListPlant___MeGetColumnCount;
    funcs->getColumnIcon = AwardListPlant___MeGetColumnIconGameAssetRef;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
