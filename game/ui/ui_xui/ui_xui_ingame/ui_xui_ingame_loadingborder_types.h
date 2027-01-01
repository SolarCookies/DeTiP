#pragma once

// ui_xui_ingame_loadingborder, native: LoadingBorder (vtbl_LoadingBorder 0x821562F8, scene 141, 13368 bytes), the leaves
// that sweep in over a scene change with a random background and the loading tips while the load runs behind them
// (stage 1 ui_xui_ingame_loadingborder.cpp), and its statics.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loading_types.h"

namespace detip::native::app {
struct appMainFileUnit_s;     // a save's content (game/app)
struct appMainFileSubUnit_s;  // a file of it
}  // namespace detip::native::app

namespace detip::native::ui {

// The loading params the active scene's controllers hand out (message 669): the load mode (0 a new garden, 1 no save,
// 2 and 3 a save, 4 the garden kept in memory, 5 and 6 a panic, 7 and 8 a live game, 9 the garden as it is), whether a
// multiplayer game session starts and its kind, then the mode's own words: a new garden's typed name or a save's
// content (308 bytes), or a live game's two words. The frontend's entitySceneControlPinataFrontendLoad_s.
union uiLoadingBorderParamsWho_u {
  Ptr<const void> data;
  uint32_t user;
};

struct uiLoadingBorderParams_s {
  int32_t mode;                        // +0
  uint32_t session;                    // +4
  uint32_t sessionKind;                // +8
  uiLoadingBorderParamsWho_u who;      // +12
  uint32_t choice;                     // +16
};

// The get loading params message (669): the params answered.
struct uiLoadingBorderMsgGetParams_s {
  obj::objMsg_s head;
  Ptr<uiLoadingBorderParams_s> params;  // +4
};

// uiLoadingBorderStaticParams_s: the loading border's params (the "loadingBorderParams" asset,
// aid_misc_pinata_ui_params_loadingborder, copied to 0x83E9A1C8), also its native record (docs/native_install.md 10.4,
// Misc as native records), the json's fields of the same names: the seconds a tip shows and the loading screens before
// a tip may show again.
struct uiLoadingBorderStaticParams_s {
  float tipSeconds;   // +0
  uint32_t tipGap;    // +4
};

// A tip of the tip list (132 bytes): the loading screen from which it may show and its loc text's aid.
struct uiLoadingBorderTip_s {
  uint32_t nextScreen;  // +0
  char aid[128];        // +4
};

// The save the load reads or makes: a save's content (kept as its bytes, so this header needs no file system types),
// or a new garden's numbered name and its number, or a live game's two words.
inline constexpr uint32_t kLoadingBorderNameChars = 40;
struct uiLoadingBorderNewGarden_s {
  char16_t name[kLoadingBorderNameChars];  // +0 "%d. %s"
  int32_t number;                          // +80
};
inline constexpr uint32_t kLoadingBorderContentBytes = 308;
union uiLoadingBorderSaveInfo_u {
  uint8_t content[kLoadingBorderContentBytes];  // a platform::ContentData_s (XCONTENT_DATA)
  uiLoadingBorderNewGarden_s newGarden;
  uint32_t words[2];
};

inline constexpr uint32_t kLoadingBorderTips = 6;
inline constexpr uint32_t kLoadingBorderTipChars = 1024;

// LoadingBorder: the load mode and the state the border runs (_MeSetLoadingBorderMode enters one, OnTick runs it), the
// save it holds, the background, six random tips and the one showing, and the save the load reads or makes.
struct uiLoadingBorder_s {
  uiBorder_s border;
  int32_t mode;                                                       // +572 the params' mode (5 and 6 the panic modes)
  uint32_t saveState;                                                 // +576 the state the border runs
  uint32_t nextState;                                                 // +580 the state entered once no save runs
  uint32_t sweptOut;                                                  // +584
  uint32_t happyMeterFrozen;                                          // +588
  uint32_t scenePopped;                                               // +592
  uint32_t paramSession;                                              // +596 the params' session flag
  uint32_t paramSessionKind;                                          // +600
  Ptr<app::appMainFileUnit_s> saveUnit;                               // +604 the save's content it holds
  Ptr<app::appMainFileSubUnit_s> saveFile;                            // +608 its file
  char backgroundAid[128];                                            // +612
  Ptr<const void> background;                                         // +740 the background's asset data
  char16_t tips[kLoadingBorderTips][kLoadingBorderTipChars];          // +744
  int32_t tipIndex;                                                   // +13032 -1 before the first
  float tipTimer;                                                     // +13036 seconds the tip has shown
  float preloadTimer;                                                 // +13040 seconds before the preload list is asked again
  uint32_t joining;                                                   // +13044 the load joins a live game (modes 7 and 8)
  uint32_t syncBegun;                                                 // +13048 a client began the session sync
  uint32_t sessionLost;                                               // +13052 the session went while loading
  uiXuiHandle tipsElement;                                            // +13056 "load_thingy"
  uiLoadingBorderSaveInfo_u saveInfo;                                 // +13060
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiLoadingBorderParams_s) == 20 && sizeof(uiLoadingBorderTip_s) == 132);
static_assert(sizeof(uiLoadingBorderSaveInfo_u) == 308 && offsetof(uiLoadingBorderNewGarden_s, number) == 80);
static_assert(sizeof(uiLoadingBorder_s) == 13368 && offsetof(uiLoadingBorder_s, saveUnit) == 604 && offsetof(uiLoadingBorder_s, background) == 740);
static_assert(offsetof(uiLoadingBorder_s, tipIndex) == 13032 && offsetof(uiLoadingBorder_s, tipsElement) == 13056 && offsetof(uiLoadingBorder_s, saveInfo) == 13060);
#endif

}  // namespace detip::native::ui
