// ui_xui_ingame_journal, native: the journal's class registration (every page and list of the journal registered and
// unregistered together) and the journal's sections: the section a tag's entry goes in and each section's parent.

#include "core/native.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSectionNone = 63;  // no journal section

// Every journal class, unregistered by name in this order.
constexpr const char16_t* kJournalClasses[] = {
    u"JournalAwards",                          // 0x82153490
    u"JournalAwardsAnimal",                    // 0x821534AC
    u"JournalAwardsPlant",                     // 0x821534D4
    u"JournalAwardsTool",                      // 0x821534FC
    u"JournalBorder",                          // 0x8214A24C
    u"JournalEntry",                           // 0x82153F80
    u"JournalEntryOptionList",                 // 0x82153F9C
    u"JournalAvatarViewer",                    // 0x82153FCC
    u"JournalHtmlControl",                     // 0x821542DC
    u"JournalEntry2",                          // 0x82154310
    u"JournalHowTo",                           // 0x821543EC
    u"JournalPlayerLog",                       // 0x82154C04
    u"JournalPlayerLogList",                   // 0x82154C28
    u"JournalPlayerStatus",                    // 0x82155170
    u"JournalContents",                        // 0x82153C60
    u"JournalContentsList",                    // 0x82153C80
    u"JournalComputerRecords",                 // 0x82153A98
    u"JournalComputerRecordsList",             // 0x82153AC8
    u"JournalPlayerPhotos",                    // 0x82154F78
    u"JournalPlayerPhotosList",                // 0x82154FA0
    u"JournalUnlockedImages",                  // 0x82155568
    u"JournalUnlockedImagesList",              // 0x82155594
    u"JournalVillageGossip",                   // 0x821556C8
    u"JournalVillageGossipList",               // 0x821556F4
    u"Ingame_Journal_LeaderboardMenu",         // 0x821547C4
    u"Ingame_Journal_LeaderboardMenu_List",    // 0x82154808
    u"Ingame_Journal_LeaderboardDisplay3",     // 0x82154510
    u"Ingame_Journal_LeaderboardDisplay4",     // 0x82154558
    u"Ingame_Journal_LeaderboardDisplay_List", // 0x821544C0
    u"JournalSpace",                           // 0x821553C0
    u"JournalSpaceList",                       // 0x821553DC
    u"JournalMVP",                             // 0x82154990
    u"JournalMVPList",                         // 0x821549A8
    u"JournalResidents",                       // 0x8215526C
    u"JournalResidentsList",                   // 0x82155290
    u"JournalNavigation",                      // 0x821316FC
};

// A value of a tag's stats record of a kind, read through a stats unit borrowed for it (0 without stats).
template <typename Kind, typename Read>
uint32_t TagStatsRead(int32_t tag, Read read) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const uint32_t value = static_cast<uint32_t>(stats::StatsRead<Kind>(JournalStatsOf(unit), read));
  JournalReleaseStats(unit);
  return value;
}

}  // namespace

// uiXuiIngameJournalRegisterClasses(): every journal page registered: each page file's own classes, and the border,
// the second entry page, the player status and the navigation here, in the original's order.
void uiXuiIngameJournalRegisterClasses() {
  uiXuiIngameJournalAwardsRegisterClasses();
  RegisterSceneClass(u"JournalBorder", JournalBorder__CreateInstance);
  uiXuiIngameJournalEntryRegisterClasses();
  RegisterSceneClass(u"JournalEntry2", JournalEntry2__CreateInstance);
  uiXuiIngameJournalHowToRegisterClasses();
  uiXuiIngameJournalPlayerLogRegisterClasses();
  RegisterSceneClass(u"JournalPlayerStatus", JournalPlayerStatus__CreateInstance);
  uiXuiIngameJournalContentsRegisterClasses();
  uiXuiIngameJournalComputerRecordsRegisterClasses();
  uiXuiIngameJournalPlayerPhotosRegisterClasses();
  uiXuiIngameJournalUnlockedImagesRegisterClasses();
  uiXuiIngameJournalVillageGossipRegisterClasses();
  uiXuiIngameJournalLeaderboardMenuRegisterClasses();
  uiXuiIngameJournalLeaderboardDisplayRegisterClasses();
  uiXuiIngameJournalSpaceRegisterClasses();
  uiXuiIngameJournalMVPRegisterClasses();
  uiXuiIngameJournalResidentsRegisterClasses();
  RegisterSceneClass(u"JournalNavigation", JournalNavigation__CreateInstance);
}
DETIP_NATIVE(sub_8261AEE0, uiXuiIngameJournalRegisterClasses);

// uiXuiIngameJournalUnRegisterClasses(): every journal class unregistered by name.
void uiXuiIngameJournalUnRegisterClasses() {
  for (const char16_t* name : kJournalClasses) {
    uiXuiUnregisterClass(name);
  }
}
DETIP_NATIVE(sub_8261B148, uiXuiIngameJournalUnRegisterClasses);

// uiXuiIngameJournalGetSectionForTag(tag, classification): the journal section a tag's entry goes in, by its class:
// none (63) for a tag without stats, of class 26 or left out of the journal; a few classes by their stats (the home
// type, the words at +944, +856 and +1088) or by the tag itself (the garden family helpers and the tags 388 to 403).
int32_t uiXuiIngameJournalGetSectionForTag(int32_t tag, int32_t classification) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  bool hidden = true;
  if (unit != nullptr) {
    const stats::statsCommon_s* stats = unit->common;
    if (support::supportPinataTagClassify(stats->ownTag) != 26 && stats->excludeFromJournal == 0) {
      hidden = false;
    }
    JournalReleaseStats(unit);
  }
  if (hidden || static_cast<uint32_t>(classification) > 44) {
    return kSectionNone;
  }
  switch (classification) {
    case 0:
      return 3;
    case 2: {
      if (support::supportPinataTagIsGardenFamilyHelper(tag) != 0) {
        return 42;
      }
      const bool range = tag >= 390 && tag <= 393;
      if (range || tag == 403) {
        return range ? 46 : 45;
      }
      return tag == 394 || tag == 388 ? 47 : 43;
    }
    case 4:
      return 17;
    case 5: {
      const uint32_t flags = TagStatsRead<stats::statsAvatarBifPlant_s>(tag, [](const stats::statsAvatarBifPlant_s& s) { return s.plantMask; });
      int32_t section = (flags & 4) != 0 ? 39 : kSectionNone;
      if ((flags & 8) != 0) {
        section = 38;
      } else if ((flags & 1) != 0) {
        section = 34;
      } else if ((flags & 2) != 0) {
        section = 35;
      }
      return section;
    }
    case 6:
      return TagStatsRead<stats::statsAvatarBifTree_s>(tag, [](const stats::statsAvatarBifTree_s& s) { return s.isABush; }) == 0 ? 37 : 36;
    case 13:
    case 24:
    case 39:
    case 42:
      return 29;
    case 14:
      return 25;
    case 17:
      return 41;
    case 18: {
      stats::statsManagerUnit_s* homeUnit = stats::meLoadStats(tag);
      const uint32_t type = stats::statsAvatarHomeGetType(JournalStatsOf(homeUnit));
      JournalReleaseStats(homeUnit);
      return type < 1 ? 31 : type == 1 ? 30 : 32;
    }
    case 22:
      return 21;
    case 23:
      return 24;
    case 25:
      return 18;
    case 27:
      return TagStatsRead<stats::statsAvatarProp_s>(tag, [](const stats::statsAvatarProp_s& s) { return s.isGardenJunk; }) != 0 ? 33 : 29;
    case 28:
      return 40;
    case 30:
      return 47;
    case 32:
    case 33:
      return 23;
    case 34:
      return 8;
    case 35:
      return 22;
    case 37:
      return 26;
    case 38:
      return 28;
    case 41:
      return 32;
    case 44:
      return 27;
    default:
      return kSectionNone;
  }
}
DETIP_NATIVE(sub_8261B318, uiXuiIngameJournalGetSectionForTag);

// uiXuiIngameJournalGetSectionParent(section): the section a journal section sits under, 63 for a top one.
int32_t uiXuiIngameJournalGetSectionParent(int32_t section) {
  switch (section) {
    case 2:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
      return 1;
    case 3:
      return 53;
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
      return 2;
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
    case 28:
      return 56;
    case 29:
    case 30:
    case 31:
    case 32:
    case 33:
      return 6;
    case 34:
    case 35:
    case 36:
    case 37:
    case 38:
    case 39:
    case 40:
    case 41:
      return 55;
    case 42:
    case 43:
    case 44:
    case 45:
    case 46:
    case 47:
      return 4;
    case 53:
      return 3;
    case 55:
      return 7;
    case 56:
      return 5;
    default:
      return kSectionNone;
  }
}
DETIP_NATIVE(sub_8261B700, uiXuiIngameJournalGetSectionParent);

// The page of a journal page's init data, and a leaderboard page's board (its +44 word, secondSelection). Native only:
// the leaderboard display reads them through these, as it can not include the journal's types
// (ui_xui_ingame_journal_leaderboard_pending.h).
JournalPage_s* JournalPageInitGetPage(const JournalPageInit_s* init) {
  return init->page;
}

uint32_t JournalPageGetLeaderboard(const JournalPage_s* page) {
  return static_cast<uint32_t>(page->secondSelection);
}

}  // namespace detip::native::ui
