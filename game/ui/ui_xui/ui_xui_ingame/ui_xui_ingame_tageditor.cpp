// ui_xui_ingame_tageditor, native: the tag (label) editor scene (TagEditor_MainMenu, scene 27): its five bars (the
// buttons, the shapes, the colour picker of an element's textures and the two colour bars) that scroll their items into
// textures, the button lists the first two show and the texture lists whose textures open and close as the bars
// scroll; and BinaryReader's destructors the link placed among them.

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/fs/fs.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/loc/loc.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/render/render_device.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_tageditor.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_tageditor_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_time.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_time_pending.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

namespace fpu = ml::fpu;

using support::supportPinataLabel_s;
using support::supportPinataLabelRect_s;
using support::supportPinataLabelWorkspace_s;

constexpr uint32_t kTagEditorScene = 27;

// The tag editor's counts of open textures (0x83E9A200) and asynchronous loads under way (0x83E9A204), the menu open
// now (0x83E9A208), and how much smaller each bar item away from the middle is drawn (0x83E9CE6C, a word nothing
// writes, so 0).
uint32_t g_openTextures = 0;
uint32_t g_asyncLoads = 0;
uiTagEditorMainMenu_s* g_currentEditor = nullptr;
constexpr uint32_t kItemShrink = 0;

// A list's blocks are item pointers.
using ItemSlot = Ptr<uiTagEditorItem_s>;
constexpr uint32_t kSlotSize = static_cast<uint32_t>(sizeof(ItemSlot));

constexpr uint32_t kLabelElementLogo = support::kLabelElementCentre;
constexpr uint8_t kLabelFlagStartingColour = 0x01;
constexpr uint8_t kLabelShapeColourised = 2;

// The bars' textures and items: the button bar's 1024 by 128 with items 128 wide 28 apart, the colour bars' 1024 by 56
// with items 50 wide 5 apart; the scroll's acceleration and top speed of each (0x821613F4, 0x82152408; 0x8215C718,
// 0x82161200).
constexpr uint32_t kBarTextureWidth = 1024;
constexpr uint32_t kButtonBarTextureHeight = 128;
constexpr uint32_t kColourBarTextureHeight = 56;
constexpr int32_t kButtonItemWidth = 128;
constexpr int32_t kButtonItemGap = 28;
constexpr int32_t kColourItemWidth = 50;
constexpr int32_t kColourItemGap = 5;
constexpr float kButtonBarAcceleration = 12.0f;
constexpr float kButtonBarTopSpeed = 8.0f;
constexpr float kColourBarAcceleration = 20.0f;
constexpr float kColourBarTopSpeed = 14.0f;

constexpr float kFirstMoveTime = std::bit_cast<float>(0x3FD9999Au);   // 1.7, 0x82161718
constexpr float kStill = std::bit_cast<float>(0x3C23D70Au);           // 0.01, 0x820E62A4: slower than this stands
constexpr float kStillBack = std::bit_cast<float>(0xBC23D70Au);       // -0.01, 0x82161184
constexpr float kCentre = 512.0f;                                     // 0x821612C4: the middle of a bar's texture
constexpr int32_t kRightEdge = 1024;
constexpr float kTextureInset = std::bit_cast<float>(0x3F400000u);    // 0.75, 0x8212BF74
constexpr float kColourInset = std::bit_cast<float>(0x3DF5C28Fu);     // 0.12, 0x82161BE8
constexpr uint32_t kNoTint = 0xFF;                                    // 0x820E8FFC

// The items' texts and the pause cue.
constexpr const char* kTagPrefix = "text";                            // 0x8210B468
constexpr uint32_t kMangledSize = 256;
constexpr const char* kPauseCue = "XACT_CUE_MUSPAUSE_PAUSE";          // 0x820D3090
constexpr uint32_t kAmbientTuneEvent = 6;
constexpr uint32_t kAmbientTuneEventClosed = 7;
constexpr uint32_t kLoctextIdSize = 128;

// The button bar's three buttons and the shape bar's three element buttons.
constexpr const char* kTextureButtonNames[] = {"randomcolourbutton", "customtagbutton", "randomshapebutton"};
struct uiTagEditorElementButton_s {
  uint32_t element;
  const char* name;
};
constexpr uiTagEditorElementButton_s kElementButtons[] = {
    {support::kLabelElementBorder, "customizeborder"},
    {support::kLabelElementBackground, "customizebackground"},
    {support::kLabelElementCentre, "customizelogo"},
};

// The button bar's buttons (the index of a button list; 0 is random colours).
constexpr uint32_t kButtonCustom = 1;
constexpr uint32_t kButtonRandomShape = 2;

// The logo textures' requirements by id (an auto stat of the player by the table at 0x820D2EC8, a player stat by the
// table at 0x820D3060, then three single stats).
constexpr int32_t kFirstAutoStatId = 79;
constexpr int32_t kLastAutoStatId = 164;
constexpr uint32_t kAutoStatTags[] = {
    113, 5, 30, 65, 73, 96, 16, 9, 23, 18, 123, 126, 59, 84, 77, 22, 26, 27, 25, 28, 33, 36, 38, 7, 136, 131, 62, 58, 15,
    45, 108, 132, 85, 60, 21, 134, 52, 20, 92, 63, 44, 101, 97, 133, 78, 24, 79, 80, 81, 19, 87, 86, 89, 61, 42, 88, 94, 43,
    75, 91, 34, 3, 90, 39, 69, 103, 40, 53, 159, 6, 17, 109, 112, 114, 119, 8, 140, 54, 11, 111, 121, 13, 129, 130, 135, 138,
};
constexpr int32_t kFirstStatId = 165;
constexpr int32_t kLastStatId = 176;
constexpr uint32_t kStats[] = {9140, 9138, 9139, 9147, 9146, 9142, 9144, 9141, 9143, 9137, 9145, 9148};
constexpr int32_t kSingleStatId = 177;
constexpr uint32_t kSingleStat = 9341;
constexpr int32_t kLastLevelStatId = 180;
constexpr uint32_t kLevelUnlockedStat = 9342;
constexpr uint32_t kLevelStat = 9235;
constexpr uint32_t kAutoStatType = 6;

// The player's saved colours (one based, 0 for none).
constexpr uint32_t kSettingColour1 = 0x1004001D;
constexpr uint32_t kSettingColour2 = 0x1004001E;

// The game messages the menu handles, and the keys of message 295 (the key in its data's first word, 220 without).
constexpr uint32_t kMsgKeyUp = 247;
constexpr uint32_t kMsgButton = 295;
constexpr uint32_t kMsgParentClosed = 660;
constexpr int32_t kKeyAccept = 80;
constexpr int32_t kKeyBack = 81;
constexpr int32_t kKeyHelp = 82;
constexpr int32_t kKeyRandomise = 97;
constexpr int32_t kKeyReset = 104;
constexpr int32_t kKeyNone = 220;
constexpr uint32_t kAbilityAccept = 80;
constexpr uint32_t kAbilityRandomise = 97;
constexpr uint32_t kAbilityReset = 104;

// The pad keys of OnPressing.
constexpr uint32_t kPadLeft = 22563;
constexpr uint32_t kPadRight = 22562;
constexpr uint32_t kPadUp = 22560;
constexpr uint32_t kPadDown = 22561;

// The help line (383, 174), and the player stat that randomises the tag once it has been seen.
constexpr uint32_t kHelpCharacter = 383;
constexpr uint32_t kHelpLine = 174;
constexpr uint32_t kStatRandomiseOnHelp = 9052;
constexpr int32_t kNoHelpLine = -1;

// The ui game's can do counts the menu holds (its own and the menus').
constexpr uint32_t kCanDoTagEditor = 236;
constexpr uint32_t kCanDoMenus = 244;

// A scene id a scene can go back to: not -1, not freed, below the scene table's.
constexpr uint32_t kFreedHandle = 0xEEEEEEEEu;
constexpr uint32_t kSceneIdLimit = 0x00960000u;

// The message the menu's handler reads: the key (295) through its data, and +12 set when taken.
struct uiTagEditorMsg_s {
  obj::objMsg_s head;
  Ptr<const int32_t> data;  // +4
  uint32_t unknown_08;      // +8
  uint32_t handled;         // +12
};

uiXuiScenePinata_s* PinataOf(uiTagEditorMainMenu_s* self) {
  return &self->scene;
}

uiTagEditorTextureList_s* TextureListOf(uiTagEditorItem_s* item) {
  return reinterpret_cast<uiTagEditorTextureList_s*>(item);
}

// The first slot of a list, its slot at an index, and its end.
ItemSlot* FirstSlot(const ds::dsList2_s* list) {
  return reinterpret_cast<ItemSlot*>(list->base.get());
}
ItemSlot* SlotAt(const ds::dsList2_s* list, uint32_t index) {
  return reinterpret_cast<ItemSlot*>(list->base.get() + static_cast<uint32_t>(list->blockSize) * index);
}
ItemSlot* EndSlot(const ds::dsList2_s* list) {
  return reinterpret_cast<ItemSlot*>(list->top.get());
}

// Whether an item can be selected (its table's slot 8).
bool CanBeSelected(uiTagEditorItem_s* item) {
  return item->vtable->isUsable(item) != 0;
}

// The selectable entry next to a bar's selected one in a direction (-1 back, 1 on), the items asked from the selected
// index outward. Returns its slot, null for none.
ItemSlot* SelectableSlot(const uiTagEditorBar_s* bar, int32_t direction) {
  const ds::dsList2_s* list = bar->list;
  ItemSlot* first = FirstSlot(list);
  const ItemSlot* current = SlotAt(list, static_cast<uint32_t>(bar->index));
  const ptrdiff_t at = current - first;
  if (direction == -1) {
    for (ptrdiff_t slot = at - 1; slot >= 0; --slot) {
      if (CanBeSelected(first[slot])) {
        return &first[slot];
      }
    }
    return nullptr;
  }
  const ptrdiff_t end = EndSlot(list) - first;
  for (ptrdiff_t slot = at + 1; slot < end; ++slot) {
    if (CanBeSelected(first[slot])) {
      return &first[slot];
    }
  }
  return nullptr;
}

// Whether a selectable entry lies that way of a bar's selection.
bool MoreThatWay(const uiTagEditorBar_s* bar, int32_t direction) {
  const ItemSlot* slot = SelectableSlot(bar, direction);
  return slot != nullptr && *slot != nullptr;
}

// A texture list's texture closed (one open texture less).
void CloseTexture(uiTagEditorTextureList_s* list) {
  asset::assetManCloseUnitX(asset::meFindUnitByData(list->texture.get()));
  list->texture = nullptr;
  g_openTextures -= 1;
}

// A texture list's texture wanted: opened now when it is neither open nor loading (one more open texture).
void Want(uiTagEditorTextureList_s* list) {
  if (list->texture == nullptr && list->loading == 0) {
    db::dbTexture_s* texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(list->name));
    list->texture = texture;
    list->wanted = 1;
    const uint32_t count = g_openTextures;
    g_openTextures = count + 1;
  }
  list->wanted = 1;
}

// The texture list a label's byte of an element picks (one based, 0 for none) from the workspace's list of the element.
uiTagEditorTextureList_s* ChosenTextureList(const supportPinataLabelWorkspace_s* workspace, uint32_t element, uint8_t choice) {
  const int32_t index = static_cast<int32_t>(choice) - 1;
  if (index == -1) {
    return nullptr;
  }
  return TextureListOf(*SlotAt(&workspace->textureLists[element], static_cast<uint32_t>(index)));
}

// The texture list of a bar taken as the label's choice of its element: wanted and in use.
void TakeBarList(uiTagEditorMainMenu_s* self, uint32_t bar, uiTagEditorTextureList_s* list) {
  self->barLists[bar] = list;
  if (list != nullptr) {
    Want(list);
    self->barLists[bar]->inUse = 1;
  }
}

// The scroll sound's name in the label globals (+1920 on the console, the sixteenth text).
const char* ScrollCueName(const supportPinataLabelWorkspace_s* workspace) {
  return workspace->globals->names[support::kLabelGlobalsScrollCue].c_str();
}

// The colour a profile colour setting names (the setting less one; the tag colour asset's words from +4 on the
// console). Natively these were read from the colour table's raw bytes, which hold a vector's pointers, not the words.
uint32_t SavedColour(const supportPinataLabelWorkspace_s* workspace, int32_t index) {
  return workspace->tagColours->savedColours[index];
}

// The player whose stats unlock textures (UiPlayer: the tutorial or just for fun garden's player when there is one,
// else the local player).
player::playerInst_s* StatsPlayer() {
  const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
  if (players->tutorialFlag != 0 || players->justForFunFlag != 0) {
    if (players->tutorialPlayer != nullptr) {
      return players->tutorialPlayer;
    }
  }
  return players->localPlayer;
}

// A copy of a texture's aid name into a texture list's 128 bytes. The original copies 128 bytes from the asset id
// array's block whatever its size; natively the copy stops at the name's end and the rest is cleared.
void CopyName(char* to, const char* from) {
  uint32_t i = 0;
  for (; i < kTagEditorTextureNameSize && from[i] != 0; ++i) {
    to[i] = from[i];
  }
  for (; i < kTagEditorTextureNameSize; ++i) {
    to[i] = 0;
  }
}

// A list's next block appended (the list grown by its allocation size when full, with meRealloc, or inlined as the
// original inlines it for the plain textures). Returns the new block.
ItemSlot* Append(ds::dsList2_s* list, bool inlineGrow) {
  if (list->top == list->max) {
    if (!inlineGrow) {
      ds::meRealloc(list, list->allocSize);
    } else {
      uint8_t* block = list->base.get();
      const uint32_t used = static_cast<uint32_t>(list->top.get() - block);
      const uint32_t size = static_cast<uint32_t>(static_cast<int32_t>(list->allocSize) * static_cast<int32_t>(list->blockSize)) + used;
      uint8_t* grown = static_cast<uint8_t*>(block != nullptr ? gl::glMemRealloc(block, size) : gl::glMemAlloc(size));
      list->base = grown;
      list->top = grown + used;
      list->max = grown + size;
    }
  }
  uint8_t* slot = list->top.get();
  list->listSize = static_cast<uint16_t>(list->listSize + 1);
  list->top = slot + list->blockSize;
  return reinterpret_cast<ItemSlot*>(slot);
}

// The items' tables: the button list's (0x8215A20C) and the texture list's (0x8215A218). Their second and third slots
// are shared stubs on the guest (ReturnOne, rex_Null).
uint32_t ReturnOne(uiTagEditorItem_s*) {
  return 1;
}

const char16_t* NoName(uiTagEditorItem_s*) {
  return nullptr;
}

const uiTagEditorItemFuncs_s* ButtonListVtable() {
  return ClassTable<uiTagEditorItemFuncs_s>([](uiTagEditorItemFuncs_s& table) {
    table.draw = TagEditor_ButtonList__Draw;
    table.getName = TagEditor__GetName;
    table.isUsable = ReturnOne;
    table.deletingDestructor = nullptr;
  });
}

// The tag colour's table (0x8215A228): drawn as the workspace's spare texture in its colour, no name, always usable.
const uiTagEditorItemFuncs_s* TagColourVtable() {
  return ClassTable<uiTagEditorItemFuncs_s>([](uiTagEditorItemFuncs_s& table) {
    table.draw = TagEditorList__DrawLabel;
    table.getName = NoName;
    table.isUsable = ReturnOne;
    table.deletingDestructor = nullptr;
  });
}

const uiTagEditorItemFuncs_s* TextureListVtable() {
  return ClassTable<uiTagEditorItemFuncs_s>([](uiTagEditorItemFuncs_s& table) {
    table.draw = TagEditor_TextureList__Draw;
    table.getName = NoName;
    table.isUsable = TagEditor_TextureList__GetCount;
    table.deletingDestructor = TagEditor_TextureList__DeletingDestructor;
  });
}

// The bars' tables: the plain bars' (0x8215A204) select their entry; the colour picker's (0x8215A208) opens the
// textures around it too.
const uiTagEditorBarFuncs_s* BarVtable() {
  return ClassTable<uiTagEditorBarFuncs_s>([](uiTagEditorBarFuncs_s& table) {
    table.select = +[](uiTagEditorBar_s* bar, uint32_t index, uint32_t) { TagEditor__SetBarSelection(bar, index); };
  });
}

const uiTagEditorBarFuncs_s* PickerBarVtable() {
  return ClassTable<uiTagEditorBarFuncs_s>([](uiTagEditorBarFuncs_s& table) {
    table.select = TagEditor_ButtonBar__SetSelectedAndOpen;
  });
}

// vtbl_TagEditor_MainMenu: the pinata scene's table with the menu's init, destroy, tick, presses and message handler.
const uiXuiSceneFuncs_s* TagEditorVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return TagEditor_MainMenu__OnInit(SceneAs<uiTagEditorMainMenu_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { TagEditor_MainMenu__OnDestroy(SceneAs<uiTagEditorMainMenu_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { TagEditor_MainMenu__OnTick(SceneAs<uiTagEditorMainMenu_s>(scene), seconds); };
    table.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t) { return TagEditor_MainMenu__OnPressing(SceneAs<uiTagEditorMainMenu_s>(scene), object, key); };
    table.onKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle, uint32_t, uint32_t) { return TagEditor_MainMenu__OnKeyUp(SceneAs<uiTagEditorMainMenu_s>(scene)); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { TagEditor_MainMenu__GameMessageHandler(SceneAs<uiTagEditorMainMenu_s>(scene), msg); };
  });
}

// The fields of a bar its construction sets.
struct uiTagEditorBarSetup_s {
  db::dbTexture_s* texture;
  int32_t itemWidth;
  int32_t itemGap;
  ds::dsList2_s* list;
  float acceleration;
  float topSpeed;
  const uiTagEditorBarFuncs_s* vtable;
};

// A bar made (operator new and its inlined constructor), null when out of memory: its texture, sizes and list, no
// selection (-1), changed, standing, the label and workspace kept.
uiTagEditorBar_s* NewBar(uiTagEditorMainMenu_s* self, const uiTagEditorBarSetup_s& setup) {
  auto* bar = static_cast<uiTagEditorBar_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(uiTagEditorBar_s))));
  if (bar == nullptr) {
    return nullptr;
  }
  supportPinataLabelWorkspace_s* workspace = self->workspace;
  supportPinataLabel_s* label = self->label;
  bar->acceleration = setup.acceleration;
  bar->topSpeed = setup.topSpeed;
  bar->speed = 0.0f;
  bar->offset = 0.0f;
  bar->unknown_30 = 1.0f;
  bar->texture = setup.texture;
  bar->itemWidth = setup.itemWidth;
  bar->itemGap = setup.itemGap;
  bar->list = setup.list;
  bar->index = -1;
  bar->changed = 1;
  bar->selected = nullptr;
  bar->direction = 0;
  bar->stopAtNext = 0;
  bar->label = label;
  bar->workspace = workspace;
  bar->dirty = 1;
  bar->vtable = setup.vtable;
  return bar;
}

// A button made (operator new of its 1052 bytes, then a constructor given the scene's loc text), null when out of
// memory; then appended to the workspace's list.
template <typename Construct>
void AddButton(uiTagEditorMainMenu_s* self, ds::dsList2_s* list, Construct construct) {
  auto* button = static_cast<uiTagEditorButtonList_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(uiTagEditorButtonList_s))));
  if (button != nullptr) {
    char id[kLoctextIdSize];
    XuiClass_Scene_Pinata__GetStaticTextLoctextId(PinataOf(self), id);
    const void* locText = XuiClass_Scene_Pinata__GetStaticTextLoctext(self->scene.scene.desc.package, reinterpret_cast<const uint8_t*>(id));
    button = construct(button, locText);
  }
  *static_cast<ItemSlot*>(ds::dsList2Insert(list)) = &button->item;
}

// A bar's table slot 0: the entry at an index selected (1: the picker opens its textures now).
void SelectEntry(uiTagEditorBar_s* bar, uint32_t index) {
  bar->vtable->select(bar, index, 1);
}

// The selected item of a bar.
uiTagEditorItem_s* SelectedItem(const uiTagEditorBar_s* bar) {
  return *bar->selected;
}

// A bar deselected and marked changed.
void ResetBar(uiTagEditorBar_s* bar) {
  bar->index = -1;
  bar->changed = 1;
  bar->selected = nullptr;
  bar->dirty = 1;
}

// A bar of the upper row made the active one, the two colour bars reset and the highlight moved there.
void Activate(uiTagEditorMainMenu_s* self, uiTagEditorBar_s* bar) {
  self->activeBar = bar;
  self->cursorBar = bar;
  ResetBar(self->primaryBar);
  ResetBar(self->secondaryBar);
  TagEditor_MainMenu__SetWantedCursorPos(self, self->buttonBarHighlight, kFirstMoveTime, 0);
}

// The help line said, the arrow buttons disabled; showAgain is kept.
void ShowHelp(uiTagEditorMainMenu_s* self, int32_t showAgain) {
  self->helpLineDone = showAgain;
  self->helpLine = static_cast<int32_t>(game::gameEventSendCharacterFromTable(kHelpCharacter, kHelpLine, nullptr, nullptr, nullptr, 1));
  for (const uiXuiHandle button : {self->leftButton, self->rightButton, self->upButton, self->downButton}) {
    entity::XuiControlSetEnable(button, 0);
  }
}

// Whether the scene the menu nests in is a real one to go back to.
bool CanGoBack(uint32_t back) {
  return back != 0xFFFFFFFFu && back != kFreedHandle && (back & 0xFFFF0000u) < kSceneIdLimit;
}

// Leaving: back to the scene it nests in when there is a real one, else closed.
void GoBack(uiTagEditorMainMenu_s* self) {
  const uint32_t back = self->scene.scene.childScene;
  if (CanGoBack(back)) {
    XuiClass_Scene__NavigateBackToScene(&self->scene.scene, back);
    return;
  }
  XuiClass_Scene__Close(&self->scene.scene);
}

// Accept: on the button bar its button runs (random colours, the custom tag's shapes, or a random shape), a label still
// in its starting colours getting its own first; on the shape bar the chosen element's textures open on the picker with
// its colours selected on the colour bars.
void OnAccept(uiTagEditorMainMenu_s* self) {
  if (self->activeBar == self->buttonBar) {
    const uint32_t kind = reinterpret_cast<const uiTagEditorButtonList_s*>(SelectedItem(self->buttonBar))->index;
    const bool startingColour = (self->label->rawData.flags & kLabelFlagStartingColour) != 0;
    if (kind < kButtonCustom) {
      if (startingColour) {
        TagEditor_MainMenu__SetBarLists(self);
      }
      TagEditor_MainMenu__SetRandomColour(&self->scene.scene);
    } else if (kind == kButtonCustom) {
      if (startingColour) {
        TagEditor_MainMenu__SetStartingColour(self);
        TagEditor_MainMenu__SetBarLists(self);
      }
      if (self->activeBar == self->buttonBar) {
        Activate(self, self->shapeBar);
      }
    } else if (kind == kButtonRandomShape) {
      if (startingColour) {
        TagEditor_MainMenu__SetStartingColour(self);
      }
      TagEditor_MainMenu__RefreshBarLists(self);
    }
    return;
  }
  if (self->activeBar != self->shapeBar) {
    return;
  }
  const auto* shape = reinterpret_cast<const uiTagEditorButtonList_s*>(SelectedItem(self->shapeBar));
  Activate(self, self->pickerBar);
  XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityAccept, 0);
  const uint32_t element = shape->element;
  const support::supportPinataLabelElementData_s colours = self->label->rawData.elements[element];
  uiTagEditorBar_s* picker = self->pickerBar;
  picker->list = &self->workspace->textureLists[element];
  ResetBar(picker);
  SelectEntry(self->pickerBar, static_cast<uint32_t>(colours.texture) - 1u);
  SelectEntry(self->primaryBar, colours.primaryColour);
  SelectEntry(self->secondaryBar, colours.secondaryColour);
}

// Back: from the picker its selection becomes the label's choice of its element and the textures out of sight (six
// either side of the selection kept) are closed, back to the shape bar; from the shape bar back to the button bar;
// from the button bar the help line again, or leaving.
void OnBack(uiTagEditorMainMenu_s* self) {
  if (self->activeBar == self->pickerBar) {
    uiTagEditorTextureList_s* list = TextureListOf(SelectedItem(self->pickerBar));
    Ptr<uiTagEditorTextureList_s>& slot = self->barLists[list->element];
    if (slot.get() != list) {
      slot->inUse = 0;
      TagEditor_TextureList__Release(slot);
      slot = list;
      list->inUse = 1;
    }
    const uiTagEditorBar_s* picker = self->pickerBar;
    const int32_t index = picker->index;
    const int32_t first = std::max(0, index - 6);
    const ds::dsList2_s* entries = picker->list;
    const int32_t lastEntry = static_cast<int32_t>(entries->listSize) - 1;
    const int32_t last = std::min(lastEntry, index + 6);
    ItemSlot* end = SlotAt(entries, static_cast<uint32_t>(last));
    // Retail quirk: the walk steps one pointer whatever the block size (the lists are of pointers, so it matches).
    for (ItemSlot* at = SlotAt(entries, static_cast<uint32_t>(first)); at <= end; ++at) {
      uiTagEditorTextureList_s* textures = TextureListOf(*at);
      if (textures->inUse != 0) {
        continue;
      }
      if (textures->texture != nullptr) {
        CloseTexture(textures);
      }
      textures->wanted = 0;
    }
    Activate(self, self->shapeBar);
    XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityAccept, 1);
    return;
  }
  if (self->activeBar == self->shapeBar) {
    Activate(self, self->buttonBar);
    return;
  }
  if (self->activeBar != self->buttonBar) {
    return;
  }
  if (self->labelChanged != 0) {
    ShowHelp(self, 0);
    return;
  }
  GoBack(self);
}

// Reset: the label set back to the player's, each element's texture list chosen again from it where it changed, and
// back to the button bar.
void OnReset(uiTagEditorMainMenu_s* self) {
  supportPinataLabel_s* players = support::supportPinataLabelGetPlayersLabelTexture(0xFFFFFFFFu);
  supportPinataLabel_s* label = self->label;
  support::supportPinataLabelSet(&label->rawData, &players->rawData);
  label->dirty = 1;
  for (uint32_t bar = 0; bar < kTagEditorBarLists; ++bar) {
    uiTagEditorTextureList_s* current = self->barLists[bar];
    // Retail quirk: without a list the original reads its id and clears its use at guest addresses 4 and 152.
    const int32_t id = current != nullptr ? current->id : 0;
    if (static_cast<int32_t>(players->rawData.elements[bar].texture) == id) {
      continue;
    }
    if (current != nullptr) {
      current->inUse = 0;
      TagEditor_TextureList__Release(current);
    }
    TakeBarList(self, bar, ChosenTextureList(self->workspace, bar, players->rawData.elements[bar].texture));
  }
  Activate(self, self->buttonBar);
}

// The label's choice of an element taken from the bar the cursor moved to: the picker's texture (`which` 0), or a colour
// bar's colour of the picker's element (1 the first colour, 2 the second).
void SetChoiceFromBar(uiTagEditorMainMenu_s* self, const uiTagEditorBar_s* bar, uint32_t which) {
  supportPinataLabel_s* label = self->label;
  uint8_t* bytes = reinterpret_cast<uint8_t*>(&label->rawData);
  if (which == 0) {
    const uiTagEditorTextureList_s* list = TextureListOf(SelectedItem(bar));
    label->dirty = 1;
    bytes[list->element * 3] = static_cast<uint8_t>(list->id);
    if (list->element == kLabelElementLogo) {
      label->rawData.flags = list->shouldColourise != 0 ? kLabelShapeColourised : 0;
    }
    return;
  }
  const auto* colour = reinterpret_cast<const uiTagEditorTagColour_s*>(SelectedItem(bar));
  const uiTagEditorTextureList_s* picked = TextureListOf(SelectedItem(self->pickerBar));
  label->dirty = 1;
  bytes[picked->element * 3 + which] = static_cast<uint8_t>(colour->index);
}

// One item drawn into the bar's texture at a rect (its table's slot 0, at full alpha).
void DrawItem(const uiTagEditorBar_s* bar, uiTagEditorItem_s* item, const supportPinataLabelRect_s* rect) {
  item->vtable->draw(item, rect, bar->label, bar->workspace, 1.0f);
}

// The selection moved to an index (the bar's table slot 0, no textures opened) and the scroll sound played in the ui's
// scene.
void MoveTo(uiTagEditorBar_s* bar, uint32_t index) {
  bar->vtable->select(bar, index, 0);
  const char* cue = ScrollCueName(bar->workspace);
  app::appScene_s* scene = XuiSystem_c__meGetSceneWorkspace(uiSystemInstGetXuiSystem());
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
}

}  // namespace

uint32_t* TagEditorOpenTextureCount() {
  return &g_openTextures;
}

uint32_t* TagEditorAsyncLoadCount() {
  return &g_asyncLoads;
}

uiTagEditorMainMenu_s* TagEditorMainMenuOpen() {
  return g_currentEditor;
}

// TagEditor_MainMenu's fields as ui_xui_module_pending.h declares them (native only): the tag being edited and the count
// of the workspace's tag colours.
uiTagEditorTag_s* TagEditor_MainMenuGetTag(uiXuiScene_s* editor) {
  return reinterpret_cast<uiTagEditorTag_s*>(SceneAs<uiTagEditorMainMenu_s>(editor)->label.get());
}

int32_t TagEditor_MainMenuGetColourCount(uiXuiScene_s* editor) {
  return SceneAs<uiTagEditorMainMenu_s>(editor)->workspace->tagColours->count;
}

// TagEditor_MainMenu::CreateInstance(handle, out): a new tag editor menu (scene 27), its elements cleared. kXuiOk, or
// kXuiOutOfMemory.
int32_t TagEditor_MainMenu__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiTagEditorMainMenu_s>(object, out, kTagEditorScene, TagEditorVtable(), [](uiTagEditorMainMenu_s* menu) {
    for (uiXuiHandle* element = &menu->cursor; element <= &menu->inputHandler; ++element) {
      *element = 0;
    }
  });
}
DETIP_NATIVE(sub_8263FFB8, TagEditor_MainMenu__CreateInstance);

// TagEditor_MainMenu::OnInit(this): the label (a copy of the player's) and the garden's label workspace set up; the
// elements found, the arrows and input handler made to hold; the three bar textures made and the five bars with their
// buttons; each element's texture list chosen from the label and its texture wanted; the cursor made and the highlight
// placed; the ui game's can do counted in; the pause cue set up and the ambient tune told. Returns 1.
uint32_t TagEditor_MainMenu__OnInit(uiTagEditorMainMenu_s* self) {
  self->label = support::supportPinataLabelCreate(&support::supportPinataLabelGetPlayersLabelTexture(0xFFFFFFFFu)->rawData);
  supportPinataLabelWorkspace_s* workspace = garden::gardenMainGetGarden()->label;
  self->workspace = workspace;
  support::supportPinataLabelWorkspaceRequireTextureLists(workspace);
  g_currentEditor = self;
  const uiXuiHandle handle = self->scene.scene.handle;
  uiXuiElementGetChildById(handle, u"previewimage", &self->previewImage);
  uiXuiElementGetChildById(handle, u"buttonbar", &self->buttonBarImage);
  uiXuiElementGetChildById(handle, u"primarycolourbar", &self->primaryBarImage);
  uiXuiElementGetChildById(handle, u"secondarycolourbar", &self->secondaryBarImage);
  uiXuiElementGetChildById(handle, u"buttonbarhighlight", &self->buttonBarHighlight);
  uiXuiElementGetChildById(handle, u"primarycolourbarhighlight", &self->primaryHighlight);
  uiXuiElementGetChildById(handle, u"secondarycolourbarhighlight", &self->secondaryHighlight);
  uiXuiElementGetChildById(handle, u"cursor", &self->cursor);
  uiXuiElementGetChildById(handle, u"upbutton", &self->upButton);
  uiXuiElementGetChildById(handle, u"downbutton", &self->downButton);
  uiXuiElementGetChildById(handle, u"leftbutton", &self->leftButton);
  uiXuiElementGetChildById(handle, u"rightbutton", &self->rightButton);
  uiXuiElementGetChildById(handle, u"selectiontitle", &self->selectionTitle);
  uiXuiElementGetChildById(handle, u"inputhandler", &self->inputHandler);
  for (const uiXuiHandle button : {self->leftButton, self->rightButton, self->inputHandler}) {
    XuiClass_Button_c___MeEnsureXuiClass_Button_c();
    void* object = nullptr;
    uiXuiObjectFromHandle(button, &object);
    static_cast<uiXuiButton_s*>(object)->holdable = 1;
  }
  uiXuiSystemImageElementSetTexture(self->previewImage, &self->label->texture);
  uiTagEditorBarTexture_s& buttonTexture = self->barTextures[0];
  uiTagEditorBarTexture_s& primaryTexture = self->barTextures[1];
  uiTagEditorBarTexture_s& secondaryTexture = self->barTextures[2];
  support::supportPinataLabelCreateTexture(&buttonTexture.texture, &buttonTexture.d3dTexture, kBarTextureWidth, kButtonBarTextureHeight);
  support::supportPinataLabelCreateTexture(&primaryTexture.texture, &primaryTexture.d3dTexture, kBarTextureWidth, kColourBarTextureHeight);
  support::supportPinataLabelCreateTexture(&secondaryTexture.texture, &secondaryTexture.d3dTexture, kBarTextureWidth, kColourBarTextureHeight);
  self->buttonBar = NewBar(self, {&buttonTexture.texture, kButtonItemWidth, kButtonItemGap, &self->workspace->pointerLists[0], kButtonBarAcceleration, kButtonBarTopSpeed, BarVtable()});
  self->shapeBar = NewBar(self, {&buttonTexture.texture, kButtonItemWidth, kButtonItemGap, &self->workspace->pointerLists[1], kButtonBarAcceleration, kButtonBarTopSpeed, BarVtable()});
  self->pickerBar = NewBar(self, {&buttonTexture.texture, kButtonItemWidth, kButtonItemGap, nullptr, kButtonBarAcceleration, kButtonBarTopSpeed, PickerBarVtable()});
  self->primaryBar = NewBar(self, {&primaryTexture.texture, kColourItemWidth, kColourItemGap, &self->workspace->tagList, kColourBarAcceleration, kColourBarTopSpeed, BarVtable()});
  uiTagEditorBar_s* secondaryBar = NewBar(self, {&secondaryTexture.texture, kColourItemWidth, kColourItemGap, &self->workspace->tagList, kColourBarAcceleration, kColourBarTopSpeed, BarVtable()});
  uiTagEditorBar_s* buttonBar = self->buttonBar;
  self->secondaryBar = secondaryBar;
  self->shownBar = nullptr;
  self->helpLineDone = 1;
  self->activeBar = buttonBar;
  self->cursorBar = buttonBar;
  for (uint32_t index = 0; index < 3; ++index) {
    AddButton(self, &self->workspace->pointerLists[0], [self, index](uiTagEditorButtonList_s* button, const void* locText) {
      db::dbTexture_s* texture = static_cast<db::dbTexture_s*>(self->workspace->listUnits[index].get());
      return TagEditor_ButtonList__TagEditor_ButtonList(button, index, &self->label->texture, texture, locText, kTextureButtonNames[index]);
    });
  }
  SelectEntry(self->buttonBar, 1);
  for (const uiTagEditorElementButton_s& entry : kElementButtons) {
    AddButton(self, &self->workspace->pointerLists[1], [&entry](uiTagEditorButtonList_s* button, const void* locText) { return TagEditor_ButtonList__TagEditor_ButtonList(button, entry.element, locText, entry.name); });
  }
  SelectEntry(self->shapeBar, 1);
  for (uint32_t bar = 0; bar < kTagEditorBarLists; ++bar) {
    TakeBarList(self, bar, ChosenTextureList(self->workspace, bar, self->label->rawData.elements[bar].texture));
  }
  JournalCursor_s* cursor = JournalCursor_New();
  self->cursorObject = cursor != nullptr ? JournalCursor__JournalCursor(cursor, self->cursor, nullptr) : nullptr;
  TagEditor_MainMenu__SetWantedCursorPos(self, self->buttonBarHighlight, kFirstMoveTime, 1);
  self->refreshImages = 1;
  self->labelChanged = 5;
  self->helpLine = kNoHelpLine;
  self->onPicker = 0;
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    *uiGameCanDoGetCount(set, kCanDoTagEditor) += 1;
    *uiGameCanDoGetCount(set, kCanDoMenus) += 1;
  }
  // The pause cue: its sound cleared and set up, the ambient tune told, the cue's token asked for at full volume.
  scene::sceneSfxUnit_s* unit = &self->sfxUnit;
  gl::glMemClear1(unit, 0, static_cast<uint32_t>(sizeof(scene::sceneSfxUnit_s)));
  unit->sfxRef = 0;
  unit->isFirstFrame = 1;
  unit->rpc.variable[0] = 0;
  unit->rpc.value = -1.0f;
  entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kAmbientTuneEvent);
  libcmt::strncpy_s(self->cue, kTagEditorCueSize, kPauseCue, kTagEditorCueSize - 1);
  app::appScene_s* scene = XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system);
  const uint32_t token = audio::audioCueIdGetToken(self->cue);
  scene::sceneSfxUnitRequestHash(&scene->sfx, unit, 0, nullptr, &token, 0, nullptr, 0, 1.0f);
  self->scene.scene.pauseSceneTimer = 1;
  return 1;
}
DETIP_NATIVE(sub_82640078, TagEditor_MainMenu__OnInit);

// TagEditor_MainMenu::OnDestroy(this): the label copy's texture let go and the label freed; the cursor, the button bar
// and the shape bar deleted (the picker and the two colour bars are not, as on the console); the three bar textures let
// go; the workspace's texture lists released; the ui game's can do counts given back; the ambient tune told; the pause
// cue's sound unit released from the scene's sounds (left linked, its active list kept pointing into the freed menu);
// no menu open any more.
void TagEditor_MainMenu__OnDestroy(uiTagEditorMainMenu_s* self) {
  supportPinataLabel_s* label = self->label;
  db::dbTextureReleaseDbTexture(&label->texture);
  render::Release(label->d3dTexture);
  label->d3dTexture = {};
  gl::glMemFree(label);
  self->label = nullptr;
  JournalCursor_Delete(self->cursorObject);
  self->cursorObject = nullptr;
  gl::glMemFree(self->buttonBar.get());
  self->buttonBar = nullptr;
  gl::glMemFree(self->shapeBar.get());
  self->shapeBar = nullptr;
  for (uiTagEditorBarTexture_s& bar : self->barTextures) {
    db::dbTextureReleaseDbTexture(&bar.texture);
    render::Release(bar.d3dTexture);
    bar.d3dTexture = {};
  }
  support::supportPinataLabelWorkspaceReleaseTextureLists(self->workspace);
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    for (const uint32_t offset : {kCanDoTagEditor, kCanDoMenus}) {
      int32_t* count = uiGameCanDoGetCount(set, offset);
      if (*count > 0) {
        *count -= 1;
      }
    }
  }
  entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(kAmbientTuneEventClosed);
  app::appScene_s* scene = XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system);
  scene::sceneSfxUnitRelease(&scene->sfx, &self->sfxUnit);
  g_currentEditor = nullptr;
}
DETIP_NATIVE(sub_826409D8, TagEditor_MainMenu__OnDestroy);

// TagEditor_MainMenu::GameMessageHandler(this, msg): the keys of message 295 (accept, back, help, randomise and reset)
// acted on and marked taken; a key up stops the cursor's bar at its next item; message 660 left unhandled. Every
// message then goes to the pinata scene's handler.
void TagEditor_MainMenu__GameMessageHandler(uiTagEditorMainMenu_s* self, obj::objMsg_s* msg) {
  auto* message = reinterpret_cast<uiTagEditorMsg_s*>(msg);
  const uint32_t id = msg->id;
  if (id == kMsgKeyUp) {
    self->cursorBar->stopAtNext = 1;
  } else if (id == kMsgParentClosed) {
    message->handled = 0;
  } else if (id == kMsgButton) {
    const int32_t* data = message->data;
    const int32_t key = data != nullptr ? *data : kKeyNone;
    switch (key) {
      case kKeyAccept:
        OnAccept(self);
        message->handled = 1;
        break;
      case kKeyBack:
        OnBack(self);
        message->handled = 1;
        break;
      case kKeyHelp:
        if (self->labelChanged != 0) {
          ShowHelp(self, 1);
        } else {
          XuiClass_Scene__Close(&self->scene.scene);
        }
        message->handled = 1;
        break;
      case kKeyRandomise:
        support::supportPinataLabelSave(&self->label->rawData);
        message->handled = 1;
        break;
      case kKeyReset:
        OnReset(self);
        message->handled = 1;
        break;
      default:
        break;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(PinataOf(self), msg);
}
DETIP_NATIVE(sub_826417C0, TagEditor_MainMenu__GameMessageHandler);

// TagEditor::GetName(this): a button's name (its +28).
const char16_t* TagEditor__GetName(uiTagEditorItem_s* self) {
  return reinterpret_cast<uiTagEditorButtonList_s*>(self)->name;
}
DETIP_NATIVE(sub_82640068, TagEditor__GetName);

// TagEditor_TextureList::GetCount(this): whether the texture can be used (what CheckRequirements answered).
uint32_t TagEditor_TextureList__GetCount(uiTagEditorItem_s* self) {
  return TextureListOf(self)->usable;
}
DETIP_NATIVE(sub_82640070, TagEditor_TextureList__GetCount);

// TagEditor_MainMenu::OnKeyUp(this): the cursor's bar stops at its next item. Returns 1.
uint32_t TagEditor_MainMenu__OnKeyUp(uiTagEditorMainMenu_s* self) {
  self->cursorBar->stopAtNext = 1;
  return 1;
}
DETIP_NATIVE(sub_826410D8, TagEditor_MainMenu__OnKeyUp);

// TagEditor_MainMenu::SetBarLists(this): each element's texture list set to the workspace's first of the element, the
// label's choice of the element set from it, its texture wanted and the list in use; the label's flags set to 2.
void TagEditor_MainMenu__SetBarLists(uiTagEditorMainMenu_s* self) {
  self->label->rawData.flags = 2;
  for (uint32_t bar = 0; bar < kTagEditorBarLists; ++bar) {
    uiTagEditorTextureList_s* list = TextureListOf(*FirstSlot(&self->workspace->textureLists[bar]));
    self->barLists[bar] = list;
    self->label->rawData.elements[bar].texture = static_cast<uint8_t>(list->id);
    Want(self->barLists[bar]);
    self->barLists[bar]->inUse = 1;
  }
}
DETIP_NATIVE(sub_82641340, TagEditor_MainMenu__SetBarLists);

// TagEditor_MainMenu::RefreshBarLists(this): the label marked changed; each element's old texture list let go and a
// random usable one of the workspace taken, the label's choice set from it, its texture wanted and the list in use; the
// logo's sets the label's flags to 2 when it is colourised, else 0.
void TagEditor_MainMenu__RefreshBarLists(uiTagEditorMainMenu_s* self) {
  self->label->dirty = 1;
  for (uint32_t bar = 0; bar < kTagEditorBarLists; ++bar) {
    if (self->barLists[bar] != nullptr) {
      self->barLists[bar]->inUse = 0;
      TagEditor_TextureList__Release(self->barLists[bar]);
    }
    uiTagEditorTextureList_s* list = TextureListOf(TagEditorList__PickRandomUsable(&self->workspace->textureLists[bar]));
    self->barLists[bar] = list;
    self->label->rawData.elements[bar].texture = static_cast<uint8_t>(list->id);
    Want(self->barLists[bar]);
    self->barLists[bar]->inUse = 1;
    if (bar == kLabelElementLogo) {
      self->label->rawData.flags = self->barLists[kLabelElementLogo]->shouldColourise != 0 ? kLabelShapeColourised : 0;
    }
  }
}
DETIP_NATIVE(sub_826413F0, TagEditor_MainMenu__RefreshBarLists);

// TagEditor_MainMenu::SetStartingColour(this): the label's two colours: the player's saved ones (one based settings) or
// two different random tag colours; when they come out the same, a random one replaces a saved one. The label is marked
// changed, out of its starting colours, and every element given the two colours.
void TagEditor_MainMenu__SetStartingColour(uiTagEditorMainMenu_s* self) {
  const ds::dsList2_s* colours = &self->workspace->tagList;
  const uiTagEditorItem_s* first = TagEditorList__PickRandom(colours);
  const uiTagEditorItem_s* second = TagEditorList__PickRandom(colours);
  while (first == second) {
    second = TagEditorList__PickRandom(colours);
  }
  const int32_t saved1 = static_cast<int32_t>(player::playerProfileGetXSettingInt(kSettingColour1)) - 1;
  const int32_t saved2 = static_cast<int32_t>(player::playerProfileGetXSettingInt(kSettingColour2)) - 1;
  const uint32_t firstIndex = static_cast<uint32_t>(reinterpret_cast<const uiTagEditorTagColour_s*>(first)->index);
  const uint32_t secondIndex = static_cast<uint32_t>(reinterpret_cast<const uiTagEditorTagColour_s*>(second)->index);
  uint32_t colour1 = saved1 >= 0 ? SavedColour(self->workspace, saved1) : firstIndex;
  uint32_t colour2 = saved2 >= 0 ? SavedColour(self->workspace, saved2) : secondIndex;
  if (static_cast<int32_t>(colour1) == static_cast<int32_t>(colour2)) {
    if (saved2 < 0) {
      colour2 = firstIndex;
    } else if (saved1 < 0) {
      colour1 = secondIndex;
    }
  }
  supportPinataLabel_s* label = self->label;
  label->dirty = 1;
  label->rawData.flags = static_cast<uint8_t>(label->rawData.flags & 0xFE);
  const uint8_t byte1 = static_cast<uint8_t>(colour1);
  for (support::supportPinataLabelElementData_s& element : label->rawData.elements) {
    element.primaryColour = byte1;
  }
  const uint8_t byte2 = static_cast<uint8_t>(colour2);
  for (support::supportPinataLabelElementData_s& element : label->rawData.elements) {
    element.secondaryColour = byte2;
  }
}
DETIP_NATIVE(sub_826411F8, TagEditor_MainMenu__SetStartingColour);

// TagEditor::ScrollBar(bar, direction): with an entry selected and a selectable entry that way (-1 or 1), the bar
// scrolls that way from the start.
void TagEditor__ScrollBar(uiTagEditorBar_s* bar, int32_t direction) {
  if (bar->selected == nullptr || (direction != -1 && direction != 1)) {
    return;
  }
  if (!MoreThatWay(bar, direction)) {
    return;
  }
  bar->direction = direction;
  bar->stopAtNext = 0;
}
DETIP_NATIVE(sub_82641FF8, TagEditor__ScrollBar);

// TagEditor::CanScrollBar(bar, direction): whether an entry is selected and a selectable entry lies that way (-1 or 1).
uint32_t TagEditor__CanScrollBar(uiTagEditorBar_s* bar, int32_t direction) {
  if (bar->selected == nullptr || (direction != -1 && direction != 1)) {
    return 0;
  }
  return MoreThatWay(bar, direction) ? 1u : 0u;
}
DETIP_NATIVE(sub_82642120, TagEditor__CanScrollBar);

// TagEditor_TextureList::Create(list, name, element): a texture list per asset the name matches (assetDbGetList into a
// 128 entry asset id array), each made (164 bytes, numbered from 1, colourised) and appended to the list; the array
// freed after (the original inlines assetIdArrayFree).
void TagEditor_TextureList__Create(ds::dsList2_s* list, const char* name, uint32_t element) {
  asset::assetIdArray_s* ids = asset::assetIdArrayAllocX(128, 0);
  asset::assetDbGetList(ids, name);
  const int32_t count = static_cast<int32_t>(ids->aidList.listSize);
  if (count > 0) {
    ds::dsList2ConstructX(list, static_cast<int32_t>(kSlotSize), count, 0);
    for (int32_t i = 0; i < count; ++i) {
      const char* id = asset::assetIdArrayGetString(ids, static_cast<uint32_t>(i));
      ItemSlot* slot = Append(list, false);
      auto* block = static_cast<uiTagEditorTextureList_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(uiTagEditorTextureList_s))));
      uiTagEditorTextureList_s* textures = block != nullptr ? TagEditor_TextureList__Construct(block, i + 1, element, id, 1) : nullptr;
      *slot = textures != nullptr ? &textures->item : nullptr;
    }
  }
  asset::assetIdArrayFree(ids);
}
DETIP_NATIVE(sub_82643310, TagEditor_TextureList__Create);

// TagEditor::SetBarSelection(bar, index): the bar's selection set: its index and entry, changed and dirty.
void TagEditor__SetBarSelection(uiTagEditorBar_s* bar, uint32_t index) {
  const ds::dsList2_s* list = bar->list;
  bar->index = static_cast<int32_t>(index);
  bar->changed = 1;
  bar->dirty = 1;
  bar->selected = SlotAt(list, index);
}
DETIP_NATIVE(sub_82642770, TagEditor__SetBarSelection);

// TagEditor::NextSelectable(bar, index, outIndex): the first entry after the index that can be selected, its index
// followed in *outIndex when given. Null when none is.
uiTagEditorItem_s* TagEditor__NextSelectable(uiTagEditorBar_s* bar, uint32_t index, uint32_t* outIndex) {
  const ds::dsList2_s* list = bar->list;
  const ItemSlot* end = EndSlot(list);
  const ItemSlot* entry = SlotAt(list, index) + 1;
  if (outIndex != nullptr) {
    *outIndex = index + 1;
  }
  while (entry < end) {
    uiTagEditorItem_s* item = *entry;
    if (CanBeSelected(item)) {
      return item;
    }
    ++entry;
    if (outIndex != nullptr) {
      *outIndex += 1;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_826427A0, TagEditor__NextSelectable);

// TagEditor::PreviousSelectable(bar, index, outIndex): as NextSelectable, backwards from before the index.
uiTagEditorItem_s* TagEditor__PreviousSelectable(uiTagEditorBar_s* bar, uint32_t index, uint32_t* outIndex) {
  const ds::dsList2_s* list = bar->list;
  ItemSlot* first = FirstSlot(list);
  ptrdiff_t entry = (SlotAt(list, index) - first) - 1;
  if (outIndex != nullptr) {
    *outIndex = index - 1;
  }
  while (entry >= 0) {
    uiTagEditorItem_s* item = first[entry];
    if (CanBeSelected(item)) {
      return item;
    }
    --entry;
    if (outIndex != nullptr) {
      *outIndex -= 1;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82642840, TagEditor__PreviousSelectable);

// A tag colour of the colour bars, made by the label workspace for each of its tag colours (12 bytes the original
// makes inline with operator new). Natively allocated as the label lists' buttons are, so TagEditor_ItemFree frees both.
// Null when it could not be allocated.
uiTagEditorTagColour_s* TagEditor_TagColour__Create(int32_t index, uint32_t colour) {
  auto* self = static_cast<uiTagEditorTagColour_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(uiTagEditorTagColour_s))));
  if (self != nullptr) {
    self->item.vtable = TagColourVtable();
    self->index = index;
    self->colour = colour;
  }
  return self;
}

// An item of the label workspace's lists without a destructor of its own (a button, a tag colour) freed (the original's
// operator delete).
void TagEditor_ItemFree(uiTagEditorItem_s* item) {
  gl::glMemFree(item);
}

// TagEditor_ButtonList::TagEditor_ButtonList(this, index, texture0, texture1, locText, tag): a button of two textures at
// alphas 0.5 and 1, named from its tag ("text" mangled) in the loc text. Returns this.
uiTagEditorButtonList_s* TagEditor_ButtonList__TagEditor_ButtonList(uiTagEditorButtonList_s* self, uint32_t index, db::dbTexture_s* texture0, db::dbTexture_s* texture1, const void* locText, const char* tag) {
  self->texture1 = texture1;
  self->index = index;
  self->texture0 = texture0;
  self->item.vtable = ButtonListVtable();
  self->alpha0 = 0.5f;
  self->alpha1 = 1.0f;
  char mangled[kMangledSize];
  loc::meMangleTagName(kTagPrefix, tag, mangled, static_cast<int32_t>(kMangledSize));
  loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(locText), mangled, self->name, kTagEditorButtonNameChars, 0);
  return self;
}
DETIP_NATIVE(sub_82642A38, TagEditor_ButtonList__TagEditor_ButtonList);

// TagEditor_ButtonList::TagEditor_ButtonList(this, element, locText, tag): a button of a label element at full alpha
// with no textures, named from its tag in the loc text. Returns this.
uiTagEditorButtonList_s* TagEditor_ButtonList__TagEditor_ButtonList(uiTagEditorButtonList_s* self, uint32_t element, const void* locText, const char* tag) {
  self->element = element;
  self->alpha0 = 1.0f;
  self->alpha1 = 1.0f;
  self->texture0 = nullptr;
  self->item.vtable = ButtonListVtable();
  self->texture1 = nullptr;
  char mangled[kMangledSize];
  loc::meMangleTagName(kTagPrefix, tag, mangled, static_cast<int32_t>(kMangledSize));
  loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(locText), mangled, self->name, kTagEditorButtonNameChars, 0);
  return self;
}
DETIP_NATIVE(sub_82642AD0, TagEditor_ButtonList__TagEditor_ButtonList);

// TagEditor_TextureList::TagEditor_TextureList(this, id, element, name, shouldColourise): its aid name copied, nothing
// open, and whether it can be used worked out. Returns this.
uiTagEditorTextureList_s* TagEditor_TextureList__Construct(uiTagEditorTextureList_s* self, int32_t id, uint32_t element, const char* name, uint32_t shouldColourise) {
  self->id = id;
  self->element = element;
  self->item.vtable = TextureListVtable();
  CopyName(self->name, name);
  self->shouldColourise = static_cast<int32_t>(shouldColourise);
  self->texture = nullptr;
  self->loading = 0;
  self->wanted = 0;
  self->inUse = 0;
  self->usable = TagEditor_TextureList__CheckRequirements(self, name);
  return self;
}
DETIP_NATIVE(sub_82642CE8, TagEditor_TextureList__Construct);

// TagEditor_TextureList's deleting destructor(this, flags): destructed, and freed with flag 1. Returns this.
uiTagEditorItem_s* TagEditor_TextureList__DeletingDestructor(uiTagEditorItem_s* self, uint32_t flags) {
  TagEditor_TextureList__Destruct(TextureListOf(self));
  if ((flags & 1u) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_82642D58, TagEditor_TextureList__DeletingDestructor);

// TagEditor_TextureList::~TagEditor_TextureList(this): its texture closed when open.
void TagEditor_TextureList__Destruct(uiTagEditorTextureList_s* self) {
  self->item.vtable = TextureListVtable();
  if (self->texture != nullptr) {
    CloseTexture(self);
  }
}
DETIP_NATIVE(sub_82642DA8, TagEditor_TextureList__Destruct);

// TagEditor_TextureList::Open(this, now): the texture wanted; when it is neither open nor loading it is opened now (one
// more open texture) or asynchronously by its stats aid (one more load under way).
void TagEditor_TextureList__Open(uiTagEditorTextureList_s* self, uint32_t now) {
  if (self->texture != nullptr || self->loading != 0) {
    self->wanted = 1;
    return;
  }
  if (now != 0) {
    self->texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(self->name));
    self->wanted = 1;
    g_openTextures += 1;
    return;
  }
  uint8_t aid[asset::kAidSize];
  self->loading = 1;
  self->wanted = 1;
  g_asyncLoads += 1;
  asset::statsCommonGetStatsAidFromTag(self->name, aid);
  asset::assetManOpenAsync(aid, self, TagEditorList__OnAssetLoaded);
  self->wanted = 1;
}
DETIP_NATIVE(sub_826431D8, TagEditor_TextureList__Open);

// TagEditor_TextureList::Release(this): when it is not in use, its texture closed and no longer wanted.
void TagEditor_TextureList__Release(uiTagEditorTextureList_s* self) {
  if (self->inUse != 0) {
    return;
  }
  if (self->texture != nullptr) {
    CloseTexture(self);
  }
  self->wanted = 0;
}
DETIP_NATIVE(sub_826432A0, TagEditor_TextureList__Release);

// BinaryReader::~BinaryReader(this): its table set back to BinaryReader's (the original keeps nothing else).
void BinaryReader__dtor(BinaryReader_s* self) {
  static const BinaryReaderFuncs_s* const table = ClassTable<BinaryReaderFuncs_s>([](BinaryReaderFuncs_s& funcs) { funcs.deletingDestructor = BinaryReader__DeletingDestructor; });
  self->vtable = table;
}
DETIP_NATIVE(sub_82A7D310, BinaryReader__dtor);

// BinaryReader's deleting destructor(this, flags): destructed, and freed with flag 1. Returns this.
BinaryReader_s* BinaryReader__DeletingDestructor(BinaryReader_s* self, uint32_t flags) {
  BinaryReader__dtor(self);
  if ((flags & 1u) != 0) {
    gl::glMemFree(self);
  }
  return self;
}
DETIP_NATIVE(sub_82A7D328, BinaryReader__DeletingDestructor);

// TagEditor_MainMenu::OnTick(this, seconds): the active and both colour bars ticked; the bar images given their textures
// again when asked; the label's choices taken from the bar the cursor moved to (on the button bar, the selection title
// set from the standing item); the label drawn when changed; reset and randomise allowed while the label differs from
// the player's, accept while not on the picker; the cursor ticked and the arrows shown by whether the bar can scroll;
// once the help line has been seen the tag maybe randomised and the scene sent back (or closed).
void TagEditor_MainMenu__OnTick(uiTagEditorMainMenu_s* self, float seconds) {
  TagEditor_ButtonBar__Tick(self->activeBar, seconds);
  TagEditor_ButtonBar__Tick(self->primaryBar, seconds);
  TagEditor_ButtonBar__Tick(self->secondaryBar, seconds);
  if (self->refreshImages != 0) {
    self->refreshImages = 0;
    const uiXuiHandle images[kTagEditorBarLists] = {self->buttonBarImage, self->primaryBarImage, self->secondaryBarImage};
    for (uint32_t i = 0; i < kTagEditorBarLists; ++i) {
      uiXuiSystemImageElementSetTexture(images[i], &self->barTextures[i].texture);
    }
  }

  uiTagEditorBar_s* bar = self->cursorBar;
  if (bar->changed != 0 || bar != self->shownBar) {
    self->shownBar = bar;
    if (bar == self->pickerBar) {
      SetChoiceFromBar(self, bar, 0);
    } else if (bar == self->primaryBar) {
      SetChoiceFromBar(self, bar, 1);
    } else if (bar == self->secondaryBar) {
      SetChoiceFromBar(self, bar, 2);
    } else {
      const float speed = bar->speed;
      if (!(speed > kStill) && !(speed < kStillBack)) {
        uiTagEditorItem_s* item = SelectedItem(bar);
        uiSetText(self->selectionTitle, item->vtable->getName(item));
      }
    }
  }

  supportPinataLabel_s* label = self->label;
  if (label->dirty != 0) {
    support::supportPinataLabelTick(label, self->workspace);
  }
  const supportPinataLabel_s* players = support::supportPinataLabelGetPlayersLabelTexture(0xFFFFFFFFu);
  const uint8_t* playerBytes = reinterpret_cast<const uint8_t*>(&players->rawData);
  const uint8_t* labelBytes = reinterpret_cast<const uint8_t*>(&self->label->rawData);
  int32_t changed = 0;
  for (uint32_t i = 0; i < sizeof(support::supportPinataLabelRawData_s); ++i) {
    if (playerBytes[i] != labelBytes[i]) {
      changed = 1;
      break;
    }
  }
  if (self->labelChanged != changed) {
    self->labelChanged = changed;
    XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityReset, static_cast<uint32_t>(changed));
    XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityRandomise, static_cast<uint32_t>(self->labelChanged));
  }
  const int32_t onPicker = self->pickerBar == self->activeBar ? 1 : 0;
  if (self->onPicker != onPicker) {
    self->onPicker = onPicker;
    XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityAccept, onPicker == 0 ? 1u : 0u);
  }
  JournalCursor__Tick(self->cursorObject, seconds);
  XuiElementSetShow(self->leftButton, TagEditor__CanScrollBar(self->cursorBar, -1));
  const uiTagEditorBar_s* cursorBar = self->cursorBar;
  const uint32_t canScrollOn = cursorBar->selected != nullptr && MoreThatWay(cursorBar, 1) ? 1u : 0u;
  XuiElementSetShow(self->rightButton, canScrollOn);

  const int32_t helpLine = self->helpLine;
  if (helpLine == kNoHelpLine || uiGameAlertCheckViewed(static_cast<uint32_t>(helpLine)) == 0) {
    return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatRandomiseOnHelp, StatsPlayer()) != 0) {
    support::supportPinataLabelSave(&self->label->rawData);
  }
  const int32_t done = self->helpLineDone;
  self->helpLine = kNoHelpLine;
  if (done == 0) {
    const uint32_t back = self->scene.scene.childScene;
    if (CanGoBack(back)) {
      XuiClass_Scene__NavigateBackToScene(&self->scene.scene, back);
      return;
    }
  }
  XuiClass_Scene__Close(&self->scene.scene);
}
DETIP_NATIVE(sub_82640B08, TagEditor_MainMenu__OnTick);

// TagEditor_MainMenu::OnPressing(this, source, key): left and right scroll the cursor's bar (right only with a
// selectable entry that way); up and down move the cursor between the colour bars and the upper row, the highlight
// following. 1 for those keys, 0 for any other.
uint32_t TagEditor_MainMenu__OnPressing(uiTagEditorMainMenu_s* self, [[maybe_unused]] uiXuiHandle source, uint32_t key) {
  // The original passes no snap word to SetWantedCursorPos here (r6 is whatever it held); natively 0.
  if (key == kPadLeft) {
    TagEditor__ScrollBar(self->cursorBar, -1);
    return 1;
  }
  if (key == kPadRight) {
    uiTagEditorBar_s* bar = self->cursorBar;
    if (bar->selected != nullptr && MoreThatWay(bar, 1)) {
      bar->direction = 1;
      bar->stopAtNext = 0;
    }
    return 1;
  }
  if (key == kPadUp) {
    const uiTagEditorBar_s* bar = self->cursorBar;
    if (bar == self->secondaryBar) {
      self->cursorBar = self->primaryBar;
      TagEditor_MainMenu__SetWantedCursorPos(self, self->primaryHighlight, 1.0f, 0);
    } else if (bar == self->primaryBar) {
      self->cursorBar = self->activeBar;
      TagEditor_MainMenu__SetWantedCursorPos(self, self->buttonBarHighlight, kFirstMoveTime, 0);
    }
    return 1;
  }
  if (key == kPadDown) {
    const uiTagEditorBar_s* bar = self->cursorBar;
    uiTagEditorBar_s* next = nullptr;
    uiXuiHandle highlight = 0;
    if (bar == self->pickerBar) {
      next = self->primaryBar;
      highlight = self->primaryHighlight;
    } else if (bar == self->primaryBar) {
      next = self->secondaryBar;
      highlight = self->secondaryHighlight;
    } else {
      return 1;
    }
    self->cursorBar = next;
    TagEditor_MainMenu__SetWantedCursorPos(self, highlight, 1.0f, 0);
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82640F38, TagEditor_MainMenu__OnPressing);

// TagEditor_MainMenu::SetWantedCursorPos(this, element, seconds, snap): the cursor sent over the element: its bounds as
// the size, its position and height ratio from its full transform (when it is an element), and the sign of its
// rotation, reached in `seconds`.
void TagEditor_MainMenu__SetWantedCursorPos(uiTagEditorMainMenu_s* self, uiXuiHandle element, float seconds, uint32_t snap) {
  float width = 0.0f;
  float height = 0.0f;
  ml::mlQuat rotation{};
  // Retail quirk: without the transform the original reads what its frame held; natively the transform is cleared.
  ml::mlMtx44 transform{};
  uiXuiElementGetBounds(element, &width, &height);
  uiXuiElementGetRotation(element, &rotation);
  if (element != 0) {
    const uiXuiClass_s* elementClass = uiXuiElementClass();
    if (elementClass != nullptr) {
      const uiXuiHandle cast = uiXuiDynamicCast(element, elementClass);
      if (cast != 0) {
        void* object = nullptr;
        if (uiXuiObjectFromHandle(cast, &object) >= 0 && object != nullptr) {
          uiXuiElementGetFullXForm(cast, &transform);
        }
      }
    }
  }
  const float ratio = transform.m[3][1] / transform.m[1][1];
  const ml::mlVec2 position{transform.m[3][0], ratio};
  const float angle = rotation.w > 0.0f ? rotation.z : -rotation.z;
  JournalCursor__SetWanted(self->cursorObject, element, 1, &position, width, height, angle, seconds, 1, snap, 0);
}
DETIP_NATIVE(sub_826410F0, TagEditor_MainMenu__SetWantedCursorPos);

// TagEditor_ButtonBar::Tick(bar, seconds): the scroll's speed raised toward its top speed in the scroll's direction and
// the offset moved; each whole item the offset passes moves the selection one item (with the scroll sound), until
// nothing selectable lies further or the bar was told to stop, when the scroll stops. Then the bar is drawn into its
// texture: the selected item in the middle and the selectable ones either side, each smaller than the last, out to the
// texture's edges.
void TagEditor_ButtonBar__Tick(uiTagEditorBar_s* bar, float seconds) {
  const int32_t direction = bar->direction;
  const float acceleration = bar->acceleration;
  const float speedBefore = bar->speed;
  bar->changed = 0;
  const float topSpeed = bar->topSpeed;
  const float speed = speedBefore + acceleration * static_cast<float>(direction) * seconds;
  bar->speed = speed;
  if (speed > topSpeed) {
    bar->speed = topSpeed;
  } else if (speed < -topSpeed) {
    bar->speed = -topSpeed;
  }
  const float clamped = bar->speed;
  if (clamped > kStill || clamped < kStillBack) {
    bar->offset += clamped * seconds;
    bar->dirty = 1;
  }

  bool stop = true;
  if (bar->selected != nullptr) {
    const float offset = bar->offset;
    uint32_t index = 0;
    if (offset > 1.0f) {
      const uiTagEditorItem_s* next = TagEditor__NextSelectable(bar, static_cast<uint32_t>(bar->index), &index);
      bar->offset -= 1.0f;
      if (next != nullptr) {
        MoveTo(bar, index);
      }
      stop = bar->stopAtNext != 0 || next == nullptr || !MoreThatWay(bar, 1);
    } else if (offset < -1.0f) {
      const uiTagEditorItem_s* previous = TagEditor__PreviousSelectable(bar, static_cast<uint32_t>(bar->index), &index);
      bar->offset += 1.0f;
      if (previous != nullptr) {
        MoveTo(bar, index);
      }
      stop = bar->stopAtNext != 0 || previous == nullptr || !MoreThatWay(bar, -1);
    } else {
      stop = false;
    }
  }
  if (stop) {
    bar->direction = 0;
    bar->speed = 0.0f;
    bar->offset = 0.0f;
  }

  // The selected item's rect, centred on the texture and shifted by the offset; the texture's whole rect.
  const int32_t width = bar->itemWidth;
  const int32_t gap = bar->itemGap;
  const float offset = bar->offset;
  const db::dbTexture_s* texture = bar->texture;
  supportPinataLabelRect_s item;
  const supportPinataLabelRect_s whole{0, 0, static_cast<int32_t>(texture->width), static_cast<int32_t>(texture->height)};
  item.top = 0;
  item.bottom = width;
  bar->dirty = 0;
  const float shifted = static_cast<float>(static_cast<int32_t>(0u - (static_cast<uint32_t>(gap) + static_cast<uint32_t>(width)))) * offset + kCentre;
  const int32_t left = fpu::ConvertToInt32TowardZero(static_cast<float>(shifted - static_cast<float>(width / 2)));
  item.right = width + left;
  item.left = left;
  uiOffscreenBegin(&whole);

  if (bar->selected != nullptr) {
    DrawItem(bar, SelectedItem(bar), &item);
    const ds::dsList2_s* list = bar->list;
    ItemSlot* first = FirstSlot(list);
    const ptrdiff_t end = EndSlot(list) - first;

    // To the right, while the items start inside the texture.
    uint32_t size = static_cast<uint32_t>(bar->itemWidth);
    int32_t x = static_cast<int32_t>(static_cast<uint32_t>(bar->itemGap) + static_cast<uint32_t>(bar->itemWidth)) + left;
    item.left = x;
    item.right = static_cast<int32_t>(size + static_cast<uint32_t>(x));
    const ptrdiff_t selected = bar->selected.get() - first;
    for (ptrdiff_t slot = selected + 1; slot < end && x < kRightEdge; ++slot) {
      if (!CanBeSelected(first[slot])) {
        continue;
      }
      DrawItem(bar, first[slot], &item);
      x = static_cast<int32_t>(static_cast<uint32_t>(bar->itemGap) + static_cast<uint32_t>(item.left) + static_cast<uint32_t>(bar->itemWidth));
      item.left = x;
      size -= kItemShrink;
      item.bottom = static_cast<int32_t>(size);
      item.right = static_cast<int32_t>(size + static_cast<uint32_t>(x));
    }

    // To the left, while the items end inside the texture.
    size = static_cast<uint32_t>(bar->itemWidth);
    const uint32_t leftX = static_cast<uint32_t>(left) - static_cast<uint32_t>(bar->itemGap) - size;
    item.left = static_cast<int32_t>(leftX);
    item.bottom = static_cast<int32_t>(size);
    item.right = static_cast<int32_t>(size + leftX);
    for (ptrdiff_t slot = selected - 1; slot >= 0 && item.right > 0; --slot) {
      if (!CanBeSelected(first[slot])) {
        continue;
      }
      DrawItem(bar, first[slot], &item);
      size -= kItemShrink;
      item.bottom = static_cast<int32_t>(size);
      const uint32_t nextX = static_cast<uint32_t>(item.left) - static_cast<uint32_t>(bar->itemGap) - static_cast<uint32_t>(bar->itemWidth);
      item.left = static_cast<int32_t>(nextX);
      item.right = static_cast<int32_t>(size + nextX);
    }
  }
  uiOffscreenResolve(db::dbTextureGetCurrentFrameHeader(bar->texture));
}
DETIP_NATIVE(sub_82642238, TagEditor_ButtonBar__Tick);

// TagEditor_ButtonBar::SetSelectedAndOpen(bar, index, now): the textures of up to six selectable entries either side of
// the index opened (now or asynchronously); while scrolling, the next one beyond in the scroll's direction is let go
// (back) or closed outright when not in use (on). Then the index is selected.
void TagEditor_ButtonBar__SetSelectedAndOpen(uiTagEditorBar_s* bar, uint32_t index, uint32_t now) {
  uint32_t cursor = index;
  uiTagEditorItem_s* list = nullptr;
  for (int32_t opened = 0; opened < 6; ++opened) {
    list = TagEditor__NextSelectable(bar, cursor, &cursor);
    if (list == nullptr) {
      break;
    }
    TagEditor_TextureList__Open(TextureListOf(list), now);
  }
  if (bar->direction == -1 && list != nullptr) {
    uiTagEditorItem_s* beyond = TagEditor__NextSelectable(bar, cursor, &cursor);
    if (beyond != nullptr) {
      TagEditor_TextureList__Release(TextureListOf(beyond));
    }
  }

  cursor = index;
  for (int32_t opened = 0; opened < 6; ++opened) {
    list = TagEditor__PreviousSelectable(bar, cursor, &cursor);
    if (list == nullptr) {
      break;
    }
    TagEditor_TextureList__Open(TextureListOf(list), now);
  }
  if (bar->direction == 1 && list != nullptr) {
    uiTagEditorItem_s* beyond = TagEditor__PreviousSelectable(bar, cursor, &cursor);
    if (beyond != nullptr && TextureListOf(beyond)->inUse == 0) {
      uiTagEditorTextureList_s* textures = TextureListOf(beyond);
      if (textures->texture != nullptr) {
        CloseTexture(textures);
      }
      textures->wanted = 0;
    }
  }

  // SetBarSelection, inlined.
  const ds::dsList2_s* entries = bar->list;
  bar->index = static_cast<int32_t>(index);
  bar->changed = 1;
  bar->dirty = 1;
  bar->selected = SlotAt(entries, index);
}
DETIP_NATIVE(sub_826428E0, TagEditor_ButtonBar__SetSelectedAndOpen);

// TagEditor_ButtonList::Draw(this, rect, label, workspace, alpha): a button of two textures draws the first over the top
// left three quarters of the rect and the second over the bottom right three quarters (each at its alpha); a button of
// one texture draws it over the rect; an element button draws the element with the texture list the label chose for it.
void TagEditor_ButtonList__Draw(uiTagEditorItem_s* self, const supportPinataLabelRect_s* rect, supportPinataLabel_s* label, supportPinataLabelWorkspace_s* workspace, float alpha) {
  const auto* button = reinterpret_cast<const uiTagEditorButtonList_s*>(self);
  db::dbTexture_s* texture0 = button->texture0;
  if (texture0 == nullptr) {
    const uint32_t element = button->element;
    const uiTagEditorTextureList_s* list = ChosenTextureList(workspace, element, label->rawData.elements[element].texture);
    // Retail quirk: with no choice the original reads the texture at guest address 140; natively there is none.
    db::dbTexture_s* texture = list != nullptr ? list->texture.get() : nullptr;
    support::supportPinataLabelDrawElement(label, element, texture, workspace, rect, alpha);
    return;
  }
  const float alpha0 = button->alpha0;
  if (button->texture1 == nullptr) {
    support::supportPinataLabelDrawTexture(texture0, rect, 0, kNoTint, kNoTint, alpha0);
    return;
  }
  const int32_t width = fpu::ConvertToInt32TowardZero(static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(rect->right) - static_cast<uint32_t>(rect->left))) * kTextureInset);
  const int32_t height = fpu::ConvertToInt32TowardZero(static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(rect->bottom) - static_cast<uint32_t>(rect->top))) * kTextureInset);
  const supportPinataLabelRect_s first{rect->left, rect->top, rect->left + width, rect->top + height};
  const supportPinataLabelRect_s second{rect->right - width, rect->bottom - height, rect->right, rect->bottom};
  support::supportPinataLabelDrawTexture(texture0, &first, 0, kNoTint, kNoTint, alpha0);
  support::supportPinataLabelDrawTexture(button->texture1, &second, 0, kNoTint, kNoTint, button->alpha1);
}
DETIP_NATIVE(sub_82642B68, TagEditor_ButtonList__Draw);

// TagEditor_TextureList::CheckRequirements(this, name): whether the texture can be used. Only the logo's textures have
// requirements: an uncoloured one the auto stat its name numbers (after its last '_', plus 2), a coloured one by its id
// (79 to 164 an auto stat, 165 to 176 a player stat, 177 one stat, 178 to 180 a level unlocked and reached); the rest
// are always usable (1).
uint32_t TagEditor_TextureList__CheckRequirements(uiTagEditorTextureList_s* self, const char* name) {
  if (self->element != kLabelElementLogo) {
    return 1;
  }
  if (self->shouldColourise == 0) {
    const char* number = fs::strrchr(const_cast<char*>(name), '_') + 1;
    const int32_t tag = libcmt::atol(number) + 2;
    return support::supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatType, tag, StatsPlayer());
  }
  const int32_t id = self->id;
  if (id >= kFirstAutoStatId && id <= kLastAutoStatId) {
    return support::supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatType, static_cast<int32_t>(kAutoStatTags[id - kFirstAutoStatId]), StatsPlayer());
  }
  if (id >= kFirstStatId && id <= kLastStatId) {
    return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStats[id - kFirstStatId], StatsPlayer());
  }
  if (id == kSingleStatId) {
    return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kSingleStat, StatsPlayer());
  }
  if (id > kSingleStatId && id <= kLastLevelStatId) {
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kLevelUnlockedStat, StatsPlayer()) == 0) {
      return 0;
    }
    const uint32_t level = static_cast<uint32_t>(self->id - kSingleStatId);
    return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kLevelStat, StatsPlayer()) == level ? 1u : 0u;
  }
  return 1;
}
DETIP_NATIVE(sub_82642E08, TagEditor_TextureList__CheckRequirements);

// TagEditor_TextureList::Draw(this, rect, label, workspace, alpha): the open texture drawn: a coloured one over the rect
// tinted with the label's two colours of its element; an uncoloured one untinted, inset by 0.12 of the rect's size on
// every side. Nothing while the texture is not open.
void TagEditor_TextureList__Draw(uiTagEditorItem_s* self, const supportPinataLabelRect_s* rect, supportPinataLabel_s* label, supportPinataLabelWorkspace_s* workspace, float alpha) {
  const uiTagEditorTextureList_s* list = TextureListOf(self);
  db::dbTexture_s* texture = list->texture;
  if (texture == nullptr) {
    return;
  }
  if (list->shouldColourise != 0) {
    const support::supportPinataLabelColourTable_s* colours = workspace->tagColours;
    const support::supportPinataLabelElementData_s& choice = label->rawData.elements[list->element];
    const uint32_t colourB = colours->colours[choice.secondaryColour];
    const uint32_t colourA = colours->colours[choice.primaryColour];
    support::supportPinataLabelDrawTexture(texture, rect, 1, colourA, colourB, alpha);
    return;
  }
  supportPinataLabelRect_s inset = *rect;
  const int32_t top = inset.top;
  const int32_t bottom = inset.bottom;
  const float marginY = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(bottom) - static_cast<uint32_t>(top))) * kColourInset;
  inset.bottom = fpu::ConvertToInt32TowardZero(static_cast<float>(static_cast<float>(bottom) - marginY));
  inset.top = fpu::ConvertToInt32TowardZero(static_cast<float>(static_cast<float>(top) + marginY));
  const int32_t left = inset.left;
  const int32_t right = inset.right;
  const float marginX = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(right) - static_cast<uint32_t>(left))) * kColourInset;
  inset.left = fpu::ConvertToInt32TowardZero(static_cast<float>(static_cast<float>(left) + marginX));
  inset.right = fpu::ConvertToInt32TowardZero(static_cast<float>(static_cast<float>(right) - marginX));
  support::supportPinataLabelDrawTexture(texture, &inset, 0, kNoTint, kNoTint, alpha);
}
DETIP_NATIVE(sub_82643028, TagEditor_TextureList__Draw);

// TagEditor_TextureList::CreateFromTwoLists(list, colouredName, plainName): a texture list per asset each name matches,
// the coloured ones first (made by the constructor) and the plain ones after (its constructor inlined, uncoloured), all
// of the logo and numbered from 1 on, appended to the list; both id arrays freed (the original inlines
// assetIdArrayFree).
void TagEditor_TextureList__CreateFromTwoLists(ds::dsList2_s* list, const char* colouredName, const char* plainName) {
  asset::assetIdArray_s* coloured = asset::assetIdArrayAllocX(128, 0);
  asset::assetDbGetList(coloured, colouredName);
  const int32_t colouredCount = static_cast<int32_t>(coloured->aidList.listSize);
  asset::assetIdArray_s* plain = asset::assetIdArrayAllocX(128, 0);
  asset::assetDbGetList(plain, plainName);
  const int32_t plainCount = static_cast<int32_t>(plain->aidList.listSize);
  if (plainCount + colouredCount > 0) {
    ds::dsList2ConstructX(list, static_cast<int32_t>(kSlotSize), plainCount + colouredCount, 0);
    for (int32_t i = 0; i < colouredCount; ++i) {
      const char* id = asset::assetIdArrayGetString(coloured, static_cast<uint32_t>(i));
      ItemSlot* slot = Append(list, false);
      auto* block = static_cast<uiTagEditorTextureList_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(uiTagEditorTextureList_s))));
      uiTagEditorTextureList_s* textures = block != nullptr ? TagEditor_TextureList__Construct(block, i + 1, kLabelElementLogo, id, 1) : nullptr;
      *slot = textures != nullptr ? &textures->item : nullptr;
    }
    for (int32_t i = 0; i < plainCount; ++i) {
      const char* id = asset::assetIdArrayGetString(plain, static_cast<uint32_t>(i));
      ItemSlot* slot = Append(list, true);
      auto* textures = static_cast<uiTagEditorTextureList_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(uiTagEditorTextureList_s))));
      if (textures != nullptr) {
        textures->item.vtable = TextureListVtable();
        textures->element = kLabelElementLogo;
        textures->id = i + colouredCount + 1;
        CopyName(textures->name, id);
        textures->texture = nullptr;
        textures->loading = 0;
        textures->wanted = 0;
        textures->inUse = 0;
        textures->shouldColourise = 0;
        textures->usable = TagEditor_TextureList__CheckRequirements(textures, id);
      }
      *slot = textures != nullptr ? &textures->item : nullptr;
    }
  }
  asset::assetIdArrayFree(coloured);
  asset::assetIdArrayFree(plain);
}
DETIP_NATIVE(sub_82643450, TagEditor_TextureList__CreateFromTwoLists);

}  // namespace detip::native::ui
