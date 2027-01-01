#pragma once

// ui_xui_ingame_competition (border, hud, judge selection, leaderboard, options), native: the competition's scenes
// other than the lobby: the competition border, the hud and its message popup, the judge selection, the judge talk
// line, the leaderboard and its list, the options and the quick search. Each struct keeps the guest's fields in the
// guest's order after its base; the sizes are asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>
#include <string>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_params_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_pending.h"

namespace detip::native::fx {
struct effectScreenBlur;  // the screen blur behind the judge selection (game/fx)
}  // namespace detip::native::fx

namespace detip::native::loc {
struct locText_s;  // an open loctext asset (game/loc/loc_types.h)
}  // namespace detip::native::loc

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// CompetitionBorder (scene 108)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kCompetitionBorderTips = 6;
inline constexpr uint32_t kCompetitionBorderTipChars = 1024;

// CompetitionBorder (12884 bytes on the guest): the border of a pinata competition, its sub state on the way into and
// out of the lobby, and six random tips.
struct uiCompetitionBorder_s {
  uiBorder_s border;
  int32_t subState;                                                      // +572
  int32_t closeWhenDone;                                                 // +576 the scene closes once the border is done
  char16_t tips[kCompetitionBorderTips][kCompetitionBorderTipChars];     // +580
  int32_t tip;                                                           // +12868 the tip showing, -1 before the first
  float tipTime;                                                         // +12872 seconds the tip has shown
  Ptr<const void> background;                                            // +12876 the loading background's asset
  int32_t showing;                                                       // +12880
};

// ---------------------------------------------------------------------------------------------------------------------
// CompetitionHud (scene 106) and its message popup (scene 107, a plain pinata scene)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kCompetitionHudSlots = 4;
inline constexpr uint32_t kCompetitionHudAmmo = 3;

// The function the hud's owner is told of a prompt pressed with (the hud's owner, the key and the user).
using uiCompetitionHudPressFunc = void (*)(void* owner, uint32_t key, uint32_t user);

// The block the hud is opened with: its mode (1 a race) and the press callback.
struct uiCompetitionHudInit_s {
  uint32_t unknown_00;
  int32_t mode;                           // +4
  Fn<uiCompetitionHudPressFunc> pressed;  // +8
};

// A slot's fade (20 bytes): its opacity, a word, its meter's centre on screen and its radius.
struct uiCompetitionHudFade_s {
  float opacity;
  uint32_t unknown_04;
  float x;
  float y;
  float radius;
};

// CompetitionHud (848 bytes on the guest): the co-op hud, then per slot three prompts (a button object and its
// element), the meters and ammo pips, the fades, the mode, the start light, the press callback, the message popup and
// the lap display.
struct uiCompetitionHud_s {
  uiCoOpHud_s coop;
  Ptr<uiXuiButton_s> promptButtons[kCompetitionHudSlots];              // +580
  uiXuiHandle promptVisuals[kCompetitionHudSlots];                  // +596
  Ptr<uiXuiButton_s> secondButtons[kCompetitionHudSlots];              // +612
  uiXuiHandle secondVisuals[kCompetitionHudSlots];                  // +628
  Ptr<uiXuiButton_s> reviewButtons[kCompetitionHudSlots];              // +644
  uiXuiHandle reviewVisuals[kCompetitionHudSlots];                  // +660
  uiXuiHandle meters[kCompetitionHudSlots];                         // +676 "pFactorMeter%i"
  uiXuiHandle ammo[kCompetitionHudSlots][kCompetitionHudAmmo];      // +692
  uiCompetitionHudFade_s fades[kCompetitionHudSlots];               // +740
  int32_t mode;                                                     // +820 1 a race, 0 a points game
  int32_t startLight;                                               // +824
  Fn<uiCompetitionHudPressFunc> pressed;                            // +828 told with the scene's owner (+12)
  Ptr<uiXuiScenePinata_s> message;                                  // +832 the message popup while it shows
  uiXuiHandle lapDisplay;                                           // +836
  uiXuiHandle lapCurrent;                                           // +840
  uiXuiHandle lapMax;                                               // +844
};

// ---------------------------------------------------------------------------------------------------------------------
// JudgeSelection (scene 101)
// ---------------------------------------------------------------------------------------------------------------------

struct uiJudgeSelection_s;

inline constexpr uint32_t kJudgeSelectionPlayers = 5;
inline constexpr uint32_t kJudgeSelectionSlots = 4;

// The function told as the selection closes (its context and the scene).
using uiJudgeSelectionClosedFunc = void (*)(void* context, uiJudgeSelection_s* selection);

// The block the judge selection is opened with: the closed callback and its context, and the pick sound.
struct uiJudgeSelectionInit_s {
  Fn<uiJudgeSelectionClosedFunc> closed;  // +0
  Ptr<void> context;                      // +4
  Ptr<void> unknown_08;                   // +8
  uint32_t pickSound;                     // +12
};

// A player block (64 bytes): its list's element and object, its judge's name, description, misc and image elements,
// whether it has picked, whether it still picks here (a local or AI player), the judge it ended with, its list's
// wobble, its AI timer, whether it is the AI's, its pick timers and the scene.
struct uiJudgeSelectionPlayer_s {
  uiXuiHandle scrollList;            // +0 "scrollList%d"
  Ptr<uiXuiScrollyList_s> list;      // +4
  uiXuiHandle judgeName;             // +8
  uiXuiHandle judgeDescription;      // +12
  uiXuiHandle misc;                  // +16
  uiXuiHandle judgeImage;            // +20 "selectedJudge%d"
  int32_t picked;                    // +24
  uint32_t unknown_1C;               // +28
  int32_t canPick;                   // +32
  int32_t finalJudge;                // +36 once the selection finishes
  float wobble;                      // +40
  float aiTimer;                     // +44
  int32_t isAi;                      // +48
  float pickTimer;                   // +52
  float pickTimer2;                  // +56
  Ptr<uiJudgeSelection_s> owner;     // +60
};

// A judge (40 bytes): its shown name, name, shown description and description (heap copies), its shown image and own
// image, its tag and index, the slot that picked it (-1 none) and why it cannot be picked (0 free, 2 unknown, 3 not
// shown at all, 4 taken).
struct uiJudgeSelectionJudge_s {
  Ptr<char16_t> shownName;     // +0
  Ptr<char16_t> name;          // +4
  Ptr<char16_t> shownText;     // +8
  Ptr<char16_t> text;          // +12
  Ptr<const void> image;       // +16 the list's (the default image for an unknown judge)
  Ptr<const void> ownImage;    // +20
  int32_t tag;                 // +24
  int32_t index;               // +28
  int32_t slot;                // +32
  int32_t state;               // +36
};

// JudgeSelection (944 bytes on the guest).
struct uiJudgeSelection_s {
  uiXuiScenePinata_s scene;
  uiJudgeSelectionPlayer_s players[kJudgeSelectionPlayers];   // +472
  ds::dsList2_s judges;                                       // +792 of uiJudgeSelectionJudge_s
  Ptr<const uiJudgeSelectionParams_s> params;                 // +812
  uint32_t localUser;                                         // +816
  uint32_t memberCountPlusOne;                                // +820
  int32_t localSlot;                                          // +824
  Fn<uiJudgeSelectionClosedFunc> closed;                      // +828
  Ptr<void> closedContext;                                    // +832
  uint32_t inboxHandler;                                      // +836 the live message handler registered
  float finishDelay;                                          // +840
  int32_t slotPicks[kJudgeSelectionPlayers];                  // +844 -1 none
  int32_t picksSent;                                          // +864
  int32_t finished;                                           // +868
  float pickTime;                                             // +872
  float pickTime2;                                            // +876
  Ptr<const void> takenImage;                                 // +880
  Ptr<const void> defaultImage;                               // +884
  uint32_t pickSound;                                         // +888
  Ptr<fx::effectScreenBlur> blur;                             // +892 the screen blur behind the screen
  uiXuiHandle clockElements[3 * kJudgeSelectionSlots];        // +896 the slots' "clock%d" elements, then their
                                                              // "hour_hand" (+912) and "countdown" (+928) children
};

// The parts of uiJudgeSelection_s.clockElements: a slot's clock, hour hand and countdown are at these plus the slot.
// (The original reaches the AI's slot 4 past the clocks, into the hands and countdowns.)
inline constexpr uint32_t kJudgeClock = 0;
inline constexpr uint32_t kJudgeClockHand = kJudgeSelectionSlots;
inline constexpr uint32_t kJudgeClockCountdown = 2 * kJudgeSelectionSlots;

// The callbacks a judge list (CompetitionScrollyList, scene 93) is created with: the scrolly list's init block
// (uiXuiScrollyListInit_s: its items filled as the navigate callback, its pick finished, no select callback, focus
// taken when it has a local user, and the arrow keys, price label and held steps words), then the slot holder
// CompetitionScrollyList::OnInit strokes its selection box with (uiCompetitionListCallbacks_s.texture), none here.
// Pointer wide fields, so the 64 bit layout still lines up with both.
using uiScrollyListFillItemFunc = void (*)(uiXuiScrollyList_s* list, uint32_t index, uint32_t a, uint32_t b, uiJudgeSelectionPlayer_s* item);
using uiScrollyListFinishedFunc = uint32_t (*)(uiXuiScrollyList_s* list, uint32_t judge, uiJudgeSelectionPlayer_s* player);
struct uiScrollyListCallbacks_s {
  Fn<uiScrollyListFillItemFunc> fill;      // +0
  Fn<uiScrollyListFinishedFunc> finished;  // +4
  Ptr<void> select;                        // +8
  uint32_t hasUser;                        // +12 the list's takesFocus
  uint32_t arrowKeys;                      // +16
  uint32_t showLabel;                      // +20
  uint32_t pressable;                      // +24 1
  Ptr<const void> holder;                  // +28
};

// The block the avatar finder is opened with: the avatar the cursor points at.
struct uiAvatarFinderInit_s {
  Ptr<avatar::avatarInst_s> avatar;
};

// The judge selection's messages: a client asking the host to pick for a slot (450), a judge picked (451: the judge,
// the slot and whether the pick stands), a client joined (453) and the picks done (455: each slot's judge).
struct uiJudgePickedMsg_s {
  uint32_t judge;
  uint32_t slot;
  uint32_t confirmed;
};

// ---------------------------------------------------------------------------------------------------------------------
// JudgeTalk (scene 102)
// ---------------------------------------------------------------------------------------------------------------------

// JudgeTalk (484 bytes on the guest): the text element of the language's script, its random seed and the line kind.
struct uiJudgeTalk_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle text;  // +472
  uint32_t seed;     // +476
  uint32_t kind;     // +480
};

// ---------------------------------------------------------------------------------------------------------------------
// CompetitionLeaderboard (scene 105) and its list CompetitionLeaderboardItems
// ---------------------------------------------------------------------------------------------------------------------

// A leaderboard entry: its rank (below 0 a rank tag), its name, its player's xuid and its score.
struct uiCompetitionLeaderboardEntry_s {
  int32_t rank;               // +0
  Ptr<const char16_t> name;   // +4
  uint64_t xuid;              // +8
  float score;                // +16
};

// The list's selection changed callback (the journal list pages' kind: the list, a, the data, the position, x, y,
// z).
using uiListSelectionChangedFunc = void (*)(uiXuiHandle list, uint32_t a, void* data, const ml::mlVec2* position, double x, double y, double z);

// CompetitionLeaderboardItems (132 bytes on the guest): a hyper list of the entries.
struct uiCompetitionLeaderboardItems_s {
  uiXuiList_s list;
  Fn<uiListSelectionChangedFunc> selectionChanged;  // +28
  char16_t entryVisual[32];                         // +32 the entries' visual's name
  uint32_t unknown_60;                              // +96
  ds::dsList2_s entries;                            // +100 of uiCompetitionLeaderboardEntry_s
  uint32_t count;                                   // +120
  int32_t showScores;                               // +124
  Ptr<const loc::locText_s> locText;                // +128 the open loc text for the rank names
};

// The functions the leaderboard tells: its owner of the selection (context, selection, aid) and of back or close
// (context, 0 or 3).
using uiLeaderboardSelectionFunc = void (*)(void* context, uint32_t selection, uint64_t aid);
using uiLeaderboardOwnerFunc = void (*)(void* context, uint32_t code);

// The block the leaderboard is opened with.
struct uiCompetitionLeaderboardInit_s {
  Fn<uiLeaderboardSelectionFunc> selection;  // +0
  Fn<uiLeaderboardOwnerFunc> owner;          // +4
  Ptr<void> context;                         // +8
  int32_t custom;                            // +12 the custom label (and the scores) show
  Ptr<const ds::dsList2_s> entries;          // +16
};

// CompetitionLeaderboard (500 bytes on the guest).
struct uiCompetitionLeaderboard_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle list;                          // +472 "leaderboardDisplayList"
  Fn<uiLeaderboardSelectionFunc> selection;  // +476
  Fn<uiLeaderboardOwnerFunc> owner;          // +480
  Ptr<void> context;                         // +484
  Ptr<JournalCursor_s> cursor;               // +488
  uiXuiHandle cursorHint;                    // +492 "button_Cursor"
  int32_t cursorHintPending;                 // +496
};

// ---------------------------------------------------------------------------------------------------------------------
// CompetitionOptions (scene 91) and CompetitionSearchQuick (scene 103)
// ---------------------------------------------------------------------------------------------------------------------

// What the options tell as they close: the link (1 live, 2 system link, 3 neither) and whether the game is public.
struct uiCompetitionOptionsFeedback_s {
  uint32_t link;
  uint32_t isPublic;
};

using uiCompetitionOptionsFinishedFunc = void (*)(void* context, uint32_t accepted, uiCompetitionOptionsFeedback_s* feedback);

// The block the options are opened with.
struct uiCompetitionOptionsInit_s {
  Fn<uiCompetitionOptionsFinishedFunc> finished;  // +0
  Ptr<void> context;                              // +4
  uint32_t unknown_08;                            // +8
  int32_t createGame;                             // +12
};

// CompetitionOptions (524 bytes on the guest): its labels, the choice and what can be chosen.
struct uiCompetitionOptions_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle okLabel;                            // +472
  uiXuiHandle liveLabel;                          // +476
  uiXuiHandle slLabel;                            // +480 system link
  uiXuiHandle rankedLabel;                        // +484
  uiXuiHandle unrankedLabel;                      // +488
  uiXuiHandle publicLabel;                        // +492
  uiXuiHandle privateLabel;                       // +496
  int32_t accepted;                               // +500
  int32_t createGame;                             // +504 the public and private choices count
  int32_t noLive;                                 // +508 live cannot be chosen
  int32_t noSystemLink;                           // +512 system link cannot be chosen
  Fn<uiCompetitionOptionsFinishedFunc> finished;  // +516
  Ptr<void> context;                              // +520
};

using uiCompetitionSearchFinishedFunc = void (*)(void* context, uint32_t joined, int32_t result);

// The block the quick search is opened with.
struct uiCompetitionSearchQuickInit_s {
  Fn<uiCompetitionSearchFinishedFunc> finished;  // +0
  Ptr<void> context;                             // +4
};

// CompetitionSearchQuick (496 bytes on the guest).
struct uiCompetitionSearchQuick_s {
  uiXuiScenePinata_s scene;
  Fn<uiCompetitionSearchFinishedFunc> finished;  // +472
  Ptr<void> context;                             // +476
  int32_t status;                                // +480 1 searching, 2 done, 3 joining, 4 joining failed
  int32_t joined;                                // +484
  int32_t result;                                // +488 the result picked, -1 for none
  uiXuiHandle statusHeading;                     // +492
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiCompetitionBorder_s) == 12884 && offsetof(uiCompetitionBorder_s, tip) == 12868);
static_assert(sizeof(uiCompetitionHud_s) == 848 && offsetof(uiCompetitionHud_s, meters) == 676 && offsetof(uiCompetitionHud_s, mode) == 820);
static_assert(sizeof(uiJudgeSelectionPlayer_s) == 64 && sizeof(uiJudgeSelectionJudge_s) == 40);
static_assert(sizeof(uiJudgeSelection_s) == 944 && offsetof(uiJudgeSelection_s, judges) == 792 && offsetof(uiJudgeSelection_s, blur) == 892);
static_assert(sizeof(uiJudgeTalk_s) == 484);
static_assert(sizeof(uiCompetitionLeaderboardItems_s) == 132 && offsetof(uiCompetitionLeaderboardItems_s, entries) == 100);
static_assert(sizeof(uiCompetitionLeaderboard_s) == 500);
static_assert(sizeof(uiCompetitionOptions_s) == 524 && sizeof(uiCompetitionSearchQuick_s) == 496);
#endif

}  // namespace detip::native::ui
