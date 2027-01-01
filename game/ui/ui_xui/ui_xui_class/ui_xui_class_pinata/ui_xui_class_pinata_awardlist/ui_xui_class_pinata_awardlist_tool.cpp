// ui_xui_class_pinata_awardlist_tool, native: AwardListTool, the journal's award list of tools (its entries, column
// state and sort), and the message map the three award lists share (AwardListPlant::DispatchMessageMap, which the link
// placed here).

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
#include "lib/crt/crt.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kClassTool = 33;
constexpr int32_t kClassToolUpgrade = 37;
constexpr int32_t kClassNotAnAward = 26;
constexpr uint32_t kStatToolOwned = 21;     // the auto player stat of an owned tool
constexpr uint32_t kStatUpgradeLevel = 9025;  // the player stats the columns compare against
constexpr uint32_t kStatToolLevelLow = 9027;
constexpr uint32_t kStatToolLevelHigh = 9028;

// The tool tags of the list: three runs, each stopping at its own last tag before the run's end.
constexpr int32_t kLowToolsEnd = 1132;   // 1112 to 1116
constexpr int32_t kHighToolsEnd = 1154;  // 1134 to 1139

uiAwardList_s* Award(void* self) {
  return static_cast<uiAwardList_s*>(self);
}

// The player whose stats the tool list shows: the tutorial's while the tutorial runs and it has one, else the local
// player (inlined by stage 1).
player::playerInst_s* StatsPlayer() {
  if (player::playerInstGetTutorialFlag() != 0 && player::playerInstGetTutorialPlayer() != nullptr) {
    return player::playerInstGetTutorialPlayer();
  }
  return player::playerInstGetLocalPlayer();
}

bool InLowTools(int32_t tag) {
  return tag > 1111 && tag < kLowToolsEnd;
}

bool InHighTools(int32_t tag) {
  return tag > 1133 && tag < kHighToolsEnd;
}

// The tags from `first` to before `end` added as entries, counting the rows added, stopping at the first tag more than
// `span` past `base`.
void AddTagRun(uiAwardList_s* self, int32_t first, int32_t end, int32_t base, uint32_t span) {
  for (int32_t tag = first; tag < end; ++tag) {
    if (static_cast<uint32_t>(tag - base) > span) {
      return;
    }
    if (AwardListTool___MeAddTag(self, tag) != 0) {
      ++self->rowCount;
    }
  }
}

}  // namespace

// AwardListPlant::DispatchMessageMap(this, msg): an item count for all items answered with the list's item count;
// everything else goes to XuiClassList_c's map. Stage 1 repeats the same test twice more on the way.
int32_t AwardListPlant__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmGetItemCountAll) {
    int32_t* data = static_cast<int32_t*>(msg->data.get());
    if (data[0] == 0) {
      data[1] = static_cast<int32_t>(static_cast<uiXuiList_s*>(self)->items->listSize);
      msg->handled = 1;
      return kXuiOk;
    }
  }
  return XuiClassList_c__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_825BA6A8, AwardListPlant__DispatchMessageMap);

// AwardListTool::scalar_deleting_dtor(this, flags): its textures released, the award list destroyed, and freed when
// bit 0 of flags is set. Returns this.
void* AwardListTool__scalar_deleting_dtor(void* instance, uint32_t flags) {
  uiAwardList_s* self = Award(instance);
  self->hyper.list.vtable = &AwardListToolGetFuncs()->hyper.list;
  AwardList___MeReleaseTextures(self);
  AwardList__dtor(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825BAA68, AwardListTool__scalar_deleting_dtor);

// AwardListTool::_MeSortList(this): the entries sorted by AwardListTool_meQuickSortFn when there are any.
void AwardListTool___MeSortList(void* instance) {
  ds::dsList2_s* entries = Award(instance)->entries;
  uint8_t* base = entries->base;
  if (entries->top <= base) {
    return;
  }
  crt::qsort(base, entries->listSize, entries->blockSize, AwardListTool_meQuickSortFn);
}
DETIP_NATIVE(sub_825BADE8, AwardListTool___MeSortList);

// AwardListTool::_MeGetColumnIconGameAssetRef(this): the tick icon for every column.
const char* AwardListTool___MeGetColumnIconGameAssetRef(void* self, uint32_t column) {
  return "tickIcon";
}
DETIP_NATIVE(sub_825BAF50, AwardListTool___MeGetColumnIconGameAssetRef);

// AwardListTool::_MeFillList(this): the tools the player has as entries, from three runs of tool tags.
void AwardListTool___MeFillList(void* instance) {
  uiAwardList_s* self = Award(instance);
  AddTagRun(self, 929, 949, 928, 6);
  AddTagRun(self, 1112, kLowToolsEnd, 1111, 5);
  AddTagRun(self, 1134, kHighToolsEnd, 1133, 6);
}
DETIP_NATIVE(sub_825BAAD0, AwardListTool___MeFillList);

// AwardListTool::_MeAddTag(this, tag): an entry for a tool the player has (in just for fun mode, every tool) that is an
// award and is not left out of the journal: its tag, order key (the low half of its stat value) and localised name.
// Returns whether it was added. Stage 1 counts the stats unit down and reads the stats without testing for none;
// natively a tag without stats is not added.
uint32_t AwardListTool___MeAddTag(uiAwardList_s* self, int32_t tag) {
  if (player::playerInstGetJustForFunFlag() == 0) {
    const uint32_t owned = support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatToolOwned, tag, StatsPlayer());
    if (owned == 0) {
      return owned;
    }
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
DETIP_NATIVE(sub_825BABB8, AwardListTool___MeAddTag);

// AwardListTool::_MeGetColumnEnabled(this, tag): whether the player's level of the tool (in just for fun mode, any)
// reaches the level the tool's stats ask for (an upgrade's order key, else its tool level). Stage 1 counts the stats
// unit down and reads the stats without testing for none; natively a tag without stats asks for level 0.
uint32_t AwardListTool___MeGetColumnEnabled(void* self, int32_t tag, uint32_t column) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  uint32_t wanted = 0;
  if (stats != nullptr) {
    if (support::supportPinataTagClassify(stats->ownTag) == kClassToolUpgrade) {
      wanted = stats::statsCommonGetStatValue(stats) & 0xFFFF;
    } else {
      wanted = stats::statsCommonGetToolLevel(stats);
    }
  }
  if (unit != nullptr) {
    --unit->refCount;  // statsManagerClose, inlined
  }
  uint32_t level = 0;
  if (player::playerInstGetJustForFunFlag() != 0) {
    level = wanted;
  } else {
    const int32_t kind = support::supportPinataTagClassify(tag);
    uint32_t stat = 0;
    if (kind == kClassTool) {
      stat = tag < kLowToolsEnd ? kStatToolLevelLow : kStatToolLevelHigh;
    } else if (kind == kClassToolUpgrade) {
      stat = kStatUpgradeLevel;
    }
    if (stat != 0) {
      level = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, StatsPlayer());
    }
  }
  return level >= wanted ? 1u : 0u;
}
DETIP_NATIVE(sub_825BACB0, AwardListTool___MeGetColumnEnabled);

// AwardListTool_meQuickSortFn(a, b): the low tools before the high ones and the plain tools after their upgrades, then
// the entries by order key, as qsort's -1, 0 or 1.
int32_t AwardListTool_meQuickSortFn(const void* a, const void* b) {
  const uiAwardListEntry_s* entryA = static_cast<const uiAwardListEntry_s*>(a);
  const uiAwardListEntry_s* entryB = static_cast<const uiAwardListEntry_s*>(b);
  const int32_t tagA = entryA->tag;
  const int32_t classA = support::supportPinataTagClassify(tagA);
  if (classA == kClassTool) {
    if (InLowTools(tagA)) {
      const int32_t tagB = entryB->tag;
      const int32_t classB = support::supportPinataTagClassify(tagB);
      if (classB == kClassTool) {
        if (!InLowTools(tagB) && InHighTools(tagB)) {
          return -1;
        }
      } else if (classB == kClassToolUpgrade) {
        return 1;
      }
    } else if (InHighTools(tagA)) {
      const int32_t tagB = entryB->tag;
      const int32_t classB = support::supportPinataTagClassify(tagB);
      if (classB == kClassTool) {
        if (InLowTools(tagB)) {
          return 1;
        }
      } else if (classB == kClassToolUpgrade) {
        return 1;
      }
    }
  } else if (classA == kClassToolUpgrade) {
    if (support::supportPinataTagClassify(entryB->tag) == kClassTool) {
      return -1;
    }
  }
  const uint32_t levelA = entryA->level;
  const uint32_t levelB = entryB->level;
  if (levelA < levelB) {
    return -1;
  }
  return levelA != levelB ? 1 : 0;
}
DETIP_NATIVE(sub_825BAE18, AwardListTool_meQuickSortFn);

namespace {

uint32_t OneColumn(void*, int32_t, uint32_t) {
  return 1;
}
uint32_t OneCount(void*) {
  return 1;
}

}  // namespace

// vtbl_AwardListTool (0x8214A9E8): the award list's with the award lists' message map and the tool list's destructor,
// fill, sort, column state and icon; every column can be earned (ReturnOne) and there is one column (ReturnOne).
const uiAwardListFuncs_s* AwardListToolGetFuncs() {
  static const uiAwardListFuncs_s* const table = [] {
    uiAwardListFuncs_s* funcs = New<uiAwardListFuncs_s>();
    *funcs = *AwardListGetFuncs();
    funcs->hyper.list.impl.dispatchMessageMap = AwardListPlant__DispatchMessageMap;
    funcs->hyper.list.deletingDestructor = AwardListTool__scalar_deleting_dtor;
    funcs->fillList = AwardListTool___MeFillList;
    funcs->sortList = AwardListTool___MeSortList;
    funcs->getCanDoColumn = OneColumn;
    funcs->getColumnEnabled = AwardListTool___MeGetColumnEnabled;
    funcs->getColumnCount = OneCount;
    funcs->getColumnIcon = AwardListTool___MeGetColumnIconGameAssetRef;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
