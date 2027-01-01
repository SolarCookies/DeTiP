#pragma once

// ui_xui, native: the structs of the game's XUI layer (stage 1 game/ui/ui_xui): the xui system (XuiSystem_c over
// CXuiModule), its handle lists and focus stack, the scene class every game scene derives from (XuiClass_Scene and
// XuiClass_Scene_Pinata), the messages the game sends its scenes, and the constant tables of scenes, packages, the skin
// and the fonts. The same names, fields and order as stage 1; offsets in the comments are the guest's.
//
// The game's XUI classes are C++ objects with a vtable at +0 and the handle of the element they implement at +4. Natively
// each class's vtable is an arena object of Fn slots built on first use (the <Class>GetFuncs functions, native only and
// unmarked: the guest's tables are constant data). A slot the guest fills with a shared do nothing function (nullsub_1,
// ReturnOne, rex_Null) holds a local function that does the same.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "render/render_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::db {

struct dbTexture_s;

}  // namespace detip::native::db

namespace detip::native::obj {

struct objInst_s;
struct objMsg_s;

}  // namespace detip::native::obj

namespace detip::native::pad {

struct padInfo_s;

}  // namespace detip::native::pad

namespace detip::native::ui {

struct uiXuiSystem_s;
struct uiXuiScene_s;
struct uiXuiScenePinata_s;

// The first two slots of every game class's vtable: the object procedure (CXuiElementImplBase::ObjectProc, which hands
// the message to the message map) and the message map. Every vtable struct below starts with them, and every class
// instance starts with a Ptr to its vtable, so CXuiElementImplBase's code reads any instance's first two slots through
// uiXuiImplFuncs_s.
using uiXuiImplObjectProcFunc = int32_t (*)(void* self, uiXuiMessage_s* msg);
using uiXuiImplDispatchFunc = int32_t (*)(void* self, uiXuiMessage_s* msg);
struct uiXuiImplFuncs_s {
  Fn<uiXuiImplObjectProcFunc> objectProc;       // +0x00
  Fn<uiXuiImplDispatchFunc> dispatchMessageMap;  // +0x04
};

// CXuiElementImplBase: what every game class instance starts with.
struct uiXuiElementImpl_s {
  Ptr<const uiXuiImplFuncs_s> vtable;  // +0x00 the class family's vtable, which starts with uiXuiImplFuncs_s
  uiXuiHandle handle;                  // +0x04 the element it implements
};

// The vtable of an element class without scene behaviour (the button, the dynamic texture, the speech bubble, the
// experience bar beads and wedges, the gamer pic and tag): the two common slots and the deleting destructor.
using uiXuiImplDeletingDestructorFunc = void* (*)(void* self, uint32_t flags);
struct uiXuiElementFuncs_s {
  uiXuiImplFuncs_s impl;                                    // +0x00
  Fn<uiXuiImplDeletingDestructorFunc> deletingDestructor;   // +0x08
};

struct uiXuiListItem_s;
struct uiXuiSourceData_s;

// The vtable of XuiClassBasicList_c (vtbl_XuiClassBasicList_c 0x821279E8): the two common slots, then the handlers its
// message map calls. Slots the guest fills with a shared do nothing function hold local ones.
using uiXuiListVoidFunc = void (*)(void* self);
using uiXuiListAnswerFunc = int32_t (*)(void* self);
using uiXuiListWordFunc = int32_t (*)(void* self, uint32_t value);
using uiXuiListGameMessageFunc = void (*)(void* self, obj::objMsg_s* msg);
using uiXuiListSourceImageFunc = int32_t (*)(void* self, uiXuiSourceData_s* data, uint32_t* handled);
using uiXuiListKeyFunc = uint32_t (*)(void* self, uint32_t key, uint32_t user);
using uiXuiBasicListSelectionFunc = void (*)(void* self, int32_t item, int32_t old);
using uiXuiBasicListSourceTextFunc = int32_t (*)(void* self, Ptr<const void>* text, uint32_t item, uint32_t index);
using uiXuiBasicListImagePathFunc = int32_t (*)(void* self, Ptr<const char16_t>* path, uint32_t item, uint32_t index);
struct uiXuiBasicListFuncs_s {
  uiXuiImplFuncs_s impl;                                    // +0x00
  Fn<uiXuiListVoidFunc> onInit;                             // +0x08
  Fn<uiXuiListVoidFunc> onDestroy;                          // +0x0C
  Fn<uiXuiListVoidFunc> onTick;                             // +0x10
  Fn<uiXuiListGameMessageFunc> onNotify;                    // +0x14 a game message
  Fn<uiXuiListVoidFunc> slot18;                             // +0x18
  Fn<uiXuiListVoidFunc> slot1C;                             // +0x1C
  Fn<uiXuiListSourceImageFunc> getSourceImage;              // +0x20
  Fn<uiXuiImplDeletingDestructorFunc> deletingDestructor;   // +0x24
  Fn<uiXuiListAnswerFunc> getItemCount;                     // +0x28
  Fn<uiXuiBasicListSelectionFunc> onSelectionChanged;       // +0x2C
  Fn<uiXuiListWordFunc> onSetCurSel;                        // +0x30
  Fn<uiXuiListVoidFunc> onRender;                           // +0x34
  Fn<uiXuiListKeyFunc> onKeyDown;                           // +0x38
  Fn<uiXuiListKeyFunc> onKeyUp;                             // +0x3C
  Fn<uiXuiListAnswerFunc> getWantFocus;                     // +0x40
  Fn<uiXuiListWordFunc> onSetFocus;                         // +0x44
  Fn<uiXuiListWordFunc> onKillFocus;                        // +0x48
  Fn<uiXuiBasicListSourceTextFunc> getSourceText;           // +0x4C
  Fn<uiXuiBasicListImagePathFunc> getImagePath;             // +0x50
};

// The vtable of XuiClassList_c and the lists on it (vtbl_XuiClassList_c 0x82127D18; the hyper lists and the award
// lists add slots after +0x54).
using uiXuiListItemFunc = int32_t (*)(void* self, uint32_t index, uiXuiListItem_s* item);
using uiXuiListSelectionFunc = void (*)(void* self, uiXuiListItem_s* item, int32_t index, uiXuiListItem_s* oldItem, int32_t old);
struct uiXuiListFuncs_s {
  uiXuiImplFuncs_s impl;                                    // +0x00
  Fn<uiXuiListVoidFunc> onInit;                             // +0x08
  Fn<uiXuiListVoidFunc> onDestroy;                          // +0x0C
  Fn<uiXuiListVoidFunc> onTick;                             // +0x10
  Fn<uiXuiListGameMessageFunc> onNotify;                    // +0x14 a game message
  Fn<uiXuiListVoidFunc> slot18;                             // +0x18
  Fn<uiXuiListVoidFunc> slot1C;                             // +0x1C
  Fn<uiXuiListSourceImageFunc> getSourceImage;              // +0x20
  Fn<uiXuiImplDeletingDestructorFunc> deletingDestructor;   // +0x24
  Fn<uiXuiListItemFunc> initListItem;                       // +0x28 fills an item; 0 when there is none
  Fn<uiXuiListItemFunc> killListItem;                       // +0x2C
  Fn<uiXuiListAnswerFunc> getItemCount;                     // +0x30
  Fn<uiXuiListWordFunc> onCheckChanged;                     // +0x34
  Fn<uiXuiListSelectionFunc> onItemNavigate;                // +0x38
  Fn<uiXuiListWordFunc> onSetCurrentSelection;              // +0x3C 0 when it takes the selection
  Fn<uiXuiListVoidFunc> onRender;                           // +0x40
  Fn<uiXuiListKeyFunc> onKeyDown;                           // +0x44
  Fn<uiXuiListKeyFunc> onKeyUp;                             // +0x48
  Fn<uiXuiListAnswerFunc> getWantFocus;                     // +0x4C
  Fn<uiXuiListWordFunc> onSetFocus;                         // +0x50
  Fn<uiXuiListWordFunc> onKillFocus;                        // +0x54
};

// The vtable of XuiClass_Scene and every scene class on it (vtbl_XuiClass_Scene, 0x82127D80; XuiClass_Scene_Pinata's
// adds slots from +0x80). The names say what XuiClass_Scene's message map calls each slot for.
using uiXuiSceneVoidFunc = void (*)(uiXuiScene_s* self);
using uiXuiSceneAnswerFunc = uint32_t (*)(uiXuiScene_s* self);
using uiXuiSceneStateFunc = void (*)(uiXuiScene_s* self, uint32_t state, uint32_t old);
using uiXuiSceneButtonFunc = uint32_t (*)(uiXuiScene_s* self, uiXuiHandle object, uint32_t key, uint32_t user);
using uiXuiSceneDeletingDestructorFunc = uiXuiScene_s* (*)(uiXuiScene_s* self, uint32_t flags);
using uiXuiSceneOwnerFunc = void (*)(uiXuiScene_s* self, obj::objInst_s* owner);
using uiXuiSceneInitFunc = uint32_t (*)(uiXuiScene_s* self, void* initValue);
using uiXuiSceneTickFunc = void (*)(uiXuiScene_s* self, float seconds);
using uiXuiSceneCloseFunc = void (*)(uiXuiScene_s* self, uint32_t back);
using uiXuiSceneWordFunc = uint32_t (*)(uiXuiScene_s* self, uint32_t value);
using uiXuiSceneNavigateFunc = uiXuiHandle (*)(uiXuiScene_s* self, uiXuiHandle target, uiXuiHandle control);
using uiXuiSceneGameMessageFunc = void (*)(uiXuiScene_s* self, obj::objMsg_s* msg);
using uiXuiSceneFrameNameFunc = uint32_t (*)(uiXuiScene_s* self, const char16_t* name);
using uiXuiSceneCloseImmediatelyFunc = void (*)(uiXuiScene_s* self, uint32_t fromHandle);
using uiXuiSceneTextFunc = const char16_t* (*)(uiXuiScene_s* self);
struct uiXuiSceneFuncs_s {
  uiXuiImplFuncs_s impl;                                      // +0x00
  Fn<uiXuiSceneStateFunc> onStateChange;                      // +0x08
  Fn<uiXuiSceneButtonFunc> canHandleButton;                   // +0x0C
  Fn<uiXuiSceneDeletingDestructorFunc> deletingDestructor;    // +0x10
  Fn<uiXuiSceneOwnerFunc> setOwner;                           // +0x14
  Fn<uiXuiSceneInitFunc> onInit;                              // +0x18
  Fn<uiXuiSceneVoidFunc> onDestroy;                           // +0x1C
  Fn<uiXuiSceneTickFunc> onTick;                              // +0x20
  Fn<uiXuiSceneVoidFunc> onRender;                            // +0x24
  Fn<uiXuiSceneAnswerFunc> wantsRender;                       // +0x28 0 marks the render handled
  Fn<uiXuiSceneVoidFunc> onOpenStart;                         // +0x2C a transition in starts
  Fn<uiXuiSceneCloseFunc> onCloseStart;                       // +0x30 a transition out starts (back or not)
  Fn<uiXuiSceneVoidFunc> onClosed;                            // +0x34 a transition out ended
  Fn<uiXuiSceneVoidFunc> onObjectRemoved;                     // +0x38
  Fn<uiXuiSceneVoidFunc> onOpened;                            // +0x3C a transition in ended
  Fn<uiXuiSceneAnswerFunc> slot40;                            // +0x40
  Fn<uiXuiSceneAnswerFunc> slot44;                            // +0x44
  Fn<uiXuiSceneButtonFunc> onNotifyPress;                     // +0x48
  Fn<uiXuiSceneButtonFunc> onNotifyKeyCancel;                 // +0x4C
  Fn<uiXuiSceneButtonFunc> onNotifyKeyUp;                     // +0x50
  Fn<uiXuiSceneButtonFunc> onKeyUp;                           // +0x54
  Fn<uiXuiSceneWordFunc> onSetFocus;                          // +0x58 the element losing the focus
  Fn<uiXuiSceneWordFunc> onKillFocus;                         // +0x5C the element taking the focus
  Fn<uiXuiSceneWordFunc> onKeyRepeat;                         // +0x60
  Fn<uiXuiSceneNavigateFunc> onControlNavigate;               // +0x64
  Fn<uiXuiSceneGameMessageFunc> gameMessageHandler;           // +0x68
  Fn<uiXuiSceneFrameNameFunc> onNamedFrameEnd;                // +0x6C
  Fn<uiXuiSceneFrameNameFunc> onNamedFrameStart;              // +0x70
  Fn<uiXuiSceneAnswerFunc> show;                              // +0x74
  Fn<uiXuiSceneAnswerFunc> hide;                              // +0x78
  Fn<uiXuiSceneAnswerFunc> slot7C;                            // +0x7C
  Fn<uiXuiSceneAnswerFunc> slot80;                            // +0x80
  Fn<uiXuiSceneVoidFunc> slot84;                              // +0x84
  Fn<uiXuiSceneCloseImmediatelyFunc> closeImmediately;        // +0x88 XuiClass_Scene_Pinata's
  Fn<uiXuiSceneTextFunc> getEmptyText;                        // +0x8C the scrolly list's
  Fn<uiXuiSceneVoidFunc> slot90;                              // +0x90
  Fn<uiXuiSceneVoidFunc> slot94;                              // +0x94
  Fn<uiXuiSceneAnswerFunc> getField468;                       // +0x98 the scrolly list's
};

// Native only: cells drawn one column on from a source image, in a copy of the square behind it, as many a row as a column:
// filled with its colours (0xAARRGGBB) as stripes, or an outline when it has none.
struct uiXuiSourceCells_s {
  std::vector<std::vector<uint32_t>> stripes;
};

// XUIMessageGetSourceData (XM_GET_SOURCE_TEXT's and XM_GET_SOURCE_IMAGE's data): the item and the index of its data
// asked for, and what the control answers: its text, or its image as a path or as a brush (a class showing a texture
// it draws into hands out the brush at +0x14).
struct uiXuiSourceData_s {
  int32_t item;                  // +0x00
  int32_t index;                 // +0x04
  uint32_t unknown_08;
  Ptr<const void> text;          // +0x0C the source text (a string, or a list item's html text)
  union {
    Ptr<const char16_t> image;   // +0x10 the image path
    float value;                 // XuiClassList_c's selection value, handed out with its text
  };
  uiXuiHandle brush;             // +0x14 the image as a brush, 0 for none
  const uiXuiSourceCells_s* cells;  // native only: null for none
};

// An image of a list item (112 bytes, cleared when made): an asset texture, a pinata label or a texture that exists,
// loaded while an item control shows it and purged 30 frames after none does.
inline constexpr uint32_t kXuiListImageAsset = 0;
inline constexpr uint32_t kXuiListImageLabel = 1;
inline constexpr uint32_t kXuiListImageTexture = 2;
struct uiXuiListImage_s {
  Ptr<void> data;          // +0x00 the asset unit's data or the db texture (db::dbTexture_s)
  render::TextureId texture;  // +0x04 a pinata label's render texture
  uint32_t kind;           // +0x08 kXuiListImage*
  uint32_t unknown_0C;
  union {
    uint8_t bytes[16];     // +0x10 the asset id (8 bytes) or the label (10 bytes)
    render::TextureId texture;  // the texture that exists
  } source;
  char16_t url[32];        // +0x20 the image's url for the UI
  uint32_t loaded;         // +0x60
  uint32_t uses;           // +0x64
  int32_t timer;           // +0x68 frames until the image is purged
  uint32_t unknown_6C;
};

// One of a list item's four slots: an html text and an image.
struct uiXuiListItemSlot_s {
  Ptr<uiXuiHtmlText_s> text;
  Ptr<uiXuiListImage_s> image;
};

// An item of XuiClassList_c (44 bytes).
struct uiXuiListItem_s {
  uiXuiListItemSlot_s slots[4];  // +0x00
  uint32_t check;                // +0x20
  uint32_t enable;               // +0x24
  uint32_t unknown_28;
};

// XuiClassList_c (28 bytes).
struct uiXuiList_s {
  Ptr<const uiXuiListFuncs_s> vtable;  // +0x00
  uiXuiHandle handle;                  // +0x04
  Ptr<ds::dsList_s> items;             // +0x08 uiXuiListItem_s
  uint32_t locked;                     // +0x0C set while the list changes its own selection
  uint32_t inserting;                  // +0x10 set while its init inserts the items
  uint32_t keepsShoulders;             // +0x14 the shoulder keys are not eaten
  float selectionValue;                // +0x18 handed out with the source text
};

// XuiClassBasicList_c (12 bytes).
struct uiXuiBasicList_s {
  Ptr<const uiXuiBasicListFuncs_s> vtable;  // +0x00
  uiXuiHandle handle;                       // +0x04
  uint32_t locked;                          // +0x08 set while the list changes its own selection
};

// XUINotify's selection change and check change blocks.
struct uiXuiNotifySelChanged_s {
  int32_t item;
  int32_t old;
};
struct uiXuiNotifyCheck_s {
  int32_t item;
  uint32_t check;
};

// The descriptors of the constant tables (guest data: the scenes at 0x82BDC0C8, the skin at 0x82BE6988 and the fonts
// after it). Their first fields are shared: the kind (1 a scene, 2 the skin, 3 a font), the package and the asset name.
inline constexpr uint32_t kXuiDescScene = 1;
inline constexpr uint32_t kXuiDescSkin = 2;
inline constexpr uint32_t kXuiDescFont = 3;

// A scene's descriptor (288 bytes), copied into every scene of the id (XuiClass_Scene's +0x24).
struct uiXuiSceneDesc_s {
  uint32_t kind;          // +0x000
  uint32_t package;       // +0x004 the package the scene's file is in
  char name[256];         // +0x008 the scene's asset name
  uint32_t unknown_108;   // +0x108
  uint32_t common;        // +0x10C the asset is a common one (aid_xui<kind>_common_...), else a pinata one
  uint32_t modal;         // +0x110 holds the pads while it has the focus
  uint32_t busy;          // +0x114
  uint32_t noMating;      // +0x118 mating is not allowed while it is open
  uint32_t shortScale;    // +0x11C scaled to 0.75 high
};

// The skin's or a font's descriptor (536 bytes).
struct uiXuiFontDesc_s {
  uint32_t kind;          // +0x000
  uint32_t package;       // +0x004
  char name[256];         // +0x008
  uint32_t unknown_108;   // +0x108
  uint32_t common;        // +0x10C
  char face[260];         // +0x110 the typeface's name
  uint32_t notify;        // +0x214 the skin tells the root it changed; a font's typeface size (0.06) as a word
};

inline constexpr uint32_t kXuiSceneCount = 150;
inline constexpr uint32_t kXuiPackageCount = 127;
inline constexpr uint32_t kXuiFontCount = 20;

// A file a package caches beside it (24 bytes): a texture or another asset of its dependency list, open.
inline constexpr int32_t kXuiPackageFileTexture = 1;
inline constexpr int32_t kXuiPackageFileAsset = 2;
inline constexpr int32_t kXuiPackageFileNone = 3;
struct uiXuiPackageFile_s {
  int32_t type;          // +0x00 kXuiPackageFile*
  uint32_t unknown_04;
  uint8_t aid[8];        // +0x08 the asset's id
  Ptr<void> data;        // +0x10 the open unit's data
  uint32_t unknown_14;
};

// A package's user: the owner that cached it, or the handle of a scene made from it (8 bytes).
struct uiXuiPackageUser_s {
  Ptr<void> owner;
  uint32_t handle;
};

struct uiXuiPackageData_s;  // an open package's files and their trees (ui_xui_managers_types.h)

// A package (32 bytes, 127 of them at 0x82BDB0C0).
struct uiXuiPackage_s {
  Ptr<const char> title;     // +0x00 its display name ("Pinata_Font_English")
  Ptr<ds::dsList2_s> users;  // +0x04 uiXuiPackageUser_s
  uint32_t wanted;           // +0x08 cached without an owner: never purged when its users go
  Ptr<const uiXuiPackageData_s> data;  // +0x0C the open package (the guest's XUIZ archive read whole)
  uint32_t dataSize;                    // +0x10 the bytes the asset system counts for it
  Ptr<const char> name;      // +0x14 its asset name ("pinata_font_english")
  Ptr<ds::dsList_s> files;   // +0x18 uiXuiPackageFile_s, sorted by id
  uint32_t fileCount;        // +0x1C
};

// A handle list's node (12 bytes): a handle and the element it stands for.
struct uiXuiHandleNode_s {
  uint32_t handle;
  uiXuiHandle object;
  uint32_t removed;   // removed during a walk, taken out at its end
};

// uiXuiSystemHandleList_c (32 bytes): the handles of one scene id, sorted for a binary search; the adds and removals
// made during a walk are held back until it ends.
struct uiXuiHandleList_s {
  uint32_t allocSize;                // +0x00 the blocks each list is made with
  uint32_t growSize;                 // +0x04 the node list's grow step
  Ptr<ds::dsList_s> list;            // +0x08 uiXuiHandleNode_s
  Ptr<ds::dsList_s> safeDeleteList;  // +0x0C Ptr<uiXuiHandleNode_s>, removed during a walk
  Ptr<ds::dsList_s> safeInsertList;  // +0x10 uiXuiHandleNode_s, added during a walk
  uint32_t iterating;                // +0x14 walks under way
  uint32_t binarySearch;             // +0x18 the node list is kept sorted
  uint32_t nextId;                   // +0x1C the low half of the next handle
};

// XuiHandleManager_c: a handle list per scene id. A scene's id in the manager is its scene id in the top half and its
// list's handle in the low half.
struct uiXuiHandleManager_s {
  Ptr<uiXuiHandleList_s> lists[kXuiSceneCount];
};

// The focus change callback the focus manager tells (old focus, new focus, context).
using uiXuiFocusChangeFunc = void (*)(uint32_t oldFocus, uint32_t newFocus, void* context);

struct uiXuiScreenBlur_s;  // the screen blur effect a paused scene timer shows (fx effectScreenBlur)

// XuiFocusManager (40 bytes): the stack of scene ids, the focused one on top.
struct uiXuiFocusManager_s {
  Ptr<ds::dsList_s> focusStack;            // +0x00 uint32_t scene ids
  uint32_t modalMode;                      // +0x04 the pads are held for a modal scene
  uint32_t numModal;                       // +0x08
  uint32_t pausedSceneTimer;               // +0x0C
  uint32_t numPauseSceneTimer;             // +0x10
  Ptr<uiXuiScreenBlur_s> blurEffect;       // +0x14 while paused
  Fn<uiXuiFocusChangeFunc> focusChangeCallback;  // +0x18
  Ptr<void> focusChangeContext;            // +0x1C
  uint32_t lastFocusHandle;                // +0x20
  Ptr<uiXuiSystem_s> xuiSystem;            // +0x24
};

// The vtable of the xui system (vtbl_XuiSystem_c 0x82129990, vtbl_XuiSystemPinata 0x8215A6B0; CXuiModule's has the
// first ten).
using uiXuiSystemVoidFunc = void (*)(uiXuiSystem_s* self);
using uiXuiSystemResultFunc = int32_t (*)(uiXuiSystem_s* self);
using uiXuiSystemDeletingDestructorFunc = uiXuiSystem_s* (*)(uiXuiSystem_s* self, uint32_t flags);
using uiXuiSystemFrameFunc = void (*)(uiXuiSystem_s* self, float milliseconds);
using uiXuiSystemSecondsFunc = int32_t (*)(uiXuiSystem_s* self, float seconds);
using uiXuiSystemButtonFunc = void (*)(uiXuiSystem_s* self, const void* keystroke);
struct uiXuiSystemFuncs_s {
  Fn<uiXuiSystemDeletingDestructorFunc> deletingDestructor;  // +0x00
  Fn<uiXuiSystemVoidFunc> uninit;                            // +0x04
  Fn<uiXuiSystemFrameFunc> runFrame;                         // +0x08 given the milliseconds since the last frame
  Fn<uiXuiSystemSecondsFunc> runFrameSeconds;                // +0x0C
  Fn<uiXuiSystemSecondsFunc> processInput;                   // +0x10
  Fn<uiXuiSystemResultFunc> render;                          // +0x14
  Fn<uiXuiSystemResultFunc> preRender;                       // +0x18
  Fn<uiXuiSystemResultFunc> registerXuiClasses;              // +0x1C
  Fn<uiXuiSystemResultFunc> unregisterXuiClasses;            // +0x20
  Fn<uiXuiSystemResultFunc> createMainCanvas;                // +0x24
  Fn<uiXuiSystemVoidFunc> registerProjectClasses;            // +0x28
  Fn<uiXuiSystemVoidFunc> unregisterProjectClasses;          // +0x2C
  Fn<uiXuiSystemButtonFunc> onGameButtonPress;               // +0x30
  Fn<uiXuiSystemVoidFunc> onInit;                            // +0x34
  Fn<uiXuiSystemVoidFunc> onTick;                            // +0x38
  Fn<uiXuiSystemVoidFunc> onKill;                            // +0x3C
};

// The pads the xui system reads (uiXuiSystemPadInfo_s, 268 bytes at +0x78): the pad module's info, the pad first.
struct uiXuiSystemPadInfo_s {
  Ptr<pad::padInfo_s> pad;
  uint8_t unknown_04[264];
};

// XuiSystem_c over CXuiModule (XuiSystemPinata adds the join timer; 400 bytes).
struct uiXuiSystem_s {
  Ptr<const uiXuiSystemFuncs_s> vtable;    // +0x00
  uint32_t unknown_04;
  uiXuiHandle root;                        // +0x08 the root canvas
  Ptr<uiXuiRenderDc_s> dc;                 // +0x0C
  uint32_t initialised;                    // +0x10
  uint32_t ownsRender;                     // +0x14 the module made the renderer and lets it go
  uint32_t unknown_18;
  uint32_t unknown_1C;
  uint64_t frequency;                      // +0x20 the performance counter's
  uint64_t lastCounter;                    // +0x28 the counter at the last frame
  uint32_t skinLoaded;                     // +0x30
  uint32_t fontRegistered;                 // +0x34
  uint32_t unknown_38;
  uint32_t unknown_3C;
  uint32_t sceneCount;                     // +0x40 scenes made and not destroyed
  Ptr<ds::dsList_s> unknown_44;            // +0x44 a list of 4 byte blocks
  Ptr<ds::dsList_s> unknown_48;            // +0x48 a list of 4 byte blocks
  uint32_t skinPending;                    // +0x4C cleared once the skin is loaded
  uint32_t unknown_50;
  Ptr<uiXuiHandleManager_s> handleManager; // +0x54
  Ptr<uiXuiFocusManager_s> focusManager;   // +0x58
  uint32_t unknown_5C;                     // +0x5C -1
  uint32_t unknown_60;                     // +0x60 -1
  Ptr<app::appScene_s> scene;              // +0x64 the scene workspace it shows
  uint32_t unknown_68;
  float unknown_6C;
  float frameSeconds;                      // +0x70 the seconds the animations last ran by (XuiSystem_c::RunAnims)
  uint32_t unknown_74;
  uiXuiSystemPadInfo_s padInfo;            // +0x78
  uint32_t unknown_184;
  float joinTimer;                         // +0x188 seconds the couch join stays blocked (XuiSystemPinata)
  uint32_t unknown_18C;
};

// The block a scene is made with (XuiSceneCreateEx's init data): what XuiClass_Scene::_MeOnInit takes.
struct uiXuiSceneCreateInit_s {
  Ptr<uiXuiSystem_s> system;    // +0x00 set by CreateScene
  uint32_t parent;              // +0x04 the id of the scene it nests in, -1 for none
  uint8_t user;                 // +0x08 255 for every user
  uint8_t unknown_09[3];
  uint32_t rendersToTexture;    // +0x0C
  Ptr<obj::objInst_s> owner;    // +0x10 told when the scene goes
  Ptr<void> data;               // +0x14 handed to the scene's init
};

// XuiClass_Scene (456 bytes).
struct uiXuiScene_s {
  Ptr<const uiXuiSceneFuncs_s> vtable;  // +0x000
  uiXuiHandle handle;                   // +0x004
  uint32_t widescreenScaled;            // +0x008 scenes 70, 30 and 90 when the scenes are scaled
  Ptr<obj::objInst_s> owner;            // +0x00C an object told when the scene goes (message 243)
  uint32_t active;                      // +0x010
  uint32_t unknown_014;
  int32_t sceneId;                      // +0x018
  int32_t state;                        // +0x01C 0 idle, 1 to 4 transitions, 5 closed
  Ptr<uiXuiSystem_s> system;            // +0x020
  uiXuiSceneDesc_s desc;                // +0x024 its scene descriptor
  uint32_t resultOk;                    // +0x144 what its init answered
  uint32_t navigationA;                 // +0x148
  uint32_t navigationB;                 // +0x14C
  uint32_t focusGiven;                  // +0x150
  uint32_t takesFocus;                  // +0x154
  uint32_t hasRenderTarget;             // +0x158
  uint32_t navigateLocked;              // +0x15C
  uint32_t unknown_160;
  uint32_t skipRender;                  // +0x164
  uint32_t pauseSceneTimer;             // +0x168 pauses the scene timer while it has the focus
  uint32_t pausedTimer;                 // +0x16C one of those pausing it now
  uint32_t wantsInput;                  // +0x170
  uint8_t user;                         // +0x174 255 for any
  uint8_t unknown_175[3];
  uint32_t id;                          // +0x178 its id in the handle manager
  uint32_t childScene;                  // +0x17C the id of the scene it nests in, -1 for none
  Ptr<uint32_t> children;               // +0x180 the ids of a tab scene's children
  uint32_t lastFocus;                   // +0x184
  Ptr<db::dbTexture_s> dbTexture;       // +0x188 the render texture
  render::TextureId d3dTexture;         // +0x18C
  uint32_t rendersToTexture;            // +0x190
  uint32_t textureWidth;                // +0x194 the render texture's size: the scene's rectangle aligned out to 32
  uint32_t textureHeight;               // +0x198
  uint32_t unknown_19C;
  uint32_t unknown_1A0;
  float unknown_1A4;
  float unknown_1A8;
  float unknown_1AC;
  float unknown_1B0;                    // 1
  float unknown_1B4;                    // 1
  uint32_t unknown_1B8;                 // 1
  uint32_t hasActions;                  // +0x1BC
  uint32_t scaled;                      // +0x1C0 scaled down for the screen
  uint32_t raised;                      // +0x1C4 moved 90 down (scenes 77 and 114)
};

// XuiClass_Scene_Pinata (472 bytes): the scene with its actions and abilities for the button menu.
inline constexpr uint32_t kXuiActionsSize = 256;
inline constexpr uint32_t kXuiAbilitiesSize = 880;
struct uiXuiScenePinata_s {
  uiXuiScene_s scene;
  Ptr<uint8_t> actions;      // +0x1C8 256 bytes from the action list resource
  Ptr<uint32_t> abilities;   // +0x1CC 880 bytes from the abilities resource, a word per ability
  uint32_t actionSet;        // +0x1D0 the action set the actions came from, 0 for the scene's own
  uint32_t localPlayer;      // +0x1D4 the scene belongs to the local player
};

// The quick search scene (SearchQuick, 488 bytes, scene 112): its callback told of the answer.
using uiSearchQuickCallback = void (*)(void* argument, uint32_t kind, uint32_t result);
struct uiSearchQuick_s {
  uiXuiScenePinata_s pinata;
  Fn<uiSearchQuickCallback> callback;  // +0x1D8
  Ptr<void> argument;                  // +0x1DC
  uint32_t searching;                  // +0x1E0
  uiXuiHandle statusHeading;           // +0x1E4
};

// The block the quick search is made with (its init data): the callback and its argument.
struct uiSearchQuickInit_s {
  Fn<uiSearchQuickCallback> callback;
  Ptr<void> argument;
};

// The game messages the pinata scenes read: a button action (295, as supportPinataMsgAction_s lays it out: the action,
// its kind first; its trigger; handled at +12, after the trigger pointer natively, where the sender reads its answer), a
// pad message (245 and 246: a word) and an app scene promoted from the journal (the scene).
struct uiXuiButtonActionMsg_s {
  uint32_t id;
  Ptr<const int32_t> action;
  Ptr<const void> trigger;
  uint32_t handled;
};
struct uiXuiPadMsg_s {
  uint32_t id;
  uint32_t value;
};
struct uiXuiScenePromotedMsg_s {
  uint32_t id;
  Ptr<app::appScene_s> scene;
};

// The game's messages to its scenes (36 bytes, ui_system builds them): XUIMessage, then whether the receiver is the
// first of the focus stack, the answer, whether the system is active, and for the game message the game's message.
inline constexpr uint32_t kXuiGameTick = 0x08000001;
inline constexpr uint32_t kXuiGameKeyUp = 0x08000002;
inline constexpr uint32_t kXuiGameKeyDown = 0x08000003;
inline constexpr uint32_t kXuiGameMessage = 0x08000004;
struct uiXuiGameMessage_s {
  uiXuiMessage_s base;
  uint32_t first;               // +0x14
  uint32_t result;              // +0x18
  uint32_t active;              // +0x1C the scenes are not blocked
  Ptr<obj::objMsg_s> gameMsg;   // +0x20 the game message's (kXuiGameMessage)
};

// The data of a key message (kXuiGameKeyDown, kXuiGameKeyUp), which follows the message in its frame (+0x20).
struct uiXuiGameKey_s {
  uint32_t key;        // +0x00 the key code
  uint16_t unknown_04;
  uint8_t unknown_06[2];
  uint32_t kind;       // +0x08 the message id again
  uint8_t user;        // +0x0C
  uint8_t unknown_0D[3];
  uint32_t focus;      // +0x10
};

// XUIMessageInit (kXmInit's data): the block the scene was made with.
struct uiXuiInit_s {
  Ptr<uiXuiSceneCreateInit_s> params;
};

// XUIMessageTransition (kXmTransitionStart's and kXmTransitionEnd's data).
inline constexpr uint32_t kXuiTransitionTo = 1;
inline constexpr uint32_t kXuiTransitionFrom = 2;
inline constexpr uint32_t kXuiTransitionBackTo = 3;
inline constexpr uint32_t kXuiTransitionBackFrom = 4;
struct uiXuiTransition_s {
  uint32_t type;        // kXuiTransition*
  uint32_t unknown_04;
  uint32_t action;      // 2 when the scene goes back
};

// XUINotify (kXmNotify's data).
inline constexpr uint32_t kXuiNotifyPress = 1;
inline constexpr uint32_t kXuiNotifySetFocus = 2;   // a control took a user's focus; its block is the element it came from
inline constexpr uint32_t kXuiNotifyKillFocus = 3;  // a control lost it; its block is the element it went to
inline constexpr uint32_t kXuiNotifyKeyUp = 7;
inline constexpr uint32_t kXuiNotifySelChanged = 4;
inline constexpr uint32_t kXuiNotifyCheck = 6;
struct uiXuiNotify_s {
  uint32_t action;
  uiXuiHandle source;
  uint32_t unknown_08;
  Ptr<void> extra;   // the action's block: the key up's (+4 set when the press is refused), a selection or check change
};

// XUIMessageControlNavigate (kXmControlNavigate's data).
struct uiXuiControlNavigate_s {
  uint32_t direction;
  uiXuiHandle control;
  uiXuiHandle target;
  uint32_t refused;
};

// XUIMessageSize (kXmSize's data).
struct uiXuiSize_s {
  float oldWidth;
  float oldHeight;
  float width;
  float height;
};

// XUIMessageRender and the pre render's data (20 bytes).
struct uiXuiRenderData_s {
  Ptr<uiXuiRenderDc_s> dc;
  uint32_t colourFactor;  // ARGB, the start of what each element multiplies its opacity into; white
  uint32_t blendMode;     // 1 (normal)
  uint32_t unknown_0C;
  uint32_t unknown_10;
};

// XUIMessageSetSourceImage (28 bytes): an image path, or a brush with the path null.
struct uiXuiSourceImage_s {
  uint32_t unknown_00;
  int32_t index;
  uint32_t unknown_08;
  uint32_t unknown_0C;
  Ptr<const char16_t> path;
  uiXuiHandle brush;           // +0x14 the image as a brush (XuiControlSetImageBrush), the path null
  uint32_t unknown_18;
};

// The objMsg a scene's owner gets when the scene goes (243), the scene after the id.
struct uiXuiSceneDestroyedMsg_s {
  uint32_t id;
  Ptr<uiXuiScene_s> scene;
};

}  // namespace detip::native::ui
