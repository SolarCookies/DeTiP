// support_pinata_label, native: the pinata labels: the label workspace (the player's labels and their textures), drawing
// a label's elements into its texture, and the labels a pinata juice wears. The retail build also placed the journal's
// leaderboard read requests here (the source map puts them in this file): the two reads, the rows they returned, and
// which boards the journal may show.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_model.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_pending.h"
#include "game/support/support_pinata_label_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_tageditor.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_tageditor_types.h"
#include "lib/crt/crt.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace pinata_label;

namespace {

constexpr const char* kGlobalsName = "tags_globals";              // 0x8213DF00
constexpr const char* kDefaultAnimalTag = "default_animal_tag";   // 0x8213DF10

constexpr uint32_t kTextureSize = 256;
constexpr uint32_t kTextureFormat = 0x18280186;  // lis 6184, ori 390
constexpr uint32_t kTextureTypeTexture = 3;

constexpr uint32_t kCurrentPlayer = 0xFFFFFFFFu;
constexpr uint32_t kPlayerLabelStat = 9108;
constexpr uint32_t kMsgLabel = 321;
constexpr uint32_t kSessionKeyCurrent = 101;

// The pixel shader constants the label draws with: plain (7) or tinted by two colours (13).
constexpr uint32_t kConstantsPlain = 7;
constexpr uint32_t kConstantsTinted = 13;
constexpr uint32_t kTintColourA = 0x000000FFu;  // the word at 0x820E8FFC
constexpr uint32_t kTintColourB = 0xFFFFFFFFu;  // the word at 0x820E8FF8

constexpr float kByteToUnit = std::bit_cast<float>(0x3B808081u);  // 0x82161114, 1 / 255
constexpr float kCentreInset = std::bit_cast<float>(0x3DF5C28Fu);  // 0x82161BE8, 0.12

constexpr uint32_t kNodeElementData = 46085;  // lis 0, ori 46085
constexpr const char* kNameElements[kLabelElements] = {"elements[supportPinataLabelElement_Background]", "elements[supportPinataLabelElement_Border]", "elements[supportPinataLabelElement_Centre]"};  // 0x8213DF44, 0x8213DF74, 0x8213DFA0

// The tag texture objects' element in the tag list, and the pointer blocks of the lists of objects.
constexpr int32_t kPointerBlock = static_cast<int32_t>(sizeof(Ptr<void>));

// The label's raw data cleared and given `flags`.
void ClearRawData(supportPinataLabelRawData_s* rawData, uint8_t flags) {
  gl::glMemClear1(rawData, 0, static_cast<uint32_t>(sizeof(supportPinataLabelRawData_s)));
  rawData->flags = flags;
}

// The renderer's texture of a label made and wrapped in its dbTexture, as supportPinataLabelCreateTexture does it.
db::dbTexture_s* MakeTexture(db::dbTexture_s* texture, render::TextureId* d3dTexture, uint32_t width, uint32_t height) {
  const render::TextureId created = render::CreateGameTexture(width, height, 1u, 1u, 0u, kTextureFormat, 0u, kTextureTypeTexture);
  *d3dTexture = created;
  return db::dbTextureCreateDbTextureFromExistingD3DTexture(created, texture);
}

// An empty label in place: cleared raw data with `flags`, marked dirty, its texture made.
void ConstructEmptyLabel(supportPinataLabel_s* label, uint8_t flags) {
  ClearRawData(&label->rawData, flags);
  label->dirty = 1;
  MakeTexture(&label->texture, &label->d3dTexture, kTextureSize, kTextureSize);
}

// assetManOpen on a name printed from a format of the label globals and an index.
db::dbTexture_s* OpenIndexed(char* buffer, const char* format, uint32_t index) {
  asset::assetIdPrintf(buffer, format, index);
  return static_cast<db::dbTexture_s*>(asset::assetManOpen(buffer));
}

// A dsList2_s's memory let go (unless kept for reuse) and the list emptied.
void ReleaseList2(ds::dsList2_s* list) {
  uint8_t* const base = list->base.get();
  if (base != nullptr && reinterpret_cast<uintptr_t>(base) != UINTPTR_MAX && ds::meKeepSpareList(list) == 0) {
    gl::glMemFree(list->base.get());
  }
  list->base = nullptr;
  list->max = nullptr;
  list->listSize = 0;
  list->blockSize = 0;
  list->allocSize = 0;
  list->top = nullptr;
}

// The object of each block of a list of object pointers.
template <typename Visit>
void ForEachObject(const ds::dsList2_s* list, Visit visit) {
  const uint8_t* const top = list->top.get();
  for (const uint8_t* entry = list->base.get(); entry < top; entry += sizeof(Ptr<void>)) {
    visit(reinterpret_cast<const Ptr<void>*>(entry)->get());
  }
}

// The entry `element - 1` of a workspace texture list, null for element 0.
void* TextureListEntry(const ds::dsList2_s* list, uint32_t element) {
  const int32_t index = static_cast<int32_t>(element) - 1;
  if (index == -1) {
    return nullptr;
  }
  const uint8_t* block = list->base.get() + static_cast<uint32_t>(list->blockSize) * static_cast<uint32_t>(index);
  return reinterpret_cast<const Ptr<void>*>(block)->get();
}

// An entry's texture (the texture list's +140). Retail quirk: for element 0 there is no entry and the original reads
// its texture from guest address 140; natively there is no texture.
db::dbTexture_s* TextureOfEntry(const void* entry) {
  return entry != nullptr ? static_cast<const ui::uiTagEditorTextureList_s*>(entry)->texture.get() : nullptr;
}

}  // namespace

// supportPinataLabelWorkspaceConstruct(): the label workspace allocated: the label globals and their units opened, the
// current and own labels and the four players' labels made empty with their textures.
supportPinataLabelWorkspace_s* supportPinataLabelWorkspaceConstruct() {
  uint8_t aid[asset::kAidSize];
  auto* workspace = static_cast<supportPinataLabelWorkspace_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(supportPinataLabelWorkspace_s))));
  game::gameAssetRefGetAid(kGlobalsName, aid);
  auto* globals = static_cast<supportPinataLabelGlobals_s*>(asset::assetManOpen_821D1CD0(aid));
  workspace->globals = globals;
  workspace->tagColours = static_cast<supportPinataLabelColourTable_s*>(asset::assetManOpen(globals->names[kLabelGlobalsTagColours].c_str()));
  workspace->defaultTexture = static_cast<db::dbTexture_s*>(asset::assetManOpen(workspace->globals->names[kLabelGlobalsDefault].c_str()));
  workspace->plainTexture = static_cast<db::dbTexture_s*>(asset::assetManOpen(workspace->globals->names[kLabelGlobalsPlain].c_str()));
  workspace->spare = asset::assetManOpen(workspace->globals->names[kLabelGlobalsSpare].c_str());
  supportPinataLabel_s* current = &workspace->current;
  ClearRawData(&current->rawData, kLabelFlagDefault);
  current->dirty = 1;
  supportPinataLabelCreateTexture(&current->texture, &current->d3dTexture, kTextureSize, kTextureSize);
  for (supportPinataLabel_s& player : workspace->players) {
    ConstructEmptyLabel(&player, kLabelFlagDefault);
  }
  ConstructEmptyLabel(&workspace->own, kLabelFlagDefault);
  workspace->listUnits[0] = nullptr;
  workspace->listUnits[1] = nullptr;
  workspace->listUnits[2] = nullptr;
  workspace->listsLoaded = 0;
  return workspace;
}
DETIP_NATIVE(sub_8257F5D0, supportPinataLabelWorkspaceConstruct);

// supportPinataLabelWorkspaceRequireTextureLists(workspace): the texture lists the label editor picks from built: two
// lists of owned objects, the background, border and centre texture lists, one tag texture object per tag colour, and
// the three units they need.
void supportPinataLabelWorkspaceRequireTextureLists(supportPinataLabelWorkspace_s* workspace) {
  workspace->listsLoaded = 1;
  ds::dsList2ConstructX(&workspace->pointerLists[0], kPointerBlock, 3, 0);
  ds::dsList2ConstructX(&workspace->pointerLists[1], kPointerBlock, 3, 0);
  ui::TagEditor_TextureList__Create(&workspace->textureLists[kLabelElementBackground], workspace->globals->names[kLabelGlobalsBackgroundList].c_str(), 0u);
  ui::TagEditor_TextureList__Create(&workspace->textureLists[kLabelElementBorder], workspace->globals->names[kLabelGlobalsBorderList].c_str(), 1u);
  const supportPinataLabelGlobals_s* globals = workspace->globals.get();
  ui::TagEditor_TextureList__CreateFromTwoLists(&workspace->textureLists[kLabelElementCentre], globals->names[kLabelGlobalsCentreListA].c_str(), globals->names[kLabelGlobalsCentreListB].c_str());
  const supportPinataLabelColourTable_s* tags = workspace->tagColours.get();
  ds::dsList2_s* list = &workspace->tagList;
  const uint32_t* name = tags->colours.data();
  const int32_t count = tags->count;
  if (count > 0) {
    ds::dsList2ConstructX(list, kPointerBlock, count, 0);
    for (int32_t i = 0; i < count; ++i) {
      // dsList2 append, inlined: the list grown when full, one more block.
      if (list->top == list->max) {
        ds::meRealloc(list, list->allocSize);
      }
      uint8_t* const slot = list->top.get();
      list->listSize = static_cast<uint16_t>(list->listSize + 1);
      list->top = slot + list->blockSize;
      *reinterpret_cast<Ptr<void>*>(slot) = ui::TagEditor_TagColour__Create(i, *name);
      ++name;
    }
  }
  workspace->listUnits[0] = asset::assetManOpen(workspace->globals->names[kLabelGlobalsListUnitA].c_str());
  workspace->listUnits[1] = asset::assetManOpen(workspace->globals->names[kLabelGlobalsListUnitB].c_str());
  workspace->listUnits[2] = asset::assetManOpen(workspace->globals->names[kLabelGlobalsListUnitC].c_str());
}
DETIP_NATIVE(sub_8257F748, supportPinataLabelWorkspaceRequireTextureLists);

// supportPinataLabelWorkspaceReleaseTextureLists(workspace): what RequireTextureLists built let go: the owned objects
// deleted, the texture lists destroyed through their virtual destructors, the lists emptied and the units closed.
void supportPinataLabelWorkspaceReleaseTextureLists(supportPinataLabelWorkspace_s* workspace) {
  workspace->listsLoaded = 0;
  for (ds::dsList2_s& list : workspace->pointerLists) {
    ForEachObject(&list, [](void* object) { ui::TagEditor_ItemFree(static_cast<ui::uiTagEditorItem_s*>(object)); });
    ReleaseList2(&list);
  }
  for (ds::dsList2_s& list : workspace->textureLists) {
    ForEachObject(&list, [](void* object) {
      if (object != nullptr) {
        auto* const item = static_cast<ui::uiTagEditorItem_s*>(object);
        item->vtable->deletingDestructor(item, 1);
      }
    });
    ReleaseList2(&list);
  }
  ForEachObject(&workspace->tagList, [](void* object) { ui::TagEditor_ItemFree(static_cast<ui::uiTagEditorItem_s*>(object)); });
  ReleaseList2(&workspace->tagList);
  for (Ptr<void>& unit : workspace->listUnits) {
    asset::assetManCloseData(unit.get());
    unit = nullptr;
  }
}
DETIP_NATIVE(sub_8257F8C8, supportPinataLabelWorkspaceReleaseTextureLists);

// supportPinataLabelWorkspaceTick(workspace): every dirty label drawn again: the current one, the local player's (after
// it takes the player's saved label) and those of the session's connected members.
void supportPinataLabelWorkspaceTick(supportPinataLabelWorkspace_s* workspace) {
  if (workspace->current.dirty != 0) {
    supportPinataLabelTick(&workspace->current, workspace);
  }
  meSupportPinataLabelTickPlayer(player::playerInstGetCurrentPlayer(), &workspace->own);
  if (workspace->own.dirty != 0) {
    supportPinataLabelTick(&workspace->own, workspace);
  }
  live::liveSessionInst_s* session = live::liveSessionsGetDefault();
  for (int32_t i = 0; i < static_cast<int32_t>(kLabelWorkspacePlayers); ++i) {
    supportPinataLabel_s* label = &workspace->players[i];
    if (session != nullptr) {
      const uint8_t member = static_cast<uint8_t>(i);
      if (live::liveSessionInstIsMemberConnected(session, member) != 0) {
        meSupportPinataLabelTickPlayer(player::playerInstGetFromKey(member), label);
      }
    }
    if (label->dirty != 0) {
      supportPinataLabelTick(label, workspace);
    }
  }
}
DETIP_NATIVE(sub_8257FAA0, supportPinataLabelWorkspaceTick);

// supportPinataLabelTick(label, workspace): the label drawn into its texture (made first when it has none). A default
// or plain label draws alone; otherwise each element's texture comes from the loaded texture lists, or from the label
// globals' units opened for the drawing and closed after.
void supportPinataLabelTick(supportPinataLabel_s* label, supportPinataLabelWorkspace_s* workspace) {
  label->dirty = 0;
  if ((label->texture.flags & kLabelTextureMade) == 0) {
    supportPinataLabelCreateTexture(&label->texture, &label->d3dTexture, kTextureSize, kTextureSize);
  }
  const uint8_t flags = label->rawData.flags;
  if ((flags & kLabelFlagDefault) != 0 || (flags & kLabelFlagPlain) != 0) {
    supportPinataLabelDraw(label, workspace, &label->texture, nullptr, nullptr, nullptr);
    return;
  }
  const supportPinataLabelElementData_s* elements = label->rawData.elements;
  if (workspace->listsLoaded != 0) {
    void* const background = TextureListEntry(&workspace->textureLists[kLabelElementBackground], elements[kLabelElementBackground].texture);
    void* const border = TextureListEntry(&workspace->textureLists[kLabelElementBorder], elements[kLabelElementBorder].texture);
    void* const centre = TextureListEntry(&workspace->textureLists[kLabelElementCentre], elements[kLabelElementCentre].texture);
    db::dbTexture_s* const centreTexture = TextureOfEntry(centre);
    db::dbTexture_s* const borderTexture = TextureOfEntry(border);
    db::dbTexture_s* const backgroundTexture = TextureOfEntry(background);
    supportPinataLabelDraw(label, workspace, &label->texture, backgroundTexture, borderTexture, centreTexture);
    return;
  }
  char backgroundName[kLabelGlobalsNameSize];
  char borderName[kLabelGlobalsNameSize];
  char centreName[kLabelGlobalsNameSize];
  db::dbTexture_s* const background = OpenIndexed(backgroundName, workspace->globals->names[kLabelGlobalsBackgroundFormat].c_str(), elements[kLabelElementBackground].texture);
  db::dbTexture_s* const border = OpenIndexed(borderName, workspace->globals->names[kLabelGlobalsBorderFormat].c_str(), elements[kLabelElementBorder].texture);
  const uint8_t centreFlags = label->rawData.flags;
  const uint32_t centreIndex = elements[kLabelElementCentre].texture;
  const supportPinataLabelGlobals_s* globals = workspace->globals.get();
  db::dbTexture_s* centre = nullptr;
  if ((centreFlags & kLabelFlagAlternateCentre) != 0) {
    centre = OpenIndexed(centreName, globals->names[kLabelGlobalsPatternFormat].c_str(), centreIndex);
  } else {
    centre = OpenIndexed(centreName, globals->names[kLabelGlobalsCentreFormat].c_str(), centreIndex);
  }
  supportPinataLabelDraw(label, workspace, &label->texture, background, border, centre);
  asset::assetManCloseData(background);
  asset::assetManCloseData(border);
  asset::assetManCloseData(centre);
}
DETIP_NATIVE(sub_8257FBA8, supportPinataLabelTick);

// supportPinataLabelDraw(label, workspace, texture, background, border, centre): the label drawn offscreen into its
// texture: the default label's texture, the plain texture tinted, or the background, centre and border elements.
void supportPinataLabelDraw(supportPinataLabel_s* label, supportPinataLabelWorkspace_s* workspace, db::dbTexture_s* texture, db::dbTexture_s* background, db::dbTexture_s* border, db::dbTexture_s* centre) {
  const supportPinataLabelRect_s rect{0, 0, static_cast<int32_t>(kTextureSize), static_cast<int32_t>(kTextureSize)};
  ui::uiOffscreenBegin(&rect);
  const uint8_t flags = label->rawData.flags;
  if ((flags & kLabelFlagDefault) != 0) {
    db::dbTexture_s* const source = workspace->defaultTexture.get();
    if (source != nullptr) {
      const render::TextureRef header = db::dbTextureGetCurrentFrameHeader(source);
      render::SetPixelShaderConstant(0, ml::mlVec4{1.0f, 1.0f, 1.0f, 1.0f});
      ui::uiOffscreenDrawTexture(&rect, header, 1u, 2u, kConstantsPlain);
    }
  } else if ((flags & kLabelFlagPlain) != 0) {
    supportPinataLabelDrawTexture(workspace->plainTexture.get(), &rect, 0u, kTintColourA, kTintColourB, 1.0f);
  } else {
    supportPinataLabelDrawElement(label, kLabelElementBackground, background, workspace, &rect, 1.0f);
    supportPinataLabelDrawElement(label, kLabelElementCentre, centre, workspace, &rect, 1.0f);
    supportPinataLabelDrawElement(label, kLabelElementBorder, border, workspace, &rect, 1.0f);
  }
  ui::uiOffscreenResolve(db::dbTextureGetCurrentFrameHeader(texture));
}
DETIP_NATIVE(sub_8257FD80, supportPinataLabelDraw);

// supportPinataLabelDrawElement(label, element, texture, workspace, rect, alpha): one element drawn in its primary and
// secondary colours (the workspace's colour table). A pattern centre (label flag 2) is drawn tinted over the whole rect;
// a picture centre (flag 2 clear) untinted and inset by 12% of the rect on each side.
void supportPinataLabelDrawElement(const supportPinataLabel_s* label, uint32_t element, db::dbTexture_s* texture, const supportPinataLabelWorkspace_s* workspace, const supportPinataLabelRect_s* rect, float alpha) {
  supportPinataLabelRect_s local = *rect;
  uint32_t tinted = 1;
  if (element == kLabelElementCentre) {
    tinted = (label->rawData.flags >> 1) & 1u;
    if (tinted == 0) {
      const int32_t width = static_cast<int32_t>(static_cast<uint32_t>(local.right) - static_cast<uint32_t>(local.left));
      const int32_t height = static_cast<int32_t>(static_cast<uint32_t>(local.bottom) - static_cast<uint32_t>(local.top));
      const float insetX = static_cast<float>(width) * kCentreInset;
      const float insetY = static_cast<float>(height) * kCentreInset;
      const float newLeft = static_cast<float>(local.left) + insetX;
      const float newRight = static_cast<float>(local.right) - insetX;
      const float newBottom = static_cast<float>(local.bottom) - insetY;
      const float newTop = static_cast<float>(local.top) + insetY;
      local.left = ml::fpu::ConvertToInt32TowardZero(newLeft);
      local.right = ml::fpu::ConvertToInt32TowardZero(newRight);
      local.bottom = ml::fpu::ConvertToInt32TowardZero(newBottom);
      local.top = ml::fpu::ConvertToInt32TowardZero(newTop);
    }
  }
  const supportPinataLabelElementData_s& data = label->rawData.elements[element];
  const supportPinataLabelColourTable_s* colours = workspace->tagColours.get();
  const uint32_t colourA = colours->colours[data.primaryColour];
  const uint32_t colourB = colours->colours[data.secondaryColour];
  supportPinataLabelDrawTexture(texture, &local, tinted, colourA, colourB, alpha);
}
DETIP_NATIVE(sub_8257FEE8, supportPinataLabelDrawElement);

// supportPinataLabelRawDataIsValid(rawData): nonzero for a default or plain label, or a full label (flags 2) whose
// three elements all have a texture.
uint32_t supportPinataLabelRawDataIsValid(const supportPinataLabelRawData_s* rawData) {
  if (rawData == nullptr) {
    return 0;
  }
  const uint8_t flags = rawData->flags;
  if ((flags & kLabelFlagDefault) != 0 || (flags & kLabelFlagPlain) != 0) {
    return 1;
  }
  if (flags != kLabelFlagAlternateCentre) {
    return 0;
  }
  if (rawData->elements[kLabelElementBackground].texture == 0 || rawData->elements[kLabelElementBorder].texture == 0 || rawData->elements[kLabelElementCentre].texture == 0) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_82580088, supportPinataLabelRawDataIsValid);

bool supportPinataLabelCanBeDrawn(const supportPinataLabelRawData_s* rawData) {
  if ((rawData->flags & (kLabelFlagDefault | kLabelFlagPlain)) != 0) {
    return true;
  }
  const supportPinataLabelWorkspace_s* const workspace = GardenLabels();
  const uint32_t formats[kLabelElements] = {kLabelGlobalsBackgroundFormat, kLabelGlobalsBorderFormat, (rawData->flags & kLabelFlagAlternateCentre) != 0 ? kLabelGlobalsPatternFormat : kLabelGlobalsCentreFormat};
  const size_t colours = workspace->tagColours->colours.size();
  for (uint32_t i = 0; i < kLabelElements; ++i) {
    const supportPinataLabelElementData_s& element = rawData->elements[i];
    char name[kLabelGlobalsNameSize];
    uint8_t aid[asset::kAidSize];
    asset::assetIdPrintf(name, workspace->globals->names[formats[i]].c_str(), element.texture);
    asset::statsCommonGetStatsAidFromTag(name, aid);
    if (asset::assetDbExists(aid) == 0 || element.primaryColour >= colours || element.secondaryColour >= colours) {
      return false;
    }
  }
  return true;
}

// supportPinataLabelDrawTexture(texture, rect, tinted, colourA, colourB, alpha): a texture drawn into the offscreen
// rect, tinted by two colours (their top three bytes, each / 255) or plain white, at alpha.
void supportPinataLabelDrawTexture(db::dbTexture_s* texture, const supportPinataLabelRect_s* rect, uint32_t tinted, uint32_t colourA, uint32_t colourB, float alpha) {
  if (texture == nullptr) {
    return;
  }
  const render::TextureRef header = db::dbTextureGetCurrentFrameHeader(texture);
  uint32_t constants = kConstantsPlain;
  if (tinted != 0) {
    const float a0 = static_cast<float>(colourA >> 24);
    const float a1 = static_cast<float>((colourA >> 16) & 0xFFu);
    const float a2 = static_cast<float>((colourA >> 8) & 0xFFu);
    const float b0 = static_cast<float>(colourB >> 24);
    const float b1 = static_cast<float>((colourB >> 16) & 0xFFu);
    const float b2 = static_cast<float>((colourB >> 8) & 0xFFu);
    render::SetPixelShaderConstant(0, ml::mlVec4{a0 * kByteToUnit, a1 * kByteToUnit, a2 * kByteToUnit, alpha});
    render::SetPixelShaderConstant(1, ml::mlVec4{b0 * kByteToUnit, b1 * kByteToUnit, b2 * kByteToUnit, alpha});
    constants = kConstantsTinted;
  } else {
    render::SetPixelShaderConstant(0, ml::mlVec4{1.0f, 1.0f, 1.0f, alpha});
  }
  ui::uiOffscreenDrawTexture(rect, header, 1u, 2u, constants);
}
DETIP_NATIVE(sub_825800E8, supportPinataLabelDrawTexture);

// supportPinataLabelCreate(rawData): a new label of the raw data, dirty, with its 256 by 256 texture.
supportPinataLabel_s* supportPinataLabelCreate(const supportPinataLabelRawData_s* rawData) {
  auto* label = static_cast<supportPinataLabel_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(supportPinataLabel_s))));
  supportPinataLabelSet(&label->rawData, rawData);
  label->dirty = 1;
  supportPinataLabelCreateTexture(&label->texture, &label->d3dTexture, kTextureSize, kTextureSize);
  return label;
}
DETIP_NATIVE(sub_825802A0, supportPinataLabelCreate);

// supportPinataLabelSet(label, rawData): the label takes a copy of the raw data, or becomes a default label without.
void supportPinataLabelSet(supportPinataLabelRawData_s* label, const supportPinataLabelRawData_s* rawData) {
  if (rawData == nullptr) {
    ClearRawData(label, kLabelFlagDefault);
    return;
  }
  if (label == rawData) {
    return;
  }
  std::memcpy(label, rawData, sizeof(supportPinataLabelRawData_s));
}
DETIP_NATIVE(sub_82580308, supportPinataLabelSet);

// supportPinataLabelCreateTexture(texture, d3dTexture, width, height): a renderer texture made, kept in *d3dTexture,
// and wrapped in the dbTexture.
db::dbTexture_s* supportPinataLabelCreateTexture(db::dbTexture_s* texture, render::TextureId* d3dTexture, uint32_t width, uint32_t height) {
  return MakeTexture(texture, d3dTexture, width, height);
}
DETIP_NATIVE(sub_825803C0, supportPinataLabelCreateTexture);

// supportPinataLabelCreateTextureOverride(inst, texture): a texture override of the model's default_animal_tag texture
// that shows the label (made once the graphics thread is idle).
gl::glModelTexOverride_s* supportPinataLabelCreateTextureOverride(avatar::avatarInst_s* inst, db::dbTexture_s* texture) {
  // The avatar's draw model is the glModel_s the override is made on.
  gl::glModelTexOverride_s* override = gl::glModelTexOverrideAlloc(inst->_model.draw, kDefaultAnimalTag);
  app::appScene_s* scene = inst->scene.get();
  if (scene != nullptr) {
    scene::sceneMainPinataStallUntilGraphicsThreadIdle(scene);
  }
  if (override == nullptr) {
    return nullptr;
  }
  gl::glModelTexOverrideReplaceTexture(override, texture, 0u);
  return override;
}
DETIP_NATIVE(sub_82580428, supportPinataLabelCreateTextureOverride);

void supportPinataLabelReleaseTextureOverride(Ptr<void>* slot) {
  auto* const override = static_cast<gl::glModelTexOverride_s*>(slot->get());
  if (override == nullptr) {
    return;
  }
  gl::glModelTexOverrideRestore(override);
  gl::glMemFree(override);
  *slot = nullptr;
}

// supportPinataLabelApplyPlayersLabel(inst): the pinata wears its player's label now, and the change is sent.
void supportPinataLabelApplyPlayersLabel(avatar::avatarInst_s* inst) {
  pinatajuice::JuiceOf(inst)->labelIsPlayerLabel = 1;
  db::dbTexture_s* texture = supportPinataLabelGetCurrentTexture(inst);
  if (texture != nullptr) {
    pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(inst);
    supportPinataLabelClearTextureOverrides(juice);
    juice->labelTexOverride = supportPinataLabelCreateTextureOverride(inst, texture);
  }
  supportPinataMsg_Send_ValueChanged(inst);
}
DETIP_NATIVE(sub_825804A0, supportPinataLabelApplyPlayersLabel);

// supportPinataLabelApplyOriginalOwnersLabel(inst): the pinata wears its original owner's label again.
void supportPinataLabelApplyOriginalOwnersLabel(avatar::avatarInst_s* inst) {
  pinatajuice::JuiceOf(inst)->labelIsPlayerLabel = 0;
  db::dbTexture_s* texture = supportPinataLabelGetCurrentTexture(inst);
  if (texture != nullptr) {
    pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(inst);
    supportPinataLabelClearTextureOverrides(juice);
    juice->labelTexOverride = supportPinataLabelCreateTextureOverride(inst, texture);
  }
}
DETIP_NATIVE(sub_825804F8, supportPinataLabelApplyOriginalOwnersLabel);

// supportPinataLabelSetOriginalOwnersLabel(inst, rawData): the juice keeps its own copy of the original owner's label.
void supportPinataLabelSetOriginalOwnersLabel(avatar::avatarInst_s* inst, const supportPinataLabelRawData_s* rawData) {
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(inst);
  auto* copy = static_cast<supportPinataLabelRawData_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(supportPinataLabelRawData_s))));
  *copy = *rawData;
  if (juice->originalOwnersLabelData != nullptr) {
    gl::glMemFree(juice->originalOwnersLabelData.get());
    juice->originalOwnersLabelData = nullptr;
  }
  juice->originalOwnersLabelData = copy;
}
DETIP_NATIVE(sub_82580548, supportPinataLabelSetOriginalOwnersLabel);

// supportPinataLabelCreateTextureFromRawData(d3dTexture, rawData, workspace): a label texture drawn from raw data (a
// plain label without), its renderer texture in *d3dTexture; returns the dbTexture made of the frame's header.
db::dbTexture_s* supportPinataLabelCreateTextureFromRawData(render::TextureId* d3dTexture, const supportPinataLabelRawData_s* rawData, supportPinataLabelWorkspace_s* workspace) {
  supportPinataLabel_s label;
  if (rawData != nullptr) {
    supportPinataLabelSet(&label.rawData, rawData);
    label.dirty = 1;
  } else {
    ClearRawData(&label.rawData, kLabelFlagPlain);
    label.dirty = 1;
  }
  supportPinataLabelCreateTexture(&label.texture, &label.d3dTexture, kTextureSize, kTextureSize);
  if (label.dirty != 0) {
    supportPinataLabelTick(&label, workspace);
  }
  *d3dTexture = label.d3dTexture;
  const render::TextureRef header = db::dbTextureGetCurrentFrameHeader(&label.texture);
  return db::dbTextureCreateDbTextureFromExistingD3DTexture(header.texture, nullptr);
}
DETIP_NATIVE(sub_825805E0, supportPinataLabelCreateTextureFromRawData);

// supportPinataLabelGetPlayersLabelTexture(player): the label of a player (-1 for the active scene's cursor's player):
// a session player's label, or the local player's.
supportPinataLabel_s* supportPinataLabelGetPlayersLabelTexture(uint32_t player) {
  supportPinataLabelWorkspace_s* labels = GardenLabels();
  app::appScene_s* scene = ActiveScene();
  cursor::cursorMain_s* cursors = scene != nullptr ? SceneCursors(scene) : nullptr;
  cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(cursors, static_cast<uint8_t>(player));
  if (cursor != nullptr && cursor::cursorInstGetIsRemote(cursor) != 0) {
    player = cursor::cursorInstGetRemoteKey(cursor);
  }
  const int32_t index = static_cast<int8_t>(player);
  if (!(index > -1)) {
    return &labels->own;
  }
  return &labels->players[index];
}
DETIP_NATIVE(sub_82580690, supportPinataLabelGetPlayersLabelTexture);

// gardenMainGetLabels(player): the texture of a player's label (a session player's, or the local player's for -1).
db::dbTexture_s* gardenMainGetLabels(uint32_t player) {
  supportPinataLabelWorkspace_s* labels = GardenLabels();
  const int32_t index = static_cast<int8_t>(player);
  if (!(index > -1)) {
    return &labels->own.texture;
  }
  return &labels->players[index].texture;
}
DETIP_NATIVE(sub_82580758, gardenMainGetLabels);

// supportPinataLabelGetCurrentTexture(inst): the texture of the label the pinata shows: its player's own label, or
// the original owner's label put in the workspace's current label (drawn on the next tick), or the plain texture.
db::dbTexture_s* supportPinataLabelGetCurrentTexture(avatar::avatarInst_s* inst) {
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(inst);
  // Retail quirk: the original reads the player's label flag before it tests for a juice (from guest address 724 when
  // there is none); natively a missing juice has no flag.
  if (juice != nullptr && juice->labelIsPlayerLabel != 0) {
    return gardenMainGetLabels(kCurrentPlayer);
  }
  if (juice != nullptr) {
    const supportPinataLabelRawData_s* rawData = juice->originalOwnersLabelData.get();
    if (rawData == nullptr && juice->labelIsPlayerLabel != 0) {
      rawData = &supportPinataLabelGetPlayersLabelTexture(kCurrentPlayer)->rawData;
    }
    if (rawData != nullptr) {
      garden::gardenMain_s* garden = garden::gardenMainGetGarden();
      if (garden == nullptr) {
        return nullptr;
      }
      supportPinataLabelWorkspace_s* labels = garden::gardenMainGetLabelWorkspace(garden);
      supportPinataLabelSet(&labels->current.rawData, rawData);
      labels->current.dirty = 1;
      return &labels->current.texture;
    }
  }
  return GardenLabels()->plainTexture.get();
}
DETIP_NATIVE(sub_825807B8, supportPinataLabelGetCurrentTexture);

// supportPinataLabelClearTextureOverrides(juice): the label's texture override taken off the model and freed.
void supportPinataLabelClearTextureOverrides(pinatajuice::pinatajuiceInst_s* juice) {
  auto* override = static_cast<gl::glModelTexOverride_s*>(juice->labelTexOverride.get());
  if (override == nullptr) {
    return;
  }
  gl::glModelTexOverrideReplaceTexture(override, nullptr, 0u);
  gl::glMemFree(override);
  juice->labelTexOverride = nullptr;
}
DETIP_NATIVE(sub_82580898, supportPinataLabelClearTextureOverrides);

// supportPinataLabelSave(rawData): the current player's label saved: stored in the save data, the stat set, the game
// autosaved, and in a multiplayer game the label sent to the session (the player's key, then the raw data).
void supportPinataLabelSave(const supportPinataLabelRawData_s* rawData) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  supportPinataLabelSet(player::profileInstGetLabel(player::playerInstGetProfile(player)), rawData);
  supportPinataMsg_Send_SetClearPlayerStat(kPlayerLabelStat, 1u);
  supportPinataSaveGameAutoSaveToDefaultSpot(1u, 1u, 0u, 0u);
  if (live::liveSessionInstIsMultiplayerGame(kSessionKeyCurrent) == 0) {
    return;
  }
  uint8_t message[1 + sizeof(supportPinataLabelRawData_s)];
  const supportPinataLabelRawData_s* saved = player::profileInstGetLabel(player::playerInstGetProfile(player));
  message[0] = player::playerInstGetKey(player);
  std::memcpy(message + 1, saved, sizeof(supportPinataLabelRawData_s));
  live::liveSessionGroupSendMessage(live::liveSessionsGetCurrent(), 2u, 0xFFFFFFFFu, 1u, kMsgLabel, kChannelGame, message, nullptr, 0u, 0u);
}
DETIP_NATIVE(sub_825808F8, supportPinataLabelSave);

// meSupportPinataLabelTickPlayer(player, label): a player's label follows the label in the player's save data, marked
// dirty when it changed.
void meSupportPinataLabelTickPlayer(player::playerInst_s* player, supportPinataLabel_s* label) {
  if (player == nullptr) {
    return;
  }
  player::profileInst_s* profile = player::playerInstGetProfile(player);
  if (profile == nullptr) {
    return;
  }
  const supportPinataLabelRawData_s* saved = player::profileInstGetLabel(profile);
  if (std::memcmp(&label->rawData, saved, sizeof(supportPinataLabelRawData_s)) == 0) {
    return;
  }
  label->rawData = *saved;
  label->dirty = 1;
}
DETIP_NATIVE(sub_82580A28, meSupportPinataLabelTickPlayer);

// supportPinataLabelElementData_Serialise(stream, element): an element's colours and texture. Always 1.
int32_t supportPinataLabelElementData_Serialise(serialise::serialiseStream_s* stream, supportPinataLabelElementData_s* element) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataLabelElementData_s)));
  serialise::RWByte(stream, &element->primaryColour, "primaryColour");
  serialise::RWByte(stream, &element->secondaryColour, "secondaryColour");
  serialise::RWByte(stream, &element->texture, "texture");
  return 1;
}
DETIP_NATIVE(sub_82580B30, supportPinataLabelElementData_Serialise);

// supportPinataLabelRawData_Serialise(stream, rawData): the three elements and the flags. Always 1.
int32_t supportPinataLabelRawData_Serialise(serialise::serialiseStream_s* stream, supportPinataLabelRawData_s* rawData) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataLabelRawData_s)));
  for (uint32_t i = 0; i < kLabelElements; ++i) {
    serialise::RWStructure(stream, &rawData->elements[i], kNameElements[i], kNodeElementData, 1u, supportPinataLabelElementData_Serialise);
  }
  serialise::RWByte(stream, &rawData->flags, "flags");
  return 1;
}
DETIP_NATIVE(sub_82580C70, supportPinataLabelRawData_Serialise);

namespace {

constexpr uint32_t kTitleId = 0x4D53085F;
constexpr double kStepsPerRead = std::bit_cast<double>(0x3FB2492492492492ull);  // 0x82161890, 1 / 14
constexpr int32_t kBoardWithFriends = 2;  // the board that also reads view 7
constexpr uint32_t kKindRating = 2;        // a read around a rating, the only kind a rank window looks in
constexpr uint32_t kFriendsView = 7;
constexpr float kNever = -1.0f;  // 0x820F5ABC

constexpr uint32_t kHistoryEventMet = 1;
constexpr uint32_t kColumnTag = 1;

// The rank window the journal shows: 20 rows, starting 10 above the player.
constexpr uint32_t kWindowRows = 19;
constexpr uint32_t kWindowAbove = 10;

// The formats the columns are printed with (0x8212994C, 0x82119BF4, 0x8213DFCC, 0x8213DFDC, 0x82119F44, 0x8213DFD8).
constexpr const char16_t* kFormatGamertag = u"%hs";
constexpr const char16_t* kFormatRank = u"%d";
constexpr const char16_t* kFormatStat = u"%I64d";
constexpr const char16_t* kFormatString = u"%ls";
constexpr const char16_t* kFormatUnknown = u"";
constexpr const char16_t* kFormatNoTime = u"-";
constexpr float kTimeScale = std::bit_cast<float>(0xBA83126Fu);  // 0x820CA514, -0.001: the stat holds negated milliseconds
constexpr float kNoTimeLow = std::bit_cast<float>(0xBDCCCCCDu);  // 0x821614C8, -0.1
constexpr float kNoTimeHigh = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720, 0.1
constexpr uint32_t kGamertagSize = 16;

supportPinataLeaderboardRequest_s& Request(uint32_t request) {
  return supportPinataLeaderboardsGetReads()->requests[request];
}

uint32_t BoardViewId(uint32_t board) {
  return supportPinataLeaderboardsGetBoards()[board].viewId;
}

// The results of a read for a board, when it has the row.
leaderboard::leaderboardResults_s* ResultsWithRow(leaderboard::leaderboardRead_s* read, uint32_t viewId, uint32_t row) {
  leaderboard::leaderboardResults_s* results = leaderboard::meGetLeaderboardResults(read, viewId);
  if (results == nullptr || row >= results->rowCount) {
    return nullptr;
  }
  return results;
}

// A zeroed allocation of `size` bytes, null when it failed.
void* AllocCleared(uint32_t size) {
  void* memory = gl::glMemAlloc(size);
  if (memory != nullptr) {
    std::memset(memory, 0, size);
  }
  return memory;
}

// The text buffer filled with one argument; returns the buffer.
template <typename T>
const char16_t* PrintColumn(const char16_t* format, T value) {
  char16_t* buffer = ui::uiGetTextBuffer();
  gl::glStringUnicodePrintf(buffer, ui::kTextBufferSize, format, value);
  return buffer;
}

}  // namespace

// The journal's leaderboard reads (the guest's at 0x83D1BFE8), a module global natively.
supportPinataLeaderboardReads_s* supportPinataLeaderboardsGetReads() {
  static supportPinataLeaderboardReads_s reads{};
  return &reads;
}

// What the leaderboards read controller reads and writes in place: the read mode (+160), the controllers in the scenes
// (+164) and the two requests' reads (+1832, 1792 bytes apart).
int32_t* supportPinataLeaderboardsReadGetState() {
  return &supportPinataLeaderboardsGetReads()->mode;
}

int32_t* supportPinataLeaderboardsReadGetUsers() {
  return &supportPinataLeaderboardsGetReads()->users;
}

leaderboard::leaderboardRead_s* supportPinataLeaderboardsReadGetRead(uint32_t index) {
  return &supportPinataLeaderboardsGetReads()->requests[index].read;
}

// supportPinataLeaderboardsFindRowText(board, rank, column) (name proposed): the text of a column of the row with that
// rank in either read of the board, null when no read has the rank. Retail quirk: the rank starts as an unwritten frame
// word, but every row looked at sets it first.
const char16_t* supportPinataLeaderboardsFindRowText(uint32_t board, uint32_t rank, uint32_t column) {
  for (uint32_t request = 0; request < kLeaderboardRequests; ++request) {
    leaderboard::leaderboardRead_s* read = &Request(request).read;
    if (read->state != leaderboard::kReadDone) {
      continue;
    }
    const uint32_t viewId = BoardViewId(board);
    for (uint32_t row = 0; ResultsWithRow(read, viewId, row) != nullptr; ++row) {
      leaderboard::leaderboardResults_s* results = ResultsWithRow(read, viewId, row);
      const uint32_t rowRank = results->rows[row].rank;
      if (rowRank == rank) {
        const char16_t* text = supportPinataLeaderboardsGetReadColumnText(request, row, column);
        if (text != nullptr) {
          return text;
        }
      }
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82581570, supportPinataLeaderboardsFindRowText);

// supportPinataLeaderboardsFindRowXuid(board, rank, out) (name proposed): out set to the XUID of the row with that rank
// in either read of the board. Returns 1 when one was found.
uint32_t supportPinataLeaderboardsFindRowXuid(uint32_t board, uint32_t rank, uint64_t* out) {
  for (uint32_t request = 0; request < kLeaderboardRequests; ++request) {
    leaderboard::leaderboardRead_s* read = &Request(request).read;
    if (read->state != leaderboard::kReadDone) {
      continue;
    }
    const uint32_t viewId = BoardViewId(board);
    for (uint32_t row = 0;; ++row) {
      leaderboard::leaderboardResults_s* results = ResultsWithRow(read, viewId, row);
      if (results == nullptr) {
        break;
      }
      const uint32_t rowRank = results->rows[row].rank;
      if (rowRank == rank && supportPinataLeaderboardsGetRowXuid(request, row, out) != 0) {
        return 1;
      }
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82581A80, supportPinataLeaderboardsFindRowXuid);

// supportPinataLeaderboardsGetRowXuid(request, row, out) (name proposed): out set to the XUID of a row of the request's
// read, once its results are in. Returns 1 when the row exists.
uint32_t supportPinataLeaderboardsGetRowXuid(uint32_t request, uint32_t row, uint64_t* out) {
  supportPinataLeaderboardRequest_s& slot = Request(request);
  if (slot.read.state != leaderboard::kReadDone) {
    return 0;
  }
  leaderboard::leaderboardResults_s* results = ResultsWithRow(&slot.read, BoardViewId(static_cast<uint32_t>(slot.board)), row);
  if (results == nullptr) {
    return 0;
  }
  *out = results->rows[row].xuid;
  return 1;
}
DETIP_NATIVE(sub_82581B78, supportPinataLeaderboardsGetRowXuid);

// supportPinataLeaderboardsRequestRead(board, count, xuids) (name proposed): a read of the board for the given XUIDs
// queued in the next request slot (the two alternate). Returns the request's number, or -1 while that slot is taken.
uint32_t supportPinataLeaderboardsRequestRead(int32_t board, uint32_t count, const uint64_t* xuids) {
  supportPinataLeaderboardReads_s* reads = supportPinataLeaderboardsGetReads();
  supportPinataLeaderboardRequest_s& slot = reads->requests[(reads->lastRequest - 1u) & 1u];
  if (slot.taken != 0) {
    return 0xFFFFFFFFu;
  }
  leaderboard::leaderboardReadClear(&slot.read);
  slot.kind = 0;
  slot.board = board;
  slot.xuidCount = count;
  const uint32_t size = count << 3;
  if (size != 0 && slot.xuids != xuids) {
    std::memcpy(slot.xuids, xuids, size);
  }
  slot.taken = 1;
  const uint32_t number = reads->lastRequest + 1u;
  reads->lastRequest = number;
  slot.number = number;
  return reads->lastRequest;
}
DETIP_NATIVE(sub_82581498, supportPinataLeaderboardsRequestRead);

// supportPinataLeaderboardsGetRankWindow(board, unused, rank, first, last) (name proposed): the number of the request
// whose read covers the rank, or 0 with first and last set to the 20 rank window to read next: ten above the rank,
// moved past what the reads already hold.
uint32_t supportPinataLeaderboardsGetRankWindow(int32_t board, [[maybe_unused]] uint32_t unused, uint32_t rank, uint32_t* first, uint32_t* last) {
  uint32_t below = 0;
  uint32_t above = 0x7FFFFFFFu;
  for (uint32_t request = 0; request < kLeaderboardRequests; ++request) {
    supportPinataLeaderboardRequest_s& slot = Request(request);
    leaderboard::leaderboardRead_s* read = &slot.read;
    if (read->state != leaderboard::kReadDone || slot.kind != kKindRating) {
      continue;
    }
    const uint32_t viewId = BoardViewId(static_cast<uint32_t>(board));
    leaderboard::leaderboardResults_s* results = leaderboard::meGetLeaderboardResults(read, viewId);
    if (results == nullptr) {
      continue;
    }
    const uint32_t rows = results->rowCount;
    if (rows == 0) {
      continue;
    }
    uint32_t top = 0;
    uint32_t bottom = 0;
    leaderboard::leaderboardReadGetStatRating_ByRow(read, viewId, 0u, &top);
    leaderboard::leaderboardReadGetStatRating_ByRow(read, viewId, rows - 1u, &bottom);
    if (top <= rank && bottom >= rank) {
      return slot.number;
    }
    if (bottom > below && bottom < rank) {
      below = bottom;
    }
    if (top < above && top > rank) {
      above = top;
    }
  }
  uint32_t start = rank > kWindowAbove ? rank - kWindowAbove : 1u;
  if (start <= below) {
    start = below + 1u;
    *first = start;
    *last = start + kWindowRows;
    return 0;
  }
  uint32_t end = start + kWindowRows;
  if (end >= above) {
    end = above - 1u;
    start = end > kWindowRows ? end - kWindowRows : 1u;
  }
  *first = start;
  *last = end;
  return 0;
}
DETIP_NATIVE(sub_82581320, supportPinataLeaderboardsGetRankWindow);

// supportPinataLeaderboardsIsBoardAvailable(board) (name proposed): whether the journal shows the board: the player
// boards always, a species board once the garden's player has met the species (when the board asks for that).
uint32_t supportPinataLeaderboardsIsBoardAvailable(uint32_t board) {
  if (board < kLeaderboardPlayerBoards) {
    return 1;
  }
  const supportPinataLeaderboardBoard_s& entry = supportPinataLeaderboardsGetBoards()[board];
  if (entry.isInt == 0) {
    return 0;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return 0;
  }
  return player::playerHistoryGetEventCount(player::playerInstGetHistory(player), kHistoryEventMet, entry.tag) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82581C40, supportPinataLeaderboardsIsBoardAvailable);

// supportPinataLeaderboardsTickRead(): the two requests ticked. A running read polls its overlapped request: a failed
// step records the extended error and fails the read, a finished one moves to the next step until all are done. A
// finished XUID read has its rows sorted; a finished or failed read frees its request. A request not started starts
// once the journal may show leaderboards and the next read time has come. Then the local user's rank on every board
// is taken from the finished reads.
void supportPinataLeaderboardsTickRead() {
  supportPinataLeaderboardReads_s* reads = supportPinataLeaderboardsGetReads();
  for (uint32_t request = 0; request < kLeaderboardRequests; ++request) {
    supportPinataLeaderboardRequest_s& slot = reads->requests[request];
    leaderboard::leaderboardRead_s* read = &slot.read;
    const uint32_t started = slot.started;
    if (started == 0) {
      bool may = false;
      if (supportPinataLeaderboardsCanShow() != 0) {
        const float next = leaderboard::leaderboardGetReadDeadlines()[0];
        may = next == kNever || !(next >= app::appGetGameSeconds());
      }
      if (may && slot.taken != 0) {
        supportPinataLeaderboardsStartRead(request);
      }
      continue;
    }
    if (started != 1) {
      continue;
    }
    platform::AsyncResult_s* overlapped = &read->overlapped;
    if (read->state == leaderboard::kReadRunning && overlapped->internalLow != platform::kIoPending) {
      bool stepDone = true;
      if (platform::AsyncGetResult(overlapped, nullptr, 0) != 0) {
        read->stepResult = platform::AsyncGetExtendedError(overlapped);
        read->state = leaderboard::kReadFailed;
      } else {
        const uint32_t done = read->stepIndex + 1u;
        read->stepIndex = done;
        if (done >= read->resultCount) {
          read->state = leaderboard::kReadDone;
        } else {
          stepDone = false;
        }
      }
      if (!stepDone) {
        leaderboard::meStartNext(read);
      }
    }
    const int32_t state = read->state;
    if (state == leaderboard::kReadDone) {
      if (slot.kind == 0) {
        leaderboard::leaderboardResults_s* results = leaderboard::meGetLeaderboardResults(read, BoardViewId(static_cast<uint32_t>(slot.board)));
        if (results != nullptr) {
          const uint32_t rows = results->rowCount;
          if (rows > 1) {
            crt::qsort(results->rows.get(), rows, static_cast<uint32_t>(sizeof(leaderboard::leaderboardRow_s)), leaderboard::meCompareRows);
          }
        }
      }
      slot.started = 0;
      slot.taken = 0;
    } else if (state == leaderboard::kReadFailed) {
      slot.started = 0;
    }
  }
  const int32_t group = live::liveUserGroupGetSignedInUser();
  if (group == -1) {
    return;
  }
  const uint64_t xuid = live::liveUserGroupGetXuid(static_cast<uint32_t>(group));
  uint32_t rank = 0;
  for (uint32_t board = 0; board < kLeaderboardBoards; ++board) {
    for (uint32_t request = 0; request < kLeaderboardRequests; ++request) {
      leaderboard::leaderboardRead_s* read = &reads->requests[request].read;
      if (read->state != leaderboard::kReadDone) {
        continue;
      }
      if ((leaderboard::leaderboardReadGetStatRank_ByXUID(read, BoardViewId(board), xuid, &rank) & 0xFF) != 0) {
        reads->ranks[board] = rank;
      }
    }
  }
}
DETIP_NATIVE(sub_82580E60, supportPinataLeaderboardsTickRead);

// supportPinataLeaderboardsStartRead(request): the request's read set up and sent: cleared, this title's, one view
// (the board's, and view 7 too for board 2), the batches it takes, and the kind's own fields: the XUIDs (0), or the
// rows to read around a XUID (1), a rank (2) or a rating (3). An unknown kind is not sent. The request is marked started
// and taken.
void supportPinataLeaderboardsStartRead(uint32_t request) {
  supportPinataLeaderboardRequest_s& slot = Request(request);
  leaderboard::leaderboardRead_s* read = &slot.read;
  leaderboard::leaderboardReadClear(read);
  read->titleId = 0;
  read->titleId = kTitleId;
  read->stepResult = 0;
  read->state = 0;
  read->viewCapacity = 1;
  const double steps = std::ceil(kStepsPerRead);
  read->resultCount = static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(static_cast<double>(static_cast<float>(steps))));
  read->views = static_cast<leaderboard::leaderboardView_s*>(AllocCleared(static_cast<uint32_t>(sizeof(leaderboard::leaderboardView_s))));
  // A result block's pointer and a buffer size a batch (the guest's two arrays of words; the pointers are native sized).
  read->results = static_cast<Ptr<leaderboard::leaderboardReadResults_s>*>(AllocCleared(read->resultCount * static_cast<uint32_t>(sizeof(Ptr<leaderboard::leaderboardReadResults_s>))));
  read->bufferSizes = static_cast<uint32_t*>(AllocCleared(read->resultCount * static_cast<uint32_t>(sizeof(uint32_t))));
  const uint32_t views = read->viewCount;
  const uint32_t viewId = BoardViewId(static_cast<uint32_t>(slot.board));
  bool present = false;
  if (views != 0) {
    for (uint32_t view = 0; view < read->viewCount; ++view) {
      if (read->views[view].viewId == viewId) {
        present = true;
        break;
      }
    }
  }
  if (!present && views < read->viewCapacity) {
    read->views[views].viewId = viewId;
    ++read->viewCount;
  }
  if (slot.board == kBoardWithFriends) {
    leaderboard::leaderboardReadAddView(read, kFriendsView);
  }
  // A jump table (0x8258126C) over the kinds 0 to 3.
  bool send = true;
  switch (slot.kind) {
    case 0: {
      const uint32_t count = slot.xuidCount;
      read->xuidCount = count;
      std::memcpy(read->xuids, slot.xuids, count << 3);
      read->kind = 0;
      break;
    }
    case 1:
      read->kind = 1;
      read->pivotXuid = slot.pivotXuid;
      read->rows = slot.rows;
      break;
    case 2:
      read->pivotRank = slot.pivotRank;
      read->rows = slot.rows;
      read->kind = 2;
      break;
    case 3:
      read->pivotRating = slot.pivotRating;
      read->rows = slot.rows;
      read->kind = 3;
      break;
    default:
      send = false;
      break;
  }
  if (send) {
    leaderboard::meReadStart(read);
  }
  slot.started = 1;
  slot.taken = 1;
}
DETIP_NATIVE(sub_825810C0, supportPinataLeaderboardsStartRead);

// supportPinataLeaderboardsGetReadColumnText(request, row, column): a column of a row of the request's finished read as
// text in the shared text buffer: 0 the gamertag, 1 the rank, 4 the species (its name when it is usable and of class
// 0), 6 a time (negated milliseconds; a dash within a tenth of a second of 0), the rest the 64 bit stat. Returns the
// buffer, or null when the read is not done, the column is unknown or the row has no such value. (Stage 1 prints the
// dash from 0x8213DFC8, four bytes before the dash retail prints from 0x8213DFD8.)
const char16_t* supportPinataLeaderboardsGetReadColumnText(uint32_t request, uint32_t row, uint32_t column) {
  supportPinataLeaderboardRequest_s& slot = Request(request);
  leaderboard::leaderboardRead_s* read = &slot.read;
  const uint32_t board = static_cast<uint32_t>(slot.board);
  if (read->state != leaderboard::kReadDone || column > 8) {
    return nullptr;
  }
  // A jump table (0x825816B8) over the columns 0 to 8.
  switch (column) {
    case 0: {
      leaderboard::leaderboardResults_s* results = leaderboard::meGetLeaderboardResults(read, BoardViewId(board));
      if (results == nullptr || row >= results->rowCount) {
        return nullptr;
      }
      char name[32];
      const char* from = results->rows[row].gamertag;
      char* to = name;
      char c;
      do {
        c = *from++;
        *to++ = c;
      } while (c != 0);
      libcmt::strncpy_s(name, kGamertagSize, results->rows[row].gamertag, kGamertagSize - 1);
      return PrintColumn(kFormatGamertag, static_cast<const char*>(name));
    }
    case 1: {
      uint32_t value = 0;
      if ((leaderboard::leaderboardReadGetStatRating_ByRow(read, BoardViewId(board), row, &value) & 0xFF) == 0) {
        return nullptr;
      }
      return PrintColumn(kFormatRank, value);
    }
    case 4: {
      leaderboard::leaderboardStat_s* stat = leaderboard::meGetStatValue(read, BoardViewId(board), kColumnTag, row);
      if (stat == nullptr || stat->type != leaderboard::kDataInt32) {
        return nullptr;
      }
      const int32_t tag = stat->nData;
      if (supportPinataTagIsUsable(tag) != 0 && supportPinataTagClassify(tag) == 0) {
        return PrintColumn(kFormatString, pinataobj::pinataobjGetLocName(tag));
      }
      char16_t* buffer = ui::uiGetTextBuffer();
      gl::glStringUnicodePrintf(buffer, ui::kTextBufferSize, kFormatUnknown);
      return buffer;
    }
    case 6: {
      uint64_t value = 0;
      if ((leaderboard::leaderboardReadGetStatXUID_ByRow(read, BoardViewId(board), row, &value) & 0xFF) == 0) {
        return nullptr;
      }
      const int64_t raw = static_cast<int64_t>(value);
      const float seconds = static_cast<float>(static_cast<double>(raw)) * kTimeScale;
      if (!(seconds < kNoTimeLow) && !(seconds > kNoTimeHigh)) {
        char16_t* buffer = ui::uiGetTextBuffer();
        gl::glStringUnicodePrintf(buffer, ui::kTextBufferSize, kFormatNoTime);
        return buffer;
      }
      return PrintColumn(kFormatString, ui::uiLocTextGetFormattedTime(seconds));
    }
    default: {
      uint64_t value = 0;
      if ((leaderboard::leaderboardReadGetStatXUID_ByRow(read, BoardViewId(board), row, &value) & 0xFF) == 0) {
        return nullptr;
      }
      return PrintColumn(kFormatStat, value);
    }
  }
}
DETIP_NATIVE(sub_82581660, supportPinataLeaderboardsGetReadColumnText);

// TickerClient::GetStats(a, b, c, d): no statistics. The original only spills its arguments to their home words in the
// caller's frame, which has no host meaning. Returns 0.
uint32_t TickerClientGetStats([[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, [[maybe_unused]] uint32_t c, [[maybe_unused]] uint32_t d) {
  return 0;
}
DETIP_NATIVE(sub_82AB7BC0, TickerClientGetStats);

}  // namespace detip::native::support
