// ui_xui_class_pinata_awardlist, native: AwardList, the base of the journal's award lists (animals, plants and tools):
// the award entries every award list shares, the column textures, the rows' hyper list units, the entry serialiser
// and the sort.

#include <algorithm>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/serialise/serialise.h"
#include "game/tags/tags_save.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_pending.h"
#include "lib/crt/crt.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kVisibleRows = 6;
constexpr int32_t kEntriesGrowBy = 6;
constexpr int32_t kColumnsGrowBy = 7;
constexpr uint32_t kAidSize = 8;
constexpr uint32_t kAidTextSize = 128;
constexpr uint32_t kHtmlIconSize = 8;
constexpr int32_t kLinkTag = 1;

uiAwardList_s* Award(void* self) {
  return static_cast<uiAwardList_s*>(self);
}

const uiAwardListFuncs_s* AwardFuncs(const uiAwardList_s* self) {
  return reinterpret_cast<const uiAwardListFuncs_s*>(self->hyper.list.vtable.get());
}

// The open texture of the asset named `name`: its asset id found from the name's aid text (0 when the name has none),
// and the unit opened.
void* OpenTextureByName(const char* name) {
  uint8_t aid[kAidSize];
  char aidText[kAidTextSize];
  if (game::gameAssetRefGetAidString(name, aidText) != 0) {
    asset::statsCommonGetStatsAidFromTag(aidText, aid);
  } else {
    std::memset(aid, 0, sizeof(aid));
  }
  return asset::assetManOpen_821D1CD0(aid);
}

// The dbtexture:// url of an opened texture into `path` (empty for none).
void WriteTexturePath(char16_t* path, const void* texture) {
  if (texture != nullptr) {
    uiXuiTextureUrlWrite(path, kAwardListPathChars, texture);
  } else {
    path[0] = 0;
  }
}

// The inlined destruction of a heap dsList2_s: the list destroyed and freed.
void FreeList2(ds::dsList2_s* list) {
  ds::dsList2Destruct(list);
  gl::glMemFree(list);
}

}  // namespace

// The award entries every award list shares (0x83DC35F4): an arena object made on first use, empty until the first
// FillList builds it.
ds::dsList2_s* AwardListGetSharedEntries() {
  static ds::dsList2_s* const entries = NewArray<ds::dsList2_s>(1);
  return entries;
}

// AwardList::AwardList(this): a hyper list (built inline) with no entries or rows. Returns this.
uiAwardList_s* AwardList__AwardList(uiAwardList_s* self) {
  XuiClassList_c__XuiClassList_c(&self->hyper.list);
  self->hyper.selectionChanged = nullptr;
  self->hyper.list.vtable = &AwardListGetFuncs()->hyper.list;
  self->hyper.entryName[0] = 0;
  self->hyper.tickWhileTransitioning = 0;
  self->entries = nullptr;
  self->firstRow = 0;
  self->rowCount = 0;
  return self;
}
DETIP_NATIVE(sub_825BAF60, AwardList__AwardList);

// AwardList::vector_deleting_dtor(this, flags): the list destroyed, and freed when bit 0 of flags is set. Returns this.
void* AwardList__vector_deleting_dtor(void* instance, uint32_t flags) {
  uiAwardList_s* self = Award(instance);
  AwardList__dtor(self);
  if ((flags & 1) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_825BAFB8, AwardList__vector_deleting_dtor);

// AwardList::dtor(this): back to an XuiClassList_c, the entries forgotten and its items freed.
void AwardList__dtor(uiAwardList_s* self) {
  self->entries = nullptr;
  self->hyper.list.vtable = XuiClassList_cGetFuncs();
  self->firstRow = 0;
  self->rowCount = 0;
  gl::glMemFree(self->hyper.list.items);
  self->hyper.list.items = nullptr;
}
DETIP_NATIVE(sub_825BB010, AwardList__dtor);

// AwardList::_MeInitTextures(this): the column lists made (open textures and their urls), then for each column its
// icon's texture opened and its url written, and the cross icon (shown where a column cannot be earned) the same way.
void AwardList___MeInitTextures(uiAwardList_s* self) {
  ds::dsList2_s* textures = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(textures, static_cast<int32_t>(sizeof(Ptr<void>)), kColumnsGrowBy, 0);
  self->columnTextures = textures;
  ds::dsList2_s* paths = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(paths, static_cast<int32_t>(kAwardListPathChars * sizeof(char16_t)), kColumnsGrowBy, 0);
  self->columnPaths = paths;
  const uiAwardListFuncs_s* funcs = AwardFuncs(self);
  const uint32_t columns = funcs->getColumnCount(self);
  for (uint32_t column = 0; column < columns; ++column) {
    // Stage 1 inlines dsList2Insert for both lists.
    Ptr<void>* texture = static_cast<Ptr<void>*>(ds::dsList2Insert(self->columnTextures));
    const char* name = funcs->getColumnIcon(self, column);
    *texture = OpenTextureByName(name);
    char16_t* path = static_cast<char16_t*>(ds::dsList2Insert(self->columnPaths));
    WriteTexturePath(path, texture->get());
  }
  void* cross = OpenTextureByName("crossIcon");
  self->crossTexture = cross;
  WriteTexturePath(self->crossPath, cross);
}
DETIP_NATIVE(sub_825BB070, AwardList___MeInitTextures);

// AwardList::_MeReleaseTextures(this): every column's texture closed, both column lists destroyed and freed, and the
// cross icon's texture closed.
void AwardList___MeReleaseTextures(uiAwardList_s* self) {
  const uint32_t columns = AwardFuncs(self)->getColumnCount(self);
  for (uint32_t column = 0; column < columns; ++column) {
    ds::dsList2_s* textures = self->columnTextures;
    Ptr<void>* texture = reinterpret_cast<Ptr<void>*>(textures->base + textures->blockSize * column);
    asset::assetManCloseUnitX(asset::meFindUnitByData(texture->get()));
    *texture = nullptr;
  }
  FreeList2(self->columnTextures);
  self->columnTextures = nullptr;
  FreeList2(self->columnPaths);
  self->columnPaths = nullptr;
  asset::assetManCloseUnitX(asset::meFindUnitByData(self->crossTexture));
  self->crossTexture = nullptr;
  self->crossPath[0] = 0;
}
DETIP_NATIVE(sub_825BB2F0, AwardList___MeReleaseTextures);

// AwardList::FillList(this, unused, firstRow): the shared entries built on first use (the list fills and sorts them),
// then up to six rows from `firstRow` inserted into the list.
void AwardList__FillList(uiAwardList_s* self, uint32_t unused, int32_t firstRow) {
  self->firstRow = firstRow;
  ds::dsList2_s* entries = AwardListGetSharedEntries();
  self->entries = entries;
  if (entries->top == entries->base) {
    ds::dsList2ConstructX(entries, static_cast<int32_t>(sizeof(uiAwardListEntry_s)), kEntriesGrowBy, 0);
    const uiAwardListFuncs_s* funcs = AwardFuncs(self);
    funcs->fillList(self);
    funcs->sortList(self);
  }
  const int32_t rows = static_cast<int32_t>(self->entries->listSize) - self->firstRow;
  self->rowCount = rows;
  if (rows > kVisibleRows) {
    self->rowCount = kVisibleRows;
  }
  if (self->rowCount > 0) {
    self->hyper.list.inserting = 1;
    XuiListInsertItems(self->hyper.list.handle, 0, self->rowCount);
    self->hyper.list.inserting = 0;
  }
}
DETIP_NATIVE(sub_825BB428, AwardList__FillList);

// AwardList's row count (name proposed by stage 1: AwardList::GetItemCount)(this).
int32_t AwardList__GetItemCount(void* self) {
  return Award(self)->rowCount;
}
DETIP_NATIVE(sub_825BB4F8, AwardList__GetItemCount);

// AwardList::_MeOnGetSourceDataImage(this, data, handled): column 0 shows the item's own image; another column shows
// the cross icon when the column cannot be earned for the row's award, its texture when it was earned, and nothing
// when it was not yet. Handled, S_OK.
int32_t AwardList___MeOnGetSourceDataImage(void* instance, uiXuiSourceData_s* data, uint32_t* handled) {
  uiAwardList_s* self = Award(instance);
  const ds::dsList_s* items = self->hyper.list.items;
  const uiXuiListItem_s* item = reinterpret_cast<const uiXuiListItem_s*>(items->base + items->blockSize * static_cast<uint32_t>(data->item));
  const uint32_t column = static_cast<uint32_t>(data->index);
  const char16_t* path = nullptr;
  if (column == 0) {
    const uiXuiListImage_s* image = item->slots[0].image;
    path = image != nullptr ? image->url : nullptr;
  } else {
    const uiXuiHyperListUnit_s* award = uiXuiListItemGetHyperUnit(item);
    const int32_t tag = static_cast<int32_t>(award->data.word);
    const uiAwardListFuncs_s* funcs = AwardFuncs(self);
    if (funcs->getCanDoColumn(self, tag, column - 1) == 0) {
      path = self->crossPath;
    } else if (funcs->getColumnEnabled(self, tag, static_cast<uint32_t>(data->index) - 1) != 0) {
      ds::dsList2_s* paths = self->columnPaths;
      path = reinterpret_cast<const char16_t*>(paths->base + paths->blockSize * (static_cast<uint32_t>(data->index) - 1));
    }
  }
  data->image = path;
  *handled = 1;
  return kXuiOk;
}
DETIP_NATIVE(sub_825BB500, AwardList___MeOnGetSourceDataImage);

// AwardList::_MeSortList(this): the entries sorted by AwardList_meQuickSortFn when there are any.
void AwardList___MeSortList(void* instance) {
  ds::dsList2_s* entries = Award(instance)->entries;
  uint8_t* base = entries->base;
  if (entries->top <= base) {
    return;
  }
  crt::qsort(base, entries->listSize, entries->blockSize, AwardList_meQuickSortFn);
}
DETIP_NATIVE(sub_825BB748, AwardList___MeSortList);

// AwardList_meQuickSortFn(a, b): entries by their order key, then by name in collation order.
int32_t AwardList_meQuickSortFn(const void* a, const void* b) {
  const uiAwardListEntry_s* entryA = static_cast<const uiAwardListEntry_s*>(a);
  const uiAwardListEntry_s* entryB = static_cast<const uiAwardListEntry_s*>(b);
  const uint32_t keyA = entryA->level;
  const uint32_t keyB = entryB->level;
  if (keyA < keyB) {
    return -1;
  }
  if (keyA > keyB) {
    return 1;
  }
  const int32_t order = libcmt::wcscoll(entryA->name, entryB->name);
  if (order > 0) {
    return 1;
  }
  return order < 0 ? -1 : 0;
}
DETIP_NATIVE(sub_825BB778, AwardList_meQuickSortFn);

// AwardList::_MeInitHyperListUnit(this, unit, item, row): the unit of a row: the entry's name and its order key as the
// item's first two html texts, its tag's image, and the unit's first link set to the entry's tag. Returns 1.
uint32_t AwardList___MeInitHyperListUnit(void* instance, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t row) {
  uiAwardList_s* self = Award(instance);
  ds::dsList2_s* entries = self->entries;
  const uiAwardListEntry_s* entry = reinterpret_cast<const uiAwardListEntry_s*>(entries->base + entries->blockSize * (static_cast<uint32_t>(self->firstRow) + row));
  item->slots[0].text = uiXuiHtmlTextCreate();
  uiTextExpandIconTokens(item->slots[0].text, entry->name, 0, 0, kHtmlIconSize, 0);
  char16_t* scratch = uiTextBuffer();
  scratch[0] = 0;
  gl::glStringUnicodePrintf(scratch, kUiTextBufferSize, u"%u", entry->level);
  item->slots[1].text = uiXuiHtmlTextCreate();
  uiTextExpandIconTokens(item->slots[1].text, scratch, 0, 0, kHtmlIconSize, 0);
  uint8_t image[kAidSize];
  uiGameGetImageFromTag(entry->tag, image);
  uiXuiClassListItemSetImage(item, 0, image);
  unit->data.word = static_cast<uint32_t>(entry->tag);
  uiXuiHyperListLink_s& link = unit->links[0];
  link.kind = kLinkTag;
  link.shown = 1;
  link.data = entry->tag;
  link.gameId.key = 0xFF;
  link.gameId.id = 0;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  unit->linkCount = std::max(unit->linkCount, 1u);
  if (link.shown != 0) {
    unit->selected = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_825BB5F8, AwardList___MeInitHyperListUnit);

// awardListEntry_Serialise(stream, entry): an award entry: its tag (the call's result not kept in the stream's
// success), its name as 64 shorts and its order key. Returns 1.
int32_t awardListEntry_Serialise(serialise::serialiseStream_s* stream, uiAwardListEntry_s* entry) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(uiAwardListEntry_s));
  serialise::RWTagLeaveSuccess(stream, &entry->tag, "tag");
  stream->isSerialisingLoop = 1;
  for (uint32_t index = 0; index < kAwardEntryNameChars; ++index) {
    serialise::RWShort(stream, reinterpret_cast<uint16_t*>(&entry->name[index]), "name");
  }
  stream->isSerialisingLoop = 0;
  serialise::RWInt(stream, &entry->level, "level");
  return 1;
}
DETIP_NATIVE(sub_825BB7F0, awardListEntry_Serialise);

namespace {

void NullAward(void*) {}
uint32_t OneColumn(void*, int32_t, uint32_t) {
  return 1;
}
uint32_t ZeroColumn(void*, int32_t, uint32_t) {
  return 0;
}
uint32_t ZeroCount(void*) {
  return 0;
}
const char* NoIcon(void*, uint32_t) {
  return nullptr;
}

}  // namespace

// vtbl_AwardList (0x8214AA60): the hyper list's with the shared journal list message map (sub_825BF250), the award
// list's image source, deleting destructor, row count and unit fill; its own slots fill nothing (nullsub_1), sort,
// can do every column (ReturnOne), and answer 0 for the rest (rex_Null).
const uiAwardListFuncs_s* AwardListGetFuncs() {
  static const uiAwardListFuncs_s* const table = [] {
    uiAwardListFuncs_s* funcs = New<uiAwardListFuncs_s>();
    funcs->hyper = *XuiClassPinataHyperList_cGetFuncs();
    funcs->hyper.list.impl.dispatchMessageMap = Ingame_Journal_LeaderboardMenu_List__DispatchMessageMap;
    funcs->hyper.list.getSourceImage = AwardList___MeOnGetSourceDataImage;
    funcs->hyper.list.deletingDestructor = AwardList__vector_deleting_dtor;
    funcs->hyper.list.getItemCount = AwardList__GetItemCount;
    funcs->hyper.initHyperListUnit = AwardList___MeInitHyperListUnit;
    funcs->fillList = NullAward;
    funcs->sortList = AwardList___MeSortList;
    funcs->getCanDoColumn = OneColumn;
    funcs->getColumnEnabled = ZeroColumn;
    funcs->getColumnCount = ZeroCount;
    funcs->getColumnIcon = NoIcon;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
