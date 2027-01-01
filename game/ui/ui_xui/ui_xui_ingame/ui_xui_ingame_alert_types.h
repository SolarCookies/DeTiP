#pragma once

// ui_xui_ingame alerts, native: the structures of the alerts bar (stage 1 ui_xui_ingame_alertsbar.cpp), the alerts on
// it (ui_xui_ingame_alert.cpp and ui_xui_ingame_alert/) and their subject line. Stage 1 reaches the fields by offset;
// the names here come from its comments. Offsets in the comments are the guest's, and in the 32 bit check mode the
// sizes are the guest's (asserted below).
//
// Each class's instance starts with its base class's (the scene's `base`, an alert class's `alert`).
//
// Every alert is an IngameAlert scene. Its vtable is XuiClass_Scene_Pinata's 39 slots followed by 13 of its own
// (IngameAlertFuncs_s); each class's table is an arena object built on first use (the <Class>GetFuncs functions,
// native only and unmarked: the guest's tables are constant data). A slot the guest fills with a shared do nothing
// function (nullsub_1, ReturnOne, rex_Null) holds a local function that does the same.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/award/award_types.h"
#include "game/ds/ds_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

struct uiLocTextArgList_s;
struct uiGameAlertSaved_s;
struct uiXuiHtmlTextObj_s;
struct JournalCursor_s;
struct IngameAlert_s;
struct IngameAlertSubjectLine_s;

// The callback a return to the main garden is confirmed with: the pip's second finished callback (its init block's +8,
// stage 1 ui_xui_ingame_pip.cpp), called with its context (the alert, the init block's returnAlert), the pip's result
// and whether the pip was cancelled.
using IngameAlertReturnFunc = void (*)(IngameAlert_s* alert, uint32_t result, uint32_t cancelled);

// The alert's own vtable slots, after the scene's.
using IngameAlertVoidFunc = void (*)(IngameAlert_s* self);
using IngameAlertAnswerFunc = uint32_t (*)(IngameAlert_s* self);
using IngameAlertWordFunc = uint32_t (*)(IngameAlert_s* self, uint32_t value);
using IngameAlertTickFunc = void (*)(IngameAlert_s* self, float seconds);
using IngameAlertSaveFunc = uiGameAlertSaved_s* (*)(IngameAlert_s* self);
using IngameAlertSubjectFunc = uint32_t (*)(IngameAlert_s* self, char* key, uiLocTextArgList_s* args, const char** group, const char** tag);
using IngameAlertExtraFunc = const award::awardId_s* (*)(IngameAlert_s* self);

// IngameAlertFuncs_s: an alert class's vtable (vtbl_IngameAlert 0x8214D6C8 and the alert classes', 52 slots).
struct IngameAlertFuncs_s {
  uiXuiSceneFuncs_s scene;                        // +0x00
  Fn<IngameAlertVoidFunc> bundleLoaded;           // +0x9C its bundle is in (vtable +156)
  Fn<IngameAlertAnswerFunc> canUnloadBundle;      // +0xA0 it may wait for its bundle while alerts are blocked
  Fn<IngameAlertWordFunc> handleCommand;          // +0xA4 a button's command; nonzero when handled
  Fn<IngameAlertVoidFunc> automaticAction;        // +0xA8 what opening it does
  Fn<IngameAlertWordFunc> alertViewed;            // +0xAC viewed (cancelled or not); nonzero lets it finish
  Fn<IngameAlertTickFunc> customOnTick;           // +0xB0 the class's tick while it rests on the bar
  Fn<IngameAlertWordFunc> customEnableCommands;   // +0xB4 the class's commands on or off
  Fn<IngameAlertSaveFunc> createSaveableAlert;    // +0xB8 a saved alert for the player's log, null for none
  Fn<IngameAlertSubjectFunc> getSubjectLineText;  // +0xBC its subject line's text key and arguments
  Fn<IngameAlertExtraFunc> takeNewName;           // +0xC0 the award block the bar's own subject line shows, once
  Fn<IngameAlertAnswerFunc> canBeRemoved;         // +0xC4
  Fn<IngameAlertAnswerFunc> isDue;                // +0xC8 an automatic alert may appear
  Fn<IngameAlertAnswerFunc> barSwitchKind;        // +0xCC the kind of alerts bar switch it proposes
};

// The block an alert scene is made with (its init data), kept at +1032: the first 36 bytes of every alert class's
// parameters, which go on with the class's own.
struct IngameAlertInit_s {
  uint32_t alertsBar;            // +0x00 the alerts bar's id
  int32_t automatic;             // +0x04 hidden until it appears by itself; saveable
  int32_t keepOpen;              // +0x08
  int32_t timed;                 // +0x0C leaves the bar when its time runs out
  int32_t dismissable;           // +0x10 dismissed with the dismiss command; later, viewed once
  int32_t viewedCancelled;       // +0x14
  Ptr<uint32_t> idOut;           // +0x18 the alert's id handed back here
  Fn<IngameAlertReturnFunc> returnCallback;  // +0x1C what a confirmed return to the main garden runs (null for none)
  Ptr<IngameAlert_s> returnAlert;            // +0x20 its context
};

// The parameters the alerts bar makes an alert of an animal event with (76 bytes on the guest): the bar's id, the
// event's alert words (its gameEventAlertParams_s) and the event's own fields.
struct IngameAlertParams_s {
  IngameAlertInit_s init;
  support::supportPinataGameEventField_u fields[support::kGameEventFields];
};

// The parameters of a mate alert (scene 133): the house, the two parents and the animal, then the mating's 6 byte uid.
struct IngameAlertMateParams_s {
  IngameAlertInit_s init;
  support::supportPinataGameEventField_u house;    // +0x24
  support::supportPinataGameEventField_u parentA;  // +0x28
  support::supportPinataGameEventField_u parentB;  // +0x2C
  support::supportPinataGameEventField_u animal;   // +0x30
  uint8_t uid[6];                                  // +0x34
  uint8_t unknown_3A[2];
};

// The parameters of a mail alert (scene 132): the sender's name and the text, the mail's kind, its crate and flags, and
// its two 16 byte ids.
struct IngameAlertMailParams_s {
  IngameAlertInit_s init;
  support::supportPinataGameEventField_u sender;   // +0x24 a wide string
  support::supportPinataGameEventField_u text;     // +0x28 a wide string
  support::supportPinataGameEventField_u kind;     // +0x2C
  support::supportPinataGameEventField_u crate;    // +0x30
  support::supportPinataGameEventField_u flags;    // +0x34
  uint8_t mailId[16];                              // +0x38
  uint8_t sentId[16];                              // +0x48
};

// IngameAlert (1088 bytes): the base of every alert.
struct IngameAlert_s {
  uiXuiScenePinata_s base;                            // +0x000
  int32_t initialised;                                // +0x1D8 set at the end of OnInit
  float targetX;                                      // +0x1DC the x it slides to, a quiet NaN until placed
  float timeLeft;                                     // +0x1E0
  int32_t focused;                                    // +0x1E4 lit on the bar
  int32_t busy;                                       // +0x1E8 selected on the bar
  uint32_t place;                                     // +0x1EC its slot on the bar
  ml::mlVec selectorPosition;                         // +0x1F0 its "selector" child's position
  float selectorWidth;                                // +0x1FC where the cursor points at it
  float selectorHeight;                               // +0x200
  int32_t bundleLoading;                              // +0x204
  asset::assetDbPackageManagerLoadUnit_s bundle;      // +0x208
  uint8_t bundleId[8];                                // +0x3E0 the bundle's aid
  int32_t bundlePending;                              // +0x3E8 asked for while alerts were blocked
  int32_t returnPip;                                  // +0x3EC the open pip asks for a return to the main garden
  int32_t shown;                                      // +0x3F0
  uint32_t guideShow;                                 // +0x3F4 a guide request waiting for the alert to show
  uint32_t guideFlag;                                 // +0x3F8
  uint32_t guideShown;                                // +0x3FC
  int32_t subState;                                   // +0x400 1 sliding in, 2 sliding to its place, 3 hidden, 4 resting, 5 pip, 6 remote camera, 7 dropping, 8 gone
  int32_t asleep;                                     // +0x404 its bundle let go while alerts sleep; it does not move
  IngameAlertInit_s init;                             // +0x408
  int32_t viewed;                                     // +0x42C reported viewed
  int32_t leftBar;                                    // +0x430 a pip or remote camera opened from it
  uint32_t pip;                                       // +0x434 the pip scene's id, -1 for none
  uint32_t remoteCamera;                              // +0x438 the remote camera scene's id, -1 for none
  uint32_t pipLines;                                  // +0x43C
};

// A node of the alerts bar's lists (16 bytes).
struct IngameAlertsBarNode_s {
  ds::dsLinkedListNode_s link;  // +0x00 prev, next
  uint32_t id;                  // +0x08 the alert's id
  uint32_t index;               // +0x0C its place when it was laid out
};

// IngameAlertsBar (scene 127, 672 bytes).
inline constexpr uint32_t kAlertsBarSlots = 8;
struct IngameAlertsBar_s {
  uiXuiScenePinata_s base;                        // +0x000
  ml::mlVec slots[kAlertsBarSlots];               // +0x1D8 where each alert on show goes (placeholders A2 to A9)
  uint32_t count;                                 // +0x238 alerts on show
  uiXuiHandle switchButton;                       // +0x23C the button that switches to the bar
  uiXuiHandle backButton;                         // +0x240
  uiXuiHandle closeButton;                        // +0x244
  uiXuiHandle nextButton;                         // +0x248 the left stick's
  uiXuiHandle previousButton;                     // +0x24C
  uiXuiHandle nextButtonDpad;                     // +0x250
  uiXuiHandle previousButtonDpad;                 // +0x254
  ds::dsLinkedListNode_s shown;                   // +0x258 the alerts on show (IngameAlertsBarNode_s), first at +4
  Ptr<IngameAlertsBarNode_s> selected;            // +0x260
  int32_t layoutDirty;                            // +0x264
  int32_t onBar;                                  // +0x268 the player is on the bar
  int32_t viewing;                                // +0x26C an alert is open
  Ptr<IngameAlertSubjectLine_s> subjectLine;      // +0x270
  Ptr<IngameAlertSubjectLine_s> subjectLineOnBar; // +0x274 the award subject line
  ds::dsLinkedListNode_s waiting;                 // +0x278 the alerts waiting for room
  int32_t moving;                                 // +0x280
  float targetY;                                  // +0x284
  uint32_t holdNext;                              // +0x288
  uint32_t holdPrevious;                          // +0x28C
  float holdTime;                                 // +0x290
  uiXuiHandle cursorHint;                         // +0x294
  Ptr<JournalCursor_s> cursor;                    // +0x298
  int32_t cursorHintPending;                      // +0x29C
};

// A subject queued on a subject line (276 bytes on the guest): its loc text key, a copy of its arguments, the label
// and tag of its text when it names them, and a copy of the award it gives.
inline constexpr uint32_t kSubjectKeySize = 128;
inline constexpr uint32_t kSubjectNameSize = 64;
struct IngameAlertSubject_s {
  char key[kSubjectKeySize];             // +0x000 the loc text asset
  Ptr<uiLocTextArgList_s> args;          // +0x080 null for none
  char label[kSubjectNameSize];          // +0x084 empty for the "subject" line of tag "0"
  char tag[kSubjectNameSize];            // +0x0C4
  uint8_t unknown_104[12];
  Ptr<award::awardId_s> award;           // +0x110 a copy of the award it gives (glMemAlloc), null for none
};

// IngameAlertSubjectLine (scene 128, 656 bytes).
struct IngameAlertSubjectLine_s {
  uiXuiScenePinata_s base;               // +0x000
  float timer;                           // +0x1D8 how long the current subject has shown
  int32_t subState;                      // +0x1DC 1 waiting, 2 showing, 3 holding, 4 its award growing in, 5 hiding
  ds::dsList2_s queue;                   // +0x1E0 IngameAlertSubject_s
  int32_t closing;                       // +0x1F4
  uiXuiHandle textElement;               // +0x1F8 "text_Label"
  Ptr<uiXuiHtmlText_s> html;             // +0x1FC the text element's html text
  uiXuiHandle awardElement;              // +0x200 "awardPoints", grown in while an award is given
  int32_t manual;                        // +0x204 the next subject shows as soon as there is one
  uint32_t pending;                      // +0x208 points still to give
  uint32_t awardPoints;                  // +0x20C the points the award gives
  award::awardId_s award;                // +0x210 the award given once it has grown in
  float awardScale;                      // +0x288 the scale the award element grows to
  uint32_t unknown_28C;
};

// uiAlertParams_s: the alert parameters (g_ingameAlertParams, 0x83D1F954, 12 bytes, copied from the "alertParams"
// asset as the alert classes are registered): how fast an alert slides and drops, how long it stays, the opacity of an
// unfocused alert.
struct uiAlertParams_s {
  float speed;
  float lifetime;
  float hiddenOpacity;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(IngameAlertFuncs_s) == 208);
static_assert(sizeof(IngameAlertInit_s) == 36 && sizeof(IngameAlertParams_s) == 76);
static_assert(sizeof(IngameAlertMateParams_s) == 60 && sizeof(IngameAlertMailParams_s) == 88);
// The bundle's load unit is the asset module's native one, not the guest's 472 bytes, so IngameAlert's fields after it
// sit where the guest's do only up to it.
static_assert(offsetof(IngameAlert_s, bundle) == 520);
static_assert(sizeof(IngameAlertsBar_s) == 672 && offsetof(IngameAlertsBar_s, shown) == 600 && offsetof(IngameAlertsBar_s, cursor) == 664);
static_assert(sizeof(IngameAlertSubject_s) == 276);
static_assert(sizeof(IngameAlertSubjectLine_s) == 656 && offsetof(IngameAlertSubjectLine_s, award) == 528);
#endif

}  // namespace detip::native::ui
