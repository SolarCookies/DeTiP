#pragma once

// ui_xui_ingame_pip, native: the structs of the scenes stage 1 decompiles in ui_xui_ingame_pip.cpp: the pip (Pip, scene
// 114, the in game messages of the pinata characters: text, choices, money and cutscenes), the photo upload menu
// (PhotosUploadVisionCardMenu, scene 113), the photo viewer (PhotosViewPhoto, scene 97) and the vision card
// (PhotosVisioncard, scene 95). The photo slideshow's structs are the party map group's
// (ui_xui_ingame_partymap_types.h). Each struct keeps the guest's fields in the guest's order after its base; offsets
// in the comments are the guest's and the sizes are asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ds/ui_xui_ds_pip_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "render/render_types.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::live {
struct liveFriendsListInst_s;                      // a friends list (game/live/live_types.h)
using liveFriendsList_s = liveFriendsListInst_s;
}  // namespace detip::native::live

namespace detip::native::support {
struct supportPinataPhotoFile_s;
struct supportPinataPhotoThumbnailLayout_s;
}  // namespace detip::native::support

namespace detip::native::scene {
struct sceneSfxUnit_s;
}  // namespace detip::native::scene

namespace detip::native::ui {

struct uiLocTextArgList_s;
struct uiXuiBlockList_s;           // the gamer tag list (ui_xui_class_pinata_lists_types.h)
struct uiXuiGamertagListEntry_s;   // one of its entries
struct uiXuiSpeechBubble_s;        // a speech bubble (ui_xui_class_controls_types.h)

// ---------------------------------------------------------------------------------------------------------------------
// Pip (scene 114)
// ---------------------------------------------------------------------------------------------------------------------

// What the pip's finished callbacks are called with: the context, the result (0 none, 1 accepted, 2 declined, 3 backed
// out or aborted) and its value (the choice made, the money given, -1 for none). The init block types the two callbacks
// as ui_game_types.h's uiGamePipClosedFunc (the context only); the guest passes all three words.
using uiPipFinishedFunc3 = void (*)(void* context, uint32_t result, uint32_t value);

inline constexpr uint32_t kPipMoneyReels = 7;

// The items the pip shows (uiPipItem_s and its types' members, kPipItem*) are the pip asset's record,
// ui_xui_ds/ui_xui_ds_pip_types.h.

// Pip (1028 bytes on the guest).
struct uiXuiPip_s {
  uiXuiScenePinata_s scene;                           // its owner (+12) the object it shows for; its localPlayer word
                                                      // (+468) set when the pip's user is not the ui's
  uint32_t unknown_1D8;                               // +472
  Fn<uiPipFinishedFunc3> finished;                    // +476
  Ptr<void> finishedContext;                          // +480
  Fn<uiPipFinishedFunc3> finished2;                   // +484 held back while finished2Held is set
  Ptr<void> finished2Context;                         // +488
  uint32_t finished2Held;                             // +492
  uint32_t canLeave;                                  // +496 handed to the cutscene camera
  uint32_t statSeen;                                  // +500 player stat 9128 was set when the pip came up
  uint32_t switchToJournal;                           // +504 the pip shows in the journal
  uint32_t savingAsked;                               // +508 the saving workspace was asked for its auto save
  uint32_t noActions;                                 // +512
  uint32_t counted;                                   // +516 the pip counts in the can do sets
  uint32_t holdsCredits;                              // +520 the pip shows the credits scene
  uint32_t cutscenePip;                               // +524 the pip took over the remote camera
  uint32_t elementState;                              // +528 the pip element's state once its transition is over
  Ptr<uiXuiDsPip_s> queue;                            // +532 its unit word is the item shown next
  Ptr<uiLocTextArgList_s> parseArgs;                  // +536
  int32_t speakerTag;                                 // +540 1 for none
  uint32_t journalEntry;                              // +544
  int32_t substate;                                   // +548 0 idle, 1 loading, 2 movie, 3 text, 4 choice, 5 cutscene,
                                                      // 6 money, 7 behind the journal, 8 hidden behind a scene
  uint32_t viewed;                                    // +552 closed going back
  uint32_t result;                                    // +556
  uint32_t resultValue;                               // +560
  Ptr<const void> portrait;                           // +564 the speaker's portrait's asset data
  uint32_t closeCallbacks;                            // +568 the callbacks are due when the pip hides
  uiXuiHandle wormPrompt;                             // +572
  Ptr<uiXuiSpeechBubble_s> textBubble;                // +576 "edit"
  int32_t journalPage;                                // +580
  uiXuiHandle choiceGroup;                            // +584 "choice_edit"
  uiXuiHandle choiceButtons[kPipChoiceButtons];       // +588
  int32_t choiceStats[kPipChoiceButtons];             // +600
  uint32_t choiceCount;                               // +612
  uint32_t choiceShown;                               // +616 the seed icons are still to hide
  Ptr<uiXuiSpeechBubble_s> choiceBubble;              // +620
  uint32_t choiceSelected;                            // +624
  uint32_t movieScene;                                // +628 the nested movie scene's id
  uint32_t cutsceneMarker;                            // +632 the cutscene camera's id, -1 for none
  uiXuiHandle moneyGroup;                             // +636 "money_edit"
  int32_t moneyAmount;                                // +640
  int32_t moneyDigits[kPipMoneyReels];                // +644 -1 for a disabled reel
  uiXuiHandle moneyReels[kPipMoneyReels];             // +672
  uiXuiHandle moneyAccept;                            // +700 "money_reel_button"
  float moneyRepeatDelay;                             // +704
  uint32_t holdDown;                                  // +708 the reel steps up while held
  uint32_t holdUp;                                    // +712 the reel steps down while held
  uiXuiHandle moneyTotalText;                         // +716 "total_num"
  Ptr<uiXuiSpeechBubble_s> moneyBubble;               // +720
  float musicScales[2];                               // +724 the music's tune and ambient scales before the pip
  Ptr<app::appScene_s> menuMusicScene;                // +732 the computer menu music's scene
  Ptr<scene::sceneSfxUnit_s> menuMusicUnit;           // +736
  Ptr<scene::sceneSfxUnit_s> speechUnit;              // +740
  char itemCue[kPipCueSize];                          // +744 the shown item's speech cue
  char speechCue[kPipCueSize];                        // +872 the pip's own speech cue
  Ptr<app::appScene_s> sfxScene;                      // +1000 the scene its sounds play in
  uint32_t hasItemCue;                                // +1004 the item's cue waits to play
  uint32_t transToFinished;                           // +1008 the transition in is over
  uint32_t speechKind;                                // +1012 0 the item's cue, 1 a first sighting, 2 a character's,
                                                      // 3 a produce's
  int32_t extraActions;                               // +1016
  Ptr<const void> owner;                              // +1020 the object the pip is for: the pip closes when it goes
  uint32_t cutsceneTimer;                             // +1024 handed to the cutscene camera
};

// ---------------------------------------------------------------------------------------------------------------------
// PhotosUploadVisionCardMenu (scene 113)
// ---------------------------------------------------------------------------------------------------------------------

// The function told when the menu is done: its context, the friend's name and xuid (none without one) and whether the
// card was sent.
using uiPhotosUploadDoneFunc = void (*)(void* context, const char16_t* name, uint64_t xuid, uint32_t sent);

// The block the menu is opened with.
struct uiPhotosUploadVisionCardMenuInit_s {
  Fn<uiPhotosUploadDoneFunc> done;  // +0
  Ptr<void> context;                // +4
  uint32_t price;                   // +8
};

// uiPhotosUploadVisionCardMenuParams_s: the menu's ui params ("aid_misc_pinata_ui_params_cached_" of its scene,
// aid_misc_pinata_ui_params_cached_ingamephotosuploadvisioncardmenu), the data assetManOpen gives for it
// (docs/native_install.md 10.4, Misc as native records): the aids of the three pips the menu shows, eight bytes each,
// as PhotosUploadVisionCardMenu::OnInit keeps the pointer at +504 (0x82629998).
struct uiPhotosUploadVisionCardMenuParams_s {
  uint8_t giftConfirm[8];     // +0 aid_pip_pinata_photos_giftcardconfirm, asked once a friend is chosen
  uint8_t shareConfirm[8];    // +8 aid_pip_pinata_photos_sharecardconfirm, when the price can be paid
  uint8_t notEnoughMoney[8];  // +16 aid_pip_pinata_photos_sharecardnotenoughmoney
};

// PhotosUploadVisionCardMenu (516 bytes on the guest): sends a photo's vision card to a friend for its price.
struct uiPhotosUploadVisionCardMenu_s {
  uiXuiScenePinata_s scene;
  int32_t state;                                 // +472 1 friends loading, 2 choosing, 3 confirm, 4 affordable,
                                                 // 5 not affordable, 6 done
  Ptr<live::liveFriendsList_s> friends;          // +476
  Ptr<uiXuiBlockList_s> gamertagList;            // +480 "gamertagList"
  Ptr<uiXuiGamertagListEntry_s> gamertag;        // +484 the friend chosen
  uint32_t pip;                                  // +488 the pip asked, -1 once it closed
  Fn<uiPhotosUploadDoneFunc> done;               // +492
  Ptr<void> doneContext;                         // +496
  uiXuiHandle noFriends;                         // +500 "noFriendsLabel"
  Ptr<const uiPhotosUploadVisionCardMenuParams_s> params;  // +504 the ui params: the three pips' aids
  uint32_t price;                                // +508
  uint32_t sent;                                 // +512
};

// ---------------------------------------------------------------------------------------------------------------------
// PhotosViewPhoto (scene 97)
// ---------------------------------------------------------------------------------------------------------------------

// What the viewer tells as it goes (its context and the result: 0 back, 1 accepted, 2 closed), and once an upload ends.
using uiPhotosViewPhotoClosedFunc = void (*)(void* context, uint32_t result);
using uiPhotosViewPhotoUploadedFunc = void (*)(void* context);

inline constexpr uint32_t kPhotosViewCornerRows = 4;

// The block the viewer is opened with (48 bytes, kept at +528): the callbacks, the row of corners it shows, whether
// the photo may be uploaded, and the photo and its data for the upload.
struct uiPhotosViewPhotoInit_s {
  Fn<uiPhotosViewPhotoClosedFunc> closed;                     // +0
  Ptr<void> closedContext;                                    // +4
  Fn<uiPhotosViewPhotoUploadedFunc> uploaded;                 // +8
  Ptr<void> uploadedContext;                                  // +12
  int32_t row;                                                // +16 the row of corners shown, -1 for none
  uint32_t uploadAllowed;                                     // +20
  Ptr<support::supportPinataPhotoThumbnailLayout_s> photo;    // +24 its header (+12 set for a photo from online)
  Ptr<support::supportPinataPhotoFile_s> file;                // +28
  Ptr<const void> data;                                       // +32
  uint32_t dataSize;                                          // +36
  Ptr<const void> dataB;                                      // +40
  uint32_t dataSizeB;                                         // +44
};

// PhotosViewPhoto (580 bytes on the guest): a photo with its vision card in four rows of corner images.
struct uiPhotosViewPhoto_s {
  uiXuiScenePinata_s scene;
  int32_t state;                                    // +472 0 opening, 1 showing, 2 uploading, 3 closing
  uiXuiHandle photoCorners[kPhotosViewCornerRows];  // +476 "photoTL" and on
  uiXuiHandle mainCorners[kPhotosViewCornerRows];   // +492 "cardMainTL" and on
  uiXuiHandle thumbCorners[kPhotosViewCornerRows];  // +508 "cardThumbTL" and on
  uiXuiHandle hideBarcode;                          // +524
  uiPhotosViewPhotoInit_s init;                     // +528
  uint32_t result;                                  // +576
};

// ---------------------------------------------------------------------------------------------------------------------
// PhotosVisioncard (scene 95)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kVisioncardLogos = 4;
inline constexpr uint32_t kVisioncardCodeSize = 129;

// PhotosVisioncard (692 bytes on the guest): a photo's vision card, its barcode drawn into a texture of its own, the
// scene drawn by hand into its render texture (+392).
struct uiPhotosVisioncard_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle border;                      // +472
  uiXuiHandle photo;                       // +476
  uiXuiHandle barcode;                     // +480
  uiXuiHandle logos[kVisioncardLogos];     // +484 English, Japanese, Korean, traditional Chinese
  uiXuiHandle padlock;                     // +500
  uiXuiHandle gamertag;                    // +504 a text element
  uiXuiHandle barcodeBrush;                // +508 the image brush the barcode element is answered with
  render::TextureId barcodeTexture;        // +512 the texture the barcode is drawn into
  int32_t barcodeRect[4];                  // +516 the offscreen rectangle drawn into: 0, 0, then the sides below
  int32_t barcodeSides[2];                 // +532 the barcode element's width and height rounded up to 8 pixels
  int32_t textureSides[2];                 // +540 and rounded up to 32, the texture's
  char code[kVisioncardCodeSize];          // +548 the encoded card
  uint8_t unknown_2A5[3];
  float borderWidth;                       // +680
  float barcodeWidth;                      // +684 the barcode element's bounds
  float barcodeHeight;                     // +688
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiXuiPip_s) == 1028 && offsetof(uiXuiPip_s, finished) == 476 && offsetof(uiXuiPip_s, queue) == 532 && offsetof(uiXuiPip_s, viewed) == 552);
static_assert(offsetof(uiXuiPip_s, choiceButtons) == 588 && offsetof(uiXuiPip_s, moneyReels) == 672 && offsetof(uiXuiPip_s, musicScales) == 724);
static_assert(offsetof(uiXuiPip_s, itemCue) == 744 && offsetof(uiXuiPip_s, sfxScene) == 1000 && offsetof(uiXuiPip_s, owner) == 1020);
static_assert(sizeof(uiPhotosUploadVisionCardMenu_s) == 516 && offsetof(uiPhotosUploadVisionCardMenu_s, pip) == 488 && offsetof(uiPhotosUploadVisionCardMenu_s, sent) == 512);
static_assert(sizeof(uiPhotosViewPhotoInit_s) == 48 && sizeof(uiPhotosViewPhoto_s) == 580 && offsetof(uiPhotosViewPhoto_s, init) == 528);
static_assert(sizeof(uiPhotosVisioncard_s) == 692 && offsetof(uiPhotosVisioncard_s, barcodeBrush) == 508 && offsetof(uiPhotosVisioncard_s, code) == 548);
static_assert(offsetof(uiPhotosVisioncard_s, borderWidth) == 680);
#endif

}  // namespace detip::native::ui
