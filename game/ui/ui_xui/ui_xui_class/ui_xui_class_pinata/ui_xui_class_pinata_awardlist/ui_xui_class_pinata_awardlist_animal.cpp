// ui_xui_class_pinata_awardlist_animal, native: AwardListAnimal, the journal's award list of the animals the player has
// had resident, with seven award columns.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/variants/variant_journal.h"
#include "game/player/player.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kColumns = 7;

// The player stat of each column (0x82BA134C) and the asset name of its icon (0x820D3448).
constexpr uint32_t kColumnStats[kColumns] = {2, 3, 5, 6, 7, 8, 9};
constexpr const char* kColumnIcons[kColumns] = {
    "awardIconAnimalVisit", "awardIconAnimalReside", "awardIconAnimalMate", "awardIconAnimalMasterBreeder", "awardIconAnimalVariant1", "awardIconAnimalVariant2", "awardIconAnimalVariant3",
};

constexpr int32_t kFirstAnimalTag = 3;
constexpr int32_t kEndAnimalTag = 169;
constexpr uint32_t kStatResident = 21;
constexpr int32_t kClassNotAnAward = 26;
constexpr int32_t kClassAnimal = 0;

// The column stats GetCanDoColumn tells apart.
constexpr uint32_t kStatVisit = 2;
constexpr uint32_t kStatReside = 3;
constexpr uint32_t kStatMate = 5;
constexpr uint32_t kStatMasterBreeder = 6;
constexpr uint32_t kStatVariant1 = 7;
constexpr uint32_t kStatVariant2 = 8;
constexpr uint32_t kStatVariant3 = 9;

uiAwardList_s* Award(void* self) {
  return static_cast<uiAwardList_s*>(self);
}

// The animal tags some columns treat apart.
bool IsColumnSpecialSpecies(int32_t tag) {
  return tag == 32 || tag == 29;
}

bool IsColumnNeedsAloneSpecies(int32_t tag) {
  return tag == 52 || tag == 88 || tag == 78 || tag == 84 || tag == 61;
}

// The entry of one animal, when the player has had it resident and it is one the journal shows.
void AddAnimal(uiAwardList_s* self, int32_t tag) {
  if (support::supportPinataTagIsUsable(tag) == 0) {
    return;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  if (support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatResident, tag, player) == 0) {
    return;
  }
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  if (stats != nullptr && support::supportPinataTagClassify(stats->ownTag) != kClassNotAnAward && stats->excludeFromJournal == 0) {
    uiAwardListEntry_s* entry = static_cast<uiAwardListEntry_s*>(ds::dsList2Insert(self->entries));
    entry->tag = tag;
    entry->level = stats::statsCommonGetStatValue(stats) & 0xFFFF;
    libcmt::wcsncpy_s(entry->name, kAwardEntryNameChars, pinataobj::pinataobjGetLocNameOfStats(stats), kAwardEntryNameChars - 1);
    ++self->rowCount;
  }
  if (unit != nullptr) {
    --unit->refCount;  // statsManagerClose, inlined
  }
}

}  // namespace

// AwardListAnimal::vector_deleting_dtor(this, flags): its textures released, the award list destroyed, and freed when
// bit 0 of flags is set. Returns this.
void* AwardListAnimal__vector_deleting_dtor(void* instance, uint32_t flags) {
  uiAwardList_s* self = Award(instance);
  self->hyper.list.vtable = &AwardListAnimalGetFuncs()->hyper.list;
  AwardList___MeReleaseTextures(self);
  AwardList__dtor(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825BA2C0, AwardListAnimal__vector_deleting_dtor);

// AwardListAnimal::_MeFillList(this): an entry for every usable animal tag the current player has had resident (stat
// 21 of message 653, which stage 1 builds inline): the tag, its order key (the low half of its stat value) and its
// name. Tags of class 26 and those left out of the journal are skipped. Stage 1 counts the stats unit down and reads
// its stats without testing for none; natively a tag without stats is skipped.
void AwardListAnimal___MeFillList(void* instance) {
  uiAwardList_s* self = Award(instance);
  for (int32_t tag = kFirstAnimalTag; tag < kEndAnimalTag; ++tag) {
    AddAnimal(self, tag);
  }
  for (const int32_t tag : tags::ClassModTags(kClassAnimal)) {  // native only: the mods' species
    AddAnimal(self, tag);
  }
}
DETIP_NATIVE(sub_825BA328, AwardListAnimal___MeFillList);

// AwardListAnimal::_MeGetColumnEnabled(this, tag, column): whether the current player has the column's stat for the
// animal tag.
uint32_t AwardListAnimal___MeGetColumnEnabled(void* self, int32_t tag, uint32_t column) {
  const uint32_t result = support::supportPinataMsg_Send_QueryAutoPlayerStat(kColumnStats[column], tag, player::playerInstGetCurrentPlayer());
  return result != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825BA618, AwardListAnimal___MeGetColumnEnabled);

// AwardListAnimal::_MeGetColumnIconGameAssetRef(this, column): the asset name of the column's icon.
const char* AwardListAnimal___MeGetColumnIconGameAssetRef(void* self, uint32_t column) {
  return kColumnIcons[column];
}
DETIP_NATIVE(sub_825BA688, AwardListAnimal___MeGetColumnIconGameAssetRef);

// AwardListAnimal::_MeGetColumnCount(this): seven columns.
uint32_t AwardListAnimal___MeGetColumnCount(void* self) {
  return kColumns;
}
DETIP_NATIVE(sub_825BA6A0, AwardListAnimal___MeGetColumnCount);

// The award list's image of a column (native only as a function of the animal list's own): with the last square's come the
// cells of the mods' variants of the row's species.
int32_t AwardListAnimal___MeOnGetSourceDataImage(void* instance, uiXuiSourceData_s* data, uint32_t* handled) {
  const int32_t result = AwardList___MeOnGetSourceDataImage(instance, data, handled);
  if (static_cast<uint32_t>(data->index) == kColumns) {
    const ds::dsList_s* items = Award(instance)->hyper.list.items;
    const auto* item = reinterpret_cast<const uiXuiListItem_s*>(items->base + items->blockSize * static_cast<uint32_t>(data->item));
    data->cells = modding::variants::JournalCellsOf(static_cast<int32_t>(uiXuiListItemGetHyperUnit(item)->data.word));
  }
  return result;
}

// AwardListAnimal::_MeGetCanDoColumn(this, tag, column): whether the animal can have the column's award at all, by the
// column's stat: the visit unless the species can not do it alone (or is 32 or 29) and is not one of five species
// while the player is alone in the garden, residence unless a pest, mating neither a pest nor 32 or 29, master breeder
// that and alone in the garden, the variants neither a pest, a butterfly nor 32 or 29; never for other stats. Stage 1
// counts the stats unit down and reads the stats without testing for none; natively a tag without stats reads 0.
uint32_t AwardListAnimal___MeGetCanDoColumn(void* self, int32_t tag, uint32_t column) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const stats::statsCommon_s* data = unit != nullptr ? unit->common.get() : nullptr;
  if (unit != nullptr) {
    --unit->refCount;  // statsManagerClose, inlined
  }
  const int32_t canDo = data != nullptr ? stats::statsCommonGetAnimalCanDo(data) : 0;
  bool pest = false;
  if (support::supportPinataTagClassify(tag) == kClassAnimal) {
    pest = tags::IsSour(tag);
  }
  const bool butterfly = support::supportPinataTagIsButterfly(tag) != 0;
  support::supportPinataTag_meIsDefaultName(tag);  // its answer goes unused
  const bool special = IsColumnSpecialSpecies(tag);
  const bool needsAlone = IsColumnNeedsAloneSpecies(tag);
  const bool notAlone = player::playerInstGetJustForFunFlag() != 0;
  switch (kColumnStats[column]) {
    case kStatVisit:
      if (canDo == 0 && !special) {
        return 1;
      }
      return needsAlone && !notAlone ? 1u : 0u;
    case kStatReside:
      return pest ? 0u : 1u;
    case kStatMate:
      return !pest && !special ? 1u : 0u;
    case kStatMasterBreeder:
      return !pest && !special && !notAlone ? 1u : 0u;
    case kStatVariant1:
    case kStatVariant2:
    case kStatVariant3:
      return !pest && !butterfly && !special ? 1u : 0u;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_825BA460, AwardListAnimal___MeGetCanDoColumn);

// vtbl_AwardListAnimal (0x8214A838): the award list's with the award lists' message map and the animal list's
// destructor, fill, columns and icons.
const uiAwardListFuncs_s* AwardListAnimalGetFuncs() {
  static const uiAwardListFuncs_s* const table = [] {
    uiAwardListFuncs_s* funcs = New<uiAwardListFuncs_s>();
    *funcs = *AwardListGetFuncs();
    funcs->hyper.list.impl.dispatchMessageMap = AwardListPlant__DispatchMessageMap;
    funcs->hyper.list.deletingDestructor = AwardListAnimal__vector_deleting_dtor;
    funcs->hyper.list.getSourceImage = AwardListAnimal___MeOnGetSourceDataImage;
    funcs->fillList = AwardListAnimal___MeFillList;
    funcs->getCanDoColumn = AwardListAnimal___MeGetCanDoColumn;
    funcs->getColumnEnabled = AwardListAnimal___MeGetColumnEnabled;
    funcs->getColumnCount = AwardListAnimal___MeGetColumnCount;
    funcs->getColumnIcon = AwardListAnimal___MeGetColumnIconGameAssetRef;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
