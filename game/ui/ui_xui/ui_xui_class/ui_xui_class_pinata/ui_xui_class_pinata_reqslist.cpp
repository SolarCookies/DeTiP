// ui_xui_class_pinata_reqslist, native: XuiClassPinataReqsList_c, the requirements list (of an animal's visit,
// residence and romance, of the shops' items, of the plants and of the competitions): its units (uiXuiReqsListUnit_s,
// in a dsList2_s), the handlers that add a unit for each requirement type and the parsers that walk a requirement.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/traps_manager/traps_manager_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_pending.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"

namespace detip::native::ui {

namespace {

using requirements::reqAnimal_Structure_s;

constexpr uint32_t kAidSize = 8;
constexpr uint32_t kAidTextSize = 128;
constexpr uint32_t kNameSize = 256;
constexpr uint32_t kHtmlIconSize = 8;
constexpr uint32_t kOrTextChars = 32;
constexpr uint32_t kNumberSize = 128;

// The units' kinds.
constexpr int32_t kKindNone = 0;
constexpr int32_t kKindTag = 1;
constexpr int32_t kKindPlayerStat = 3;
constexpr int32_t kKindGarden = 4;
constexpr int32_t kKindPlayer = 5;
constexpr int32_t kKindSurface = 6;
constexpr int32_t kKindPlayerAnimal = 13;  // a player's animal found by its game id
constexpr int32_t kKindMvp = 14;           // a player on an animal's leaderboard
constexpr int32_t kKindManual = 16;

// The hidden requirements' counter: -2 shows every requirement, -1 once the placeholder was added.
constexpr int32_t kCounterShowAll = -2;
constexpr int32_t kCounterPlaceholderAdded = -1;

// The requirement indices (reqAnimalSet_e) the handlers and parsers tell apart.
constexpr uint32_t kModeVisit = 0;
constexpr uint32_t kModeResidence = 1;
constexpr uint32_t kModeRomance = 3;
constexpr uint32_t kModeFive = 5;
constexpr uint32_t kModeGardenQuery = 24;
constexpr uint32_t kModeOpen = 26;

constexpr int32_t kTagGenericTree = 1020;
constexpr int32_t kGenericTreeProduce[] = {350, 351, 352, 353, 354};
constexpr int32_t kTagClassAnimal = 0;
constexpr int32_t kTagClassShopKeeper = 30;
constexpr int32_t kTagClassSurface = 34;
constexpr int32_t kLeaderboardNone = 197;
constexpr uint32_t kObjTagPinata = 42;
constexpr int32_t kTagAmountLow = 5;
constexpr int32_t kTagAmountHigh = 13;

// The surfaces and catalysts the plant parsers walk: the surface tag of each of the 27 garden surfaces (0x820D37B8, as
// in support_pinata_surface.cpp) and the tags of the 16 catalysts (0x8214B608).
constexpr uint32_t kSurfaces = 27;
constexpr int32_t kSurfaceTags[kSurfaces] = {1, 1, 1, 670, 665, 668, 667, 671, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 664, 669, 666, 672, 673, 674, 675, 676, 677};
constexpr uint32_t kCatalysts = 16;
constexpr int32_t kCatalystTags[kCatalysts] = {1113, 1845, 1852, 1112, 1, 1846, 1847, 1848, 1849, 1850, 1851, 1853, 1854, 1855, 1856, 1857};

// The shops' names (0x820D3464) and the tag each shop's requirements are parsed as (1830 on; 1 past the last).
constexpr uint32_t kShops = 9;
constexpr const char* kShopNames[kShops] = {"GeneralStore", "PostOffice", "Doctor", "Inn", "Builder", "PetShop", "Tinker", "Hunter", "Langston"};
constexpr int32_t kShopTexts[kShops] = {1830, 1831, 1832, 1833, 1834, 1835, 1837, 1838, 1839};

// The stat bit of each packet and bag level (0x820E8888, 60 words, as in player_tool.cpp), the icon tag of a usable
// tool counted from 2206.
constexpr uint32_t kItemBits[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 0, 0, 1, 2, 3, 4, 5, 6, 0, 0, 1, 0, 0, 1, 2, 3, 4, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 0, 1, 2, 3, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0, 0, 1, 0};
constexpr int32_t kToolIconBase = 2206;
constexpr int32_t kToolIconNone = 2207;
constexpr uint32_t kToolAny = 5;

// The key of each requirement id in the requirement texts (RequirementsIdStrings, 0x82BA6ED8).
constexpr uint32_t kReqIds = 44;
constexpr const char* kRequirementIdStrings[kReqIds] = {
    "Null", "TimeIsBetween", "DoesNotJustComeIn", "BeginSection", "EndSection", "And", "Or", "Not", "GardenSurfaceCoverMultipleTagGroup", "PlayerHasAttainedLevel",
    "TargetIsOfType", "TargetIsLogicallySmaller", "TargetIsLogicallyLarger", "TargetIsOfClass", "GardenContainsTagGroup", "PlayerPoints", "PlayerHasAward",
    "PlayerHasCredits", "ActorHasEatenRequiredAmountOfAvatars", "GardenHasEnoughSpace", "InsertRequirementAsset", "AnimalHasAccessory", "AnimalCheckEvents",
    "GameTimeReached", "GamePlayTimeReached", "GardenSurfaceCoverSingle", "GardenValue", "GardenSurfaceCoverMultiple", "PlayerHasEvent", "TargetIsOfTagGroup",
    "PlayerHasAwardFilter", "PlayerHasStat", "AnimalGeneratorFlagSet", "LocalPlayerPoints", "LocalPlayerHasAttainedLevel", "PlayerIsClient", "LocalPlayerHasCredits",
    "LocalGamePlayTimeReached", "CurrentGardenIsOfType", "Dummy", "OnlineGamePlayTimeReached", "CouchSocialGamePlayTimeReached", "SelfIsOfTag", "LearntTrick",
};

// Per requirement index and level (ten levels an index, 0x820D3330 read one byte before) whether the animal's
// requirements are known before they are met: a zero byte starts the hidden counter at 1, else every requirement shows.
// The last row is the constant data after the table, which index 26 reads.
constexpr uint32_t kKnownLevels = 10;
constexpr uint8_t kKnownRequirements[] = {
    0, 1, 1, 1, 1, 1, 1, 1, 1, 0,  // 0
    0, 1, 1, 1, 1, 1, 1, 0, 0, 0,  // 1
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 2
    0, 1, 1, 0, 0, 0, 0, 0, 0, 0,  // 3
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 4
    0, 1, 1, 1, 1, 0, 0, 0, 0, 0,  // 5
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 6
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 7
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 8
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 9
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 10
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 11
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 12
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 13
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 14
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 15
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 16
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 17
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 18
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 19
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 20
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 21
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 22
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  // 23
    0, 1, 1, 1, 1, 1, 1, 0, 0, 0,  // 24
    0, 1, 1, 1, 1, 1, 1, 1, 0, 0,  // 25
    0, 63, 128, 0, 0, 130, 20, 168, 220, 130,  // 26
};

// The requirement ids _MeParseAnimalReqs steers by instead of handing them to a handler.
constexpr uint32_t kReqEnd = 0;
constexpr uint32_t kReqEndBlock = 4;   // ends a skipped block and a requirement for another animal
constexpr uint32_t kReqEndSkip = 5;    // ends a skipped block
constexpr uint32_t kReqOr = 6;         // the next requirement is an alternative to the one before
constexpr uint32_t kReqSkipBlock = 7;  // the requirements up to the next end are skipped
constexpr uint32_t kReqOnce = 22;      // in index 3 the first is only marked seen
constexpr uint32_t kReqForAnimal = 42; // the requirements up to the next block end are for the animal at +4 only

uiXuiReqsList_s* Reqs(void* self) {
  return static_cast<uiXuiReqsList_s*>(self);
}

uiXuiReqsListUnit_s* UnitAt(const ds::dsList2_s* list, uint32_t index) {
  return reinterpret_cast<uiXuiReqsListUnit_s*>(list->base + list->blockSize * index);
}

// The PowerPC slw of 1 by a bit number: 0 once bit 5 of the number is set.
uint32_t BitOf(uint32_t bit) {
  return (bit & 0x20) != 0 ? 0u : (1u << (bit & 0x1F));
}

void ClearGameId(obj::gameIdComplete_s* id) {
  id->id = 0;
  id->key = 0xFF;
  id->unknown_03 = 0;
  id->save = 0;
}

// A fresh unit's fields, as every insertion clears them: no game id, no link.
void ClearUnit(uiXuiReqsListUnit_s* unit) {
  std::memset(unit, 0, sizeof(uiXuiReqsListUnit_s));
  ClearGameId(&unit->gameId);
  unit->link = kReqsListNoTag;
}

// The entry visual set to the journal's or the competition's, as the parsers start.
void SetDefaultEntryScene(uiXuiReqsList_s* self) {
  const char16_t* scene = self->competition != 0 ? u"NEW_comp_reqs_entry" : u"NEW_journal_reqs_entry";
  libcmt::wcsncpy_s(self->hyper.entryName, kHyperListEntryNameChars, scene, kHyperListEntryNameChars - 1);
}

// The list told its new items, its inserting flag held.
void InsertItems(uiXuiReqsList_s* self, int32_t at, int32_t count) {
  self->hyper.list.inserting = 1;
  XuiListInsertItems(self->hyper.list.handle, at, count);
  self->hyper.list.inserting = 0;
}

// The tag a tag group's unit links to: the tag of its current entry, or none (1) past its end (or without a group).
int32_t TagGroupCurrentTag(const support::supportPinataTagGroup_Unit_s* group) {
  if (group == nullptr) {
    return kReqsListNoTag;
  }
  const int32_t index = group->linkIndex;
  if (!(index < static_cast<int32_t>(group->tagGroup.listSize))) {
    return kReqsListNoTag;
  }
  const ds::dsList2_s* list = &group->tagGroup;
  return reinterpret_cast<const support::supportPinataTagGroupEntry_s*>(list->base + list->blockSize * static_cast<uint32_t>(index))->value;
}

// The use count of a tag group dropped. Stage 1 drops it through a null group as well; natively nothing.
void DropGroup(support::supportPinataTagGroup_Unit_s* group) {
  if (group != nullptr) {
    --group->referenceCount;
  }
}

// The use count of a stats unit dropped (statsManagerClose, inlined). Stage 1 drops it through a null unit as well;
// natively nothing.
void DropStats(stats::statsManagerUnit_s* unit) {
  if (unit != nullptr) {
    --unit->refCount;
  }
}

const stats::statsCommon_s* StatsData(const stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? unit->common.get() : nullptr;
}

// What every requirement handler is called with (the handler table _MeParseAnimalReqs dispatches through): the garden
// (passed on to requirementsMet), the requirement and the units, the animal's tag, the object the requirement is asked
// about (requirementsMet's actor, null for none), the requirement index, the requirement set (an amount of 5 to 13
// shows as the amount less 5), the hidden requirements' counter, the requirement's bit in the index's awareness stat
// (the requirements handled before it), the count of this requirement id so far (the amount shown otherwise), the
// tally flag (an alternative after a met requirement) and the text asset to use instead of the animal's own.
struct ReqArgs {
  garden::gardenMain_s* subject;
  const reqAnimal_Structure_s* req;
  ds::dsList2_s* list;
  int32_t tag;
  avatar::avatarInst_s* query;
  uint32_t mode;
  uint32_t amount;
  int32_t* counter;
  uint32_t bit;
  uint8_t amountByte;
  uint32_t tallyOnly;
  const uint8_t* textAid;
};

using ReqHandlerFunc = uiXuiReqsListUnit_s* (*)(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid);

// meDefaultReqHandler: the unit of one requirement added to the list, the step every handler ends in. Whether the
// requirement is met comes from requirementsMet, or (queryStats set, no object) from the player stat of the index. A
// requirement the player has not been made aware of yet (its bit in the index's stat) counts against the hidden
// counter: the first hidden one becomes the "? ? ?" placeholder, the rest are left out. Returns the unit, null for
// none.
uiXuiReqsListUnit_s* meDefaultReqHandler(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t queryStats, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, int32_t kind, const char* iconRef, const uint8_t* textAid, uint32_t* outMet, avatar::avatarInst_s* target) {
  uint32_t met = 0;
  uint32_t aware = 0;
  if (queryStats == 0 || query != nullptr) {
    const reqAnimal_Structure_s* cursor = req;
    int32_t percent = 0;
    uint32_t tested = 0;
    met = static_cast<uint32_t>(requirements::requirementsMetEntry(subject, &cursor, &percent, 0, 0, target, 0, query, &tested, nullptr));
    aware = tested;
  } else {
    uint32_t stat = 0;
    switch (mode) {
      case kModeVisit:
        stat = 1;
        break;
      case kModeResidence:
        stat = 2;
        break;
      case kModeRomance:
        stat = 5;
        break;
      case kModeFive:
        stat = 3;
        break;
      case kModeGardenQuery:
        stat = 31;
        break;
      default:
        break;
    }
    if (stat != 0) {
      met = support::supportPinataMsg_Send_QueryAutoPlayerStat(stat, tag, player::playerInstGetCurrentPlayer());
    }
    aware = met;
  }
  if (outMet != nullptr) {
    *outMet = aware;
  }
  if (tag != kReqsListNoTag) {
    if (aware != 0) {
      support::supportPinataMsg_Send_ReqsAwareSet(tag, mode, bit);
    } else {
      const int32_t stat = support::supportPinataMsg_meReqsAwareStat(mode);
      aware = support::supportPinataMsg_Send_QueryAutoPlayerStat(static_cast<uint32_t>(stat), tag, player::playerInstGetCurrentPlayer()) & BitOf(bit);
    }
  }

  // A tally counts a met requirement while the last unit is not met, unless every hidden one is shown. Stage 1 reads the
  // last unit before the list's start when it is empty; natively an empty list counts nothing.
  if (tallyOnly != 0 && *counter != kCounterShowAll && list->top != list->base) {
    const uiXuiReqsListUnit_s* last = reinterpret_cast<const uiXuiReqsListUnit_s*>(list->top - list->blockSize);
    if (last->met == 0 && met != 0) {
      ++*counter;
    }
  }
  if (met == 0) {
    const int32_t hidden = *counter;
    if (hidden == 0 && tallyOnly == 0 && aware == 0) {
      uiXuiReqsListUnit_s* unit = static_cast<uiXuiReqsListUnit_s*>(ds::dsList2Insert(list));
      ClearUnit(unit);
      unit->kind = kKindNone;
      unit->met = 0;
      libcmt::wcsncpy_s(unit->text, kReqsListTextChars, u"? ? ?", kReqsListTextChars - 1);
      unit->placeholder = 1;
      *counter = kCounterPlaceholderAdded;
      return unit;
    }
    if (hidden <= 0 && hidden != kCounterShowAll && tallyOnly == 0 && aware == 0) {
      return nullptr;
    }
  }

  uiXuiReqsListUnit_s* unit = meAddNewUnitToReqsList(list, kind, static_cast<int32_t>(met), 1);
  meGetRequirementText(req, unit, tag, mode, amount, amountByte, -1, textAid);
  if (iconRef != nullptr) {
    game::gameAssetRefGetAid(iconRef, unit->icon);
  }
  if (met == 0 && *counter > 0 && tallyOnly == 0) {
    --*counter;
  }
  if (tag != kReqsListNoTag) {
    support::supportPinataMsg_Send_ReqsAwareSet(tag, mode, bit);
  }
  return unit;
}
DETIP_NATIVE(sub_825C0BA0, meDefaultReqHandler);

// meDefaultReqHandler for a handler: its own arguments passed through, with what the handler adds (whether the index's
// stat answers when there is no object, the unit's kind, its icon, where the answer goes and the target requirementsMet
// tests).
uiXuiReqsListUnit_s* DefaultReq(const ReqArgs& args, uint32_t queryStats, int32_t kind, const char* iconRef, uint32_t* outMet, avatar::avatarInst_s* target) {
  return meDefaultReqHandler(args.subject, args.req, args.list, args.tag, args.query, queryStats, args.mode, args.amount, args.counter, args.bit, args.amountByte, args.tallyOnly, kind, iconRef, args.textAid, outMet, target);
}

// A unit the handler goes on to fill: there is one and it is not the placeholder.
bool IsRealUnit(const uiXuiReqsListUnit_s* unit) {
  return unit != nullptr && unit->placeholder == 0;
}

// A unit linked to a requirement's tag (when it is usable) and given the icon of what it links to.
void LinkAndIcon(uiXuiReqsListUnit_s* unit, int32_t requirement) {
  meSetReqsListUnitLink(unit, requirement);
  meSetIconFromTag(unit, unit->link);
}

// A unit linked to the current tag of a tag group, with its icon.
void LinkToTagGroup(uiXuiReqsListUnit_s* unit, const uint8_t* groupAid) {
  support::supportPinataTagGroup_Unit_s* group = support::supportPinataTagGroupOpenAssetEx(groupAid, 1);
  meSetReqsListUnitLink(unit, TagGroupCurrentTag(group));
  meSetIconFromTag(unit, unit->link);
  DropGroup(group);
}

// The progress of a counted requirement: how far it is of its target.
void SetProgress(uiXuiReqsListUnit_s* unit, uint32_t progress, uint32_t target) {
  unit->hasProgress = 1;
  unit->progress = progress;
  unit->target = target;
}

// A surface cover's progress, in tenths, for a requirement asked about an object and not met whose cover wanted is
// above one tenth.
void SetCoverProgress(uiXuiReqsListUnit_s* unit, uint32_t wanted, const avatar::avatarInst_s* query, int32_t cover) {
  if (query == nullptr || unit->met != 0) {
    return;
  }
  if (!(wanted / 10u > 1u)) {
    return;
  }
  SetProgress(unit, static_cast<uint32_t>(cover / 10), wanted / 10u);
}

// The bait of the first garden object (the ground animals of the drawn scene) that sits in a trap and whose bait's tag
// passes `test` (the query of index 24), null when none does. Stage 1 reads guest address 48 for an object no trap
// holds; natively that object is passed over.
template <typename Test>
avatar::avatarInst_s* FindGardenObject(Test test) {
  ds::dsList2_s objects{};
  scene::scenePinataSearchGroupFindAllGroundAnimals(&objects);
  avatar::avatarInst_s* found = nullptr;
  uint8_t* const top = objects.top;
  for (uint8_t* at = objects.base; at < top; at += objects.blockSize) {
    const avatar::avatarInst_s* object = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(at);
    const ds::dsList2_s* traps = traps::trapsManagerGetTraps();
    const traps::trapData_s* trap = nullptr;
    for (uint8_t* trapAt = traps->base; trapAt < traps->top; trapAt += traps->blockSize) {
      const traps::trapData_s* candidate = reinterpret_cast<const traps::trapData_s*>(trapAt);
      if (candidate->avatar.get() == object) {
        trap = candidate;
        break;
      }
    }
    avatar::avatarInst_s* bait = trap != nullptr ? trap->bait.get() : nullptr;
    if (bait != nullptr && test(bait->_pinata.tag)) {
      found = bait;
      break;
    }
  }
  ds::dsList2Destruct(&objects);
  return found;
}

// rex_meTimeIsBetween: a time of day requirement, with the game time icon.
uiXuiReqsListUnit_s* meTimeIsBetween(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  return DefaultReq(args, 0, kKindNone, "icon_gametime", nullptr, nullptr);
}
DETIP_NATIVE(sub_825C1000, meTimeIsBetween);

// meTargetIsOfType: a requirement for an object of a tag; asked about the garden (index 24) it looks for one there.
uiXuiReqsListUnit_s* meTargetIsOfType(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const requirements::reqAnimal_TargetIsOfType_s& entry = req->targetIsOfType;
  avatar::avatarInst_s* found = nullptr;
  if (mode == kModeGardenQuery && query != nullptr) {
    const int32_t type = entry.tag;
    found = FindGardenObject([type](int32_t objectTag) { return objectTag == type; });
  }
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  uiXuiReqsListUnit_s* unit = DefaultReq(args, 0, kKindTag, nullptr, nullptr, found);
  if (IsRealUnit(unit)) {
    LinkAndIcon(unit, entry.tag);
  }
  return unit;
}
DETIP_NATIVE(sub_825C1068, meTargetIsOfType);

// meTargetIsOfClass: a requirement for an object of a class; a baby (maturity 2, class 0) shows the baby texture.
uiXuiReqsListUnit_s* meTargetIsOfClass(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const requirements::reqAnimal_TargetIsOfClass_s& entry = req->targetIsOfClass;
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  uiXuiReqsListUnit_s* unit = DefaultReq(args, 0, kKindNone, nullptr, nullptr, nullptr);
  if (IsRealUnit(unit) && entry.maturityMask == 2 && entry.tagClass == 0) {
    game::gameAssetRefGetAid("babyTexture", unit->icon);
  }
  return unit;
}
DETIP_NATIVE(sub_825C11D0, meTargetIsOfClass);

// The tag group requirement (name proposed by stage 1: meTargetIsInTagGroup): an object of a tag group; asked about the
// garden (index 24) it looks for one there.
uiXuiReqsListUnit_s* meTargetIsInTagGroup(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const requirements::reqAnimal_TargetIsOfTagGroup_s& entry = req->targetIsOfTagGroup;
  avatar::avatarInst_s* found = nullptr;
  if (mode == kModeGardenQuery && query != nullptr) {
    support::supportPinataTagGroup_Unit_s* group = support::supportPinataTagGroupOpenAssetEx(entry.taggroup, 1);
    const ds::dsList2_s* members = &group->tagGroup;
    found = FindGardenObject([members](int32_t objectTag) { return support::supportPinataTagGroupIsTagInGroup(objectTag, members, 0xFFFFFFFFu) != 0; });
    DropGroup(group);
  }
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  uiXuiReqsListUnit_s* unit = DefaultReq(args, 0, kKindTag, nullptr, nullptr, found);
  if (IsRealUnit(unit)) {
    LinkToTagGroup(unit, entry.taggroup);
  }
  return unit;
}
DETIP_NATIVE(sub_825C1280, meTargetIsInTagGroup);

// The count of a tag group: a unit linked to the group, its progress shown for a number above one.
uiXuiReqsListUnit_s* TagGroupCount(const ReqArgs& args, uint32_t queryStats, const uint8_t* groupAid, int32_t number) {
  uint32_t count = 0;
  uiXuiReqsListUnit_s* unit = DefaultReq(args, queryStats, kKindTag, nullptr, &count, nullptr);
  if (!IsRealUnit(unit)) {
    return unit;
  }
  LinkToTagGroup(unit, groupAid);
  if (args.query != nullptr && unit->met == 0 && number > 1) {
    SetProgress(unit, count, static_cast<uint32_t>(number));
  }
  return unit;
}

// XuiClassPinataReqsList_c::meGardenContainsTagGroup: a count of a tag group in the garden.
uiXuiReqsListUnit_s* meGardenContainsTagGroup(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const requirements::reqAnimal_GardenContainsTagGroup_s& entry = req->gardenContainsTagGroup;
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  return TagGroupCount(args, 0, entry.taggroup, entry.number);
}
DETIP_NATIVE(sub_825C1468, meGardenContainsTagGroup);

// XuiClassPinataReqsList_c::meGardenValue: the garden's value, with the player state icon.
uiXuiReqsListUnit_s* meGardenValue(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  return DefaultReq(args, 0, kKindGarden, "icon_playerstate", nullptr, nullptr);
}
DETIP_NATIVE(sub_825C15A0, meGardenValue);

// XuiClassPinataReqsList_c::mePlayerHasAward: an award of the player, with the awards icon.
uiXuiReqsListUnit_s* mePlayerHasAward(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  return DefaultReq(args, 0, kKindPlayerStat, "icon_playerawards", nullptr, nullptr);
}
DETIP_NATIVE(sub_825C1610, mePlayerHasAward);

// XuiClassPinataReqsList_c::meActorHasEatenRequiredAmountOfAvatars: answered by the index's stat without an object.
uiXuiReqsListUnit_s* meActorHasEatenRequiredAmountOfAvatars(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  return DefaultReq(args, 1, kKindNone, nullptr, nullptr, nullptr);
}
DETIP_NATIVE(sub_825C1680, meActorHasEatenRequiredAmountOfAvatars);

// XuiClassPinataReqsList_c::meAnimalHasAccessory: an accessory, linked to it.
uiXuiReqsListUnit_s* meAnimalHasAccessory(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  uiXuiReqsListUnit_s* unit = DefaultReq(args, 1, kKindTag, nullptr, nullptr, nullptr);
  if (IsRealUnit(unit)) {
    LinkAndIcon(unit, req->animalHasAccessory.tag);
  }
  return unit;
}
DETIP_NATIVE(sub_825C16E0, meAnimalHasAccessory);

// meAnimalHasEatenTagGroup: a count of a tag group eaten (the AnimalCheckEvents entry).
uiXuiReqsListUnit_s* meAnimalHasEatenTagGroup(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const requirements::reqAnimal_AnimalCheckEvents_s& entry = req->animalCheckEvents;
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  return TagGroupCount(args, 1, entry.taggroup, entry.number);
}
DETIP_NATIVE(sub_825C1780, meAnimalHasEatenTagGroup);

// The surface cover requirements: a surface unit linked to the surface (or the surfaces' tag group), with the cover's
// progress.
uiXuiReqsListUnit_s* SurfaceCover(const ReqArgs& args, uint32_t wanted, int32_t link, const uint8_t* groupAid) {
  uint32_t cover = 0;
  uiXuiReqsListUnit_s* unit = DefaultReq(args, 0, kKindSurface, nullptr, &cover, nullptr);
  if (!IsRealUnit(unit)) {
    return unit;
  }
  if (groupAid != nullptr) {
    LinkToTagGroup(unit, groupAid);
  } else {
    LinkAndIcon(unit, link);
  }
  SetCoverProgress(unit, wanted, args.query, static_cast<int32_t>(cover));
  return unit;
}

// XuiClassPinataReqsList_c::meGardenSurfaceCoverSingle: a cover of one surface.
uiXuiReqsListUnit_s* meGardenSurfaceCoverSingle(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const requirements::reqAnimal_GardenSurfaceCoverSingle_s& entry = req->gardenSurfaceCoverSingle;
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  return SurfaceCover(args, entry.area, entry.tag, nullptr);
}
DETIP_NATIVE(sub_825C18B8, meGardenSurfaceCoverSingle);

// XuiClassPinataReqsList_c::meGardenSurfaceCoverMultiple: a cover of several surfaces.
uiXuiReqsListUnit_s* meGardenSurfaceCoverMultiple(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const requirements::reqAnimal_GardenSurfaceCoverMultiple_s& entry = req->gardenSurfaceCoverMultiple;
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  return SurfaceCover(args, entry.area, entry.tag, nullptr);
}
DETIP_NATIVE(sub_825C19B0, meGardenSurfaceCoverMultiple);

// XuiClassPinataReqsList_c::meGardenSurfaceCoverMultipleTagGroup: a cover of the surfaces of a tag group.
uiXuiReqsListUnit_s* meGardenSurfaceCoverMultipleTagGroup(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const requirements::reqAnimal_GardenSurfaceCoverMultipleTagGroup_s& entry = req->gardenSurfaceCoverMultipleTagGroup;
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  return SurfaceCover(args, entry.area, kReqsListNoTag, entry.surfaceTagGroup);
}
DETIP_NATIVE(sub_825C1AA8, meGardenSurfaceCoverMultipleTagGroup);

// XuiClassPinataReqsList_c::mePlayerHasEvent: an event of the player's log, with the log icon; left out of the visit
// and residence lists of tags 24, 28 and 94 in just for fun mode.
uiXuiReqsListUnit_s* mePlayerHasEvent(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  if (player::playerInstGetJustForFunFlag() != 0 && (mode == kModeVisit || mode == kModeResidence)) {
    if (tag == 24 || tag == 28 || tag == 94) {
      return nullptr;
    }
  }
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  return DefaultReq(args, 0, kKindPlayer, "icon_playerlog", nullptr, nullptr);
}
DETIP_NATIVE(sub_825C1BF0, mePlayerHasEvent);

// XuiClassPinataReqsList_c::mePlayerHasStat: a player stat, with the player state icon; stats 567 and 9180 are left out
// of tag 135's residence.
uiXuiReqsListUnit_s* mePlayerHasStat(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  if (mode == kModeResidence && tag == 135) {
    const int32_t stat = req->playerHasStat.stat;
    if (stat == 567 || stat == 9180) {
      return nullptr;
    }
  }
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  return DefaultReq(args, 0, kKindPlayer, "icon_playerstate", nullptr, nullptr);
}
DETIP_NATIVE(sub_825C1CA8, mePlayerHasStat);

// meDummyInfo: an information line linked to its tag.
uiXuiReqsListUnit_s* meDummyInfo(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  uiXuiReqsListUnit_s* unit = DefaultReq(args, 0, kKindTag, nullptr, nullptr, nullptr);
  if (IsRealUnit(unit)) {
    LinkAndIcon(unit, req->dummy.tag);
  }
  return unit;
}
DETIP_NATIVE(sub_825C1D48, meDummyInfo);

// The tool requirement (name proposed by stage 1: mePlayerHasUsableTool): its icon that of the garden player's usable
// tool, 2207 without one.
uiXuiReqsListUnit_s* mePlayerHasUsableTool(garden::gardenMain_s* subject, const reqAnimal_Structure_s* req, ds::dsList2_s* list, int32_t tag, avatar::avatarInst_s* query, uint32_t mode, uint32_t amount, int32_t* counter, uint32_t bit, uint8_t amountByte, uint32_t tallyOnly, const uint8_t* textAid) {
  const ReqArgs args{subject, req, list, tag, query, mode, amount, counter, bit, amountByte, tallyOnly, textAid};
  uiXuiReqsListUnit_s* unit = DefaultReq(args, 1, kKindNone, nullptr, nullptr, nullptr);
  if (!IsRealUnit(unit)) {
    return unit;
  }
  int32_t icon = kToolIconNone;
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player != nullptr) {
    player::profileInst_s* tools = player::playerInstGetProfile(player);
    if (tools != nullptr) {
      const uint32_t tool = player::playerProfileGetToolIsUseable(tools, player, 0, kToolAny);
      if (tool != 0 && tool < sizeof(kItemBits) / sizeof(kItemBits[0])) {
        const int32_t value = static_cast<int32_t>(kItemBits[tool]) + kToolIconBase;
        if (value != kReqsListNoTag) {
          icon = value;
        }
      }
    }
  }
  meSetIconFromTag(unit, icon);
  return unit;
}
DETIP_NATIVE(sub_825C1DE8, mePlayerHasUsableTool);

// The handler of each requirement id (MeFuncList, 0x82BA1498); null for the ids the list shows nothing for.
constexpr ReqHandlerFunc kReqHandlers[kReqIds] = {
    nullptr, meTimeIsBetween, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,                    // 0 to 7
    meGardenSurfaceCoverMultipleTagGroup, meGardenValue, meTargetIsOfType, nullptr, nullptr,             // 8 to 12
    meTargetIsOfClass, meGardenContainsTagGroup, meGardenValue, mePlayerHasAward, meGardenValue,         // 13 to 17
    meActorHasEatenRequiredAmountOfAvatars, nullptr, nullptr, meAnimalHasAccessory, meAnimalHasEatenTagGroup,  // 18 to 22
    nullptr, nullptr, meGardenSurfaceCoverSingle, meGardenValue, meGardenSurfaceCoverMultiple,          // 23 to 27
    mePlayerHasEvent, meTargetIsInTagGroup, mePlayerHasAward, mePlayerHasStat, nullptr, meGardenValue,  // 28 to 33
    meGardenValue, nullptr, nullptr, nullptr, nullptr, meDummyInfo, nullptr, nullptr, nullptr,          // 34 to 42
    mePlayerHasUsableTool,                                                                              // 43
};

// One more plant unit counted; every unit after the first is marked as an alternative.
void CountBifUnit(uiXuiReqsList_s* self, uiXuiReqsListUnit_s* unit) {
  ++self->unitCount;
  if (self->unitCount > 1) {
    unit->notFirst = 1;
  }
}

// A plant unit: a met tag unit linked to `tag`.
uiXuiReqsListUnit_s* AddBifUnit(uiXuiReqsList_s* self, int32_t tag) {
  uiXuiReqsListUnit_s* unit = static_cast<uiXuiReqsListUnit_s*>(ds::dsList2Insert(&self->units));
  ClearUnit(unit);
  unit->kind = kKindTag;
  unit->met = 1;
  unit->link = tag;
  return unit;
}

// The text of a plant unit: the journal text of its stats ("<prefix>" of the class's section of the stats' journal
// entry text), or "* '<class>__<prefix>' *" when there is none. The stats unit's use count is dropped. Stage 1 reads the
// journal entry of absent stats; natively a unit without stats gets the missing text.
void SetBifUnitText(uiXuiReqsListUnit_s* unit, stats::statsManagerUnit_s* statsUnit, const stats::statsCommon_s* data, const char* className, uint32_t isTree) {
  char name[kNameSize] = {};
  if (data != nullptr) {
    stats::statsCommonGetJournalEntryLoctextAid(data, name);
  }
  DropStats(statsUnit);
  const char* prefix = isTree != 0 ? "tree_req" : "plant_req";
  if (data == nullptr || loc::locMainGetStringFromTag(name, className, prefix, unit->text, kReqsListTextChars) == 0) {
    gl::glStringUnicodePrintf(unit->text, kReqsListTextChars, u"* '%hs__%hs' *", className, prefix);
  }
}

}  // namespace

// XuiClassPinataReqsList_c::scalar_deleting_dtor(this, flags): its units cleared and destroyed, then the XuiClassList_c
// part (its items freed), and the list freed when bit 0 of flags is set. Returns this.
void* XuiClassPinataReqsList_c__scalar_deleting_dtor(void* instance, uint32_t flags) {
  uiXuiReqsList_s* self = Reqs(instance);
  self->hyper.list.vtable = &XuiClassPinataReqsList_cGetFuncs()->list;
  XuiClassPinataReqsList_c___MeFreeReqsListContents(self);
  ds::dsList2Destruct(&self->units);
  ds::dsList_s* items = self->hyper.list.items;
  self->unitCount = 0;
  self->hyper.list.vtable = XuiClassList_cGetFuncs();
  self->metCount = 0;
  self->alternativeCount = 0;
  std::memset(self->textAid, 0, sizeof(self->textAid));
  gl::glMemFree(items);
  self->hyper.list.items = nullptr;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825BF2A8, XuiClassPinataReqsList_c__scalar_deleting_dtor);

// XuiClassPinataReqsList_c::OnInit(this): the misc requirement texts opened.
void XuiClassPinataReqsList_c__OnInit(void* instance) {
  uiXuiReqsList_s* self = Reqs(instance);
  uint8_t id[kAidSize];
  game::gameAssetRefGetAid("miscReqText", id);
  self->miscTexts = asset::assetManOpen_821D1CD0(id);
}
DETIP_NATIVE(sub_825BF328, XuiClassPinataReqsList_c__OnInit);

// XuiClassPinataReqsList_c::OnDestroy(this): the misc requirement texts closed.
void XuiClassPinataReqsList_c__OnDestroy(void* instance) {
  asset::assetManCloseUnitX(asset::meFindUnitByData(Reqs(instance)->miscTexts));
}
DETIP_NATIVE(sub_825BF370, XuiClassPinataReqsList_c__OnDestroy);

// XuiClassPinataReqsList_c::_MeFreeReqsListContents(this): every unit cleared: no link, no game id.
void XuiClassPinataReqsList_c___MeFreeReqsListContents(uiXuiReqsList_s* self) {
  uint8_t* const base = self->units.base;
  uint8_t* const top = self->units.top;
  if (top == base) {
    return;
  }
  for (uint8_t* at = base; at < top; at += sizeof(uiXuiReqsListUnit_s)) {
    ClearUnit(reinterpret_cast<uiXuiReqsListUnit_s*>(at));
  }
}
DETIP_NATIVE(sub_825BF668, XuiClassPinataReqsList_c___MeFreeReqsListContents);

// XuiClassPinataReqsList_c::_MeClearReqs(this): the list's items deleted, its units cleared and emptied.
void XuiClassPinataReqsList_c___MeClearReqs(uiXuiReqsList_s* self) {
  const int32_t count = static_cast<int32_t>(self->hyper.list.items->listSize);
  if (count > 0) {
    XuiListDeleteItems(self->hyper.list.handle, 0, count);
  }
  self->unitCount = 0;
  self->metCount = 0;
  self->alternativeCount = 0;
  XuiClassPinataReqsList_c___MeFreeReqsListContents(self);
  self->units.listSize = 0;
  self->units.top = self->units.base;
}
DETIP_NATIVE(sub_825BF6E8, XuiClassPinataReqsList_c___MeClearReqs);

// XuiClassPinataReqsList_c::ParseOpenReqs(this, reqs, textAid, entryName): the entry visual set (the journal's or the
// competition's when none is given), then the requirement parsed as index 26 with every requirement shown.
void XuiClassPinataReqsList_c__ParseOpenReqs(uiXuiReqsList_s* self, const reqAnimal_Structure_s* reqs, const uint8_t* textAid, const char16_t* entryName) {
  const char16_t* scene = entryName;
  if (scene == nullptr) {
    scene = self->competition != 0 ? u"NEW_comp_reqs_entry" : u"NEW_journal_reqs_entry";
  }
  libcmt::wcsncpy_s(self->hyper.entryName, kHyperListEntryNameChars, scene, kHyperListEntryNameChars - 1);
  XuiClassPinataReqsList_c___MeParseAnimalReqs(self, reqs, kModeOpen, 0, kReqsListNoTag, nullptr, 1, textAid);
}
DETIP_NATIVE(sub_825BFC28, XuiClassPinataReqsList_c__ParseOpenReqs);

// meSetIconFromTag(unit, tag): the unit's icon from the tag's stats, unless the tag is 1 or has no stats.
void meSetIconFromTag(uiXuiReqsListUnit_s* unit, int32_t tag) {
  if (tag == kReqsListNoTag) {
    return;
  }
  stats::statsManagerUnit_s* stats = stats::meLoadStats(tag);
  if (stats == nullptr) {
    return;
  }
  const stats::statsCommon_s* data = stats->common;
  if (data != nullptr) {
    stats::statsCommonGetIconAid(data, unit->icon);
  }
  DropStats(stats);
}
DETIP_NATIVE(sub_825C0AD0, meSetIconFromTag);

// meSetReqsListUnitLink(unit, requirement): the unit links to the requirement's base tag when it is usable, else to
// nothing (1, and no kind).
void meSetReqsListUnitLink(uiXuiReqsListUnit_s* unit, int32_t requirement) {
  const int32_t tag = support::supportPinataAnimalGetBaseTag(requirement);
  if (support::supportPinataTagIsUsable(tag) != 0) {
    unit->link = tag;
    return;
  }
  unit->link = kReqsListNoTag;
  unit->kind = kKindNone;
}
DETIP_NATIVE(sub_825C0B40, meSetReqsListUnitLink);

// XuiClassPinataReqsList_c::ParseAnimalReqs(this, query, tag, mode, set, flags): the entry visual set to the default
// one without an object, then the animal's requirements of the index parsed: those of the garden's requirement set
// `set`, or without a set those of the animal's own requirements. The list is cleared when there are none.
void XuiClassPinataReqsList_c__ParseAnimalReqs(uiXuiReqsList_s* self, avatar::avatarInst_s* query, int32_t tag, uint32_t mode, uint32_t set, uint32_t flags) {
  if (query == nullptr) {
    SetDefaultEntryScene(self);
  }
  if (set != 0) {
    garden::gardenMain_s* garden = garden::gardenMainGetGarden();
    if (garden == nullptr) {
      XuiClassPinataReqsList_c___MeClearReqs(self);
      return;
    }
    XuiClassPinataReqsList_c___MeParseAnimalReqs(self, garden::gardenMainGetRequirementSet(garden, set), mode, set, tag, query, flags, nullptr);
    return;
  }
  requirements::requirementsManagerUnit_s* unit = requirements::requirementsManagerOpen(tag);
  if (unit == nullptr) {
    XuiClassPinataReqsList_c___MeClearReqs(self);
    return;
  }
  const reqAnimal_Structure_s* reqs = requirements::requirementsManagerLookUp(unit, mode);
  XuiClassPinataReqsList_c___MeParseAnimalReqs(self, reqs, mode, 0, tag, query, flags, nullptr);
  --unit->refCount;
}
DETIP_NATIVE(sub_825BFB20, XuiClassPinataReqsList_c__ParseAnimalReqs);

// XuiClassPinataReqsList_c::AddManualRequirement(this, unused, text, icon): a manual unit with the text and the icon
// (an 8 byte asset id, when there is one), added at the end and inserted into the list.
void XuiClassPinataReqsList_c__AddManualRequirement(uiXuiReqsList_s* self, uint32_t unused, const char16_t* text, const uint8_t* icon) {
  uiXuiReqsListUnit_s* unit = static_cast<uiXuiReqsListUnit_s*>(ds::dsList2Insert(&self->units));
  ClearUnit(unit);
  unit->kind = kKindManual;
  unit->met = 0;
  ++self->unitCount;
  libcmt::wcsncpy_s(unit->text, kReqsListTextChars, text, kReqsListTextChars - 1);
  if (icon != nullptr && asset::AidIsSet(icon)) {
    std::memcpy(unit->icon, icon, kAidSize);
  }
  InsertItems(self, static_cast<int32_t>(self->hyper.list.items->listSize), 1);
}
DETIP_NATIVE(sub_825BFCA8, XuiClassPinataReqsList_c__AddManualRequirement);

// XuiClassPinataReqsList_c::ParseShopReqs(this, shop): the requirements of a shop's asset ("shopReqs_<name>") parsed as
// index 26 with every requirement shown, each shop with its own text (1830 on, 1 past the last). Stage 1 reads the
// names past the nine shops; natively a shop past them has no name.
void XuiClassPinataReqsList_c__ParseShopReqs(uiXuiReqsList_s* self, uint32_t shop) {
  char id[kAidTextSize];
  char* name = uiNameBuffer();
  libcmt::sprintf_s(name, kUiTextBufferSize, "shopReqs_%s", shop < kShops ? kShopNames[shop] : "");
  if (game::gameAssetRefGetAidString(name, id) == 0) {
    return;
  }
  void* data = asset::assetManOpen(id);
  const int32_t text = shop < kShops ? kShopTexts[shop] : kReqsListNoTag;
  XuiClassPinataReqsList_c___MeParseAnimalReqs(self, static_cast<const reqAnimal_Structure_s*>(data), kModeOpen, 0, text, nullptr, 1, nullptr);
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
}
DETIP_NATIVE(sub_825BFDA8, XuiClassPinataReqsList_c__ParseShopReqs);

// XuiClassPinataReqsList_c::_MeParseBifThingPreferredSurfaces(this, mask, isTree): a unit per garden surface in the
// mask, each with its icon and the surface class's text.
void XuiClassPinataReqsList_c___MeParseBifThingPreferredSurfaces(uiXuiReqsList_s* self, uint32_t mask, uint32_t isTree) {
  SetDefaultEntryScene(self);
  XuiClassPinataReqsList_c___MeClearReqs(self);
  for (uint32_t surface = 0; surface < kSurfaces; ++surface) {
    if ((BitOf(surface) & mask) == 0) {
      continue;
    }
    uiXuiReqsListUnit_s* unit = AddBifUnit(self, kSurfaceTags[surface]);
    meSetIconFromTag(unit, unit->link);
    stats::statsManagerUnit_s* stats = stats::meLoadStats(unit->link);
    const stats::statsCommon_s* data = StatsData(stats);
    const char* className = support::supportPinataTagClassifyGetClassNameEx(kTagClassSurface, 1);
    SetBifUnitText(unit, stats, data, className, isTree);
    CountBifUnit(self, unit);
  }
  InsertItems(self, 0, self->unitCount);
}
DETIP_NATIVE(sub_825C0138, XuiClassPinataReqsList_c___MeParseBifThingPreferredSurfaces);

// XuiClassPinataReqsList_c::_MeParseBifThingCatalystMask(this, mask, isTree): a unit per usable catalyst in the mask,
// each with its icon and its tag class's text. Nothing more for an empty mask.
void XuiClassPinataReqsList_c___MeParseBifThingCatalystMask(uiXuiReqsList_s* self, uint32_t mask, uint32_t isTree) {
  SetDefaultEntryScene(self);
  XuiClassPinataReqsList_c___MeClearReqs(self);
  if (mask == 0) {
    return;
  }
  for (uint32_t catalyst = 0; catalyst < kCatalysts; ++catalyst) {
    if ((BitOf(catalyst) & mask) == 0) {
      continue;
    }
    const int32_t tag = kCatalystTags[catalyst];
    if (tag == kReqsListNoTag || support::supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    uiXuiReqsListUnit_s* unit = AddBifUnit(self, kCatalystTags[catalyst]);
    meSetIconFromTag(unit, unit->link);
    stats::statsManagerUnit_s* stats = stats::meLoadStats(unit->link);
    const stats::statsCommon_s* data = StatsData(stats);
    const int32_t tagClass = support::supportPinataTagClassify(unit->link);
    const char* className = tagClass == support::kTagClassNone ? "Unknown" : support::supportPinataTagClassGetTables()->inlineNames[tagClass];
    SetBifUnitText(unit, stats, data, className, isTree);
    CountBifUnit(self, unit);
  }
  InsertItems(self, 0, self->unitCount);
}
DETIP_NATIVE(sub_825C0320, XuiClassPinataReqsList_c___MeParseBifThingCatalystMask);

// XuiClassPinataReqsList_c::_MeParseBifTreeProduce(this, tag, clear, refresh): the entry visual set, the list cleared
// first with clear, then (for a usable tag) a met unit of the produce with its icon and name; with refresh the list is
// told of its units.
void XuiClassPinataReqsList_c___MeParseBifTreeProduce(uiXuiReqsList_s* self, int32_t tag, uint32_t clear, uint32_t refresh) {
  SetDefaultEntryScene(self);
  if (clear != 0) {
    XuiClassPinataReqsList_c___MeClearReqs(self);
  }
  if (support::supportPinataTagIsUsable(tag) == 0) {
    return;
  }
  uiXuiReqsListUnit_s* unit = static_cast<uiXuiReqsListUnit_s*>(ds::dsList2Insert(&self->units));
  ClearUnit(unit);
  unit->kind = kKindTag;
  unit->met = 1;
  unit->link = tag;
  meSetIconFromTag(unit, tag);
  const int32_t link = unit->link;
  if (link != kReqsListNoTag) {
    stats::statsManagerUnit_s* stats = stats::meLoadStats(link);
    const char16_t* name = pinataobj::pinataobjGetLocNameOfStats(StatsData(stats));
    libcmt::wcsncpy_s(unit->text, kReqsListTextChars, name, kReqsListTextChars - 1);
    DropStats(stats);
  }
  const int32_t count = self->unitCount + 1;
  self->unitCount = count;
  if (refresh != 0) {
    InsertItems(self, 0, count);
  }
}
DETIP_NATIVE(sub_825C0520, XuiClassPinataReqsList_c___MeParseBifTreeProduce);

namespace {

// The produce of the generic tree: its five fruits, the list cleared with the first and told with the last.
void ParseGenericTreeProduce(uiXuiReqsList_s* self) {
  constexpr uint32_t kFruits = sizeof(kGenericTreeProduce) / sizeof(kGenericTreeProduce[0]);
  for (uint32_t fruit = 0; fruit < kFruits; ++fruit) {
    XuiClassPinataReqsList_c___MeParseBifTreeProduce(self, kGenericTreeProduce[fruit], fruit == 0 ? 1u : 0u, fruit == kFruits - 1 ? 1u : 0u);
  }
}

}  // namespace

// XuiClassPinataReqsList_c::ParseProduceFromBifTreeInst(this, tree): the produce of a tree in the garden: the generic
// tree's five, or that of its stats. Retail bug, kept: the original then counts down the word at +8 of the stats data
// (inside its model name), not the stats unit's use count; without stats it writes guest address 8, which natively is
// left out.
void XuiClassPinataReqsList_c__ParseProduceFromBifTreeInst(uiXuiReqsList_s* self, avatar::avatarInst_s* tree) {
  const pinatajuice::pinatajuiceInst_s* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(tree->_teamData.get());
  if (juice->tag == kTagGenericTree) {
    ParseGenericTreeProduce(self);
    return;
  }
  stats::statsCommon_s* data = juice->statsUnit != nullptr ? juice->statsUnit->common.get() : nullptr;
  XuiClassPinataReqsList_c___MeParseBifTreeProduce(self, data != nullptr ? stats::statsCommonGetProduceTag(data) : 0, 1, 1);
  if (data != nullptr) {
    uint8_t* bytes = reinterpret_cast<uint8_t*>(data);
    uint32_t word = 0;
    std::memcpy(&word, bytes + 8, sizeof(word));
    --word;
    std::memcpy(bytes + 8, &word, sizeof(word));
  }
}
DETIP_NATIVE(sub_825C0658, XuiClassPinataReqsList_c__ParseProduceFromBifTreeInst);

// XuiClassPinataReqsList_c::ParseProduceFromBifTreeTag(this, tag): the produce of a tree tag: the generic tree's five,
// or that of the tag's stats. The stats unit's use count is dropped after.
void XuiClassPinataReqsList_c__ParseProduceFromBifTreeTag(uiXuiReqsList_s* self, int32_t tag) {
  if (tag == kTagGenericTree) {
    ParseGenericTreeProduce(self);
    return;
  }
  stats::statsManagerUnit_s* stats = stats::meLoadStats(tag);
  const stats::statsCommon_s* data = StatsData(stats);
  XuiClassPinataReqsList_c___MeParseBifTreeProduce(self, data != nullptr ? stats::statsCommonGetProduceTag(data) : 0, 1, 1);
  DropStats(stats);
}
DETIP_NATIVE(sub_825C0730, XuiClassPinataReqsList_c__ParseProduceFromBifTreeTag);

// meAddNewUnitToReqsList(list, kind, met, reuse): a new unit at the end of the list, or with reuse before the last
// placeholder unit when there is one, cleared, with its kind and whether it is met.
uiXuiReqsListUnit_s* meAddNewUnitToReqsList(ds::dsList2_s* list, int32_t kind, int32_t met, uint32_t reuse) {
  uiXuiReqsListUnit_s* unit = nullptr;
  uint8_t* const base = list->base;
  uint8_t* const top = list->top;
  if (reuse != 0 && top != base) {
    const uint32_t blockSize = list->blockSize;
    uint8_t* at = top - blockSize;
    while (base < at && reinterpret_cast<const uiXuiReqsListUnit_s*>(at)->placeholder == 0) {
      at -= sizeof(uiXuiReqsListUnit_s);
    }
    if (reinterpret_cast<const uiXuiReqsListUnit_s*>(at)->placeholder != 0) {
      const uint32_t index = static_cast<uint32_t>((at - base) / static_cast<int32_t>(blockSize));
      unit = static_cast<uiXuiReqsListUnit_s*>(ds::dsList2InsertAt(list, index));
    }
  }
  if (unit == nullptr) {
    unit = static_cast<uiXuiReqsListUnit_s*>(ds::dsList2Insert(list));
  }
  ClearUnit(unit);
  unit->kind = kind;
  unit->met = met;
  return unit;
}
DETIP_NATIVE(sub_825C0810, meAddNewUnitToReqsList);

// meGetRequirementText(req, unit, tag, mode, amount, amountByte, subIndex, textAid): the unit's text from the
// requirement id's key in the loc text of textAid, or without one in that of the animal's stats for the index (an
// animal's, or a shopkeeper's own), with the amount put in: the amount less 5 for an amount of 5 to 13, else the byte.
// Stage 1 leaves the asset id as its frame held it for another class; natively it is cleared.
void meGetRequirementText(const reqAnimal_Structure_s* req, uiXuiReqsListUnit_s* unit, int32_t tag, uint32_t mode, uint32_t amount, uint8_t amountByte, int32_t subIndex, const uint8_t* textAid) {
  uint8_t aid[kAidSize] = {};
  char number[kNumberSize] = {};
  const int32_t baseTag = support::supportPinataAnimalGetBaseTag(tag);
  if (textAid != nullptr && asset::AidIsSet(textAid)) {
    std::memcpy(aid, textAid, kAidSize);
  } else {
    stats::statsManagerUnit_s* stats = stats::meLoadStats(baseTag);
    const stats::statsCommon_s* data = StatsData(stats);
    const int32_t tagClass = support::supportPinataTagClassify(baseTag);
    if (data != nullptr) {
      if (tagClass == kTagClassAnimal) {
        stats::statsActorAnimalGetReqLoctextAidForMode(stats::StatsAs<stats::statsActorAnimal_s>(data), mode, aid);
      } else if (tagClass == kTagClassShopKeeper) {
        std::memcpy(aid, stats::statsCommonGetShopKeeperReqTextAid(data), kAidSize);
      }
    }
    DropStats(stats);
  }
  const int32_t count = static_cast<int32_t>(amount);
  const uint32_t shown = (count < kTagAmountLow || count > kTagAmountHigh) ? amountByte : static_cast<uint32_t>(count - kTagAmountLow);
  libcmt::sprintf_s(number, kNumberSize, "%u", shown);
  const uint32_t id = req->type;
  const char* key = id < kReqIds ? kRequirementIdStrings[id] : "";
  const char16_t* text = uiLocTextGetTextById(aid, key, number);
  if (text == nullptr) {
    return;
  }
  libcmt::wcsncpy_s(unit->text, kReqsListTextChars, text, kReqsListTextChars - 1);
}
DETIP_NATIVE(sub_825C08F8, meGetRequirementText);

// XuiClassPinataReqsList_c::_MeInitHyperListUnit(this, unit, item, row): the list item of unit `row`: the hyper link
// set from the unit's kind (a player's animal's game id, nothing for no kind and a leaderboard player, else its link
// tag), the text as html, the icon, the met flag as the item's check, the progress as a fraction ("x / y" visual) and
// the "or" text of an alternative; the alternatives and met requirements counted. Returns 1.
uint32_t XuiClassPinataReqsList_c___MeInitHyperListUnit(void* instance, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t row) {
  uiXuiReqsList_s* self = Reqs(instance);
  ds::dsList2_s* units = &self->units;
  const uiXuiReqsListUnit_s* entry = UnitAt(units, row);
  const int32_t kind = entry->kind;
  const auto setNumber = [item](uint32_t column, uint32_t value) {
    char16_t* buffer = uiTextBuffer();
    gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"%i", value);
    uiXuiClassListItemSetText(item, column, buffer);
  };
  if (kind == kKindPlayerAnimal) {
    setNumber(1, entry->progress);
    uiXuiClassListItemSetImageFromPinataLabel(item, 0, reinterpret_cast<const uint8_t*>(&entry->label));
    const uint32_t hasId = entry->gameId.id != 0 ? 1u : 0u;
    uiXuiHyperListUnitSetLinkData(unit, 0, entry->kind, entry->link, &entry->gameId, hasId);
  } else if (kind == kKindNone || kind == kKindMvp) {
    if (kind == kKindMvp) {
      setNumber(1, entry->progress);
      if (support::supportPinataLabelRawDataIsValid(&entry->label) != 0) {
        uiXuiClassListItemSetImageFromPinataLabel(item, 0, reinterpret_cast<const uint8_t*>(&entry->label));
      }
    }
    uiXuiHyperListUnitSetLinkData(unit, 0, kKindNone, kReqsListNoTag, nullptr, 0);
  } else {
    if (kind == kKindTag) {
      support::supportPinataTagIsUsable(entry->link);  // its answer goes unused
    }
    uiXuiHyperListUnitSetLinkData(unit, 0, entry->kind, entry->link, nullptr, 1);
  }
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, entry->text, 0, 0, kHtmlIconSize, 0);
  if (asset::AidIsSet(entry->icon)) {
    uiXuiClassListItemSetImage(item, 0, entry->icon);
  }
  item->check = static_cast<uint32_t>(entry->met);
  if (entry->hasProgress != 0) {
    uiXuiHyperListUnitSetVisual(unit, self->competition != 0 ? u"NEW_comp_reqs_entry_fraction" : u"NEW_journal_reqs_entry_fraction");
    setNumber(2, entry->progress);
    setNumber(3, entry->target);
  }
  if (entry->notFirst != 0) {
    char tag[kNameSize];
    char16_t text[kOrTextChars];
    loc::meMangleTagName("requirements", "or", tag, static_cast<int32_t>(sizeof(tag)));
    loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(self->miscTexts.get()), tag, text, kOrTextChars, 0);
    uiXuiClassListItemSetText(item, 1, text);
  }
  unit->markerShown = static_cast<uint32_t>(entry->notFirst);
  if (entry->notFirst != 0) {
    ++self->alternativeCount;
    const uiXuiReqsListUnit_s* previous = UnitAt(units, row - 1);
    if (previous->met != 0) {
      return 1;
    }
  }
  if (entry->met != 0) {
    ++self->metCount;
  }
  return 1;
}
DETIP_NATIVE(sub_825BF398, XuiClassPinataReqsList_c___MeInitHyperListUnit);

// XuiClassPinataReqsList_c::_MeParseAnimalReqs(this, reqs, mode, set, tag, query, flags, textAid): the list cleared,
// then each requirement of the run `reqs` (ending at id 0) handed to its handler, unless a skipped block or another
// animal's requirements hold it back; an alternative after a met requirement is marked. The hidden requirements'
// counter starts at -2 with flags, else at 1 when the animal's level knows its requirements. The units added are
// inserted. Stage 1 returns what the last handler or the insert left in r3; natively nothing.
void XuiClassPinataReqsList_c___MeParseAnimalReqs(uiXuiReqsList_s* self, const reqAnimal_Structure_s* reqs, uint32_t mode, uint32_t set, int32_t tag, avatar::avatarInst_s* query, uint32_t flags, const uint8_t* textAid) {
  XuiClassPinataReqsList_c___MeClearReqs(self);
  if (reqs != nullptr) {
    int32_t counter = 0;
    uint8_t idCounts[kReqIds] = {};
    self->mode = mode;
    if (textAid != nullptr) {
      std::memcpy(self->textAid, textAid, kAidSize);
    } else {
      std::memset(self->textAid, 0, kAidSize);
    }
    garden::gardenMain_s* garden = garden::gardenMainGetGarden();
    if (flags != 0) {
      counter = kCounterShowAll;
    } else {
      uint32_t level = 0;
      if (tag != kReqsListNoTag) {
        stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
        if (unit != nullptr) {
          const stats::statsCommon_s* stats = unit->common;
          if (stats != nullptr) {
            level = stats::statsCommonGetStatValue(stats) & 0xFFFF;
          }
          DropStats(unit);
        }
      }
      const uint32_t index = self->mode * kKnownLevels + level;
      const uint8_t known = index < sizeof(kKnownRequirements) ? kKnownRequirements[index] : 1;
      counter = known == 0 ? 1 : kCounterShowAll;
    }
    bool onceSeen = false;
    bool otherAnimal = false;
    bool skipping = false;
    bool alternative = false;
    const uiXuiReqsListUnit_s* lastAnswer = nullptr;
    uint32_t handled = 0;
    for (const reqAnimal_Structure_s* req = reqs;; ++req) {
      uint32_t id = req->type;
      if (id == kReqEnd) {
        break;
      }
      bool handle = false;
      switch (id) {
        case kReqEndBlock:
          skipping = false;
          otherAnimal = false;
          break;
        case kReqEndSkip:
          skipping = false;
          break;
        case kReqOr:
          alternative = true;
          break;
        case kReqSkipBlock:
          skipping = true;
          break;
        case kReqForAnimal:
          otherAnimal = req->selfIsOfTag.tag != tag;
          break;
        case kReqOnce:
          if (self->mode == kModeRomance && !onceSeen) {
            onceSeen = true;
            break;
          }
          handle = true;
          break;
        default:
          handle = true;
          break;
      }
      if (handle) {
        const ReqHandlerFunc handler = id < kReqIds ? kReqHandlers[id] : nullptr;
        if (!skipping && !otherAnimal && handler != nullptr) {
          const uint32_t orWithMet = alternative && lastAnswer != nullptr ? 1u : 0u;
          ds::dsList2_s* list = &self->units;
          lastAnswer = handler(garden, req, list, tag, query, mode, set, &counter, handled, idCounts[id], orWithMet, self->textAid);
          if (lastAnswer != nullptr) {
            ++self->unitCount;
            if (alternative && self->unitCount > 1) {
              UnitAt(list, static_cast<uint32_t>(self->unitCount - 1))->notFirst = 1;
            }
          }
          id = req->type;
          ++handled;
          idCounts[id] = static_cast<uint8_t>(idCounts[id] + 1);
        }
        alternative = false;
      }
    }
  }
  if (self->unitCount > 0) {
    InsertItems(self, 0, self->unitCount);
  }
}
DETIP_NATIVE(sub_825BF758, XuiClassPinataReqsList_c___MeParseAnimalReqs);

// XuiClassPinataReqsList_c::_MeParseAnimalMVPList(this, tag): the list of the animal's most valuable players: the
// entry visual set to the MVP one, then a unit per entry of the animal's leaderboard (of the garden's player): the
// player's name, score and label, linked to the animal by game id when the id finds a pinata whose global id is the
// entry's. The units are inserted. Stage 1 reads the entries at guest address 0 without a leaderboard; natively there
// are none.
void XuiClassPinataReqsList_c___MeParseAnimalMVPList(uiXuiReqsList_s* self, int32_t tag) {
  libcmt::wcsncpy_s(self->hyper.entryName, kHyperListEntryNameChars, u"NEW_journal_reqs_entry_mvp", kHyperListEntryNameChars - 1);
  XuiClassPinataReqsList_c___MeClearReqs(self);
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const uint32_t board = support::supportPinataLeaderboardsGetLeaderboardFromAnimal(tag);
  const ds::dsList2_s* records = nullptr;
  if (static_cast<int32_t>(board) != kLeaderboardNone && player != nullptr) {
    const player::profileInst_s* profile = player::playerInstGetProfile(player);
    if (profile != nullptr && profile->mvp != nullptr) {
      records = &profile->mvp->lists[board].entries;
    }
  }
  if (records != nullptr) {
    ds::dsList2_s* units = &self->units;
    for (uint8_t* at = records->base; at < records->top; at += sizeof(player::playerMVPEntry_s)) {
      const player::playerMVPEntry_s* record = reinterpret_cast<const player::playerMVPEntry_s*>(at);
      // Stage 1 inlines dsList2Insert.
      uiXuiReqsListUnit_s* entry = static_cast<uiXuiReqsListUnit_s*>(ds::dsList2Insert(units));
      std::memset(entry, 0, sizeof(uiXuiReqsListUnit_s));
      ClearGameId(&entry->gameId);
      entry->kind = kKindMvp;
      entry->met = 1;
      entry->link = tag;
      if (record->gameId.id != 0) {
        avatar::avatarInst_s* owner = game::gameIdFindOwner(&record->gameId, 1, 1);
        if (owner != nullptr && owner->objectInstance.tag == kObjTagPinata) {
          const pinatajuice::pinatajuiceInst_s* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(owner->_teamData.get());
          if (game::gameGlobalIdAreEqual(juice->globalId, record->globalId) != 0) {
            std::memcpy(&entry->gameId, &record->gameId, sizeof(obj::gameIdComplete_s));
            entry->kind = kKindPlayerAnimal;
          }
        }
      }
      std::memcpy(&entry->label, &record->label, sizeof(support::supportPinataLabelRawData_s));
      libcmt::wcsncpy_s(entry->text, kReqsListTextChars, record->name, kReqsListTextChars - 1);
      entry->progress = static_cast<uint32_t>(record->data.intValue);
      ++self->unitCount;
    }
  }
  if (self->unitCount > 0) {
    InsertItems(self, 0, self->unitCount);
  }
}
DETIP_NATIVE(sub_825BFEC8, XuiClassPinataReqsList_c___MeParseAnimalMVPList);

namespace {

// The units the list was told of (the guest shares FrontendSearchListItems::GetItemCount, which reads the same word).
int32_t GetItemCount(void* self) {
  return Reqs(self)->unitCount;
}

}  // namespace

// vtbl_XuiClassPinataReqsList_c (0x8214B670): the hyper list's with the shared journal list message map
// (sub_825BF250), the requirements list's init, destroy and deleting destructor, its unit count and unit fill.
const uiXuiHyperListFuncs_s* XuiClassPinataReqsList_cGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
    *funcs = *XuiClassPinataHyperList_cGetFuncs();
    funcs->list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->list.onInit = XuiClassPinataReqsList_c__OnInit;
    funcs->list.onDestroy = XuiClassPinataReqsList_c__OnDestroy;
    funcs->list.deletingDestructor = XuiClassPinataReqsList_c__scalar_deleting_dtor;
    funcs->list.getItemCount = GetItemCount;
    funcs->initHyperListUnit = XuiClassPinataReqsList_c___MeInitHyperListUnit;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
