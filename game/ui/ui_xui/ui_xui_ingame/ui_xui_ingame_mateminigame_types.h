#pragma once

// ui_xui_ingame_mateminigame, native: MateMiniGame (vtbl_MateMiniGame 0x82156520, scene 74, 684 bytes), the mating mini
// game's hud (its timer, clock, lives and hearts), and MateMiniGameResults (0x82156838, scene 75, 544 bytes), the
// results shown after it (stage 1 ui_xui_ingame_mateminigame.cpp; the results' CreateInstance, OnInit and OnDestroy are
// in ui_xui_ingame_mateminigameborder.cpp).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/scene/scene_sfx_unit_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// What a mini game scene's owner is told as the scene goes (its data).
using uiMateMiniGameClosedFunc = void (*)(void* data);

// The block the hud is opened with: the lives, the hearts, the tag of the pinata whose image the lives show, and the
// hearts that show the heart texture (the rest show the bonus heart).
struct uiMateMiniGameInit_s {
  uint32_t lifeCount;    // +0
  uint32_t heartCount;   // +4
  int32_t imageTag;      // +8
  uint32_t heartsTotal;  // +12
};

inline constexpr uint32_t kMateMiniGameLives = 6;
inline constexpr uint32_t kMateMiniGameHearts = 10;

struct uiMateMiniGame_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle timer;                          // +472 "timer"
  uiXuiHandle clockface;                      // +476 "clockface"
  uiXuiHandle lives[kMateMiniGameLives];      // +480 "life%u"
  uint32_t livesUsed;                         // +504
  uint32_t lifeCount;                         // +508
  Ptr<const void> lifeTexture;                // +512 the pinata's image
  uint32_t clockPaused;                       // +516 the clock was stopped by the pause
  Ptr<const void> heartTexture;               // +520
  Ptr<const void> heartBonusTexture;          // +524
  uiXuiHandle hearts[kMateMiniGameHearts];    // +528 "heartIcon%u"
  uint32_t heartsMade;                        // +568
  uint32_t heartsTotal;                       // +572
  uint32_t heartCount;                        // +576
  uiXuiHandle backgroundForLives;             // +580 "background_for_lives"
  uiXuiHandle nineGrid;                       // +584 "XuiNineGrid2"
  scene::sceneSfxUnit_s clockSfx;             // +588 the clock's tick
  uiXuiHandle speechBubbleIcon;               // +672 "speech_bubble_icon"
  Fn<uiMateMiniGameClosedFunc> closed;        // +676
  Ptr<void> closedData;                       // +680
};

// The block the results are opened with: a word kept at +532.
struct uiMateMiniGameResultsInit_s {
  uint32_t unknown_00;
  uint32_t param;  // +4
};

struct uiMateMiniGameResults_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle titleLabel;             // +472
  uiXuiHandle finishTimeLabel;        // +476
  uiXuiHandle finishTime;             // +480
  uiXuiHandle twinBonusLabel;         // +484
  uiXuiHandle heartsRemainingLabel;   // +488
  uiXuiHandle heartsRemaining;        // +492
  uiXuiHandle wildCardBonusLabel;     // +496
  uiXuiHandle timeRemainingLabel;     // +500
  uiXuiHandle timeRemaining;          // +504 also the money the mini game's SetMoneyValue shows
  uiXuiHandle coinBonusLabel;         // +508
  uiXuiHandle coinBonus;              // +512
  uiXuiHandle pressButtonLabel;       // +516 the element the html text draws its button icons into
  Ptr<uiXuiHtmlText_s> html;          // +520
  uiXuiHandle totalTimeLabel;         // +524
  uiXuiHandle totalTime;              // +528
  uint32_t param;                     // +532 the init block's +4
  Fn<uiMateMiniGameClosedFunc> closed;  // +536
  Ptr<void> closedData;               // +540
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiMateMiniGame_s) == 684 && offsetof(uiMateMiniGame_s, livesUsed) == 504 && offsetof(uiMateMiniGame_s, hearts) == 528);
static_assert(offsetof(uiMateMiniGame_s, clockSfx) == 588 && offsetof(uiMateMiniGame_s, speechBubbleIcon) == 672 && offsetof(uiMateMiniGame_s, closedData) == 680);
static_assert(sizeof(uiMateMiniGameResults_s) == 544 && offsetof(uiMateMiniGameResults_s, html) == 520 && offsetof(uiMateMiniGameResults_s, closed) == 536);
#endif

}  // namespace detip::native::ui
