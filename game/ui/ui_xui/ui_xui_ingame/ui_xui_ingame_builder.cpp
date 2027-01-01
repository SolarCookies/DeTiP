// ui_xui_ingame_builder, native: the bouncer board's grid cursor (BuilderGridCursor, stage 1's builder names) that moves
// over the five by three cells of the board's list on one of the grid's order rows, the bouncer board's list
// (BouncerBoardList) that pages through the grid's unlocked species five to a row, three rows on show, with a panel
// that shows one allowed resident at a time, and two small scenes: the bouncer board's name tag and the house block
// counter.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bud/entity_avatar_pinata_bud_bouncerboard.h"
#include "game/garden/garden.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_builder.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ui {

namespace {

constexpr float kSlideSpeed = 4.0f;    // 0x8216118C, cells a second
constexpr float kPanelSeconds = 4.0f;  // 0x8216118C: how long the panel shows a resident

constexpr uint32_t kSceneNameTag = 83;
constexpr uint32_t kSceneHouseblockCounter = 47;
constexpr uint32_t kGridColumns = 5;
constexpr int32_t kGridRows = 3;
constexpr uint32_t kSpareRows = kBouncerListRows - kBouncerListRowsShown;

// wcscoll in the C locale: the order of two names.
int32_t CompareNames(const char16_t* a, const char16_t* b) {
  while (*a != 0 && *a == *b) {
    ++a;
    ++b;
  }
  return static_cast<int32_t>(*a) - static_cast<int32_t>(*b);
}

// The grid's ordered entry at `column` of order row `orderRow`.
uiBouncerBoardGridEntry_s* OrderedEntry(uiBouncerBoardGrid_s* grid, int32_t orderRow, uint32_t column) {
  return grid->order[static_cast<uint32_t>(orderRow) * kGridColumns + column];
}

// The topmost garden scene's garden, null without one.
garden::gardenMain_s* TopGarden() {
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  return scene != nullptr && scene->game != nullptr ? scene->game->garden.get() : nullptr;
}

// An entry's icon let go: a loading one marked to let go once loaded, a loaded one closed; either way no longer
// wanted.
void LetGoIcon(uiBouncerBoardGridEntry_s* entry) {
  if (entry->iconState == kBouncerIconLoading) {
    entry->iconState = kBouncerIconLetGo;
  } else if (entry->iconState == kBouncerIconLoaded) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(entry->icon));
    entry->icon = nullptr;
    entry->iconState = kBouncerIconNone;
  } else {
    return;
  }
  entry->wanted = 0;
}

// The text buffer emptied and an image element given it as its path.
void ClearImage(uiXuiHandle image) {
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  uiXuiImageElementSetImagePath(image, text);
}

// A row's three elements hidden and its image emptied.
void HideRow(const uiBouncerBoardListRow_s& row) {
  XuiElementSetShow(row.image, 0);
  XuiElementSetShow(row.backdrop, 0);
  XuiElementSetShow(row.cross, 0);
  ClearImage(row.image);
}

// The cross of a row shown when the topmost garden allows the row's species (hidden without a garden's bouncer board).
// Retail quirk: without a garden the original reads +240 of guest address 0.
void ShowCross(const uiBouncerBoardListRow_s& row, int32_t tag) {
  const garden::gardenMain_s* garden = TopGarden();
  if (garden == nullptr || garden->bouncerBoard.board == nullptr) {
    XuiElementSetShow(row.cross, 0);
    return;
  }
  XuiElementSetShow(row.cross, garden::gardenBouncerBoardFlags(&garden->bouncerBoard).allowed[static_cast<size_t>(tags::SpeciesOf(tag))]);
}

// The table of a small pinata scene: the pinata scene's with its own init.
template <typename T, uint32_t (*OnInit)(T*)>
const uiXuiSceneFuncs_s* SmallSceneVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return OnInit(SceneAs<T>(scene)); };
  });
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// BuilderGridCursor
// ---------------------------------------------------------------------------------------------------------------------

// The cursor's labels shown or hidden (name proposed)(list, row, show): the row's image and backdrop follow `show`; the
// cross shows the topmost garden's allowed flag of the row's species; hidden, the cross goes and the image is emptied.
void BuilderGridCursor__ShowLabels([[maybe_unused]] uiBouncerBoardList_s* list, uiBouncerBoardListRow_s* row, uint32_t show) {
  XuiElementSetShow(row->image, show);
  XuiElementSetShow(row->backdrop, show);
  if (show == 0) {
    XuiElementSetShow(row->cross, 0);
    ClearImage(row->image);
    return;
  }
  ShowCross(*row, row->entry->tag);
}
DETIP_NATIVE(sub_825E3F20, BuilderGridCursor__ShowLabels);

// The cursor's tick (name proposed)(this, step): the cursor spins about its axis, and while it slides it moves along
// the slide until it lands on the target cell.
void BuilderGridCursor__Tick(uiBuilderGridCursor_s* self, float step) {
  const float spin = step + self->spin;
  self->spin = spin;
  ml::mlQuat rotation;
  d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, 0.0f, 0.0f, spin);
  uiXuiElementSetRotation(self->element, &rotation);
  if (self->sliding == 0) {
    return;
  }
  const float progress = step * kSlideSpeed + self->slideProgress;
  self->slideProgress = progress;
  if (progress > 1.0f || progress == 1.0f) {
    BuilderGridCursor__SetCell(self, self->targetX, self->targetY, self->targetFloor);
    self->sliding = 0;
    return;
  }
  const ml::mlVec position = self->position + self->slide * progress;
  uiXuiElementSetPosition(self->element, &position);
}
DETIP_NATIVE(sub_825E41F8, BuilderGridCursor__Tick);

// The cursor put on a cell (name proposed)(this, x, y, floor) and shown there.
void BuilderGridCursor__SetCell(uiBuilderGridCursor_s* self, int32_t x, int32_t y, int32_t floor) {
  uiBouncerBoard_s* board = self->board;
  self->x = x;
  self->y = y;
  self->floor = floor;
  uiBouncerBoardListRow_s* cell = &board->list->rows[static_cast<uint32_t>(y) * kGridColumns + static_cast<uint32_t>(x)];
  self->cell = cell;
  BuilderGridCursor__CellCentre(self, cell, &self->position);
  uiXuiElementSetPosition(self->element, &self->position);
  XuiElementSetShow(self->element, 1);
}
DETIP_NATIVE(sub_825E43F0, BuilderGridCursor__SetCell);

// A slide started (name proposed)(this, dx, dy, dfloor) toward the cell dx, dy away (the order row moving by dy and
// dfloor, as the original adds them) when it is on the grid and its entry is unlocked; the board's sign shows the
// entry's name.
void BuilderGridCursor__Move(uiBuilderGridCursor_s* self, int32_t dx, int32_t dy, int32_t dfloor) {
  const int32_t x = self->x + dx;
  const int32_t y = self->y + dy;
  const int32_t floor = self->floor + dy + dfloor;
  self->targetX = x;
  self->targetY = y;
  self->targetFloor = floor;
  if (x < 0 || x >= static_cast<int32_t>(kGridColumns) || y < 0 || y >= kGridRows) {
    return;
  }
  uiBouncerBoard_s* board = self->board;
  const uiBouncerBoardGridEntry_s* block = OrderedEntry(board->grid, floor, static_cast<uint32_t>(x));
  if (block->unlocked == 0) {
    return;
  }
  self->sliding = 1;
  ml::mlVec centre;
  BuilderGridCursor__CellCentre(self, &board->list->rows[static_cast<uint32_t>(y) * kGridColumns + static_cast<uint32_t>(x)], &centre);
  self->slide = centre - self->position;
  self->slideProgress = 0.0f;
  entity::entityAvatarPinataBouncerBoard_meSetNameTag(self->board->boardAvatar, block->name);
}
DETIP_NATIVE(sub_825E4480, BuilderGridCursor__Move);

// The position that centres the cursor on a cell (name proposed)(this, cell, out).
void BuilderGridCursor__CellCentre(uiBuilderGridCursor_s* self, const uiBouncerBoardListRow_s* cell, ml::mlVec* out) {
  float cellWidth = 0.0f;
  float cellHeight = 0.0f;
  float cursorWidth = 0.0f;
  float cursorHeight = 0.0f;
  uiXuiElementGetBounds(cell->image, &cellWidth, &cellHeight);
  uiXuiElementGetBounds(self->element, &cursorWidth, &cursorHeight);
  uiXuiElementGetPosition(cell->image, out);
  const float y = cellHeight * 0.5f - cursorHeight * 0.5f;
  out->x += cellWidth * 0.5f - cursorWidth * 0.5f;
  out->y += y;
}
DETIP_NATIVE(sub_825E45A8, BuilderGridCursor__CellCentre);

// An icon loaded (name proposed)(entry, aid, data), the icons' load callback: while a board is on show, an icon asked
// for (state 1) is kept and goes to the board's list, and one no longer wanted (state 2) is closed, as is any icon once
// no board is on show.
void BuilderGridCursor__ArtLoaded(void* context, [[maybe_unused]] const uint8_t* aid, void* data) {
  auto* entry = static_cast<uiBouncerBoardGridEntry_s*>(context);
  if (BouncerBoardActive() != nullptr) {
    uiBouncerBoard_s* owner = entry->grid->board;
    const int32_t state = entry->iconState;
    if (state == kBouncerIconLoading) {
      entry->icon = data;
      entry->iconState = kBouncerIconLoaded;
      BouncerBoardList_meIconLoaded(owner->list, entry);
      return;
    }
    if (state != kBouncerIconLetGo) {
      return;
    }
    entry->iconState = kBouncerIconNone;
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
}
DETIP_NATIVE(sub_825E4638, BuilderGridCursor__ArtLoaded);

// The grid order's sort (name proposed)(a, b): entries not unlocked go last, the others by their order, then by name.
int32_t BuilderGridCursor__CompareBlocks(const void* a, const void* b) {
  const uiBouncerBoardGridEntry_s* first = *static_cast<const Ptr<uiBouncerBoardGridEntry_s>*>(a);
  const uiBouncerBoardGridEntry_s* second = *static_cast<const Ptr<uiBouncerBoardGridEntry_s>*>(b);
  const uint32_t firstUnlocked = first->unlocked;
  if (firstUnlocked != 0 && second->unlocked != 0) {
    const int32_t firstOrder = static_cast<int32_t>(first->order);
    const int32_t secondOrder = static_cast<int32_t>(second->order);
    if (firstOrder != secondOrder) {
      return firstOrder - secondOrder;
    }
    return CompareNames(first->name, second->name);
  }
  return firstUnlocked == 0 ? 1 : -1;
}
DETIP_NATIVE(sub_825E46C0, BuilderGridCursor__CompareBlocks);

// ---------------------------------------------------------------------------------------------------------------------
// BouncerBoardNameTag and BuilderHouseblockCounter
// ---------------------------------------------------------------------------------------------------------------------

// BouncerBoardNameTag::CreateInstance(handle, out): a new name tag (476 bytes, scene 83). kXuiOk, or kXuiOutOfMemory.
int32_t BouncerBoardNameTag__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiBouncerBoardNameTag_s>(object, out, kSceneNameTag, SmallSceneVtable<uiBouncerBoardNameTag_s, BouncerBoardNameTag__OnInit>(), [](uiBouncerBoardNameTag_s* tag) { tag->name = 0; });
}
DETIP_NATIVE(sub_825E4718, BouncerBoardNameTag__CreateInstance);

// BouncerBoardNameTag::OnInit(this): its name label found, the scene not taking the focus. Returns 1.
uint32_t BouncerBoardNameTag__OnInit(uiBouncerBoardNameTag_s* self) {
  uiXuiElementGetChildById(self->scene.scene.handle, u"name_text", &self->name);  // 0x82150214
  self->scene.scene.takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_825E4790, BouncerBoardNameTag__OnInit);

// BuilderHouseblockCounter::CreateInstance(handle, out): a new house block counter (480 bytes, scene 47), its scene's
// word at +352 set. kXuiOk, or kXuiOutOfMemory.
int32_t BuilderHouseblockCounter__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiBuilderHouseblockCounter_s>(object, out, kSceneHouseblockCounter, SmallSceneVtable<uiBuilderHouseblockCounter_s, BuilderHouseblockCounter__OnInit>(), [](uiBuilderHouseblockCounter_s* counter) {
    counter->unknown_1D8 = 0;
    counter->count = 0;
    counter->scene.scene.unknown_160 = 1;
  });
}
DETIP_NATIVE(sub_825E47D8, BuilderHouseblockCounter__CreateInstance);

// BuilderHouseblockCounter::OnInit(this): the scene not taking the focus, its count label found. Returns 1.
uint32_t BuilderHouseblockCounter__OnInit(uiBuilderHouseblockCounter_s* self) {
  self->scene.scene.takesFocus = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"text", &self->count);  // 0x8214A220
  return 1;
}
DETIP_NATIVE(sub_825E4860, BuilderHouseblockCounter__OnInit);

// ---------------------------------------------------------------------------------------------------------------------
// BouncerBoardList
// ---------------------------------------------------------------------------------------------------------------------

// BouncerBoardList_meReset(this): the pages counted (five unlocked species a row), the panel hidden and emptied, the
// first page shown, the icons of the first four order rows' unlocked species asked for (not wanted on the panel), the
// panel's current and next icons let go when the panel wanted them, and the sign given the first row's name.
void BouncerBoardList_meReset(uiBouncerBoardList_s* self) {
  const uiXuiHandle image = self->panel[kBouncerPanelImage];
  const int32_t unlocked = self->board->grid->unlockedCount;
  self->pages = (unlocked + 4) / 5;
  ClearImage(image);
  for (const uiXuiHandle element : self->panel) {
    XuiElementSetShow(element, 0);
  }
  BouncerBoardList_meSetPage(self, 0);
  for (uint32_t order = 0; order < 4 * kGridColumns; ++order) {
    uiBouncerBoardGridEntry_s* entry = self->board->grid->order[order];
    if (entry->unlocked == 0) {
      continue;
    }
    const int32_t state = entry->iconState;
    if (state == kBouncerIconNone) {
      entry->iconState = kBouncerIconLoading;
      asset::assetManOpenAsync(entry->iconAid, entry, BuilderGridCursor__ArtLoaded);
    } else if (state == kBouncerIconLetGo) {
      entry->iconState = kBouncerIconLoading;
    }
    entry->wanted = 0;
  }
  for (uiBouncerBoardGridEntry_s* entry : {self->panelEntry.get(), self->panelNext.get()}) {
    if (entry != nullptr && entry->wanted != 0) {
      LetGoIcon(entry);
    }
  }
  // Retail quirk: with no entry on the first row the original passes guest address 12; natively an empty name.
  const uiBouncerBoardGridEntry_s* first = self->rows[0].entry;
  entity::entityAvatarPinataBouncerBoard_meSetNameTag(self->board->boardAvatar, first != nullptr ? first->name : u"");
}
DETIP_NATIVE(sub_825E3610, BouncerBoardList_meReset);

// BouncerBoardList_meIconLoaded(this, entry): with the list shown, the entry's loaded icon goes on its row; else the
// panel's current icon is let go, the next entry becomes the current one with its icon and name on the panel, and the
// panel's time restarts.
void BouncerBoardList_meIconLoaded(uiBouncerBoardList_s* self, uiBouncerBoardGridEntry_s* entry) {
  if (self->board->listShown != 0) {
    for (const uiBouncerBoardListRow_s& row : self->rows) {
      if (row.entry == entry) {
        uiXuiSystemImageElementSetTexture(row.image, row.entry->icon);
        return;
      }
    }
    return;
  }
  uiBouncerBoardGridEntry_s* current = self->panelEntry;
  if (current != nullptr) {
    LetGoIcon(current);
  }
  uiBouncerBoardGridEntry_s* next = self->panelNext;
  self->panelNext = nullptr;
  const uiXuiHandle image = self->panel[kBouncerPanelImage];
  self->panelEntry = next;
  uiXuiSystemImageElementSetTexture(image, next->icon);
  entity::entityAvatarPinataBouncerBoard_meSetNameTag(self->board->boardAvatar, self->panelEntry->name);
  self->panelTime = kPanelSeconds;
}
DETIP_NATIVE(sub_825E37D0, BouncerBoardList_meIconLoaded);

// BouncerBoardList_meSetPage(this, page): the page kept, the 15 rows back at their home positions and filled from the
// order's rows from `page` (an unlocked entry shows its icon and labels, the others are hidden and emptied), the five
// spare rows hidden and emptied.
void BouncerBoardList_meSetPage(uiBouncerBoardList_s* self, int32_t page) {
  self->page = page;
  self->filled = 0;
  for (uint32_t row = 0; row < kBouncerListRowsShown; ++row) {
    uiBouncerBoardListRow_s& at = self->rows[row];
    uiXuiElementSetPosition(at.image, &at.imageHome);
    uiXuiElementSetPosition(at.backdrop, &at.backdropHome);
    uiXuiElementSetPosition(at.cross, &at.backdropHome);
    uiBouncerBoardGridEntry_s* entry = OrderedEntry(self->board->grid, static_cast<int32_t>(row / kGridColumns) + page, row % kGridColumns);
    if (entry->unlocked != 0) {
      at.entry = entry;
      uiXuiSystemImageElementSetTexture(at.image, entry->icon);
      BuilderGridCursor__ShowLabels(self, &at, 1);
      self->filled += 1;
    } else {
      at.entry = nullptr;
      HideRow(at);
    }
  }
  for (uint32_t row = kBouncerListRowsShown; row < kBouncerListRows; ++row) {
    HideRow(self->rows[row]);
  }
}
DETIP_NATIVE(sub_825E38D0, BouncerBoardList_meSetPage);

// BouncerBoardList_meScrollPage(this, rows): a scroll one order row up (-1) or down (1) while the page stays inside the
// pages: the icons of the order row leaving view let go (unless the panel wants them) and those of the row coming in
// asked for, the slide set to one row's step (row 5's image less row 0's) against the scroll, the cursor moved left
// onto the nearest unlocked entry of its new row, and the five spare rows laid out past the edge (from the home
// positions of rows 10 to 14 or 0 to 4, less the slide) and filled from the incoming order row.
void BouncerBoardList_meScrollPage(uiBouncerBoardList_s* self, int32_t rows) {
  const int32_t page = self->page;
  self->targetPage = page + rows;
  if (self->targetPage < 0) {
    return;
  }
  const int32_t pages = self->pages;
  if (self->targetPage + 3 > pages) {
    return;
  }
  const int32_t leaving = rows == 1 ? page - 1 : page + 3;
  const int32_t coming = rows == 1 ? page + 4 : page - 2;
  if (leaving >= 0 && leaving < pages) {
    for (uint32_t column = 0; column < kGridColumns; ++column) {
      uiBouncerBoardGridEntry_s* entry = OrderedEntry(self->board->grid, leaving, column);
      if (entry->unlocked != 0 && entry->wanted == 0) {
        LetGoIcon(entry);
      }
    }
  }
  if (coming >= 0 && coming < self->pages) {
    for (uint32_t column = 0; column < kGridColumns; ++column) {
      uiBouncerBoardGrid_s* grid = self->board->grid;
      uiBouncerBoardGridEntry_s* entry = OrderedEntry(grid, coming, column);
      if (entry->unlocked != 0) {
        BouncerBoard__meRequestIcon(grid, entry, 0);
      }
    }
  }
  ml::mlVec first;
  ml::mlVec next;
  uiXuiElementGetPosition(self->rows[0].image, &first);
  uiXuiElementGetPosition(self->rows[kGridColumns].image, &next);
  self->sliding = 1;
  // The original converts the direction through a double (std, lfd, fcfid).
  const float factor = static_cast<float>(static_cast<double>(-static_cast<int64_t>(rows)));
  self->slide = (next - first) * factor;
  self->slideProgress = 0.0f;
  uiBuilderGridCursor_s* cursor = self->board->cursor;
  const int32_t column = cursor->x;
  if (column >= 0) {
    uiBouncerBoardGrid_s* grid = self->board->grid;
    int32_t at = column;
    for (int32_t moved = 0;; ++moved) {
      const int32_t edge = self->targetPage + (rows == 1 ? 2 : 0);
      if (OrderedEntry(grid, edge, static_cast<uint32_t>(at))->unlocked != 0) {
        BuilderGridCursor__Move(cursor, -moved, 0, rows);
        break;
      }
      --at;
      if (moved + 1 > self->board->cursor->x) {
        break;
      }
    }
  }
  for (uint32_t row = 0; row < kSpareRows; ++row) {
    const uiBouncerBoardListRow_s& from = self->rows[(rows == 1 ? 10u : 0u) + row];
    uiBouncerBoardListRow_s& at = self->rows[kBouncerListRowsShown + row];
    const uiXuiHandle fromElements[2] = {from.image, from.backdrop};
    ml::mlVec* homes[2] = {&at.imageHome, &at.backdropHome};
    for (uint32_t element = 0; element < 2; ++element) {
      if (ElementObjectOfClass(fromElements[element], uiXuiElementClass()) != nullptr) {
        uiXuiElementGetPosition(fromElements[element], homes[element]);
      }
    }
    const uiXuiHandle image = at.image;
    for (ml::mlVec* home : homes) {
      *home -= self->slide;
    }
    uiXuiElementSetPosition(image, &at.imageHome);
    uiXuiElementSetPosition(at.backdrop, &at.backdropHome);
    uiXuiElementSetPosition(at.cross, &at.backdropHome);
    const int32_t edge = self->targetPage + (rows == 1 ? 2 : 0);
    const uiXuiHandle rowImage = at.image;
    uiBouncerBoardGridEntry_s* entry = OrderedEntry(self->board->grid, edge, row);
    if (entry->unlocked != 0) {
      at.entry = entry;
      uiXuiSystemImageElementSetTexture(rowImage, entry->icon);
      XuiElementSetShow(at.image, 1);
      XuiElementSetShow(at.backdrop, 1);
      ShowCross(at, at.entry->tag);
    } else {
      at.entry = nullptr;
      XuiElementSetShow(rowImage, 0);
      XuiElementSetShow(at.backdrop, 0);
      XuiElementSetShow(at.cross, 0);
      ClearImage(at.image);
    }
  }
}
DETIP_NATIVE(sub_825E3A58, BouncerBoardList_meScrollPage);

// BouncerBoardList_meShowNextResident(this, force): the next allowed entry in the grid's order after the panel's
// current one becomes the next (the current one when no other is allowed and it still is, else none) and the panel's
// time restarts. When it changes, or `force` is set: with an entry the panel shows and its icon goes on (now when
// loaded, else once it loads); without one the panel shows its empty frame and the sign no name.
void BouncerBoardList_meShowNextResident(uiBouncerBoardList_s* self, uint32_t force) {
  uiBouncerBoardGridEntry_s* current = self->panelEntry;
  uiBouncerBoardGrid_s* grid = self->board->grid;
  const int32_t count = grid->count;
  int32_t index = -1;
  for (int32_t i = 0; i < count; ++i) {
    if (grid->order[i] == current) {
      index = i;
      break;
    }
  }
  uiBouncerBoardGridEntry_s* next = nullptr;
  bool found = false;
  for (int32_t step = 1; step < count; ++step) {
    uiBouncerBoardGridEntry_s* entry = grid->order[(step + index) % count];
    if (entry->allowed != 0) {
      next = entry;
      found = true;
      break;
    }
  }
  if (!found && current != nullptr && current->allowed != 0) {
    next = current;
  }
  self->panelNext = next;
  self->panelTime = kPanelSeconds;
  if (next == current && force == 0) {
    return;
  }
  const uiXuiHandle image = self->panel[kBouncerPanelImage];
  if (next == nullptr) {
    XuiElementSetShow(image, 0);
    XuiElementSetShow(self->panel[kBouncerPanelBackdrop], 0);
    XuiElementSetShow(self->panel[kBouncerPanelEmpty], 1);
    XuiElementSetShow(self->panel[kBouncerPanelCross], 0);
    ClearImage(self->panel[kBouncerPanelImage]);
    entity::entityAvatarPinataBouncerBoard_meSetNameTag(self->board->boardAvatar, u"");  // 0x82119F44
    return;
  }
  XuiElementSetShow(image, 1);
  XuiElementSetShow(self->panel[kBouncerPanelBackdrop], 1);
  XuiElementSetShow(self->panel[kBouncerPanelEmpty], 0);
  XuiElementSetShow(self->panel[kBouncerPanelCross], 1);
  uiBouncerBoardGridEntry_s* pending = self->panelNext;
  if (pending->iconState == kBouncerIconLoaded) {
    pending->wanted = 1;
    BouncerBoardList_meIconLoaded(self, self->panelNext);
    return;
  }
  self->panelTime = 0.0f;
  BouncerBoard__meRequestIcon(self->board->grid, pending, 1);
}
DETIP_NATIVE(sub_825E3FF0, BouncerBoardList_meShowNextResident);

// BouncerBoardButtons_mePress(this, object): the press of one of the cursor's four buttons (left, right, up, down)
// taken. While the cursor is not sliding it moves one cell, or past the top or bottom row the list scrolls a row.
// Returns whether the press was one of the buttons.
uint32_t BouncerBoardButtons_mePress(uiBuilderGridCursor_s* self, uiXuiHandle object) {
  uint32_t handled = 0;
  int32_t dx = 0;
  int32_t dy = 0;
  int32_t scroll = 0;
  if (object == self->buttons[0]) {
    dx = -1;
    handled = 1;
  } else if (object == self->buttons[1]) {
    dx = 1;
    handled = 1;
  } else if (object == self->buttons[2]) {
    dy = -1;
    handled = 1;
    if (self->y - 1 < 0) {
      scroll = -1;
    }
  } else if (object == self->buttons[3]) {
    dy = 1;
    handled = 1;
    if (!(self->y + 1 < kGridRows)) {
      scroll = 1;
    }
  }
  if (self->sliding == 0) {
    if (scroll != 0) {
      BouncerBoardList_meScrollPage(self->board->list, scroll);
    } else if (dx != 0 || dy != 0) {
      BuilderGridCursor__Move(self, dx, dy, 0);
    }
  }
  return handled;
}
DETIP_NATIVE(sub_825E42F0, BouncerBoardButtons_mePress);

}  // namespace detip::native::ui
