// ui_xui_ingame_journal_space, native: the journal's garden space page (a grid of 100 boxes showing how the garden's
// surface or its space is used, with a list to pick between the two) and the unlocked images page's set up, tick and
// tear down.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <string_view>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/budget/budget.h"
#include "game/cursor/cursor.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/loc/loc_detip.h"
#include "game/pinatabg/pinatabg.h"
#include "game/player/player.h"
#include "game/replay/replay.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_types.h"
#include "game/settings/settings_screen.h"
#include "game/stats/stats.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneSpace = 61;
constexpr int32_t kSceneImages = 69;
constexpr int32_t kSceneStateActive = 1;
constexpr uint32_t kGroundKind = 23;          // the garden's ground object: the background (objDefId 23), whose surface is a diggable surface instance
constexpr int32_t kEmptyBox = 1;              // the state of an empty box (and of a tag left out of the journal)
constexpr int32_t kLastBox = 99;              // boxes are filled while fewer than 99 are used
constexpr float kPercent = 100.0f;            // 0x8215C72C
constexpr double kJustUnderHalf = 0.49999999; // 0x821611A0, so the conversion rounds down
constexpr float kBoxStep = 0.01f;             // 0x820E62A4
constexpr double kBoxScale = 1.3f;            // 0x821300B0, the scale the cursor is wanted at over a box
constexpr uint32_t kAbilityOpen = 80;
constexpr uint32_t kActionOpen = 80;
constexpr uint32_t kActionBack = 81;
constexpr uint32_t kActionClose = 82;
constexpr uint32_t kActionForward = 117;
constexpr uint32_t kOpenPage = 22;
constexpr uint32_t kNoScene = 0xFFFFFFFFu;

// The surface states of the boxes, by coverage band.
constexpr int32_t kStateOutside = 673;
constexpr int32_t kStateHardSoil = 677;
constexpr int32_t kStateSoil = 664;
constexpr int32_t kStateWater = 675;
constexpr int32_t kStateGrass = 667;
constexpr int32_t kStateLongGrass = 669;
constexpr int32_t kStateSand = 665;
constexpr int32_t kStateSnow = 666;

// The unlocked images page's states and actions.
constexpr int32_t kImagesBuild = 1;
constexpr int32_t kImagesMarkNew = 2;
constexpr int32_t kImagesBrowse = 3;
constexpr int32_t kImagesOpen = 4;
constexpr int32_t kImagesShowing = 5;
constexpr int32_t kImagesClosed = 6;
constexpr uint32_t kSceneImage = 97;
constexpr uint32_t kStatImagesUnlocked = 9226;
constexpr uint32_t kActionSlot = 195;
constexpr uint32_t kActionTake = 199;
constexpr uint32_t kCounterSize = 32;

// The scene's loc text, its id asked for first.
const void* SceneLocText(uiXuiScenePinata_s* scene) {
  char aid[128];
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(scene, aid);
  return XuiClass_Scene_Pinata__GetStaticTextLoctext(scene->scene.desc.package, reinterpret_cast<const uint8_t*>(aid));
}

// The text of a loc tag ("text" mangled with `name`) of an open loc text asset, into the shared text buffer.
void LocTagText(const void* loc, const char* name) {
  char tag[256];
  loc::meMangleTagName("text", name, tag, sizeof(tag));  // 0x8210B468
  loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(loc), tag, uiTextBuffer(), kUiTextBufferSize, 0);
}

// The texture unit of a surface state.
Ptr<void>* StateTexture(JournalSpace_s* self, int32_t state) {
  return &self->textures[state - kJournalSpaceFirstState];
}

// The space view's icon of a tag: the icon of kIcons with the tag, or a new one with the unit of the tag's icon.
void* IconUnit(JournalSpace_s* self, const stats::statsCommon_s* stats) {
  ds::dsList2_s* icons = &self->icons;
  const int32_t tag = stats->ownTag;
  for (uint8_t* at = icons->base; at < icons->top.get(); at += icons->blockSize) {
    const JournalSpaceIcon_s* icon = reinterpret_cast<const JournalSpaceIcon_s*>(at);
    if (icon->tag == tag) {
      return icon->unit;
    }
  }
  JournalSpaceIcon_s* icon = static_cast<JournalSpaceIcon_s*>(ds::dsList2Insert(icons));
  icon->tag = tag;
  uint8_t aid[16] = {};
  stats::statsCommonGetIconAid(stats, aid);
  void* unit = asset::assetManOpen_821D1CD0(aid);
  icon->unit = unit;
  return unit;
}

// An unlocked image of the shared list.
JournalUnlockedImage_s* ImageAt(uint32_t index) {
  ds::dsList2_s* images = uiJournalGetImages();
  return reinterpret_cast<JournalUnlockedImage_s*>(images->base.get() + images->blockSize * index);
}

JournalUnlockedImagesList_s* ImagesList(JournalUnlockedImages_s* self, uint32_t index) {
  return JournalUnlockedImagesList__GetObjectFromHandle(self->lists[index]);
}

// The inlined _MeSetState for a state that opens nothing: leaving state 5 enables the current list again.
void SetImagesState(JournalUnlockedImages_s* self, int32_t state) {
  const int32_t current = self->state;
  if (current == state) {
    return;
  }
  if (current == kImagesShowing) {
    uiXuiControlSetEnable(ImagesList(self, self->currentList)->hyper.list.handle, 1);
  }
  self->state = state;
}

// The page's back and forward buttons and the journal's page buttons disabled, the page buttons hidden.
void DisableNavigation(JournalUnlockedImages_s* self) {
  uiXuiControlSetEnable(self->prevButton, 0);
  uiXuiControlSetEnable(self->nextButton, 0);
  const JournalNavigation_s* navigation = self->page->navigation;
  uiXuiControlSetEnable(navigation->prevButton, 0);
  uiXuiElementSetShow(navigation->prevButton, 0);
  navigation = self->page->navigation;
  uiXuiControlSetEnable(navigation->nextButton, 0);
  uiXuiElementSetShow(navigation->nextButton, 0);
}

// The cursor lit or dimmed.
void LightCursor(JournalCursor_s* cursor, int32_t lit) {
  cursor->lit = static_cast<uint32_t>(lit);
  cursor->wantedOpacity = lit != 0 ? kJournalCursorLit : kJournalCursorDimmed;
}

// The main garden cursor's camera tool opened (after the journal closed for a photo).
void OpenCameraTool() {
  cursor::cursorInst_s* cursor = GardenCursor(garden::gardenMainGetTopMostGardenScene(), 0);
  if (cursor != nullptr) {
    cursor::cursorInstOpenToolEx(cursor, 7, 58, 1, nullptr, 0);
  }
}

// The image scene's init data (scene 97, 48 bytes): told the image picked, the page, and the place of the image.
using JournalImageChosenFunc = void (*)(JournalUnlockedImages_s* page, int32_t image);
struct JournalImageSceneInit_s {
  Fn<JournalImageChosenFunc> chosen;     // +0x00
  Ptr<JournalUnlockedImages_s> page;     // +0x04
  uint32_t unknown_08;
  uint32_t unknown_0C;
  uint32_t position;                     // +0x10
  uint32_t unknown_14[7];
};

// State 1: the unlocked images listed (the image book's existing images, by index), sorted, the lists filled; then
// state 2.
void TickBuild(JournalUnlockedImages_s* self) {
  DisableNavigation(self);
  const support::supportPinataSaveGameImageList_s* book = *uiJournalGetImageBook();
  const uint32_t unlocked = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatImagesUnlocked, player::playerInstGetLocalPlayer());
  const uint32_t count = book->miscCount + unlocked;
  ds::dsList2_s* images = uiJournalGetImages();
  if (count != 0) {
    ds::dsList2ConstructX(images, sizeof(JournalUnlockedImage_s), static_cast<int32_t>(count), 0);
    for (uint32_t index = 0; index < support::kSaveGameImages; ++index) {
      if ((*uiJournalGetImageBook())->images[index].exists != 0) {
        JournalUnlockedImage_s* image = static_cast<JournalUnlockedImage_s*>(ds::dsList2InsertAndClear(images));
        image->seen = 0;
        image->index = static_cast<int32_t>(index);
      }
    }
  }
  if (images->top.get() > images->base.get()) {
    std::qsort(images->base.get(), images->listSize, images->blockSize, support::supportPinataTagGroup_meCompareByWeight);
  }
  JournalUnlockedImages__MeFillLists(self);
  SetImagesState(self, kImagesMarkNew);
}

// State 2: the next image of the page not seen yet (from the end when the page is past the one last looked at) gets
// its thumbnail and counter in its list item and is marked seen; with none left the current list is focused at its
// first item and the page is browsed (state 3).
void TickMarkNew(JournalUnlockedImages_s* self) {
  char16_t text[kCounterSize] = {};
  ds::dsList2_s* images = uiJournalGetImages();
  const uint32_t total = images->listSize;
  const int32_t first = self->page->top;
  const bool backwards = first > *uiJournalGetLastSeenFirstImage();
  uint32_t end = static_cast<uint32_t>(first) + kJournalImagesPerPage;
  end = std::min(end, total);
  uint32_t index = static_cast<uint32_t>(first);
  uint32_t stop = end;
  if (backwards) {
    index = end - 1;
    stop = static_cast<uint32_t>(first) - 1;
  }
  JournalUnlockedImage_s* found = nullptr;
  uint32_t foundIndex = 0;
  for (; index != stop && found == nullptr; index += backwards ? 0xFFFFFFFFu : 1u) {
    JournalUnlockedImage_s* image = ImageAt(index);
    if (image->seen == 0) {
      found = image;
      foundIndex = index;
    }
  }
  if (found == nullptr) {
    uiXuiElementSetFocus(self->lists[self->currentList], self->base.scene.user);
    XuiContainerSetCurSel(self->lists[self->currentList], 0);
    SetImagesState(self, kImagesBrowse);
    return;
  }
  JournalUnlockedImagesList_s* list = ImagesList(self, (foundIndex & 3) >= 2 ? 1 : 0);
  uiXuiListItem_s* item = JournalListItemAt(&list->hyper.list, foundIndex & 1);
  uiXuiHyperListUnit_s* kept = uiXuiListItemGetHyperUnit(item);
  uiXuiClassListItemKill(item);
  uint8_t thumb[8] = {};
  support::supportPinataSaveGameGetEntryPair((*uiJournalGetImageBook())->images, found->index, nullptr, thumb);
  uiXuiClassListItemSetImage(item, 0, thumb);
  gl::glStringUnicodePrintf(text, kCounterSize, u"%i/%i", foundIndex + 1, images->listSize);  // 0x82154FFC
  uiXuiClassListItemSetText(item, 0, text);
  uiXuiListItemSetHyperUnit(item, kept);
  found->seen = 1;
  DisableNavigation(self);
}

// State 4: the selected image opened in its own scene (97, which reports its pick through SetPendingImage) and shown
// large with its thumbnail when both are there; then state 5.
void TickOpen(JournalUnlockedImages_s* self) {
  JournalUnlockedImagesList_s* list = ImagesList(self, self->currentList);
  const uint32_t selection = static_cast<uint32_t>(XuiContainerGetCurSel(list->hyper.list.handle));
  const uint32_t position = self->currentList * 2 + selection;
  DisableNavigation(self);
  JournalImageSceneInit_s init = {};
  init.chosen = JournalUnlockedImages__SetPendingImage;
  init.page = self;
  init.position = position;
  self->imageScene = uiXuiSystemOpenScene(self->base.scene.system, kSceneImage, &init, uiSystemInstGetUserIndex(), self, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
  void* image = self->image;
  void* thumb = self->thumbs[position];
  const uiXuiHandle large = uiJournalLargePhotoGetElement(1);
  const uiXuiHandle small = uiJournalLargePhotoGetElement(0);
  uiXuiSystemImageElementSetTexture(large, image);
  uiXuiSystemImageElementSetTexture(small, thumb);
  const uint32_t show = image != nullptr && thumb != nullptr ? 1 : 0;
  uiXuiElementSetShow(uiJournalLargePhotoGetElement(1), show);
  uiXuiElementSetShow(uiJournalLargePhotoGetElement(0), show);
  if (self->state != kImagesShowing) {
    self->state = kImagesShowing;
  }
}

// State 5: once the image scene has closed, the image and the thumbnail let go, then by the pick: 1 closes the journal
// and opens the main garden cursor's camera tool, 2 closes the journal (both state 6), else back to browsing (state 3).
void TickShowing(JournalUnlockedImages_s* self) {
  JournalUnlockedImagesList_s* list = ImagesList(self, self->currentList);
  const uint32_t selection = static_cast<uint32_t>(XuiContainerGetCurSel(list->hyper.list.handle));
  const uint32_t position = self->currentList * 2 + selection;
  DisableNavigation(self);
  if (self->imageScene != kNoScene) {
    return;
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(self->image));
  self->image = nullptr;
  asset::assetManCloseUnitX(asset::meFindUnitByData(self->thumbs[position]));
  self->thumbs[position] = nullptr;
  if (self->pendingImage == 1) {
    JournalCloseFromPage(&self->base);
    OpenCameraTool();
    SetImagesState(self, kImagesClosed);
  } else if (self->pendingImage == 2) {
    JournalCloseFromPage(&self->base);
    SetImagesState(self, kImagesClosed);
  } else {
    SetImagesState(self, kImagesBrowse);
  }
}

// ---- Native only: the budget's lines in place of the box grid (docs/native_budget.md 10) ----
//
// The Space option shows the garden budget's view (game/budget, BudgetView) as up to three lines on the right page, each
// a label and a bar whose sections are the boxes themselves: moved and sized into the bars, each coloured by an
// XuiFigure child, their navigation set along and between the lines. The Surface option puts the boxes' scene layout
// back. Because the sections stay the boxes, the cursor, the box number read from an id and action 80 (a box's state is
// the tag its page opens) work as the grid's did. The page no longer calls _MeShowSpaceData, so it writes nothing to the
// budget. A third option opens the PC settings at the Budgets page.

// The options: the surface, the space, and the PC settings' Budgets page (native).
constexpr uint32_t kOptionSurface = 0;
constexpr uint32_t kOptionSpace = 1;
constexpr uint32_t kOptionBudgets = 2;
constexpr int32_t kOptionCount = 3;

// The lines on the right page (708 to 1228 across, 94 to 620 down): a label over a bar 520 units long, a section per box.
constexpr uint32_t kLines = 3;
constexpr uint32_t kSectionsPerLine = 24;
constexpr float kBarLeft = 708.0f;
constexpr float kBarWidth = 520.0f;
constexpr float kFirstLineTop = 104.0f;
constexpr float kLineStep = 168.0f;
constexpr float kLabelHeight = 44.0f;
constexpr float kBarTop = 50.0f;      // the bar below its line's top
constexpr float kBarHeight = 64.0f;
constexpr float kFrameWidth = 3.0f;
constexpr float kMarkWidth = 3.0f;
constexpr float kMarkDash = 6.0f;
constexpr uint32_t kMarkDashes = 5;
constexpr float kNarrowestSection = 6.0f;

// The book's colours (ARGB): its ink, the paper the free part of a bar shows, and how far a section's colour is toned
// toward the paper.
constexpr uint32_t kInkArgb = 0xFF2A2218u;
constexpr uint32_t kPaperArgb = 0xFFF4EAD0u;
constexpr uint32_t kToneTowardPaper = 64;  // of 256

// XUI's navigation directions.
constexpr uint32_t kNavUp = 0;
constexpr uint32_t kNavDown = 1;
constexpr uint32_t kNavLeft = 2;
constexpr uint32_t kNavRight = 3;

// A box's layout in the scene, kept to put back for the Surface option.
struct BoxLayout {
  ml::mlVec position{};
  float width = 0.0f;
  float height = 0.0f;
  std::array<std::u16string, 4> navigation;
};

// What a section box stands for, for the left page's info texts.
struct BoxSection {
  bool shown = false;
  std::string name;
  std::string kind;
  std::string points;
  std::string percent;
  std::string_view line;
  std::string_view unit;
  bool opens = false;
};

// One line's parts made in code: its label, the four edges of its frame, its free part and the dashes of its refusal
// mark.
struct LineParts {
  uiXuiHandle label = 0;
  std::array<uiXuiHandle, 4> frame{};
  uiXuiHandle free = 0;
  std::array<uiXuiHandle, kMarkDashes> mark{};
};

struct NativeLayout {
  std::array<BoxLayout, kJournalSpaceBoxes> kept;
  std::array<uiXuiHandle, kJournalSpaceBoxes> colours{};
  std::array<BoxSection, kJournalSpaceBoxes> sections;
  std::array<LineParts, kLines> lines;
  uiXuiHandle parent = 0;
  uiXuiHandle infoTitle = 0;
  bool showingLines = false;
};

// The layout of each open space page (one at a time, but kept by page all the same).
std::map<const JournalSpace_s*, NativeLayout>& Layouts() {
  static std::map<const JournalSpace_s*, NativeLayout> layouts;
  return layouts;
}

// A view colour (ImGui's packing, 0xAABBGGRR) as ARGB, toned toward the book's paper.
uint32_t BookColour(uint32_t abgr) {
  const uint32_t paper[3] = {(kPaperArgb >> 16) & 0xFF, (kPaperArgb >> 8) & 0xFF, kPaperArgb & 0xFF};
  const uint32_t colour[3] = {abgr & 0xFF, (abgr >> 8) & 0xFF, (abgr >> 16) & 0xFF};
  uint32_t argb = 0xFF000000u;
  for (uint32_t channel = 0; channel < 3; ++channel) {
    const uint32_t toned = (colour[channel] * (256 - kToneTowardPaper) + paper[channel] * kToneTowardPaper) >> 8;
    argb |= toned << (16 - channel * 8);
  }
  return argb;
}

// A figure made under a parent, filled with a colour.
uiXuiHandle MakeFigure(uiXuiHandle parent, uint32_t argb) {
  uiXuiHandle figure = 0;
  if (uiXuiCreateObject(u"XuiFigure", &figure) < 0 || figure == 0) {
    return 0;
  }
  uiXuiElementAddChild(parent, figure);
  uiXuiFigureSetFillColour(figure, argb);
  uiXuiElementSetShow(figure, 0);
  return figure;
}

void Place(uiXuiHandle element, float x, float y, float width, float height) {
  const ml::mlVec position{x, y, 0.0f};
  uiXuiElementSetPosition(element, &position);
  uiXuiElementSetBounds(element, width, height);
}

std::u16string BoxId(uint32_t box) {
  return u"box_" + loc::locDetipUtf16(std::to_string(box));
}

std::string_view Text(std::string_view key) {
  return loc::locDetipText(key);
}

std::string_view KindText(budget::OwnerKind kind) {
  switch (kind) {
    case budget::OwnerKind::kPinata:
      return Text("budget.kind.pinata");
    case budget::OwnerKind::kPlant:
      return Text("budget.kind.plant");
    case budget::OwnerKind::kBuilding:
      return Text("budget.kind.building");
    case budget::OwnerKind::kDecoration:
      return Text("budget.kind.decoration");
    case budget::OwnerKind::kAccessory:
      return Text("budget.kind.accessory");
    case budget::OwnerKind::kItem:
    case budget::OwnerKind::kInCrate:
    case budget::OwnerKind::kComing:
    case budget::OwnerKind::kOther:
      break;
  }
  return Text("budget.kind.item");
}

// At OnInit: each box's scene layout kept, a colour figure made in it, and each line's label, frame, free part and
// refusal mark made beside the boxes, all hidden until the Space option shows them.
void MakeNativeLayout(JournalSpace_s* self) {
  NativeLayout& layout = Layouts()[self];
  uiXuiElementGetParent(self->boxes[0].handle, &layout.parent);
  uiXuiElementGetChildById(self->base.scene.handle, u"text_InfoTitle", &layout.infoTitle);
  for (uint32_t box = 0; box < kJournalSpaceBoxes; ++box) {
    const uiXuiHandle handle = self->boxes[box].handle;
    BoxLayout& kept = layout.kept[box];
    uiXuiElementGetPosition(handle, &kept.position);
    uiXuiElementGetBounds(handle, &kept.width, &kept.height);
    for (uint32_t direction = 0; direction < 4; ++direction) {
      kept.navigation[direction] = uiXuiControlGetNavigationPath(handle, direction);
    }
    layout.colours[box] = MakeFigure(handle, kPaperArgb);
  }
  for (LineParts& line : layout.lines) {
    if (uiXuiCreateObject(u"XuiText", &line.label) >= 0 && line.label != 0) {
      uiXuiElementAddChild(layout.parent, line.label);
      uiXuiElementSetShow(line.label, 0);
    }
    for (uiXuiHandle& edge : line.frame) {
      edge = MakeFigure(layout.parent, kInkArgb);
    }
    line.free = MakeFigure(layout.parent, kPaperArgb);
    for (uiXuiHandle& dash : line.mark) {
      dash = MakeFigure(layout.parent, kInkArgb);
    }
  }
}

void ShowLineParts(NativeLayout& layout, bool show) {
  for (LineParts& line : layout.lines) {
    uiXuiElementSetShow(line.label, show ? 1 : 0);
    for (const uiXuiHandle edge : line.frame) {
      uiXuiElementSetShow(edge, show ? 1 : 0);
    }
    uiXuiElementSetShow(line.free, show ? 1 : 0);
    for (const uiXuiHandle dash : line.mark) {
      uiXuiElementSetShow(dash, show ? 1 : 0);
    }
  }
}

// The Surface option: the boxes' scene layout and navigation back, their colours and the lines' parts hidden.
void ShowGrid(JournalSpace_s* self) {
  const auto found = Layouts().find(self);
  if (found == Layouts().end() || !found->second.showingLines) {
    return;
  }
  NativeLayout& layout = found->second;
  for (uint32_t box = 0; box < kJournalSpaceBoxes; ++box) {
    const uiXuiHandle handle = self->boxes[box].handle;
    const BoxLayout& kept = layout.kept[box];
    uiXuiElementSetPosition(handle, &kept.position);
    uiXuiElementSetBounds(handle, kept.width, kept.height);
    for (uint32_t direction = 0; direction < 4; ++direction) {
      uiXuiControlSetNavigation(handle, direction, kept.navigation[direction].c_str());
    }
    uiXuiElementSetShow(handle, 1);
    uiXuiElementSetShow(layout.colours[box], 0);
    layout.sections[box] = BoxSection{};
  }
  ShowLineParts(layout, false);
  layout.showingLines = false;
}

// The box nearest across (by its middle) of a line's boxes, for up and down.
uint32_t NearestAcross(const std::vector<std::pair<uint32_t, float>>& line, float middle) {
  uint32_t best = line.front().first;
  float distance = 1e9f;
  for (const auto& [box, at] : line) {
    if (std::abs(at - middle) < distance) {
      distance = std::abs(at - middle);
      best = box;
    }
  }
  return best;
}

// The Space option: the budget's lines laid out from the boxes (10.2).
void ShowBudgetLines(JournalSpace_s* self) {
  const auto found = Layouts().find(self);
  if (found == Layouts().end()) {
    return;
  }
  NativeLayout& layout = found->second;
  const budget::View& view = budget::BudgetView(kSectionsPerLine);
  std::array<std::vector<std::pair<uint32_t, float>>, kLines> placed;
  std::vector<bool> used(kJournalSpaceBoxes, false);
  for (uint32_t index = 0; index < kLines; ++index) {
    LineParts& parts = layout.lines[index];
    const bool hasLine = index < view.lines.size();
    const float top = kFirstLineTop + kLineStep * static_cast<float>(index);
    const float barTop = top + kBarTop;
    uiXuiElementSetShow(parts.label, hasLine ? 1 : 0);
    for (const uiXuiHandle edge : parts.frame) {
      uiXuiElementSetShow(edge, hasLine ? 1 : 0);
    }
    uiXuiElementSetShow(parts.free, hasLine ? 1 : 0);
    for (const uiXuiHandle dash : parts.mark) {
      uiXuiElementSetShow(dash, 0);
    }
    if (!hasLine) {
      continue;
    }
    const budget::Line& line = view.lines[index];
    const std::string label = line.capacity != 0 ? loc::locDetipFormat("budget.journal.line", {line.label, std::to_string(budget::LinePercent(line))}) : std::string(line.label);
    Place(parts.label, kBarLeft, top, kBarWidth, kLabelHeight);
    uiXuiTextElementSetText(parts.label, loc::locDetipUtf16(label).c_str());
    Place(parts.frame[0], kBarLeft - kFrameWidth, barTop - kFrameWidth, kBarWidth + kFrameWidth * 2.0f, kFrameWidth);
    Place(parts.frame[1], kBarLeft - kFrameWidth, barTop + kBarHeight, kBarWidth + kFrameWidth * 2.0f, kFrameWidth);
    Place(parts.frame[2], kBarLeft - kFrameWidth, barTop, kFrameWidth, kBarHeight);
    Place(parts.frame[3], kBarLeft + kBarWidth, barTop, kFrameWidth, kBarHeight);
    const double scale = line.capacity != 0 ? static_cast<double>(line.capacity) : static_cast<double>(line.used) * 1.25;
    float x = kBarLeft;
    for (size_t at = 0; at < line.sections.size() && at < kSectionsPerLine; ++at) {
      const budget::Section& section = line.sections[at];
      const uint32_t box = index * kSectionsPerLine + static_cast<uint32_t>(at);
      const float width = std::max(kNarrowestSection, static_cast<float>(scale > 0.0 ? section.points / scale * kBarWidth : 0.0));
      const float right = std::min(kBarLeft + kBarWidth, x + width);
      const uiXuiHandle handle = self->boxes[box].handle;
      Place(handle, x, barTop, std::max(1.0f, right - x), kBarHeight);
      uiXuiElementSetShow(handle, 1);
      uiXuiSystemControlSetTexture_Obj(handle, self->blankTexture);
      Place(layout.colours[box], 0.0f, 0.0f, std::max(1.0f, right - x), kBarHeight);
      uiXuiFigureSetFillColour(layout.colours[box], BookColour(section.colour));
      uiXuiElementSetShow(layout.colours[box], 1);
      self->boxes[box].state = section.tag != 0 && section.count >= 1 && section.largest.empty() ? section.tag : kEmptyBox;
      BoxSection& info = layout.sections[box];
      info.shown = true;
      info.name = section.name;
      info.kind = std::string(KindText(section.kind));
      info.points = std::to_string(section.points);
      const uint64_t whole = line.capacity != 0 ? line.capacity : line.used;
      info.percent = std::to_string(whole != 0 ? (section.points * 100 + whole / 2) / whole : 0);
      info.line = line.label;
      info.unit = line.unit;
      info.opens = self->boxes[box].state != kEmptyBox;
      placed[index].emplace_back(box, (x + right) * 0.5f);
      used[box] = true;
      x = right;
    }
    Place(parts.free, x, barTop, std::max(0.0f, kBarLeft + kBarWidth - x), kBarHeight);
    uiXuiElementSetShow(parts.free, x < kBarLeft + kBarWidth ? 1 : 0);
    if (line.capacity != 0) {
      const float mark = kBarLeft + static_cast<float>(static_cast<double>(line.refuseAt) / scale) * kBarWidth;
      const float step = kBarHeight / static_cast<float>(kMarkDashes);
      for (uint32_t dash = 0; dash < kMarkDashes; ++dash) {
        Place(parts.mark[dash], mark - kMarkWidth * 0.5f, barTop + step * static_cast<float>(dash) + (step - kMarkDash) * 0.5f, kMarkWidth, kMarkDash);
        uiXuiElementSetShow(parts.mark[dash], 1);
      }
    }
  }
  // The boxes no line uses are hidden; the sections' navigation runs along each line and to the nearest across.
  for (uint32_t box = 0; box < kJournalSpaceBoxes; ++box) {
    if (!used[box]) {
      uiXuiElementSetShow(self->boxes[box].handle, 0);
      uiXuiElementSetShow(layout.colours[box], 0);
      self->boxes[box].state = kEmptyBox;
      layout.sections[box] = BoxSection{};
    }
  }
  std::vector<uint32_t> lines;
  for (uint32_t index = 0; index < kLines; ++index) {
    if (!placed[index].empty()) {
      lines.push_back(index);
    }
  }
  for (size_t at = 0; at < lines.size(); ++at) {
    const auto& line = placed[lines[at]];
    for (size_t index = 0; index < line.size(); ++index) {
      const uiXuiHandle handle = self->boxes[line[index].first].handle;
      const std::u16string left = index > 0 ? BoxId(line[index - 1].first) : (at == 0 ? std::u16string(u"list_Options") : std::u16string());
      const std::u16string right = index + 1 < line.size() ? BoxId(line[index + 1].first) : std::u16string();
      const std::u16string up = at > 0 ? BoxId(NearestAcross(placed[lines[at - 1]], line[index].second)) : std::u16string();
      const std::u16string down = at + 1 < lines.size() ? BoxId(NearestAcross(placed[lines[at + 1]], line[index].second)) : std::u16string();
      uiXuiControlSetNavigation(handle, kNavLeft, left.c_str());
      uiXuiControlSetNavigation(handle, kNavRight, right.c_str());
      uiXuiControlSetNavigation(handle, kNavUp, up.c_str());
      uiXuiControlSetNavigation(handle, kNavDown, down.c_str());
    }
  }
  layout.showingLines = true;
}

// The left page's info title and text for a section box: its name, then its kind, points and share, and whether A
// opens its page.
void ShowSectionInfo(JournalSpace_s* self, uint32_t box) {
  const auto found = Layouts().find(self);
  if (found == Layouts().end() || !found->second.showingLines || box >= kJournalSpaceBoxes || !found->second.sections[box].shown) {
    return;
  }
  const BoxSection& info = found->second.sections[box];
  if (found->second.infoTitle != 0) {
    uiSetText(found->second.infoTitle, loc::locDetipUtf16(info.name).c_str());
  }
  std::string text = loc::locDetipFormat("budget.journal.section", {info.kind, info.points, info.unit, info.percent, info.line});
  if (info.opens) {
    text += " ";
    text += Text("budget.journal.opens");
  }
  uiSetText(self->infoText, loc::locDetipUtf16(text).c_str());
}

// The space list's vtable (vtbl_JournalSpaceList, 0x82155508).
const uiXuiHyperListFuncs_s* JournalSpaceListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = NewHyperListFuncs();
    funcs->list.deletingDestructor = HistoryAnimal_List_Events__ScalarDeletingDestructor;
    funcs->list.getItemCount = +[](void* self) { return JournalSpaceList__GetItemCount(static_cast<JournalSpaceList_s*>(self)); };
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return JournalSpaceList___MeInitHyperListUnit(static_cast<JournalSpaceList_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// The space page's vtable (vtbl_JournalSpace, 0x82155468).
const uiXuiSceneFuncs_s* JournalSpaceGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    SetJournalPageSlots(funcs);
    funcs->impl.dispatchMessageMap = JournalSpace__DispatchMessageMap;
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return JournalSpace__OnInit(reinterpret_cast<JournalSpace_s*>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { JournalSpace__OnDestroy(reinterpret_cast<JournalSpace_s*>(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, float seconds) { JournalSpace__OnTick(reinterpret_cast<JournalSpace_s*>(scene), seconds); };
    funcs->onOpenStart = +[](uiXuiScene_s* scene) { JournalSpace__OnOpenShow(reinterpret_cast<JournalSpace_s*>(scene)); };
    funcs->onControlNavigate = +[](uiXuiScene_s* scene, uiXuiHandle target, [[maybe_unused]] uiXuiHandle control) { return JournalSpace__OnControlNavigate(reinterpret_cast<JournalSpace_s*>(scene), target); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalSpace__GameMessageHandler(reinterpret_cast<JournalSpace_s*>(scene), msg); };
    return funcs;
  }();
  return table;
}

// The unlocked images list's vtable (0x82155668).
const uiXuiHyperListFuncs_s* JournalUnlockedImagesListGetFuncs() {
  static const uiXuiHyperListFuncs_s* const table = [] {
    uiXuiHyperListFuncs_s* funcs = NewHyperListFuncs();
    funcs->list.deletingDestructor = JournalContents__ListScalarDeletingDestructor;
    funcs->list.getItemCount = AwardList__GetItemCount;
    funcs->initHyperListUnit = +[](void* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return JournalUnlockedImagesList___MeInitHyperListUnit(static_cast<JournalUnlockedImagesList_s*>(self), unit, item, index); };
    return funcs;
  }();
  return table;
}

// The unlocked images page's vtable (0x821555C8): the residents' message map and control navigation, and the player
// photos' selection change in its own slot (+156).
const JournalPageFuncs_s* JournalUnlockedImagesGetFuncs() {
  static const JournalPageFuncs_s* const table = [] {
    JournalPageFuncs_s* funcs = NewSceneFuncs<JournalPageFuncs_s>();
    SetJournalPageSlots(&funcs->scene);
    funcs->scene.impl.dispatchMessageMap = JournalResidents__DispatchMessageMap;
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return JournalUnlockedImages__OnInit(reinterpret_cast<JournalUnlockedImages_s*>(scene), static_cast<const JournalPageInit_s*>(init)); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { JournalUnlockedImages__OnDestroy(reinterpret_cast<JournalUnlockedImages_s*>(scene)); };
    funcs->scene.onTick = +[](uiXuiScene_s* scene, float seconds) { JournalUnlockedImages__OnTick(reinterpret_cast<JournalUnlockedImages_s*>(scene), seconds); };
    funcs->scene.onOpenStart = +[](uiXuiScene_s* scene) { JournalUnlockedImages__OnOpenShow(reinterpret_cast<JournalUnlockedImages_s*>(scene)); };
    funcs->scene.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) { return JournalUnlockedImages__OnPressing(reinterpret_cast<JournalUnlockedImages_s*>(scene), object, key); };
    funcs->scene.onControlNavigate = JournalResidents__OnControlNavigate;
    funcs->scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalUnlockedImages__GameMessageHandler(reinterpret_cast<JournalUnlockedImages_s*>(scene), msg); };
    funcs->onNotifySelChanged = JournalPlayerPhotos__OnNotifySelChanged;
    return funcs;
  }();
  return table;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// JournalSpaceList.

// JournalSpaceList::GetObjectFromHandle(handle): the list object of a handle.
JournalSpaceList_s* JournalSpaceList__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOf<JournalSpaceList_s>(handle);
}
DETIP_NATIVE(sub_82617018, JournalSpaceList__GetObjectFromHandle);

// JournalSpaceList::CreateInstance(handle, out): a new list with its entry text id. S_OK, or E_OUTOFMEMORY.
int32_t JournalSpaceList__CreateInstance(uiXuiHandle object, void** out) {
  JournalSpaceList_s* list = NewSceneInstance<JournalSpaceList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &JournalSpaceListGetFuncs()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, kHyperListEntryNameChars, u"NEW_journal_reqs_entry", 31);  // 0x8214B564
  return BindJournalInstance(&list->hyper.list.handle, list, object, out);
}
DETIP_NATIVE(sub_82617090, JournalSpaceList__CreateInstance);

// JournalSpaceList::_MeInitHyperListUnit(this, unit, item, index): the item of an option (0 the surface, 1 the space,
// natively 2 the PC settings' Budgets page): its loc text as html text, and the unit made selectable without a link.
// Returns 1.
uint32_t JournalSpaceList___MeInitHyperListUnit(JournalSpaceList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(self->hyper.list.handle, &parent);
  JournalSpace_s* page = JournalSpace__GetObjectFromHandle(parent);
  if (index == kOptionBudgets) {
    // Native only: the option's text is the program's own (game/loc/loc_detip.h).
    const std::u16string text = loc::locDetipUtf16(Text("budget.journal.option"));
    libcmt::wcsncpy_s(uiTextBuffer(), kUiTextBufferSize, text.c_str(), text.size());
  } else {
    const void* loc = SceneLocText(&page->base);
    LocTagText(loc, index == 0 ? "listitem_surface" : "listitem_space");  // 0x82155444, 0x82155458
  }
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, uiTextBuffer(), 0, 0, 8, 0);
  JournalSetUnitLink(unit, 0, 1, 0);
  return 1;
}
DETIP_NATIVE(sub_82618040, JournalSpaceList___MeInitHyperListUnit);

// JournalSpaceList::GetItemCount(this): the two options, and natively a third, the PC settings' Budgets page.
int32_t JournalSpaceList__GetItemCount([[maybe_unused]] JournalSpaceList_s* self) {
  return kOptionCount;
}
DETIP_NATIVE(sub_82618158, JournalSpaceList__GetItemCount);

// ---------------------------------------------------------------------------------------------------------------------
// JournalSpace.

// JournalSpace::GetObjectFromHandle(handle): the space page of a handle.
JournalSpace_s* JournalSpace__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOf<JournalSpace_s>(handle);
}
DETIP_NATIVE(sub_82616E68, JournalSpace__GetObjectFromHandle);

// JournalSpace::CreateInstance(handle, out): a new space page (scene 61). S_OK, or E_OUTOFMEMORY.
int32_t JournalSpace__CreateInstance(uiXuiHandle object, void** out) {
  JournalSpace_s* space = NewSceneInstance<JournalSpace_s>(out);
  if (space == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&space->base, kSceneSpace);
  space->base.scene.vtable = JournalSpaceGetFuncs();
  space->list = 0;
  space->cursorButton = 0;
  space->infoText = 0;
  space->cursor = nullptr;
  space->page = nullptr;
  return BindSceneInstance(&space->base, object, out);
}
DETIP_NATIVE(sub_82616EE0, JournalSpace__CreateInstance);

// JournalSpace::DispatchMessageMap(this, msg): a selection change of the options list, with the focus, shows the chosen
// option and keeps it in the page (no box focused); the rest goes to XuiClass_Scene.
int32_t JournalSpace__DispatchMessageMap(void* instance, uiXuiMessage_s* msg) {
  JournalSpace_s* self = static_cast<JournalSpace_s*>(instance);
  if (msg->id == kXmNotify) {
    const uiXuiNotify_s* notify = static_cast<const uiXuiNotify_s*>(msg->data.get());
    if (notify->action == kXuiNotifySelChanged) {
      if (self->focused != 0 && notify->source == self->list) {
        const int32_t option = XuiContainerGetCurSel(self->list);
        if (option != -1) {
          JournalSpace___MeShowOptionStuff(self, static_cast<uint32_t>(option));
          self->page->selection = option;
          self->page->second = 0;
        }
      }
      return 0;
    }
  }
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_82616F68, JournalSpace__DispatchMessageMap);

// JournalSpace::OnInit(this, init): the page of the entry in the init data: the texture units cleared, the icon list
// made, the blank texture opened, the texts, cursor (dimmed without the focus), options list and the 100 boxes found
// (each empty), the option shown and the titles set, and the page view counted. Returns 1.
uint32_t JournalSpace__OnInit(JournalSpace_s* self, const JournalPageInit_s* init) {
  JournalPage_s* page = init->page;
  self->page = page;
  self->focused = page->focused;
  for (Ptr<void>& texture : self->textures) {
    texture = nullptr;
  }
  ds::dsList2ConstructX(&self->icons, sizeof(JournalSpaceIcon_s), 4, 0);
  char aid[128];
  game::gameAssetRefGetAidString("gardenspace_blanktex", aid);  // 0x82155400
  self->blankTexture = asset::assetManOpen(aid);
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, u"text_Info", &self->infoText);  // 0x82154030
  uiXuiElementGetChildById(handle, u"button_Cursor", &self->cursorButton);  // 0x8214BEA4
  JournalCursor_s* cursor = New<JournalCursor_s>();
  if (cursor != nullptr) {
    cursor = JournalCursor__JournalCursor(cursor, self->cursorButton, JournalPageCursorData(self->page));
  }
  self->cursor = cursor;
  LightCursor(cursor, self->focused);
  uiXuiElementGetChildById(self->base.scene.handle, u"list_Options", &self->list);  // 0x821540B8
  char16_t* text = uiTextBuffer();
  for (uint32_t box = 0; box < kJournalSpaceBoxes; ++box) {
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"box_%i", box);  // 0x82155418
    uiXuiElementGetChildById(self->base.scene.handle, text, &self->boxes[box].handle);
    self->boxes[box].state = kEmptyBox;
  }
  MakeNativeLayout(self);  // native only: the budget's lines (docs/native_budget.md 10.4)
  JournalSpaceList_s* list = JournalSpaceList__GetObjectFromHandle(self->list);
  list->hyper.selectionChanged = JournalSpace_meSelectionChangeCallback;
  XuiContainerSetCurSel(list->hyper.list.handle, self->page->selection);
  list->hyper.list.locked = self->focused == 0 ? 1 : 0;
  JournalSpace___MeShowOptionStuff(self, static_cast<uint32_t>(self->page->selection));
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, u"text_Title", nullptr);  // 0x8214C138
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, u"text_InfoTitle", nullptr);  // 0x82154010
  JournalCountPageView();
  return 1;
}
DETIP_NATIVE(sub_82617128, JournalSpace__OnInit);

// JournalSpace::OnOpenShow(this): the scene shown and the options list focused; when the page had a box focused, that
// box is focused again and the cursor sent to it.
void JournalSpace__OnOpenShow(JournalSpace_s* self) {
  XuiClass_Scene__OnOpenShow(&self->base.scene);
  JournalSpaceList_s* list = JournalSpaceList__GetObjectFromHandle(self->list);
  uiXuiElementSetFocus(list->hyper.list.handle, self->base.scene.user);
  if (self->page->second == 0) {
    return;
  }
  uiXuiElementSetFocus(self->boxes[self->page->secondSelection].handle, 255);
  const JournalSpaceBox_s& box = self->boxes[self->page->secondSelection];
  // The original hands the page record over as the unused third word.
  JournalCursor__SetWantedOnControl(self->cursor, static_cast<uint32_t>(box.state), box.handle, 0, 1, kBoxScale);
}
DETIP_NATIVE(sub_82617338, JournalSpace__OnOpenShow);

// JournalSpace::OnDestroy(this): the texture units and the icon units closed (the blank one is shared), the icon list
// destroyed, the blank texture closed, the cursor deleted and the page view taken back.
void JournalSpace__OnDestroy(JournalSpace_s* self) {
  for (Ptr<void>& texture : self->textures) {
    if (texture != nullptr && texture.get() != self->blankTexture.get()) {
      asset::assetManCloseUnitX(asset::meFindUnitByData(texture));
      texture = nullptr;
    }
  }
  ds::dsList2_s* icons = &self->icons;
  for (uint8_t* at = icons->base; at < icons->top.get(); at += icons->blockSize) {
    JournalSpaceIcon_s* icon = reinterpret_cast<JournalSpaceIcon_s*>(at);
    if (icon->unit.get() != self->blankTexture.get()) {
      asset::assetManCloseUnitX(asset::meFindUnitByData(icon->unit));
    }
    icon->unit = nullptr;
  }
  ds::dsList2Destruct(icons);
  asset::assetManCloseUnitX(asset::meFindUnitByData(self->blankTexture));
  self->blankTexture = nullptr;
  Delete(self->cursor.get());
  self->cursor = nullptr;
  Layouts().erase(self);  // native only: the budget lines' layout (its elements go with the scene)
  JournalLowerPageView();
}
DETIP_NATIVE(sub_826173D8, JournalSpace__OnDestroy);

// JournalSpace::OnTick(this, seconds): when the page's focus changes the cursor (dimmed without the focus) and list
// follow, the open ability given unless the cursor points at nothing (1); then the cursor ticks.
void JournalSpace__OnTick(JournalSpace_s* self, float seconds) {
  const int32_t focused = self->page->focused;
  if (self->focused != focused) {
    self->focused = focused;
    LightCursor(self->cursor, focused);
    JournalSpaceList_s* list = JournalSpaceList__GetObjectFromHandle(self->list);
    list->hyper.list.locked = self->focused == 0 ? 1 : 0;
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityOpen, self->cursor->shown != 1 ? 1 : 0);
  }
  JournalCursor__Tick(self->cursor, seconds);
}
DETIP_NATIVE(sub_82617538, JournalSpace__OnTick);

// JournalSpace::OnControlNavigate(this, target): with the focus, navigating onto a box (not the list) sends the cursor
// to it (the box's number read from its id, "box_N"), gives the open ability unless the box is empty and keeps the
// box in the page; onto the list or nothing the page has no box focused. Returns the target.
uiXuiHandle JournalSpace__OnControlNavigate(JournalSpace_s* self, uiXuiHandle target) {
  if (self->focused == 0) {
    return target;
  }
  if (target == 0 || target == self->list) {
    self->page->second = 0;
    return target;
  }
  uiTextBuffer()[0] = 0;
  const char16_t* id = uiXuiElementGetId(target);
  const uint32_t box = static_cast<uint32_t>(libcmt::wtol(id + 4));
  JournalCursor__SetWantedOnControl(self->cursor, static_cast<uint32_t>(self->boxes[box].state), target, 0, 0, kBoxScale);
  const uint32_t on = self->boxes[box].state != kEmptyBox && self->focused != 0 ? 1 : 0;
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityOpen, on);
  self->page->secondSelection = static_cast<int32_t>(box);
  self->page->second = 1;
  ShowSectionInfo(self, box);  // native only: the section the box stands for, on the left page
  return target;
}
DETIP_NATIVE(sub_826175F8, JournalSpace__OnControlNavigate);

// JournalSpace::GameMessageHandler(this, msg): an action: 80 opens the journal page of what the cursor points at, 81
// and 117 navigate, 82 closes the journal; then the scene's own handling.
void JournalSpace__GameMessageHandler(JournalSpace_s* self, obj::objMsg_s* msg) {
  if (msg->id == kJournalMsgAction) {
    switch (JournalActionOf(msg)) {
      case kActionOpen:
        // Native only: on the Budgets option the PC settings open at their Budgets page. A replay keeps the screen shut,
        // as the recording's screen changed nothing the game sees.
        if (self->page->second == 0 && self->page->selection == static_cast<int32_t>(kOptionBudgets)) {
          if (!replay::replayPlaying()) {
            settings::settingsScreenOpenPage("Budgets");
          }
          JournalActionHandled(msg);
          break;
        }
        support::supportPinataMsg_Send_JournalOpenForTag(static_cast<int32_t>(self->cursor->shown), kOpenPage);
        JournalActionHandled(msg);
        break;
      case kActionBack:
        support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
        JournalActionHandled(msg);
        break;
      case kActionForward:
        support::supportPinataMsg_Send_JournalNavigateBack(1, 0);
        JournalActionHandled(msg);
        break;
      case kActionClose:
        JournalCloseFromPage(&self->base);
        JournalActionHandled(msg);
        break;
      default:
        break;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_826176E8, JournalSpace__GameMessageHandler);

// JournalSpace::_MeShowSurfaceData(this): with the active scene's garden ground (a diggable surface instance), the
// boxes show its coverage: box i (at i hundredths) gets the state of the coverage band it falls in, and the state's
// texture (opened from its stats on first use, the blank one when there is none).
void JournalSpace___MeShowSurfaceData(JournalSpace_s* self) {
  app::appScene_s* scene = app::appSceneGetSceneInState(kSceneStateActive);
  if (scene == nullptr) {
    return;
  }
  const garden::gardenMain_s* main = scene->game->garden;
  if (main == nullptr) {
    return;
  }
  avatar::avatarInst_s* ground = scene::sceneMainGetDiggableSurfaceAvatar(main->scene);
  if (ground == nullptr || ground->objectInstance.defId != kGroundKind) {
    return;
  }
  const diggablesurface::diggablesurfaceInst_s* surface = pinatabg::PinataBgOf(ground)->surface;
  if (surface == nullptr) {
    return;
  }
  float longGrass = 0.0f;
  float grass = 0.0f;
  float water = 0.0f;
  float soil = 0.0f;
  float hardSoil = 0.0f;
  float snow = 0.0f;
  float sand = 0.0f;
  float outside = 0.0f;
  diggablesurface::diggablesurfaceInstGetCoverageStats(surface, &longGrass, &grass, &water, &soil, &hardSoil, &snow, &sand, &outside);
  const float band0 = hardSoil;
  const float band1 = soil + band0;
  const float band2 = water + band1;
  const float band3 = grass + band2;
  const float band4 = longGrass + band3;
  const float band5 = band4 + sand;
  const float band6 = snow + band5;
  float at = kBoxStep;
  for (JournalSpaceBox_s& box : self->boxes) {
    int32_t state = kStateOutside;
    if (at < band0) {
      state = kStateHardSoil;
    } else if (at < band1) {
      state = kStateSoil;
    } else if (at < band2) {
      state = kStateWater;
    } else if (at < band3) {
      state = kStateGrass;
    } else if (at < band4) {
      state = kStateLongGrass;
    } else if (at < band5) {
      state = kStateSand;
    } else if (at < band6) {
      state = kStateSnow;
    }
    box.state = state;
    Ptr<void>* texture = StateTexture(self, box.state);
    if (*texture == nullptr) {
      stats::statsManagerUnit_s* unit = stats::meLoadStats(box.state);
      // Retail quirk: without stats the original opens the aid at guest address 840; natively no texture opens.
      const stats::statsCommon_s* surface = JournalStatsOf(unit);
      void* opened = surface != nullptr ? asset::assetManOpen_821D1CD0(stats::StatsAs<stats::statsAvatarSurface_s>(surface)->texture) : nullptr;
      *texture = opened;
      if (opened == nullptr) {
        *texture = self->blankTexture;
      }
      JournalReleaseStats(unit);
    }
    uiXuiSystemControlSetTexture_Obj(box.handle, *texture);
    at += kBoxStep;
  }
}
DETIP_NATIVE(sub_82617878, JournalSpace___MeShowSurfaceData);

// JournalSpace::_MeShowSpaceData(this, used): the garden's space shown in the boxes: the occupancy levels updated and
// the share scale set so the shares of every tag in the garden (not a starter) add up to the level in percent; then
// each tag's share is placed tag by tag, a box for each whole share reached (its state the tag, or 1 for a tag left out
// of the journal, with the tag's icon), counting the boxes used in *used (no more than 99).
void JournalSpace___MeShowSpaceData(JournalSpace_s* self, int32_t* used) {
  garden::gardenBudgetWorkspace_s* budget = garden::gardenBudgetGet();
  budget->occupancyDirty = 1;
  garden::meUpdateOccupancyLevels();
  budget->occupancyScale = 1.0f;
  float total = 0.0f;
  for (int32_t tag = 0; tag < tags::End(); ++tag) {
    if (support::supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    if (garden::gardenBudgetIsStarterTag(tag) != 0 || budget::PerTag().counts[tag] == 0) {
      continue;
    }
    const float share = garden::gardenBudgetGetTagShare(tag);
    total += share;
  }
  const float level = budget->occupancyLevel * kPercent;
  budget->occupancyScale = level / total;
  float placed = 0.0f;
  for (int32_t tag = 0; tag < tags::End(); ++tag) {
    if (support::supportPinataTagIsUsable(tag) == 0) {
      continue;
    }
    stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
    const stats::statsCommon_s* stats = JournalStatsOf(unit);
    float share = 0.0f;
    if ((tag == 1 || budget::PerTag().counts[tag] != 0) && garden::gardenBudgetIsStarterTag(tag) == 0) {
      share = garden::gardenBudgetGetTagShare(tag);
    }
    placed += share;
    if (!(placed < 1.0f) && share > 0.0f) {
      void* icon = IconUnit(self, stats);
      const float boxes = static_cast<float>(ml::fpu::ConvertToInt64(static_cast<double>(placed) - kJustUnderHalf));
      int32_t filled = 0;
      for (; static_cast<float>(filled) < boxes; ++filled) {
        const int32_t box = *used;
        if (box < kLastBox) {
          JournalSpaceBox_s& target = self->boxes[box];
          const uint32_t excluded = stats::statsCommonGetExcludeFromJournal(stats);
          target.state = excluded != 0 ? kEmptyBox : tag;
          uiXuiSystemControlSetTexture_Obj(target.handle, icon);
          ++*used;
        }
      }
      placed -= static_cast<float>(filled);
    }
    // The original lowers the use count through a null unit too.
    JournalReleaseStats(unit);
  }
}
DETIP_NATIVE(sub_82617AA8, JournalSpace___MeShowSpaceData);

// JournalSpace::_MeShowOptionStuff(this, option): option 0 shows the surface's info text and data; option 1 the
// space's info text and, with an active garden, its data. Natively the space's data is the budget's lines laid out from
// the boxes (ShowBudgetLines) in place of the original's grid (_MeShowSpaceData, the boxes after the last one used left
// empty), which is no longer called; and option 2 (the PC settings' Budgets page) keeps the lines and says what A does.
void JournalSpace___MeShowOptionStuff(JournalSpace_s* self, uint32_t option) {
  const void* loc = SceneLocText(&self->base);
  if (option == kOptionSurface) {
    ShowGrid(self);
    LocTagText(loc, "info_surface");  // 0x82155428
    uiSetText(self->infoText, uiTextBuffer());
    JournalSpace___MeShowSurfaceData(self);
    return;
  }
  if (option == kOptionBudgets) {
    uiSetText(self->infoText, loc::locDetipUtf16(Text("budget.journal.optioninfo")).c_str());
  } else if (option == kOptionSpace) {
    LocTagText(loc, "info_space");  // 0x82155438
    uiSetText(self->infoText, uiTextBuffer());
  } else {
    return;
  }
  app::appScene_s* scene = app::appSceneGetSceneInState(kSceneStateActive);
  if (scene == nullptr || scene->game->garden == nullptr) {
    return;
  }
  ShowBudgetLines(self);
}
DETIP_NATIVE(sub_82617D60, JournalSpace___MeShowOptionStuff);

// JournalSpace::SetCursorStuff(this, item, unit, position, width, height, rotation): the page's cursor wanted over the
// selected unit at 1.15 its size, lit while the unit is live and the page has the focus; the open ability by the same
// test.
void JournalSpace__SetCursorStuff(JournalSpace_s* self, [[maybe_unused]] uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  const bool live = JournalUnitIsLive(unit);
  JournalCursor_s* cursor = self->cursor;
  if (cursor != nullptr) {
    const uint32_t target = static_cast<uint32_t>(JournalSelectedLink(unit)->data);
    const uint32_t wanted = live && self->focused != 0 ? 1 : 0;
    JournalCursor__SetWanted(cursor, 0, target, position, width, height, rotation, kJournalCursorScale, wanted, 0, 1);
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityOpen, live && self->focused != 0 ? 1 : 0);
}
DETIP_NATIVE(sub_82617EE0, JournalSpace__SetCursorStuff);

// JournalSpace_meSelectionChangeCallback(list, item, unit, position, width, height, rotation): the space page that owns
// the list moves its cursor.
void JournalSpace_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(list, &parent);
  JournalSpace_s* page = JournalSpace__GetObjectFromHandle(parent);
  JournalSpace__SetCursorStuff(page, item, unit, position, width, height, rotation);
}
DETIP_NATIVE(sub_82617FD0, JournalSpace_meSelectionChangeCallback);

// uiXuiIngameJournalSpaceRegisterClasses(): the space page (a XuiScene) and its list (a XuiList) registered.
void uiXuiIngameJournalSpaceRegisterClasses() {
  RegisterSceneClass(u"JournalSpace", JournalSpace__CreateInstance);
  RegisterJournalListClass(u"JournalSpaceList", JournalSpaceList__CreateInstance);
}
DETIP_NATIVE(sub_82618160, uiXuiIngameJournalSpaceRegisterClasses);

// ---------------------------------------------------------------------------------------------------------------------
// JournalUnlockedImages and its list.

// JournalUnlockedImagesList::GetObjectFromHandle(handle): the list object of a handle.
JournalUnlockedImagesList_s* JournalUnlockedImagesList__GetObjectFromHandle(uiXuiHandle handle) {
  return JournalObjectOf<JournalUnlockedImagesList_s>(handle);
}
DETIP_NATIVE(sub_82618350, JournalUnlockedImagesList__GetObjectFromHandle);

// JournalUnlockedImagesList::CreateInstance(handle, out): a new list with its entry text id and no images. S_OK, or
// E_OUTOFMEMORY.
int32_t JournalUnlockedImagesList__CreateInstance(uiXuiHandle object, void** out) {
  JournalUnlockedImagesList_s* list = NewSceneInstance<JournalUnlockedImagesList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &JournalUnlockedImagesListGetFuncs()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, kHyperListEntryNameChars, u"NEW_journal_player_photo_entry", 31);  // 0x8215502C
  list->images = nullptr;
  list->first = 0;
  list->shown = 0;
  return BindJournalInstance(&list->hyper.list.handle, list, object, out);
}
DETIP_NATIVE(sub_826183C8, JournalUnlockedImagesList__CreateInstance);

// JournalUnlockedImages::CreateInstance(handle, out): a new unlocked images page (scene 69), its fields cleared but
// the image scene and the pick. S_OK, or E_OUTOFMEMORY.
int32_t JournalUnlockedImages__CreateInstance(uiXuiHandle object, void** out) {
  JournalUnlockedImages_s* images = NewSceneInstance<JournalUnlockedImages_s>(out);
  if (images == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&images->base, kSceneImages);
  images->base.scene.vtable = &JournalUnlockedImagesGetFuncs()->scene;
  images->lists[0] = 0;
  images->lists[1] = 0;
  images->cursorButton = 0;
  images->prevButton = 0;
  images->nextButton = 0;
  images->page = nullptr;
  images->focused = 0;
  images->cursor = nullptr;
  images->currentList = 0;
  images->selection = 0;
  images->leaving = 0;
  images->state = 0;
  images->image = nullptr;
  for (Ptr<void>& thumb : images->thumbs) {
    thumb = nullptr;
  }
  return BindSceneInstance(&images->base, object, out);
}
DETIP_NATIVE(sub_82618290, JournalUnlockedImages__CreateInstance);

// JournalUnlockedImages::OnOpenShow(this) (name proposed): the scene shown, then its current list focused.
void JournalUnlockedImages__OnOpenShow(JournalUnlockedImages_s* self) {
  XuiClass_Scene__OnOpenShow(&self->base.scene);
  uiXuiElementSetFocus(self->lists[self->currentList], self->base.scene.user);
}
DETIP_NATIVE(sub_82618718, JournalUnlockedImages__OnOpenShow);

// JournalUnlockedImages::OnDestroy(this): the cursor deleted, the default menu actions back, the image scene destroyed,
// the page's four images marked unseen in the shared list, its texture units closed, and with the last images page the
// shared list and the image book freed.
void JournalUnlockedImages__OnDestroy(JournalUnlockedImages_s* self) {
  Delete(self->cursor.get());
  self->cursor = nullptr;
  uiGameSetDefaultInMenuCanDos();
  const uint32_t scene = self->imageScene;
  if (scene != kNoScene) {
    const uiXuiHandle object = uiXuiHandleManagerGetObj(self->base.scene.system->handleManager, scene);
    if (object != 0) {
      uiXuiSceneInterruptTransitions(object);
      uiXuiDestroyObject(object);
    }
    self->imageScene = kNoScene;
  }
  const uint32_t count = uiJournalGetImages()->listSize;
  JournalUnlockedImagesList_s* list = ImagesList(self, 0);
  uint32_t index = list->first;
  uint32_t end = index + kJournalImagesPerPage;
  end = std::min(end, count);
  for (; index < end; ++index) {
    ImageAt(index)->seen = 0;
  }
  if (self->image != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(self->image));
    self->image = nullptr;
  }
  for (Ptr<void>& thumb : self->thumbs) {
    if (thumb != nullptr) {
      asset::assetManCloseUnitX(asset::meFindUnitByData(thumb));
      thumb = nullptr;
    }
  }
  uint32_t* pagesOpen = uiJournalGetImagesPagesOpen();
  --*pagesOpen;
  if (*pagesOpen != 0) {
    return;
  }
  ds::dsList2Destruct(uiJournalGetImages());
  uiJournalClearImageBookWords();
  support::supportPinataSaveGameImageList_s** book = uiJournalGetImageBook();
  if (*book != nullptr) {
    gl::glMemFree(*book);
    *book = nullptr;
  }
}
DETIP_NATIVE(sub_82618760, JournalUnlockedImages__OnDestroy);

// JournalUnlockedImages::OnInit(this, init): the page of the init data (its default image's aid kept, the page made the
// open one), its lists, cursor button and buttons found, the cursor made (dimmed without the focus); the first images
// page builds the image book (state 1), a later one fills its lists (state 2). The navigation is disabled and the page
// view counted. Returns 1.
uint32_t JournalUnlockedImages__OnInit(JournalUnlockedImages_s* self, const JournalPageInit_s* init) {
  self->page = init->page;
  *uiJournalGetImagesPage() = self;
  uint8_t* defaultImage = uiJournalGetDefaultImage();
  if (defaultImage != init->defaultImage) {
    std::memcpy(defaultImage, init->defaultImage, sizeof(init->defaultImage));
  }
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, u"list_Entries1", &self->lists[0]);  // 0x821536C4
  uiXuiElementGetChildById(handle, u"list_Entries2", &self->lists[1]);  // 0x82153B00
  uiXuiElementGetChildById(handle, u"button_Cursor", &self->cursorButton);  // 0x8214BEA4
  uiXuiElementGetChildById(handle, u"backButton", &self->prevButton);  // 0x82153520
  uiXuiElementGetChildById(handle, u"forwardButton", &self->nextButton);  // 0x82153538
  const JournalPage_s* page = self->page;
  uint32_t* pagesOpen = uiJournalGetImagesPagesOpen();
  const uint32_t open = *pagesOpen + 1;
  self->focused = page->focused;
  const int32_t secondList = page->second;
  *pagesOpen = open;
  self->currentList = secondList != 0 ? 1 : 0;
  JournalCursor_s* cursor = New<JournalCursor_s>();
  if (cursor != nullptr) {
    cursor = JournalCursor__JournalCursor(cursor, self->cursorButton, JournalPageCursorData(self->page));
  }
  self->cursor = cursor;
  LightCursor(cursor, self->focused);
  if (*pagesOpen == 1) {
    support::supportPinataSaveGameImageList_s* book = static_cast<support::supportPinataSaveGameImageList_s*>(gl::glMemAlloc(sizeof(support::supportPinataSaveGameImageList_s)));
    *uiJournalGetImageBook() = book;
    support::supportPinataSaveGame_meBuildUnlockedImageList(*uiJournalGetImageBook());
    SetImagesState(self, kImagesBuild);
  } else {
    JournalUnlockedImages__MeFillLists(self);
    SetImagesState(self, kImagesMarkNew);
  }
  DisableNavigation(self);
  JournalCountPageView();
  return 1;
}
DETIP_NATIVE(sub_82618468, JournalUnlockedImages__OnInit);

// JournalUnlockedImages::OnTick(this, seconds): a change of the page's focus updates the buttons, the lists and the
// cursor (lit while the current list's selected image is live and seen); then the state ticks (1 builds the list, 2
// marks the new images, 3 updates the buttons, 4 opens the selected image, 5 waits for it to close, 0 and 6 keep the
// navigation off), the cursor ticks, and the photo actions are given while browsing (state 3) only.
void JournalUnlockedImages__OnTick(JournalUnlockedImages_s* self, float seconds) {
  const int32_t focused = self->page->focused;
  if (self->focused != focused) {
    self->focused = focused;
    int32_t lit = focused;
    JournalUnlockedImages__MeUpdateBackForwardButtons(self, static_cast<uint32_t>(focused));
    for (uint32_t index = 0; index < kJournalImagesLists; ++index) {
      JournalUnlockedImagesList_s* list = ImagesList(self, index);
      list->hyper.list.locked = self->focused == 0 ? 1 : 0;
      if (index != self->currentList || lit == 0) {
        continue;
      }
      const uiXuiListItem_s* item = XuiClassList_c__GetSelectedItem(&list->hyper.list);
      if (item == nullptr) {
        continue;
      }
      lit = JournalUnitIsLive(uiXuiListItemGetHyperUnit(item)) ? 1 : 0;
      const uint32_t first = list->first;
      const int32_t selection = XuiContainerGetCurSel(list->hyper.list.handle);
      if (ImageAt(static_cast<uint32_t>(selection) + first)->seen == 0) {
        lit = 0;
      }
    }
    LightCursor(self->cursor, lit);
  }
  switch (self->state) {
    case kImagesBuild:
      TickBuild(self);
      break;
    case kImagesMarkNew:
      TickMarkNew(self);
      break;
    case kImagesBrowse:
      JournalUnlockedImages__MeUpdateBackForwardButtons(self, 1);
      break;
    case kImagesOpen:
      TickOpen(self);
      break;
    case kImagesShowing:
      TickShowing(self);
      break;
    case 0:
    case kImagesClosed:
      DisableNavigation(self);
      break;
    default:
      break;
  }
  JournalCursor__Tick(self->cursor, seconds);
  const bool browsing = self->state == kImagesBrowse;
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionSlot, browsing ? 1 : 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionTake, browsing ? support::supportPinataPermissions_meCanUseCouchCursor() : 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionBack, browsing ? 1 : 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionClose, browsing ? 1 : 0);
}
DETIP_NATIVE(sub_826188F8, JournalUnlockedImages__OnTick);

}  // namespace detip::native::ui
