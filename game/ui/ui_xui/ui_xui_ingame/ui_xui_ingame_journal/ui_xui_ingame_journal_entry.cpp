// ui_xui_ingame_journal_entry, native: the journal's entry page (its options list, requirements list, avatar viewers and
// html text) and the JournalCursor every journal page and the alerts bar move over their controls.

#include <algorithm>
#include <cstring>
#include <string>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/app/app_access.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/modding/variants/variant_journal.h"
#include "game/modding/variants/variant_meals.h"
#include "game/modding/variants/variant_standins.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_screen.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_pages_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

using ml::fpu::NegMulSub;
using ml::fpu::Select;

constexpr int32_t kSceneEntry = 49;

// An animal's colour displacement of evolved variant i (0 to 2) from its evolve stats.
uint32_t VariantColourDisplacement(const stats::statsActorAnimal_Evolve_s& evolve, uint32_t i) {
  const uint32_t displacements[] = {evolve.variant1ColourDisplacement, evolve.variant2ColourDisplacement, evolve.variant3ColourDisplacement};
  return displacements[i];
}
constexpr float kEase = 8.0f;              // 0x82152408, the weight of the time left in a move
constexpr float kMoveTime = 0.125f;        // 0x821611F4
constexpr float kOneDegree = 0.0174532924f;  // 0x821611E0
constexpr float kAwayOffset = 75.0f;       // 0x82BF8010, how far an entry viewer without an egg moves right
constexpr float kHtmlDelay = 30.0f;        // 0x820E74F4, the html control's wait before it scrolls

constexpr int32_t kNoSelection = -1;
constexpr uint32_t kOptionCount = 22;      // the animal options; a plant has 4
constexpr uint32_t kHtmlTimerMessage = kXuiGameTick;
constexpr uint32_t kXmSetSourceText = 2016;

// The objMsg ids the entry page takes and sends.
constexpr uint32_t kMsgOptionQuery = 337;
constexpr uint32_t kMsgPlayerQuery = 653;
constexpr uint32_t kMsgOpenPage = 686;
constexpr uint32_t kMsgOpenVideo = 693;
constexpr uint32_t kMsgOpenMateVideo = 694;
constexpr uint32_t kMsgSelectAvatar = 695;

// The actions of the entry page.
constexpr uint32_t kActionOpen = 80;
constexpr uint32_t kActionBack = 81;
constexpr uint32_t kActionClose = 82;
constexpr uint32_t kActionViewVideo = 89;
constexpr uint32_t kActionViewMateVideo = 90;
constexpr uint32_t kActionForward = 117;

// The kinds of link a unit's link opens.
constexpr int32_t kLinkTag = 1;
constexpr int32_t kLinkMateVideo = 8;
constexpr int32_t kLinkMateHybridVideo = 9;
constexpr int32_t kLinkAppearVideo = 10;

// The tags the entry treats apart.
constexpr int32_t kTagDinosaur = 29;
constexpr int32_t kTagDragon = 32;
constexpr int32_t kTagHybridMate = 90;
constexpr int32_t kTagGardenAnimals = 131;
constexpr int32_t kNoLeaderboard = 197;

// The loc keys of the options: the plant's four, then the animal's 22 (0x820D3140).
constexpr const char* kPlantOptionKeys[] = {"plant_Info", "plant_Surface", "plant_Catalyst1", "plant_Produce"};
constexpr const char* kAnimalOptionKeys[kOptionCount] = {"animal_Info", "animal_MVP", "animal_Appear", "animal_Unblock", "animal_Enter", "animal_Bait", "animal_Resident", "animal_Mate", "animal_MateHybrid", "animal_Variant1", "animal_Variant2", "animal_Variant3", "animal_Evolve", "animal_EvolveButterfly0", "animal_EvolveButterfly1", "animal_EvolveButterfly2", "animal_EvolveButterfly3", "animal_EvolveButterfly4", "animal_EvolveButterfly5", "animal_EvolveButterfly6", "animal_EvolveButterfly7", "animal_EvolveButterfly8"};
// Native only: the options from kOptionCount on are the pages of the mods' variants (game/modding/variants/variant_journal.h),
// numbered on from the game's three in the words of the third's title.
constexpr uint32_t kLastVariantOption = 11;
constexpr uint32_t kGameVariants = 3;
// The requirement set of each animal option (0x820D31A8).
constexpr uint32_t kOptionReqSets[kOptionCount] = {26, 26, 0, 25, 1, 24, 5, 3, 16, 13, 14, 15, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10};
// 337: the entry page answers with its selected option.
struct JournalOptionQueryMsg_s {
  obj::objMsg_s head;
  uint32_t answered;   // +0x04
  uint32_t option;     // +0x08
};

// 653 sent to the player: whether a plant's option shows (the answer at +12).
struct JournalPlayerQueryMsg_s {
  obj::objMsg_s head;
  uint32_t kind;       // +0x04 18 for a class 6 plant, else 14
  int32_t tag;         // +0x08
  uint32_t answer;     // +0x0C
};

// 693 and 694: a video of a tag opened (694 a mate video, the hybrid one when `hybrid` is set).
struct JournalOpenVideoMsg_s {
  obj::objMsg_s head;
  int32_t tag;         // +0x04
  uint32_t hybrid;     // +0x08
};

// 695: an avatar opened in the journal.
struct JournalSelectAvatarMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
};

// Whether a handle is an element of the UI tree (the cursor code's inlined cast and object lookup).
bool IsElement(uiXuiHandle handle) {
  return handle != 0 && uiXuiDynamicCast(handle, uiXuiElementClass()) != 0;
}

// The current full transform's position of a control, zero when the control is no element (the original leaves its
// frame as it was then).
ml::mlVec2 ControlPosition(uiXuiHandle control) {
  ml::mlMtx44 xform = {};
  if (IsElement(control)) {
    uiXuiElementGetFullXForm(control, &xform);
  }
  return {xform.m[3][0], xform.m[3][1]};
}

// The player the journal is about: the tutorial player while the tutorial or the just for fun game runs and there is
// one, else the local player.
player::playerInst_s* JournalPlayer() {
  return player::playerInstGetCurrentPlayer();
}

// An auto player stat of the journal's player for a tag.
uint32_t AutoStat(uint32_t stat, int32_t tag) {
  return support::supportPinataMsg_Send_QueryAutoPlayerStat(stat, tag, JournalPlayer());
}

// The garden's animal of an option, 1 without a garden.
int32_t GardenOptionAnimal(uint32_t option) {
  const garden::gardenMain_s* main = garden::gardenMainGetGarden();
  return main != nullptr ? garden::gardenMainGetOptionAnimal(main, option) : 1;
}

// The pinata scene a sub garden is shown from, as the entry tests it.
bool InSubGarden() {
  return support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) != 0;
}

// An avatar's model shaded: 0 for a known one, 1 for one shown as a silhouette.
void ShadeViewer(const uiXuiAvatarViewer_s* viewer, bool known) {
  const float shade = known ? 0.0f : 1.0f;
  avatar::avatarInst_s* avatar = viewer->avatar;
  if (avatar == nullptr) {
    return;
  }
  model::modelInst_s* model = avatar->_model.draw;
  if (model != nullptr) {
    avatar::glModelSetShade(model, shade);
  }
}

// The option list or requirements list object that has the focus, null when neither has.
uiXuiList_s* FocusedList(JournalEntry_s* self) {
  if (uiXuiElementTreeHasFocus(self->optionList) != 0) {
    return &JournalEntryOptionList__GetObjectFromHandle(self->optionList)->hyper.list;
  }
  if (uiXuiElementTreeHasFocus(self->reqsList) != 0) {
    return &XuiClassPinataReqsList_c__GetObjectFromHandle(self->reqsList)->hyper.list;
  }
  return nullptr;
}

// The unit of a list's selected item, null for none.
uiXuiHyperListUnit_s* SelectedUnit(uiXuiList_s* list) {
  const uiXuiListItem_s* item = XuiClassList_c__GetSelectedItem(list);
  return item != nullptr ? uiXuiListItemGetHyperUnit(item) : nullptr;
}

// The open (80) and two view (89, 90) abilities of the page.
void SetAbilities(JournalEntry_s* self, uint32_t open, uint32_t view) {
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionOpen, open);
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionViewVideo, view);
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionViewMateVideo, view);
}

// A journal page of a kind opened through a 686 message: no section (63), the usual layouts (39 and 4), no avatar, its
// index and top item.
void SendOpenPage(uint32_t kind, uint32_t index, uint32_t topItem) {
  support::supportPinataMsgJournalOpen_s msg{};
  obj::objMsgInit(&msg.head, kMsgOpenPage);
  msg.kind = kind;
  msg.item = 63;
  msg.layout12 = 39;
  msg.layout16 = 4;
  msg.avatar = nullptr;
  msg.index = index;
  msg.topItem = topItem;
  msg.scroll = 0;
  support::_meSendMessageToJournal(&msg.head);
}

// A video of a tag opened: 693, or 694 with the hybrid flag.
void SendOpenVideo(uint32_t id, int32_t tag, uint32_t hybrid) {
  JournalOpenVideoMsg_s msg;
  obj::objMsgInit(&msg.head, id);
  msg.hybrid = hybrid;
  msg.tag = tag;
  support::_meSendMessageToJournal(&msg.head);
}

// The requirements list shown and the info text and its background hidden, or the other way round.
void ShowRequirements(JournalEntry_s* self, uiXuiReqsList_s* reqs, bool show) {
  const uiXuiHandle handle = reqs->hyper.list.handle;
  if (show) {
    if (uiXuiElementIsShown(handle) == 0) {
      uiXuiElementSetShow(handle, 1);
    }
  } else {
    XuiClassPinataReqsList_c___MeClearReqs(reqs);
    if (uiXuiElementIsShown(handle) != 0) {
      uiXuiElementSetShow(handle, 0);
    }
  }
  uiXuiElementSetShow(self->infoText, show ? 0 : 1);
  uiXuiElementSetShow(self->infoBackground, show ? 0 : 1);
}

// The viewer's avatar animated anew in a mode (3 with its catalyst, 2 without): its streams killed and its default and
// catalyst animations started paused.
void AnimateViewer(uiXuiAvatarViewer_s* viewer, avatar::avatarInst_s* avatar, int32_t mode, uint32_t catalyst) {
  viewer->journal.state = mode;
  viewer->journal.timer = 0.0f;
  support::meKillStreams(avatar);
  viewer->journal.stage = 0;
  viewer->journal.catalyst = mode == 3 ? catalyst : 0;
  support::meStartAndPauseDefaultAnimations(avatar, &viewer->journal);
  support::meStartAndPauseCatalystAnimations(avatar, &viewer->journal);
}

// The first word of a plant's catalyst items (the catalyst), 0 for none.
uint32_t CatalystOf(const void* catalystInfo) {
  return catalystInfo != nullptr ? *static_cast<const uint32_t*>(catalystInfo) : 0;
}

// The viewer's catalyst, 0 for none.
uint32_t ViewerCatalyst(const uiXuiAvatarViewer_s* viewer) {
  return CatalystOf(viewer->catalystInfo);
}

// The scene's static text asset.
const loc::locText_s* SceneText(JournalEntry_s* self) {
  char aid[128];
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(&self->base, aid);
  return static_cast<const loc::locText_s*>(XuiClass_Scene_Pinata__GetStaticTextLoctext(self->base.scene.desc.package, reinterpret_cast<const uint8_t*>(aid)));
}

// The option's title: its loc key ("option" mangled with the key) of the scene's static text asset, into the info
// title.
void SetOptionTitle(JournalEntry_s* self, const char* key) {
  char tag[256];
  loc::meMangleTagName("option", key, tag, sizeof(tag));
  loc::meGetStringFromTagInOpenAsset(SceneText(self), tag, uiTextBuffer(), kUiTextBufferSize, 0);
  uiXuiTextElementSetText(self->infoTitleText, uiTextBuffer());
}

// A plant's option shown: 0 the info, 1 the catalyst's preferred surfaces (of the player's own pinata, else the tag's),
// 2 the viewer's catalyst's mask (and the viewer animated with it), 3 the produce of the own pinata or the tag; then
// the viewer animated by whether the player has seen the plant's three stages (auto stats 14 to 16, 18 to 20 for a
// class 6 plant).
void UpdatePlantOption(JournalEntry_s* self, uint32_t option) {
  uiXuiReqsList_s* reqs = XuiClassPinataReqsList_c__GetObjectFromHandle(self->reqsList);
  JournalAvatarViewer_s* viewerObject = JournalAvatarViewer__GetObjectFromHandle(self->entryViewer);
  uiXuiAvatarViewer_s* viewer = &viewerObject->viewer;
  JournalPage_s* page = self->page;
  const int32_t tag = page->tag;
  const bool classSix = support::supportPinataTagClassify(tag) == 6;
  bool animated = false;
  switch (option) {
    case 0:
      ShowRequirements(self, reqs, false);
      break;
    case 1: {
      avatar::avatarInst_s* own = page->ownPinata;
      stats::statsManagerUnit_s* catalystUnit = nullptr;
      int32_t classTag = 0;
      if (own != nullptr) {
        // The own pinata's stats; the original lowers their word +8 below as if they were a unit (a retail quirk).
        stats::statsCommon_s* holder = JournalStatsOf(avatar::pinataActorGetStatsUnit(own));
        catalystUnit = stats::meLoadStats(stats::StatsRead<stats::statsAvatarBifCommon_s>(holder, [](const stats::statsAvatarBifCommon_s& s) { return s.seedTag; }));
        classTag = avatar::pinataActorGetClassTag(own);
        const stats::statsCommon_s* catalystStats = JournalStatsOf(catalystUnit);
        XuiClassPinataReqsList_c___MeParseBifThingPreferredSurfaces(reqs, stats::StatsRead<stats::statsAvatarSeed_s>(catalystStats, [](const stats::statsAvatarSeed_s& s) { return s.preferredSurfaces; }), support::supportPinataTagClassify(classTag) == 6 ? 1 : 0);
        JournalReleaseStats(catalystUnit);
        stats::statsCommonLowerWord8(holder);
      } else {
        stats::statsManagerUnit_s* holder = stats::meLoadStats(tag);
        catalystUnit = stats::meLoadStats(stats::StatsRead<stats::statsAvatarBifCommon_s>(JournalStatsOf(holder), [](const stats::statsAvatarBifCommon_s& s) { return s.seedTag; }));
        classTag = tag;
        const stats::statsCommon_s* catalystStats = JournalStatsOf(catalystUnit);
        XuiClassPinataReqsList_c___MeParseBifThingPreferredSurfaces(reqs, stats::StatsRead<stats::statsAvatarSeed_s>(catalystStats, [](const stats::statsAvatarSeed_s& s) { return s.preferredSurfaces; }), support::supportPinataTagClassify(classTag) == 6 ? 1 : 0);
        JournalReleaseStats(catalystUnit);
        JournalReleaseStats(holder);
      }
      ShowRequirements(self, reqs, true);
      break;
    }
    case 2: {
      const void* catalyst = nullptr;
      if (viewer->avatar != nullptr) {
        catalyst = viewer->catalystInfo;
      } else {
        stats::statsManagerUnit_s* unit = stats::meLoadStats(viewer->tag);
        catalyst = support::supportPinataBifGetCatalystItemsInfo(JournalStatsOf(unit));
        JournalReleaseStats(unit);
      }
      if (catalyst == nullptr) {
        break;
      }
      avatar::avatarInst_s* own = self->page->ownPinata;
      const bool six = support::supportPinataTagClassify(own != nullptr ? avatar::pinataActorGetClassTag(own) : self->page->tag) == 6;
      XuiClassPinataReqsList_c___MeParseBifThingCatalystMask(reqs, CatalystOf(catalyst), six ? 1 : 0);
      ShowRequirements(self, reqs, true);
      avatar::avatarInst_s* avatar = viewer->avatar;
      if (avatar == nullptr) {
        break;
      }
      AnimateViewer(viewer, avatar, 3, ViewerCatalyst(viewer));
      animated = true;
      break;
    }
    case 3: {
      avatar::avatarInst_s* own = page->ownPinata;
      if (own != nullptr) {
        XuiClassPinataReqsList_c__ParseProduceFromBifTreeInst(reqs, own);
      } else {
        XuiClassPinataReqsList_c__ParseProduceFromBifTreeTag(reqs, tag);
      }
      ShowRequirements(self, reqs, true);
      break;
    }
    default:
      break;
  }
  if (!animated) {
    bool grown = true;
    const uint32_t first = classSix ? 18 : 14;
    for (uint32_t stat = first; stat <= first + 2 && grown; ++stat) {
      grown = AutoStat(stat, self->page->tag) != 0;
    }
    avatar::avatarInst_s* avatar = viewer->avatar;
    if (avatar != nullptr) {
      if (grown) {
        AnimateViewer(viewer, avatar, 3, ViewerCatalyst(viewer));
      } else {
        AnimateViewer(viewer, avatar, 2, 0);
      }
    }
  }
  SetOptionTitle(self, kPlantOptionKeys[option]);
}

// The title of an animal's option in the scene's open text.
void ReadAnimalOptionTitle(const loc::locText_s* text, uint32_t option) {
  char tag[256];
  loc::meMangleTagName("option", kAnimalOptionKeys[option < kOptionCount ? option : kLastVariantOption], tag, sizeof(tag));  // 0x82154154
  loc::meGetStringFromTagInOpenAsset(text, tag, uiTextBuffer(), kUiTextBufferSize, 0);
  if (option < kOptionCount) {
    return;
  }
  std::u16string title(uiTextBuffer());
  if (const size_t digit = title.find(u'0' + kGameVariants); digit != std::u16string::npos) {
    const std::string number = std::to_string(option - kOptionCount + kGameVariants + 1);
    title.replace(digit, 1, std::u16string(number.begin(), number.end()));
  }
  libcmt::wcsncpy_s(uiTextBuffer(), kUiTextBufferSize, title.c_str(), kUiTextBufferSize - 1);
}

// Whether the player knows an animal: on a client one of the kind in the top garden scene that is not hidden, else the
// auto stat 4 or 3 of the tag.
bool AnimalIsKnown(int32_t tag) {
  if (live::liveSessionInstIsClient(0) == 0 || garden::gardenMainGetTopMostGardenScene() == nullptr || InSubGarden()) {
    return AutoStat(4, tag) != 0 || AutoStat(3, tag) != 0;
  }
  for (ds::dsLinkedListNode_s* node = app::appSceneGetFirstAvatarNode(garden::gardenMainGetTopMostGardenScene()); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const animal = avatar::avatarInstFromListNode(node);
    if (animal->_pinata.tagClass != 0 || animal->_pinata.tag != tag) {
      continue;
    }
    const auto* const body = reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(animal)->body.get());
    if (body == nullptr || body->flags[pinataactor::kFlagWantResident] != 0) {
      return true;
    }
  }
  return false;
}

// Native only: the mod's variant whose page an option is, null for the game's options.
const modding::variants::Requirement* ModVariantOf(int32_t tag, uint32_t option) {
  return option >= kOptionCount ? modding::variants::JournalPageVariant(tag, option - kOptionCount) : nullptr;
}

// Native only: what a pinata eats to become a mod's variant, in the words of the game's own variants.
void ShowModRequirements(uiXuiReqsList_s* reqs, const modding::variants::Requirement& variant, int32_t tag, avatar::avatarInst_s* own) {
  const modding::variants::VariantPage* const page = modding::variants::VariantPageOf(variant);
  void* const asset = page != nullptr ? asset::assetManOpen(page->program.c_str()) : nullptr;
  if (asset == nullptr) {
    XuiClassPinataReqsList_c___MeClearReqs(reqs);
    return;
  }
  libcmt::wcsncpy_s(reqs->hyper.entryName, kHyperListEntryNameChars, own != nullptr ? u"NEW_journal_reqs_own_entry" : u"NEW_journal_reqs_entry", 31);
  uint8_t texts[sizeof(reqs->textAid)] = {};
  if (!page->texts.empty()) {
    asset::statsCommonGetStatsAidFromTag(page->texts.c_str(), texts);
  }
  XuiClassPinataReqsList_c___MeParseAnimalReqs(reqs, static_cast<const requirements::reqAnimal_Structure_s*>(asset), kOptionReqSets[9], 0, tag, own, 1, texts);
  asset::assetManCloseData(asset);
}

// Native only: the viewer's pinata in what the mods make of the option's look, and on the page of a mod's variant in greys
// until the player has made it, as an unseen species is.
void ShowModLook(const JournalEntry_s* self, const uiXuiAvatarViewer_s* viewer, uint32_t option) {
  if (viewer->avatar == nullptr || modding::variants::JournalPagesOf(self->page->tag) == 0) {
    return;
  }
  const modding::variants::Requirement* const variant = ModVariantOf(self->page->tag, option);
  if (variant != nullptr) {
    modding::variants::StandInForLook(viewer->avatar, *variant);
  }
  ShadeViewer(viewer, AnimalIsKnown(self->page->tag) && (variant == nullptr || modding::variants::JournalPageKnown(*variant)));
}

// An animal's option shown: 0 the info, 1 the MVP list of the own pinata's or the tag's, 2 to 21 a requirement set
// (13 to 21 the garden's, by the option less 8; 9 and on marked); a variant option (9 to 11) also colours the viewer
// by its variant, the others put its colour back.
void UpdateAnimalOption(JournalEntry_s* self, uint32_t option) {
  uiXuiReqsList_s* reqs = XuiClassPinataReqsList_c__GetObjectFromHandle(self->reqsList);
  JournalAvatarViewer_s* viewerObject = JournalAvatarViewer__GetObjectFromHandle(self->entryViewer);
  uiXuiAvatarViewer_s* viewer = &viewerObject->viewer;
  bool listed = false;
  if (option == 0) {
    ShowRequirements(self, reqs, false);
  } else if (option == 1) {
    const JournalPage_s* page = self->page;
    avatar::avatarInst_s* own = page->ownPinata;
    XuiClassPinataReqsList_c___MeParseAnimalMVPList(reqs, own != nullptr ? own->_pinata.tag : page->tag);
    ShowRequirements(self, reqs, true);
  } else if (option < kOptionCount) {
    const JournalPage_s* page = self->page;
    avatar::avatarInst_s* own = page->ownPinata;
    const uint32_t set = kOptionReqSets[option];
    const bool garden = option >= 13;
    const uint32_t marked = option >= 9 ? 1 : 0;
    const uint32_t index = garden ? option - 8 : 0;
    if (own != nullptr) {
      reqs->competition = 0;
      libcmt::wcsncpy_s(reqs->hyper.entryName, kHyperListEntryNameChars, u"NEW_journal_reqs_own_entry", 31);  // 0x8214B484
      XuiClassPinataReqsList_c__ParseAnimalReqs(reqs, own, own->_pinata.tag, set, index, marked);
    } else if (garden) {
      XuiClassPinataReqsList_c__ParseAnimalReqs(reqs, nullptr, page->tag, set, index, marked);
    } else {
      const int32_t tag = page->tag;
      libcmt::wcsncpy_s(reqs->hyper.entryName, kHyperListEntryNameChars, reqs->competition != 0 ? u"NEW_journal_reqs_known_entry" : u"NEW_journal_reqs_entry", 31);  // 0x8214A67C, 0x8214B564
      requirements::requirementsManagerUnit_s* unit = requirements::requirementsManagerOpen(tag);
      if (unit == nullptr) {
        XuiClassPinataReqsList_c___MeClearReqs(reqs);
      } else {
        // requirementsManagerLookUp takes the unit and the set; the original passes its registers on as they were.
        const requirements::reqAnimal_Structure_s* requirements = requirements::requirementsManagerLookUp(unit, set);
        XuiClassPinataReqsList_c___MeParseAnimalReqs(reqs, requirements, set, 0, tag, nullptr, marked, nullptr);
        --unit->refCount;
      }
    }
    listed = true;
  } else if (const modding::variants::Requirement* const variant = ModVariantOf(self->page->tag, option); variant != nullptr) {
    ShowModRequirements(reqs, *variant, self->page->tag, self->page->ownPinata);
    listed = true;
  }
  if (listed) {
    ShowRequirements(self, reqs, true);
  }
  const bool variant_option = option >= 9 && option <= 11;
  if (viewer->avatar != nullptr) {
    modding::variants::StandInForColour(viewer->avatar, viewer->tag, variant_option ? static_cast<int32_t>(self->variants[option - 9]) : -1);  // native only: a mod's look of it
  }
  if (variant_option) {
    XuiClassPinataAvatarViewer_c__SetColourDisplacement(viewer, self->variants[option - 9]);
  } else {
    avatar::avatarInst_s* avatar = viewer->avatar;
    if (avatar != nullptr) {
      model::modelInst_s* model = avatar->_model.draw;
      if (model != nullptr) {
        gl::glModelSetColourDisplacementBlendByName(model, "default", 1.0f);  // 0x82115BCC
      }
      const int32_t variant = viewer->colourDisplacement;
      if (variant != -1) {
        avatar::avatarModelSetColourDisplacementByIndex(viewer->avatar, static_cast<uint32_t>(variant) & 0xFF, 0.0f);
        viewer->colourDisplacement = -1;
      }
    }
  }
  ShowModLook(self, viewer, option);
  ReadAnimalOptionTitle(SceneText(self), option);
  uiXuiTextElementSetText(self->infoTitleText, uiTextBuffer());
}

// Native only: the egg viewer's egg with the pattern a mod's species has for it.
void ShowEggPattern(const JournalEntry_s* self, avatar::avatarInst_s* egg) {
  if (self->kind == 0 && egg != nullptr) {
    entity::entityAvatarPinataEggShowPatternOf(egg, self->page->tag);
  }
}

// The entry viewer moved out of sight (75 to the right) and the egg viewer hidden: an entry with no egg to show.
void HideEgg(JournalEntry_s* self, const uiXuiAvatarViewer_s* egg) {
  ml::mlVec position = {};
  uiXuiElementGetPosition(self->entryViewer, &position);
  position.x += kAwayOffset;
  uiXuiElementSetPosition(self->entryViewer, &position);
  uiXuiElementSetShow(egg->handle, 0);
}

// The egg viewer showing a tag, turning one degree a frame about the upright.
void ViewEgg(JournalEntry_s* self, uiXuiAvatarViewer_s* egg, int32_t tag) {
  XuiClassPinataAvatarViewer_c__ViewPinataObject(egg, tag, 0, JournalEntry_meAvatarViewerCreatedAvatarCallback, self);
  egg->autoRotation.x = 0.0f;
  egg->autoRotation.z = 0.0f;
  egg->autoRotate = 1;
  egg->autoRotation.y = kOneDegree;
}

// A list's top item and selection put back from the page, its selection callback set and the list locked while the
// page's lists are not ready.
void RestoreList(JournalEntry_s* self, uiXuiHyperList_s* list, int32_t top, int32_t selection) {
  const uiXuiHandle handle = list->list.handle;
  list->selectionChanged = JournalEntry_meSelectionChangeCallback;
  XuiContainerSetTopItem(handle, top);
  XuiContainerSetCurSel(list->list.handle, selection);
  list->list.locked = self->listsReady == 0 ? 1 : 0;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The XDK helpers the file holds.

// XuiElementGetBounds(element, width, height): the element's size (the folded copy of the sized bounds message).
// S_OK.
int32_t XuiElementGetBoundsSized(uiXuiHandle element, float* width, float* height) {
  uiXuiElementGetBounds(element, width, height);
  return kXuiOk;
}
DETIP_NATIVE(sub_822943C0, XuiElementGetBoundsSized);

// XuiElementGetBounds(element, width, height): the element's size. S_OK.
int32_t XuiElementGetBounds(uiXuiHandle element, float* width, float* height) {
  uiXuiElementGetBounds(element, width, height);
  return kXuiOk;
}
DETIP_NATIVE(sub_823F1958, XuiElementGetBounds);

// XuiContainerGetTopItem(container): the container's top item through a get top item message, -1 when it fails.
int32_t XuiContainerGetTopItem(uiXuiHandle container) {
  uiXuiMessage_s msg = {};
  int32_t top = 0;
  XuiMessageGetTopItem(&msg, &top);
  if (uiXuiSendMessage(container, &msg) < 0) {
    return -1;
  }
  return top;
}
DETIP_NATIVE(sub_8260CB58, XuiContainerGetTopItem);

// The mate mini game's state 8 with its character line forgotten (-1), a helper the linker folded here.
void Folded_ChangeToState8(entity::scenecontrol::mateminigame::Inst* inst) {
  inst->gameEvent = 0xFFFFFFFFu;
  entity::scenecontrol::mateminigame::meChangeState(inst, 8);
}
DETIP_NATIVE(sub_823F1948, Folded_ChangeToState8);

// XuiClassPinataAvatarViewer_c::CreateInstance(handle, out): a new avatar viewer. S_OK, or E_OUTOFMEMORY when there is
// no memory or its constructor gives none back.
int32_t XuiClassPinataAvatarViewer_c__CreateInstance(uiXuiHandle object, void** out) {
  uiXuiAvatarViewer_s* block = NewSceneInstance<uiXuiAvatarViewer_s>(out);
  if (block == nullptr) {
    return kXuiOutOfMemory;
  }
  uiXuiAvatarViewer_s* viewer = XuiClassPinataAvatarViewer_c__XuiClassPinataAvatarViewer_c(block);
  if (viewer == nullptr) {
    return kXuiOutOfMemory;
  }
  return BindJournalInstance(&viewer->handle, viewer, object, out);
}
DETIP_NATIVE(sub_825C4228, XuiClassPinataAvatarViewer_c__CreateInstance);

// XuiClassPinataAvatarViewer_c::DestroyInstance(object): the viewer's deleting destructor (its vtable's +24, freeing).
// S_OK.
int32_t XuiClassPinataAvatarViewer_c__DestroyInstance(void* object) {
  if (object != nullptr) {
    uiXuiAvatarViewer_s* viewer = static_cast<uiXuiAvatarViewer_s*>(object);
    viewer->vtable->deletingDestructor(viewer, 1);
  }
  return kXuiOk;
}
DETIP_NATIVE(sub_825C4298, XuiClassPinataAvatarViewer_c__DestroyInstance);

// ---------------------------------------------------------------------------------------------------------------------
// JournalCursor.

// JournalCursor::JournalCursor(this, control, data): a still, unlit cursor at its control's place, the control shown.
// Returns the cursor.
JournalCursor_s* JournalCursor__JournalCursor(JournalCursor_s* self, uiXuiHandle control, void* data) {
  self->timeLeft = 0.0f;
  self->control = control;
  self->wantedOpacity = 0.0f;
  self->data = data;
  self->target = 0;
  self->shown = 1;
  self->lit = 0;
  JournalCursor__Reset(self);
  self->wantedX = self->x;
  self->wantedY = self->y;
  self->wantedWidth = self->width;
  self->wantedRotation = self->rotation;
  self->wantedHeight = self->height;
  uiXuiElementSetShow(self->control, 1);
  return self;
}
DETIP_NATIVE(sub_8260B998, JournalCursor__JournalCursor);

// The cursor's size (72 bytes on the guest), for the scenes that make one with operator new, and the fields the
// party map and the competition lobby write in place: whether it is lit (+0x10) and its wanted opacity (+0x40).
uint32_t JournalCursorSize() {
  return static_cast<uint32_t>(sizeof(JournalCursor_s));
}

void JournalCursorSetLit(JournalCursor_s* cursor, uint32_t lit) {
  cursor->lit = lit;
}

void JournalCursorSetWantedOpacity(JournalCursor_s* cursor, float opacity) {
  cursor->wantedOpacity = opacity;
}

void JournalCursorSetLitAndOpacity(JournalCursor_s* cursor, uint32_t lit, float opacity) {
  cursor->lit = lit;
  cursor->wantedOpacity = opacity;
}

JournalCursor_s* JournalCursor_New() {
  return static_cast<JournalCursor_s*>(libcmt::operator_new(JournalCursorSize()));
}

JournalCursor_s* JournalCursor_Allocate() {
  return JournalCursor_New();
}

void JournalCursor_Delete(JournalCursor_s* cursor) {
  libcmt::operator_delete(cursor);
}

// JournalCursor::Reset(this): the current position from the control's full transform, the size from its bounds, the
// rotation from its rotation and the opacity from the wanted one (given to the control too).
void JournalCursor__Reset(JournalCursor_s* self) {
  const ml::mlVec2 position = ControlPosition(self->control);
  self->x = position.x;
  self->y = position.y;
  XuiElementGetBoundsSized(self->control, &self->width, &self->height);
  ml::mlQuat rotation = {};
  uiXuiElementGetRotation(self->control, &rotation);
  const uiXuiHandle control = self->control;
  const float opacity = self->wantedOpacity;
  self->opacity = opacity;
  self->rotation = rotation.z;
  if (IsElement(control)) {
    uiXuiElementSetOpacity(control, opacity);
  }
}
DETIP_NATIVE(sub_8260BA28, JournalCursor__Reset);

// JournalCursor::Tick(this, seconds): a move runs its time down (to 0) and eases the current position, size and
// rotation to the wanted ones (8 times the time left weighs the current); the opacity steps to the wanted one by at
// most `seconds`. The control follows whenever something changed.
void JournalCursor__Tick(JournalCursor_s* self, float seconds) {
  bool moved = false;
  float left = self->timeLeft;
  if (left > 0.0f) {
    left -= seconds;
    self->timeLeft = left;
    if (!(left >= 0.0f)) {  // a NaN time is cleared too
      self->timeLeft = 0.0f;
    }
    const float weight = self->timeLeft * kEase;
    const float rest = 1.0f - weight;
    self->x = self->x * weight + rest * self->wantedX;
    self->y = self->wantedY * rest + self->y * weight;
    const float widthPart = self->width * weight;
    const float rotationPart = self->rotation * weight;
    const float heightPart = self->height * weight;
    self->width = widthPart + self->wantedWidth * rest;
    self->rotation = rotationPart + self->wantedRotation * rest;
    self->height = heightPart + self->wantedHeight * rest;
    moved = true;
  }
  const float wanted = self->wantedOpacity;
  const float opacity = self->opacity;
  if (!(opacity == wanted)) {
    const float difference = wanted - opacity;
    const float most = -seconds;
    const float step = std::min(std::max(most, difference), seconds);
    self->opacity = step + opacity;
  } else if (!moved) {
    return;
  }
  JournalCursor__MeApplyCurrentToControl(self);
}
DETIP_NATIVE(sub_8260BB18, JournalCursor__Tick);

// JournalCursor::_MeApplyCurrentToControl(this): the control placed at the current position, scaled to the current
// size over its bounds, rotated and given the current opacity.
void JournalCursor__MeApplyCurrentToControl(JournalCursor_s* self) {
  ml::mlVec vector = {self->x, self->y, 0.0f};
  uiXuiElementSetPosition(self->control, &vector);
  float width = 0.0f;
  float height = 0.0f;
  XuiElementGetBoundsSized(self->control, &width, &height);
  vector = {self->width / width, self->height / height, 1.0f};
  if (IsElement(self->control)) {
    uiXuiElementSetScale(self->control, &vector);
  }
  const ml::mlQuat rotation = {0.0f, 0.0f, self->rotation, 1.0f};
  uiXuiElementSetRotation(self->control, &rotation);
  const uiXuiHandle handle = self->control;
  const float opacity = self->opacity;
  if (IsElement(handle)) {
    uiXuiElementSetOpacity(handle, opacity);
  }
}
DETIP_NATIVE(sub_8260BEA0, JournalCursor__MeApplyCurrentToControl);

// JournalCursor::SetWantedOnControl(this, state, control, a, c, scale): the cursor wanted over a control: its full
// transform's position, its bounds and its rotation (turned when the rotation's last word is not above 0), at the
// scale, lit, at once when `c` says so, in the cursor's parent's space.
void JournalCursor__SetWantedOnControl(JournalCursor_s* self, uint32_t state, uiXuiHandle control, [[maybe_unused]] uint32_t a, uint32_t c, double scale) {
  float width = 0.0f;
  float height = 0.0f;
  XuiElementGetBoundsSized(control, &width, &height);
  ml::mlQuat quat = {};
  uiXuiElementGetRotation(control, &quat);
  const ml::mlVec2 position = ControlPosition(control);
  float rotation = quat.z;
  if (!(quat.w > 0.0f)) {
    rotation = -rotation;
  }
  JournalCursor__SetWanted(self, control, state, &position, width, height, rotation, scale, 1, c, 1);
}
DETIP_NATIVE(sub_8260BC10, JournalCursor__SetWantedOnControl);

// JournalCursor::SetWanted(this, target, shown, position, width, height, rotation, scale, lit, now, inParent): the
// cursor wanted at the scaled size centred where the unscaled one was, at the rotation, lit (full opacity) or dimmed;
// with inParent the position is taken into the parent's space (less its position and pivot, over its scale, plus the
// pivot); with now it jumps there at once, else it moves there over an eighth of a second.
void JournalCursor__SetWanted(JournalCursor_s* self, uint32_t target, uint32_t shown, const ml::mlVec2* position, double width, double height, double rotation, double scale, uint32_t lit, uint32_t now, uint32_t inParent) {
  self->lit = lit;
  self->wantedOpacity = lit != 0 ? kJournalCursorLit : kJournalCursorDimmed;
  self->shown = shown;
  self->wantedRotation = static_cast<float>(rotation);
  self->target = target;
  const float wantedWidth = static_cast<float>(width * scale);
  self->wantedWidth = wantedWidth;
  self->wantedHeight = static_cast<float>(height * scale);
  const float growX = static_cast<float>(static_cast<double>(wantedWidth) - width);
  const float growY = static_cast<float>(static_cast<double>(self->wantedHeight) - height);
  self->wantedX = position->x - growX * 0.5f;
  self->wantedY = position->y - growY * 0.5f;
  if (inParent != 0) {
    uiXuiHandle parent = 0;
    uiXuiElementGetParent(self->control, &parent);
    ml::mlVec pivot = {};
    ml::mlVec parentPosition = {};
    ml::mlVec parentScale = {};
    uiXuiElementGetPivot(parent, &pivot);
    uiXuiElementGetPosition(parent, &parentPosition);
    uiXuiElementGetScale(parent, &parentScale);
    const float offsetX = (self->wantedX - parentPosition.x) - pivot.x;
    const float offsetY = (self->wantedY - parentPosition.y) - pivot.y;
    const float scaledX = offsetX / parentScale.x;
    const float scaledY = offsetY / parentScale.y;
    self->wantedX = scaledX + pivot.x;
    self->wantedY = scaledY + pivot.y;
  }
  float moveTime = 0.0f;
  if (now != 0) {
    self->x = self->wantedX;
    self->y = self->wantedY;
    self->rotation = self->wantedRotation;
    self->width = self->wantedWidth;
    self->height = self->wantedHeight;
    self->opacity = self->wantedOpacity;
    JournalCursor__MeApplyCurrentToControl(self);
  } else {
    moveTime = kMoveTime;
  }
  self->timeLeft = moveTime;
}
DETIP_NATIVE(sub_8260BD18, JournalCursor__SetWanted);

// ---------------------------------------------------------------------------------------------------------------------
// JournalEntryOptionList.

// The option list's vtable (vtbl_JournalEntryOptionList, 0x82154260): the hyper list's with its own init, tick,
// destructor, item count and unit filler.
const uiXuiHyperListFuncs_s* JournalEntryOptionListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = NewHyperListFuncs();
    funcs->list.onInit = +[](void* self) { JournalEntryOptionList__OnInit(static_cast<JournalEntryOptionList_s*>(self)); };
    funcs->list.onTick = +[](void* self) { JournalEntryOptionList__OnTick(static_cast<JournalEntryOptionList_s*>(self)); };
    funcs->list.deletingDestructor = +[](void* self, uint32_t flags) -> void* { return JournalEntryOptionList__scalar_deleting_dtor(static_cast<JournalEntryOptionList_s*>(self), flags); };
    funcs->list.getItemCount = +[](void* self) { return JournalEntryOptionList__GetItemCount(static_cast<JournalEntryOptionList_s*>(self)); };
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return JournalEntryOptionList___MeInitHyperListUnit(static_cast<JournalEntryOptionList_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// JournalEntryOptionList::GetObjectFromHandle(handle): the options list of a handle.
JournalEntryOptionList_s* JournalEntryOptionList__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOf<JournalEntryOptionList_s>(handle);
}
DETIP_NATIVE(sub_82608EE0, JournalEntryOptionList__GetObjectFromHandle);

// JournalEntryOptionList::CreateInstance(handle, out): a new options list with an option list of words (22 to a block)
// and no kind (2). S_OK, or E_OUTOFMEMORY.
int32_t JournalEntryOptionList__CreateInstance(uiXuiHandle object, void** out) {
  JournalEntryOptionList_s* list = NewSceneInstance<JournalEntryOptionList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &JournalEntryOptionListGetFuncs()->list;
  list->kind = 2;
  list->textAsset = nullptr;
  ds::dsList2ConstructX(&list->options, sizeof(uint32_t), static_cast<int32_t>(kOptionCount), 0);
  return BindJournalInstance(&list->hyper.list.handle, list, object, out);
}
DETIP_NATIVE(sub_82608F58, JournalEntryOptionList__CreateInstance);

// JournalEntryOptionList::scalar_deleting_dtor(this, flags): the option list destroyed, back to an XuiClassList_c with
// its item block freed, freed when the flags ask. Returns this.
JournalEntryOptionList_s* JournalEntryOptionList__scalar_deleting_dtor(JournalEntryOptionList_s* self, uint32_t flags) {
  self->hyper.list.vtable = &JournalEntryOptionListGetFuncs()->list;
  ds::dsList2Destruct(&self->options);
  self->hyper.list.vtable = XuiClassList_cGetFuncs();
  gl::glMemFree(self->hyper.list.items);
  self->hyper.list.items = nullptr;
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_8260ADB0, JournalEntryOptionList__scalar_deleting_dtor);

// JournalEntryOptionList::OnInit(this): the entry text id set and nothing selected. The original returns wcsncpy_s's
// answer, which no caller reads.
void JournalEntryOptionList__OnInit(JournalEntryOptionList_s* self) {
  libcmt::wcsncpy_s(self->hyper.entryName, kHyperListEntryNameChars, u"NEW_journal_option_entry", 31);  // 0x8215415C
  self->unknown_84 = 0;
}
DETIP_NATIVE(sub_8260AE38, JournalEntryOptionList__OnInit);

// JournalEntryOptionList::GetItemCount(this): the options.
int32_t JournalEntryOptionList__GetItemCount(JournalEntryOptionList_s* self) {
  return self->options.listSize;
}
DETIP_NATIVE(sub_8260B988, JournalEntryOptionList__GetItemCount);

// JournalEntryOptionList::OnTick(this): the hyper list's (a jump to XuiClassPinataHyperList_c::OnTick).
void JournalEntryOptionList__OnTick(JournalEntryOptionList_s* self) {
  XuiClassPinataHyperList_c__OnTick(self);
}
DETIP_NATIVE(sub_8260B990, JournalEntryOptionList__OnTick);

// JournalEntryOptionList::_MeInitHyperListUnit(this, unit, item, index): the option at the index shown in its item (its
// loc text "option" mangled with its key); an animal's options add their video or picture link (the appear and mate
// videos, the leaderboard and the garden animals). Returns 1, 0 for a list of no known kind.
uint32_t JournalEntryOptionList___MeInitHyperListUnit(JournalEntryOptionList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  uint8_t aid[16] = {};
  char key[256];
  const uint32_t kind = self->kind;
  if (kind > 1) {
    return 0;
  }
  const uint32_t option = *reinterpret_cast<const uint32_t*>(self->options.base.get() + self->options.blockSize * index);
  const auto setText = [&](const char* name) {
    loc::meMangleTagName("option", name, key, sizeof(key));  // 0x82154154
    loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(self->textAsset.get()), key, uiTextBuffer(), kUiTextBufferSize, 0);
    uiXuiClassListItemSetText(item, 0, uiTextBuffer());
  };
  const auto setLink = [&](int32_t linkKind, int32_t data, uint32_t shown) { uiXuiHyperListUnitSetLinkData(unit, 0, linkKind, data, nullptr, shown); };
  if (kind == 1) {
    unit->data.word = option;
    setLink(0, 1, 0);
    setText(kPlantOptionKeys[option]);
    return 1;
  }
  unit->data.word = option;
  ReadAnimalOptionTitle(static_cast<const loc::locText_s*>(self->textAsset.get()), option);
  uiXuiClassListItemSetText(item, 0, uiTextBuffer());
  const auto setImage = [&](const char* icon) {
    game::gameAssetRefGetAid(icon, aid);
    uiXuiClassListItemSetImage(item, 0, aid);
  };
  const auto setTagImage = [&](int32_t tag) {
    uiGameGetImageFromTag(tag, aid);
    uiXuiClassListItemSetImage(item, 0, aid);
    setLink(kLinkTag, tag, 1);
  };
  switch (option) {
    case 2: {
      if (AutoStat(1, self->tag) == 0 || uiGameGetFirstSightingCutscene(self->tag, aid) == 0) {
        break;
      }
      // A tag named with "zz1" or "zz2" has its appear video only while the scene of state 33 or 34 is up.
      bool video = false;
      if (tags::RegionOf(self->tag) == tags::Region::kPinarctic) {
        video = app::appSceneGetSceneInState(33) != nullptr;
      } else if (tags::RegionOf(self->tag) != tags::Region::kDessertDesert) {
        video = true;
      } else {
        video = app::appSceneGetSceneInState(34) != nullptr;
      }
      if (!video) {
        break;
      }
      setImage("icon_viewappearvideo");  // 0x82154190
      setLink(kLinkAppearVideo, self->tag, 1);
      return 1;
    }
    case 7:
    case 8: {
      const uint32_t known = option == 7 ? AutoStat(5, self->tag) : support::supportPinataMsg_Send_QueryPlayerStatForPlayer(9233, JournalPlayer());
      if (known == 0 || InSubGarden()) {
        break;
      }
      setImage("icon_viewmatevideo");  // 0x821541A8
      setLink(option == 7 ? kLinkMateVideo : kLinkMateHybridVideo, self->tag, 1);
      return 1;
    }
    case 12: {
      stats::statsManagerUnit_s* unit12 = stats::meLoadStats(self->tag);
      const int32_t board = stats::StatsRead<stats::statsActorAnimal_s>(JournalStatsOf(unit12), [](const stats::statsActorAnimal_s& s) { return s.evolutionTag; });
      JournalReleaseStats(unit12);
      setTagImage(board);
      return 1;
    }
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
      setTagImage(GardenOptionAnimal(option));
      return 1;
    default:
      break;
  }
  setLink(0, 1, 0);
  return 1;
}
DETIP_NATIVE(sub_8260AE80, JournalEntryOptionList___MeInitHyperListUnit);

// JournalEntryOptionList::_MePopulateWithAnimalOptions(this): the options an animal's page offers, each by what the
// animal is (its stats +2300, a butterfly, a default named animal, the dragon or dinosaur, a sour pinata)
// and what the player has seen of it (its auto stats and leaderboard).
void JournalEntryOptionList___MePopulateWithAnimalOptions(JournalEntryOptionList_s* self) {
  const auto add = [self](uint32_t option) { *static_cast<uint32_t*>(ds::dsList2Insert(&self->options)) = option; };
  stats::statsManagerUnit_s* unit = stats::meLoadStats(self->tag);
  const uint32_t special = static_cast<uint32_t>(stats::StatsRead<stats::statsActorAnimal_s>(JournalStatsOf(unit), [](const stats::statsActorAnimal_s& s) { return s.evolvedAnimal; }));
  JournalReleaseStats(unit);
  const int32_t tag = self->tag;
  const bool sour = support::supportPinataTagClassify(tag) == 0 && tags::IsSour(tag);  // the original looks for "pest" (0x82131BEC) in the name
  const uint32_t butterfly = support::supportPinataTagIsButterfly(self->tag);
  const uint32_t justForFun = static_cast<uint32_t>(player::playerInstGetJustForFunFlag());
  const uint32_t defaultName = support::supportPinataTag_meIsDefaultName(self->tag);
  const int32_t own = self->tag;
  const bool unique = own == kTagDragon || own == kTagDinosaur;
  for (uint32_t option = 0; option < kOptionCount; ++option) {
    switch (option) {
      case 0:
        add(0);
        break;
      case 1: {
        if (sour || special != 0) {
          break;
        }
        const uint32_t board = support::supportPinataLeaderboardsGetLeaderboardFromAnimal(self->tag);
        if (static_cast<int32_t>(board) == kNoLeaderboard) {
          break;
        }
        // The leaderboard's list of the player's profile; the original tests its address against 0 before its count.
        const player::playerMVPInst_s* mvp = XuiClass_Scene_Pinata__GetCurrentPlayer()->profile->mvp;
        if (mvp != nullptr && mvp->lists[board].entries.listSize != 0) {
          add(1);
        }
        break;
      }
      case 2:
      case 6:
        if (special == 0 && !unique) {
          add(option);
        }
        break;
      case 3:
        if (justForFun == 0 && requirements::requirementsExist(self->tag, 25) != 0) {
          add(3);
        }
        break;
      case 4:
        if (special == 0 && defaultName == 0 && !unique) {
          add(4);
        }
        break;
      case 5:
        if (defaultName != 0) {
          add(5);
        }
        break;
      case 7:
        if (!sour && justForFun == 0 && !unique) {
          add(7);
        }
        break;
      case 8:
        if (self->tag == kTagHybridMate) {
          add(8);
        }
        break;
      case 9:
      case 10:
      case 11:
        if (!sour && butterfly == 0 && !unique && AutoStat(option - 2, self->tag) != 0) {
          add(option);
        }
        break;
      case 12:
        if (!sour && self->tag != kTagGardenAnimals && !unique && AutoStat(10, self->tag) != 0) {
          add(12);
        }
        break;
      default:
        if (self->tag == kTagGardenAnimals && AutoStat(3, GardenOptionAnimal(option)) != 0) {
          add(option);
        }
        break;
    }
  }
  for (uint32_t page = 0; page < modding::variants::JournalPagesOf(self->tag); ++page) {
    add(kOptionCount + page);  // native only
  }
}
DETIP_NATIVE(sub_8260B330, JournalEntryOptionList___MePopulateWithAnimalOptions);

// JournalEntryOptionList::_MePopulateWithPlantOptions(this): a plant's options: 0 and 1 always, 2 when the player's
// answer to message 653 (kind 18 for a class 6 plant, else 14) says so, and 3 for a class 6 plant the player has auto
// stat 24 of.
void JournalEntryOptionList___MePopulateWithPlantOptions(JournalEntryOptionList_s* self) {
  const auto add = [self](uint32_t option) { *static_cast<uint32_t*>(ds::dsList2Insert(&self->options)) = option; };
  const bool classSix = support::supportPinataTagClassify(self->tag) == 6;
  for (uint32_t option = 0; option < 4; ++option) {
    if (option == 2) {
      const int32_t tag = self->tag;
      player::playerInst_s* player = JournalPlayer();
      if (player == nullptr) {
        continue;
      }
      JournalPlayerQueryMsg_s msg;
      obj::objMsgInit(&msg.head, kMsgPlayerQuery);
      msg.tag = tag;
      msg.answer = 0;
      msg.kind = classSix ? 18 : 14;
      player::playerInstSendMessage(player, &msg);
      if (msg.answer != 0) {
        add(2);
      }
    } else if (option == 3) {
      if (classSix && AutoStat(24, self->tag) != 0) {
        add(3);
      }
    } else {
      add(option);
    }
  }
}
DETIP_NATIVE(sub_8260B830, JournalEntryOptionList___MePopulateWithPlantOptions);

// ---------------------------------------------------------------------------------------------------------------------
// JournalAvatarViewer.

// The viewer's vtable (vtbl_JournalAvatarViewer, 0x821542C0): the avatar viewer's with its own focus and deleting
// destructor.
const uiXuiAvatarViewerFuncs_s* JournalAvatarViewerGetFuncs() {
  static const uiXuiAvatarViewerFuncs_s* const table = [] {
    uiXuiAvatarViewerFuncs_s* funcs = New<uiXuiAvatarViewerFuncs_s>();
    *funcs = *XuiClassPinataAvatarViewer_cGetFuncs();
    funcs->onAvatarCreated = +[]([[maybe_unused]] uiXuiAvatarViewer_s* self) {};
    funcs->onSetFocus = +[](uiXuiAvatarViewer_s* self, [[maybe_unused]] uint32_t value) { JournalAvatarViewer__OnSetFocus(reinterpret_cast<JournalAvatarViewer_s*>(self)); };
    funcs->customDraw = XuiClassPinataAvatarViewer_c___MeCustomDraw;
    funcs->playsRandomAnims = +[]([[maybe_unused]] uiXuiAvatarViewer_s* self) { return 1; };
    funcs->deletingDestructor = +[](void* self, uint32_t flags) -> void* { return JournalAvatarViewer__scalar_deleting_dtor(static_cast<JournalAvatarViewer_s*>(self), flags); };
    return funcs;
  }();
  return table;
}

// JournalAvatarViewer::GetObjectFromHandle(handle): the avatar viewer of a handle.
JournalAvatarViewer_s* JournalAvatarViewer__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOf<JournalAvatarViewer_s>(handle);
}
DETIP_NATIVE(sub_82608FF8, JournalAvatarViewer__GetObjectFromHandle);

// JournalAvatarViewer::CreateInstance(handle, out): a new avatar viewer telling no one of its focus. S_OK, or
// E_OUTOFMEMORY.
int32_t JournalAvatarViewer__CreateInstance(uiXuiHandle object, void** out) {
  JournalAvatarViewer_s* viewer = NewSceneInstance<JournalAvatarViewer_s>(out);
  if (viewer == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassPinataAvatarViewer_c__XuiClassPinataAvatarViewer_c(&viewer->viewer);
  viewer->focusChanged = nullptr;
  viewer->viewer.vtable = JournalAvatarViewerGetFuncs();
  return BindJournalInstance(&viewer->viewer.handle, viewer, object, out);
}
DETIP_NATIVE(sub_82609070, JournalAvatarViewer__CreateInstance);

// JournalAvatarViewer::scalar_deleting_dtor(this, flags): destroyed as an avatar viewer, freed when the flags ask.
// Returns this.
JournalAvatarViewer_s* JournalAvatarViewer__scalar_deleting_dtor(JournalAvatarViewer_s* self, uint32_t flags) {
  self->viewer.vtable = JournalAvatarViewerGetFuncs();
  XuiClassPinataAvatarViewer_c__dtor(&self->viewer);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_8260BFE8, JournalAvatarViewer__scalar_deleting_dtor);

// JournalAvatarViewer::OnSetFocus(this): the focus callback told the viewer's bounds (its size, and the position of its
// full transform), its rotation's z mirrored when the rotation's last word is not above 0. (Stage 1 names the
// transform call CXuiControl::SetText; it fills the 64 byte matrix whose position it reads.)
void JournalAvatarViewer__OnSetFocus(JournalAvatarViewer_s* self) {
  if (self->focusChanged == nullptr) {
    return;
  }
  const uiXuiHandle handle = self->viewer.handle;
  float width = 0.0f;
  float height = 0.0f;
  XuiElementGetBounds(handle, &width, &height);
  ml::mlQuat rotation = {};
  uiXuiElementGetRotation(handle, &rotation);
  ml::mlMtx44 xform = {};
  uiXuiElementGetFullXForm(handle, &xform);
  const ml::mlVec2 corner = {xform.m[3][0], xform.m[3][1]};
  const float x = rotation.w > 0.0f ? rotation.z : -rotation.z;
  self->focusChanged(handle, nullptr, nullptr, &corner, width, height, x);
}
DETIP_NATIVE(sub_8260C268, JournalAvatarViewer__OnSetFocus);

// JournalAvatarViewer::_MeApplyUnlockedAppearance(this): the dinosaur (tag 29) shows its unlocked switches and colour
// (the player stats 9235 to 9238; on a client the closest dinosaur's in the active scene instead), and the dragon (tag
// 32) its textures. Returns 0 for a dinosaur with nothing unlocked on a client, else 1.
uint32_t JournalAvatarViewer___MeApplyUnlockedAppearance(JournalAvatarViewer_s* self) {
  // The search filter at 0x820DA08C, which asks nothing.
  constexpr scene::scenePinataSearchFlags_s kSearchFilter = {0, 0, 0};
  uint32_t unlocked = 1;
  avatar::avatarInst_s* avatar = self->viewer.avatar;
  const int32_t tag = avatar->_pinata.tag;
  if (tag != kTagDinosaur) {
    if (tag == kTagDragon) {
      entity::entityBodyPinataAnimalDragonSetupTextures(avatar, 16);
    }
    return unlocked;
  }
  const auto stat = [](uint32_t id) { return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(id, JournalPlayer()); };
  uint32_t first = stat(9235) & 0xFF;
  uint32_t second = stat(9236) & 0xFF;
  uint32_t third = stat(9237) & 0xFF;
  uint32_t colour = stat(9238);
  if (live::liveSessionInstIsClient(0) != 0) {
    app::appScene_s* scene = app::appSceneGetSceneInState(1);
    const ml::mlVec origin = {};
    avatar::avatarInst_s* pinata = scene::scenePinataSearchFindClosestPinataTag(scene, nullptr, &origin, kTagDinosaur, 0, nullptr, &kSearchFilter, 0, 0.0f);
    if (pinata != nullptr) {
      first = avatar::avatarModelGetSwitchState(pinata, 10);
      second = avatar::avatarModelGetSwitchState(pinata, 11);
      third = avatar::avatarModelGetSwitchState(pinata, 12);
      colour = support::supportPinataAnimalDinosaurGetColourIndex(pinata);
    } else if ((first & 0xFF) == 0 && (second & 0xFF) == 0 && (third & 0xFF) == 0) {
      unlocked = 0;
    }
  }
  support::supportPinataAnimalDinosaurSetColourIndex(self->viewer.avatar, colour);
  support::supportPinataAnimalDinosaurSetSwitches(self->viewer.avatar, first, second, third);
  return unlocked;
}
DETIP_NATIVE(sub_8260C048, JournalAvatarViewer___MeApplyUnlockedAppearance);

// ---------------------------------------------------------------------------------------------------------------------
// JournalHtmlControl.

namespace {

// The html control's vtable (vtbl_JournalHtmlControl, 0x82154304): its message map and deleting destructor.
const uiXuiElementFuncs_s* JournalHtmlControlGetFuncs() {
  static const uiXuiElementFuncs_s* const table = [] {
    uiXuiElementFuncs_s* funcs = New<uiXuiElementFuncs_s>();
    funcs->impl.objectProc = CXuiElementImplBase__ObjectProc;
    funcs->impl.dispatchMessageMap = JournalHtmlControl__DispatchMessageMap;
    funcs->deletingDestructor = +[](void* self, uint32_t flags) -> void* { return JournalHtmlControl__vector_deleting_dtor(static_cast<JournalHtmlControl_s*>(self), flags); };
    return funcs;
  }();
  return table;
}

}  // namespace

// JournalHtmlControl::CreateInstance(handle, out): a new html control with its html text. S_OK, or E_OUTOFMEMORY.
int32_t JournalHtmlControl__CreateInstance(uiXuiHandle object, void** out) {
  JournalHtmlControl_s* control = NewSceneInstance<JournalHtmlControl_s>(out);
  if (control == nullptr) {
    return kXuiOutOfMemory;
  }
  control->base.handle = 0;
  control->html = uiXuiHtmlTextCreate();
  control->base.vtable = &JournalHtmlControlGetFuncs()->impl;
  return BindJournalInstance(&control->base.handle, control, object, out);
}
DETIP_NATIVE(sub_8260C820, JournalHtmlControl__CreateInstance);

// JournalHtmlControl::vector_deleting_dtor(this, flags): the html text destroyed, freed when the flags ask. Returns
// this.
JournalHtmlControl_s* JournalHtmlControl__vector_deleting_dtor(JournalHtmlControl_s* self, uint32_t flags) {
  self->base.vtable = &JournalHtmlControlGetFuncs()->impl;
  uiXuiHtmlTextDestroy(self->html);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_8260CA60, JournalHtmlControl__vector_deleting_dtor);

// JournalHtmlControl::_MeOnSetSourceText(this): a shown html control without the focus waits its delay (counted down
// by the frame's length), then scrolls its text to the end once. Hidden or focused it starts the wait again. The
// scroll info's +16 and +4 words it subtracts are taken as the line count and the top line. Returns 0.
uint32_t JournalHtmlControl___MeOnSetSourceText(JournalHtmlControl_s* self) {
  const uiXuiHandle handle = self->base.handle;
  if (uiXuiElementIsShown(handle) == 0 || uiXuiElementHasFocus(self->base.handle) != 0) {
    self->scrolled = 0;
    self->delay = kHtmlDelay;
    return 0;
  }
  if (self->scrolled != 0) {
    return 0;
  }
  const float left = self->delay - app::appGetDeltaTick();
  self->delay = left;
  if (left > 0.0f) {
    return 0;
  }
  int32_t lines = 0;
  int32_t top = 0;
  int32_t visible = 0;
  uiXuiHtmlControlGetVScrollInfo(self->base.handle, &lines, &top, &visible);
  uiXuiHtmlControlVScrollBy(self->base.handle, lines - top);
  self->scrolled = 1;
  return 0;
}
DETIP_NATIVE(sub_8260C328, JournalHtmlControl___MeOnSetSourceText);

// JournalHtmlControl::DispatchMessageMap(this, msg): init (19) resets the control's smooth scroll and its wait, destroy
// (10) clears its html text's texture cache, a source text (2016) is expanded into its html text and handed out in its
// place, and the game tick (0x08000001) runs _MeOnSetSourceText. Returns 0.
int32_t JournalHtmlControl__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  JournalHtmlControl_s* self = static_cast<JournalHtmlControl_s*>(instance);
  switch (msg->id) {
    case kXmInit: {
      const uiXuiHandle handle = self->base.handle;
      self->textHandle = handle;
      XuiHtmlControlSetSmoothScroll2(handle);
      self->delay = kHtmlDelay;
      self->scrolled = 0;
      return 0;
    }
    case kXmDestroy:
      XuiHTMLText___MeClearTextureCache(self->html);
      return 0;
    case kXmSetSourceText: {
      uiXuiSourceData_s* data = static_cast<uiXuiSourceData_s*>(msg->data.get());
      const char16_t* text = static_cast<const char16_t*>(data->text.get());
      if (text != nullptr) {
        uiTextExpandIconTokens(self->html, text, 0, 1, 1, 0);
        data->text = self->html.get();
      }
      return 0;
    }
    case kHtmlTimerMessage:
      return static_cast<int32_t>(JournalHtmlControl___MeOnSetSourceText(self));
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8260C970, JournalHtmlControl__DispatchMessageMap);

// ---------------------------------------------------------------------------------------------------------------------
// JournalEntry.

// The entry page's vtable (vtbl_JournalEntry, 0x821541C0).
const uiXuiSceneFuncs_s* JournalEntryGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    SetJournalPageSlots(funcs);
    funcs->impl.dispatchMessageMap = JournalEntry__DispatchMessageMap;
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return JournalEntry__OnInit(reinterpret_cast<JournalEntry_s*>(scene), static_cast<const JournalEntryInit_s*>(init)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { JournalEntry__OnDestroy(reinterpret_cast<JournalEntry_s*>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { JournalEntry__OnTick(reinterpret_cast<JournalEntry_s*>(scene), seconds); };
    funcs->onOpenStart = +[](uiXuiScene_s* scene) { JournalEntry__OnOpenShow(reinterpret_cast<JournalEntry_s*>(scene)); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalEntry__GameMessageHandler(reinterpret_cast<JournalEntry_s*>(scene), msg); };
    return funcs;
  }();
  return table;
}

// JournalEntry::CreateInstance(handle, out): a new entry page (scene 49), no handles, page or cursor yet. S_OK, or
// E_OUTOFMEMORY.
int32_t JournalEntry__CreateInstance(uiXuiHandle object, void** out) {
  JournalEntry_s* entry = NewSceneInstance<JournalEntry_s>(out);
  if (entry == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&entry->base, kSceneEntry);
  entry->base.scene.vtable = JournalEntryGetFuncs();
  entry->entryIdText = 0;
  entry->infoTitleText = 0;
  entry->infoText = 0;
  entry->infoBackground = 0;
  entry->levelText = 0;
  entry->valueText = 0;
  entry->unknown_1F0 = 0;
  entry->unknown_1F4 = 0;
  entry->optionList = 0;
  entry->reqsList = 0;
  entry->entryViewer = 0;
  entry->eggViewer = 0;
  entry->cursorButton = 0;
  entry->page = nullptr;
  entry->cursor = nullptr;
  return BindSceneInstance(&entry->base, object, out);
}
DETIP_NATIVE(sub_82608D18, JournalEntry__CreateInstance);

// JournalEntry::DispatchMessageMap(this, msg): a selection change notify, once the lists are ready, keeps the options'
// or the requirements' selection and top in the page (and which list is current); the rest goes to XuiClass_Scene.
int32_t JournalEntry__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  JournalEntry_s* self = static_cast<JournalEntry_s*>(instance);
  if (msg->id == kXmNotify) {
    const uiXuiNotify_s* notify = static_cast<const uiXuiNotify_s*>(msg->data.get());
    if (notify->action == kXuiNotifySelChanged) {
      const uiXuiHandle source = notify->source;
      if (self->listsReady == 0) {
        return 0;
      }
      if (source == self->optionList) {
        const int32_t selection = XuiContainerGetCurSel(self->optionList);
        if (selection != kNoSelection) {
          self->page->selection = selection;
          self->page->top = XuiContainerGetTopItem(self->optionList);
          self->page->second = 0;
          self->optionMoved = 1;
        }
      } else if (source == self->reqsList) {
        const int32_t selection = XuiContainerGetCurSel(self->reqsList);
        if (selection != kNoSelection) {
          self->page->secondSelection = selection;
          self->page->secondTop = XuiContainerGetTopItem(self->reqsList);
          self->page->second = 1;
        }
      }
      return 0;
    }
  }
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_82608DC8, JournalEntry__DispatchMessageMap);

// JournalEntry::OnOpenShow(this): the scene shown, then the current list (requirements or options) focused.
void JournalEntry__OnOpenShow(JournalEntry_s* self) {
  XuiClass_Scene__OnOpenShow(&self->base.scene);
  uiXuiHandle list = 0;
  if (self->page->second != 0) {
    list = XuiClassPinataReqsList_c__GetObjectFromHandle(self->reqsList)->hyper.list.handle;
  } else {
    list = JournalEntryOptionList__GetObjectFromHandle(self->optionList)->hyper.list.handle;
  }
  uiXuiElementSetFocus(list, self->base.scene.user);
}
DETIP_NATIVE(sub_826099A0, JournalEntry__OnOpenShow);

// JournalEntry::OnDestroy(this): the default menu actions back and the cursor deleted.
void JournalEntry__OnDestroy(JournalEntry_s* self) {
  uiGameSetDefaultInMenuCanDos();
  Delete(self->cursor.get());
  self->cursor = nullptr;
}
DETIP_NATIVE(sub_82609A00, JournalEntry__OnDestroy);

// JournalEntry_meSelectionChangeCallback(list, item, unit, position, width, height, rotation): the entry page that owns
// the list moves its cursor.
void JournalEntry_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(list, &parent);
  JournalEntry__SetCursorStuff(JournalObjectOf<JournalEntry_s>(parent), item, unit, position, width, height, rotation);
}
DETIP_NATIVE(sub_8260A9D8, JournalEntry_meSelectionChangeCallback);

// meReturnToMainGardenAndSelectAvatarCallback(avatar, a, cancelled): not cancelled, the avatar opened in the journal
// (message 695).
void meReturnToMainGardenAndSelectAvatarCallback(void* avatar, [[maybe_unused]] uint32_t a, uint32_t cancelled) {
  if (cancelled != 0) {
    return;
  }
  JournalSelectAvatarMsg_s msg;
  obj::objMsgInit(&msg.head, kMsgSelectAvatar);
  msg.avatar = static_cast<avatar::avatarInst_s*>(avatar);
  support::_meSendMessageToJournal(&msg.head);
}
DETIP_NATIVE(sub_8260C640, meReturnToMainGardenAndSelectAvatarCallback);

// uiXuiIngameJournalEntryRegisterClasses(): the entry page (a XuiScene), its options list (a XuiList), avatar viewer
// (a XuiControl) and html control (a XuiHtmlControl) registered.
void uiXuiIngameJournalEntryRegisterClasses() {
  RegisterSceneClass(u"JournalEntry", JournalEntry__CreateInstance);
  RegisterJournalListClass(u"JournalEntryOptionList", JournalEntryOptionList__CreateInstance);
  RegisterJournalClass(u"JournalAvatarViewer", u"XuiControl", JournalAvatarViewer__CreateInstance, XuiClassPinataAvatarViewer_c__DestroyInstance);
  RegisterJournalClass(u"JournalHtmlControl", u"XuiHtmlControl", JournalHtmlControl__CreateInstance, XuiClassPinataGamerTag__DestroyInstance);
}
DETIP_NATIVE(sub_8260C3F8, uiXuiIngameJournalEntryRegisterClasses);

// JournalEntry_meAvatarViewerCreatedAvatarCallback(viewer, entry): once the entry viewer made its avatar, the viewer's
// unlocked appearance applied and its avatar shaded unless the player knows the animal (on a client one of the kind in
// the top garden scene not hidden, else the auto stat 4 or 3 of the tag).
void JournalEntry_meAvatarViewerCreatedAvatarCallback(uiXuiHandle viewer, void* entry) {
  JournalEntry_s* self = static_cast<JournalEntry_s*>(entry);
  if (viewer == self->eggViewer) {
    ShowEggPattern(self, JournalAvatarViewer__GetObjectFromHandle(viewer)->viewer.avatar);  // native only
  }
  if (viewer != self->entryViewer) {
    return;
  }
  JournalAvatarViewer_s* object = JournalAvatarViewer__GetObjectFromHandle(viewer);
  const int32_t tag = self->page->tag;
  const bool known = support::supportPinataTagClassify(tag) != 0 || AnimalIsKnown(tag);
  object->viewer.unlocked = JournalAvatarViewer___MeApplyUnlockedAppearance(object);
  ShadeViewer(&object->viewer, known);
  if (const uiXuiHyperListUnit_s* const selected = SelectedUnit(&JournalEntryOptionList__GetObjectFromHandle(self->optionList)->hyper.list); self->kind == 0 && selected != nullptr) {
    ShowModLook(self, &object->viewer, selected->data.word);
  }
}
DETIP_NATIVE(sub_8260C688, JournalEntry_meAvatarViewerCreatedAvatarCallback);

// JournalEntry::OnTick(this, seconds): when the page's ready flag changes the lists take it (locked while not ready),
// the cursor lights for a live link of the focused list and the abilities follow (opening only another entry than this
// one); a moved option updates the lists once ready; then the cursor ticks.
void JournalEntry__OnTick(JournalEntry_s* self, float seconds) {
  const int32_t ready = self->page->focused;
  if (self->listsReady != ready) {
    self->listsReady = ready;
    JournalEntryOptionList_s* options = JournalEntryOptionList__GetObjectFromHandle(self->optionList);
    options->hyper.list.locked = self->listsReady == 0 ? 1 : 0;
    uiXuiReqsList_s* reqs = XuiClassPinataReqsList_c__GetObjectFromHandle(self->reqsList);
    reqs->hyper.list.locked = self->listsReady == 0 ? 1 : 0;
    bool sameEntry = false;
    uint32_t lit = static_cast<uint32_t>(self->listsReady);
    if (lit != 0) {
      uiXuiList_s* list = nullptr;
      if (uiXuiElementTreeHasFocus(options->hyper.list.handle) != 0) {
        list = &options->hyper.list;
      } else if (uiXuiElementTreeHasFocus(reqs->hyper.list.handle) != 0) {
        list = &reqs->hyper.list;
      }
      uiXuiHyperListUnit_s* unit = list != nullptr ? SelectedUnit(list) : nullptr;
      if (unit != nullptr) {
        const uiXuiHyperListLink_s* link = JournalSelectedLink(unit);
        lit = JournalUnitIsLive(unit) ? 1 : 0;
        if (link->kind == kLinkTag && self->page->tag == link->data) {
          sameEntry = true;
        }
      }
    }
    JournalCursor_s* cursor = self->cursor;
    cursor->lit = lit;
    cursor->wantedOpacity = lit != 0 ? kJournalCursorLit : kJournalCursorDimmed;
    const bool view = lit != 0 && self->listsReady != 0;
    SetAbilities(self, view && !sameEntry ? 1 : 0, view ? 1 : 0);
  }
  if (self->listsReady != 0 && self->optionMoved != 0) {
    JournalEntry__UpdateListsForSelectedOption(self, kNoSelection);
    self->optionMoved = 0;
  }
  JournalCursor__Tick(self->cursor, seconds);
}
DETIP_NATIVE(sub_8260A438, JournalEntry__OnTick);

// JournalEntry::GameMessageHandler(this, msg): actions (295): open and the two views act on the selected item, back
// (81) and forward (117) navigate, 82 closes the journal; 337 answers with the selected option. The scene's handling
// follows.
void JournalEntry__GameMessageHandler(JournalEntry_s* self, obj::objMsg_s* msg) {
  if (msg->id == kJournalMsgAction) {
    switch (JournalActionOf(msg)) {
      case kActionOpen:
      case kActionViewVideo:
      case kActionViewMateVideo:
        JournalEntry___MeItemSelected(self);
        JournalActionHandled(msg);
        break;
      case kActionBack:
        support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
        JournalActionHandled(msg);
        break;
      case kActionClose:
        JournalCloseFromPage(&self->base);
        JournalActionHandled(msg);
        break;
      case kActionForward:
        support::supportPinataMsg_Send_JournalNavigateBack(1, 0);
        JournalActionHandled(msg);
        break;
      default:
        break;
    }
  } else if (msg->id == kMsgOptionQuery) {
    JournalEntryOptionList_s* options = JournalEntryOptionList__GetObjectFromHandle(self->optionList);
    const uint32_t option = SelectedUnit(&options->hyper.list)->data.word;
    JournalOptionQueryMsg_s* query = reinterpret_cast<JournalOptionQueryMsg_s*>(msg);
    query->answered = 1;
    query->option = option;
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_8260A650, JournalEntry__GameMessageHandler);

// JournalEntry::SetCursorStuff(this, item, unit, position, width, height, rotation): the cursor wanted over the selected
// link at 1.15 times its size, lit for a live link once the lists are ready; the tab's action set by the link's kind
// (89 for an appear video, 90 for the mate videos, else 80) and the abilities set (opening only another entry than this
// one).
void JournalEntry__SetCursorStuff(JournalEntry_s* self, [[maybe_unused]] uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  const uiXuiHyperListLink_s* link = JournalSelectedLink(unit);
  const int32_t tag = link->data;
  const int32_t kind = link->kind;
  const bool live = JournalUnitIsLive(unit);
  JournalCursor_s* cursor = self->cursor;
  if (cursor != nullptr) {
    const uint32_t lit = live && self->listsReady != 0 ? 1 : 0;
    JournalCursor__SetWanted(cursor, 0, static_cast<uint32_t>(tag), position, width, height, rotation, kJournalCursorScale, lit, 0, 1);
  }
  bool sameEntry = false;
  int32_t action = kActionOpen;
  switch (kind) {
    case kLinkTag:
      sameEntry = self->page->tag == tag;
      break;
    case kLinkMateVideo:
    case kLinkMateHybridVideo:
      action = kActionViewMateVideo;
      break;
    case kLinkAppearVideo:
      action = kActionViewVideo;
      break;
    default:
      break;
  }
  garden::meSetTabEntryValue(reinterpret_cast<garden::gardenTabScene_s*>(self), 0, action);
  const bool view = live && self->listsReady != 0;
  SetAbilities(self, view && !sameEntry ? 1 : 0, view ? 1 : 0);
}
DETIP_NATIVE(sub_8260A810, JournalEntry__SetCursorStuff);

// JournalEntry::_MeItemSelected(this): the selected link of the focused list followed: the lists' tops, selections and
// focus kept in the page, then by the link's kind the journal opened for a tag, a menu, the player status or log or
// the leaderboard list, a journal message sent (686 to 695), or the owner of a game id selected (from a sub garden
// through a pip asking to return to the main garden).
void JournalEntry___MeItemSelected(JournalEntry_s* self) {
  uiXuiList_s* list = FocusedList(self);
  if (list == nullptr) {
    return;
  }
  uiXuiHyperListUnit_s* unit = SelectedUnit(list);
  if (unit == nullptr) {
    return;
  }
  int32_t linkData = 0;
  obj::gameIdComplete_s gameId = {};
  const uint32_t kind = uiXuiHyperListUnitGetSelectedLinkData(unit, &linkData, &gameId);
  JournalPage_s* page = self->page;
  page->selection = XuiContainerGetCurSel(self->optionList);
  page->top = XuiContainerGetTopItem(self->optionList);
  page->secondSelection = XuiContainerGetCurSel(self->reqsList);
  page->secondTop = XuiContainerGetTopItem(self->reqsList);
  page->second = uiXuiElementTreeHasFocus(self->reqsList);
  const int32_t value = linkData;
  switch (kind) {
    case 1:
      support::supportPinataMsg_Send_JournalOpenForTag(value, 22);
      break;
    case 3:
      // The original passes a second word (1) the native call does not take.
      support::supportPinataMsg_Send_JournalOpenMenu(13);
      break;
    case 4:
      support::supportPinataMsg_Send_JournalOpenPlayerStatus();
      break;
    case 5:
      support::supportPinataMsg_Send_JournalOpenPlayerLog(0);
      break;
    case 6:
      SendOpenPage(10, 1, 0);
      break;
    case 7:
      SendOpenPage(10, 1, 1);
      break;
    case 8:
      SendOpenVideo(kMsgOpenMateVideo, linkData, 0);
      break;
    case 9:
      SendOpenVideo(kMsgOpenMateVideo, linkData, 1);
      break;
    case 10:
      SendOpenVideo(kMsgOpenVideo, linkData, 0);
      break;
    case 11:
      support::supportPinataMsg_Send_OpenLeaderboardList();
      break;
    case 12:
      SendOpenPage(8, static_cast<uint32_t>(linkData), 0);
      break;
    case 13: {
      avatar::avatarInst_s* owner = game::gameIdFindOwner(&gameId, 1, 1);
      if (owner == nullptr) {
        break;
      }
      if (InSubGarden()) {
        game::gameEventSendCharacterFromTablePipCallback(383, 85, 0, owner, 0, meReturnToMainGardenAndSelectAvatarCallback, owner, 0xFFFFFFFFu);
      } else {
        JournalSelectAvatarMsg_s msg;
        obj::objMsgInit(&msg.head, kMsgSelectAvatar);
        msg.avatar = owner;
        support::_meSendMessageToJournal(&msg.head);
      }
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_8260AA88, JournalEntry___MeItemSelected);

// JournalEntry::UpdateListsForSelectedOption(this, index): the option at the index (-1 the selected one) shown: its
// requirements or the info in the requirements list, the viewer animated or coloured for it, and its title.
void JournalEntry__UpdateListsForSelectedOption(JournalEntry_s* self, int32_t index) {
  JournalEntryOptionList_s* options = JournalEntryOptionList__GetObjectFromHandle(self->optionList);
  const uiXuiListItem_s* item = nullptr;
  if (index == kNoSelection) {
    item = XuiClassList_c__GetSelectedItem(&options->hyper.list);
  } else {
    item = JournalListItemAt(&options->hyper.list, static_cast<uint32_t>(index));
  }
  const uint32_t kind = self->kind;
  const uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(item);
  if (kind == 1) {
    UpdatePlantOption(self, unit->data.word);
  } else if (kind == 0) {
    UpdateAnimalOption(self, unit->data.word);
  }
}
DETIP_NATIVE(sub_82609A40, JournalEntry__UpdateListsForSelectedOption);

// JournalEntry::OnInit(this, init): the entry page set up for the page it was opened for (its option asked for in the
// init data): its texts and lists found, the tag's name, value, level and info shown, the cursor made, the tag in the
// entry viewer and its seed (a plant) or egg (an animal) in the egg viewer, the options list filled for the tag and its
// selection put back, the lists updated, and the page counted open. Returns 1.
uint32_t JournalEntry__OnInit(JournalEntry_s* self, const JournalEntryInit_s* init) {
  self->optionMoved = 0;
  JournalPage_s* page = init->page;
  self->page = page;
  self->listsReady = page->focused;
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, u"text_EntryID", &self->entryIdText);  // 0x82153FF4
  uiXuiElementGetChildById(handle, u"text_InfoTitle", &self->infoTitleText);  // 0x82154010
  uiXuiElementGetChildById(handle, u"text_Info", &self->infoText);  // 0x82154030
  uiXuiElementGetChildById(handle, u"bg_Info", &self->infoBackground);  // 0x82154044
  uiXuiElementGetChildById(handle, u"text_LevelValue", &self->levelText);  // 0x82154054
  uiXuiElementGetChildById(handle, u"text_ValueValue", &self->valueText);  // 0x82154074
  uiXuiElementGetChildById(handle, u"control_EntryViewer", &self->entryViewer);  // 0x8214F43C
  uiXuiElementGetChildById(handle, u"control_EggViewer", &self->eggViewer);  // 0x82154094
  uiXuiElementGetChildById(handle, u"list_Options", &self->optionList);  // 0x821540B8
  uiXuiElementGetChildById(handle, u"list_Requirements", &self->reqsList);  // 0x821540D4
  uiXuiElementGetChildById(handle, u"button_Cursor", &self->cursorButton);  // 0x8214BEA4
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, u"text_LevelTitle", nullptr);  // 0x821540F8
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, u"text_ValueTitle", nullptr);  // 0x82154118
  const int32_t tagClass = support::supportPinataTagClassify(self->page->tag);
  if (tagClass == 0) {
    self->kind = 0;
  } else if (tagClass > 4 && tagClass <= 6) {
    self->kind = 1;
  } else {
    self->kind = 2;
  }
  JournalEntryOptionList_s* options = JournalEntryOptionList__GetObjectFromHandle(self->optionList);
  uiXuiReqsList_s* reqs = XuiClassPinataReqsList_c__GetObjectFromHandle(self->reqsList);
  JournalCursor_s* memory = New<JournalCursor_s>();
  self->cursor = memory != nullptr ? JournalCursor__JournalCursor(memory, self->cursorButton, JournalPageCursorData(self->page)) : nullptr;
  JournalAvatarViewer_s* viewerObject = JournalAvatarViewer__GetObjectFromHandle(self->entryViewer);
  uiXuiAvatarViewer_s* viewer = &viewerObject->viewer;
  XuiClassPinataAvatarViewer_c__ViewPinataObject(viewer, self->page->tag, 0, JournalEntry_meAvatarViewerCreatedAvatarCallback, self);
  const int32_t tag = self->page->tag;
  viewer->enableLighting = AutoStat(21, tag);
  uiXuiAvatarViewer_s* egg = &JournalAvatarViewer__GetObjectFromHandle(self->eggViewer)->viewer;
  stats::statsManagerUnit_s* statsUnit = stats::meLoadStats(self->page->tag);
  const stats::statsCommon_s* stats = JournalStatsOf(statsUnit);
  uiXuiTextElementSetText(self->entryIdText, pinataobj::pinataobjGetLocNameOfStats(stats));
  gl::glStringUnicodePrintf(uiTextBuffer(), kUiTextBufferSize, u"%d", stats::StatsRead<stats::statsCommon_s>(stats, [](const stats::statsCommon_s& s) { return s.pricing.price; }));  // 0x82134290
  uiXuiTextElementSetText(self->valueText, uiTextBuffer());
  gl::glStringUnicodePrintf(uiTextBuffer(), kUiTextBufferSize, u"%d", stats::StatsRead<stats::statsCommon_s>(stats, [](const stats::statsCommon_s& s) { return s.gameLevel; }) & 0xFFFF);
  uiXuiTextElementSetText(self->levelText, uiTextBuffer());
  const int32_t infoClass = support::supportPinataTagClassify(self->page->tag);
  const char* className = JournalClassSection(infoClass);
  char aid[128];
  stats::statsCommonGetJournalEntryLoctextAid(stats, aid);
  if (loc::locMainGetStringFromTag(aid, className, "info", uiTextBuffer(), kUiTextBufferSize) == 0) {  // 0x82131744
    gl::glStringUnicodePrintf(uiTextBuffer(), kUiTextBufferSize, u"");
  }
  uiSetText(self->infoText, uiTextBuffer());
  if (self->kind == 1) {
    // A plant: its seed in the egg viewer when it has a usable one, shaded until the player has seen it (auto stat 23).
    char* seedName = uiNameBuffer();
    seedName[0] = 0;
    libcmt::sprintf_s(seedName, kUiTextBufferSize, "supportPinataTag_Seed_%s", support::supportPinataTagGetShortestName(self->page->tag));  // 0x82154138
    const int32_t seed = support::supportPinataTagGetFromName(seedName);
    if (support::supportPinataTagIsUsable(seed) == 0) {
      HideEgg(self, egg);
    } else {
      ViewEgg(self, egg, seed);
      ShadeViewer(egg, AutoStat(23, seed) != 0);
    }
    // The plant itself shaded until the player has it (auto stat 13 for a class 5 plant, else 17).
    const int32_t plant = self->page->tag;
    const uint32_t stat = support::supportPinataTagClassify(plant) == 5 ? 13 : 17;
    ShadeViewer(viewer, AutoStat(stat, plant) != 0);
  } else if (self->kind == 0) {
    // An animal: its egg (stats +1640) in the egg viewer once the player has seen one (auto stat 5), and its three
    // variants kept; the requirements list shown.
    bool shown = false;
    if (AutoStat(5, self->page->tag) != 0) {
      stats::statsManagerUnit_s* eggUnit = stats::meLoadStats(self->page->tag);
      const int32_t eggTag = stats::StatsRead<stats::statsActorAnimal_s>(JournalStatsOf(eggUnit), [](const stats::statsActorAnimal_s& s) { return s.mateData.eggTag; });
      JournalReleaseStats(eggUnit);
      if (support::supportPinataTagIsUsable(eggTag) != 0 && eggTag != 1) {
        XuiClassPinataAvatarViewer_c__ViewPinataObject(egg, eggTag, 0, JournalEntry_meAvatarViewerCreatedAvatarCallback, self);
        egg->autoRotate = 1;
        egg->autoRotation = {0.0f, kOneDegree, 0.0f};
        shown = true;
      }
    }
    if (!shown) {
      HideEgg(self, egg);
    }
    for (uint32_t i = 0; i < kJournalEntryVariants; ++i) {
      self->variants[i] = stats::StatsRead<stats::statsActorAnimal_s>(stats, [i](const stats::statsActorAnimal_s& s) { return VariantColourDisplacement(s.evolve, i); });
    }
    uiXuiElementSetShow(reqs->hyper.list.handle, 1);
  }
  JournalReleaseStats(statsUnit);
  char staticAid[128];
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(&self->base, staticAid);
  uint8_t resourceAid[16] = {};
  asset::statsCommonGetStatsAidFromTag(staticAid, resourceAid);
  const uiXuiPackageFile_s* resource = uiXuiPackageManagerGetResource(self->base.scene.desc.package, resourceAid);
  const void* asset = resource != nullptr ? resource->data.get() : nullptr;
  options->textAsset = asset;
  options->kind = self->kind;
  options->tag = self->page->tag;
  if (static_cast<int32_t>(options->hyper.list.items->listSize) > 0) {
    XuiListDeleteItems(options->hyper.list.handle, 0, static_cast<int32_t>(options->hyper.list.items->listSize));
  }
  if (options->kind < 1) {
    JournalEntryOptionList___MePopulateWithAnimalOptions(options);
  } else if (options->kind == 1) {
    JournalEntryOptionList___MePopulateWithPlantOptions(options);
  }
  const uint32_t count = options->options.listSize;
  if (count != 0) {
    options->hyper.list.inserting = 1;
    XuiListInsertItems(options->hyper.list.handle, 0, static_cast<int32_t>(count));
    options->hyper.list.inserting = 0;
  }
  // The option the journal asked for (below 22) selected when the list has it.
  if (init->option < static_cast<int32_t>(kOptionCount)) {
    const uint32_t itemCount = static_cast<uint32_t>(options->hyper.list.vtable->getItemCount(options));
    for (uint32_t i = 0; i < itemCount; ++i) {
      if (static_cast<int32_t>(uiXuiListItemGetHyperUnit(JournalListItemAt(&options->hyper.list, i))->data.word) == init->option) {
        self->page->selection = static_cast<int32_t>(i);
        break;
      }
    }
  }
  RestoreList(self, &options->hyper, self->page->top, self->page->selection);
  JournalEntry__UpdateListsForSelectedOption(self, self->page->selection);
  RestoreList(self, &reqs->hyper, self->page->secondTop, self->page->secondSelection);
  JournalCountPageView();
  return 1;
}
DETIP_NATIVE(sub_826090E8, JournalEntry__OnInit);

}  // namespace detip::native::ui
