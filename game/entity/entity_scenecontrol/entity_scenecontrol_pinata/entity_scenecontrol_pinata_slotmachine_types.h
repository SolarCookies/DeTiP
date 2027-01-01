#pragma once

// entity_scenecontrol_pinata_slotmachine, native: the slot machine shop controller's structures. The instance (2128
// bytes on the guest, its getSize) and parameters (576 bytes) after the scene controller's, the shop item records the
// machine pages through, and the speech phrase lookup the controller keeps (0x83A58990). Names are proposed from the
// stage 1 code (the beta has no layout for them); every offset is the retail one stage 1 reads.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cam/cam_types.h"
#include "game/db/db_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;  // a scene (game/scene)

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenShopItems_s;  // a garden shop's item list (stage 1 game/garden, the garden's +19468 + 40 a shop)

}  // namespace detip::native::garden

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::ui {

struct uiXuiScene_s;           // an XUI scene object of the game's ui classes (stage 1 game/ui)
struct uiShopAccessoriser_s;   // the accessory shop scene, ShopAccessoriser (ui_xui_ingame_shop_accessoriser_types.h)

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// An item the slot machine shows: the fields of a shop item record the controller reads (the garden shop's items and
// the machine's own pages hold them; their full layout belongs to the garden and the slot machine avatar).
struct entitySceneControlPinataSlotMachineItem_s {
  int32_t tag;            // +0x00 supportPinataTag_e
  int32_t kind;           // +0x04 the tag's class (4 accessory, 10 crate, 19 house, 30 hunter, 43 trap)
  int32_t type;           // +0x08 the machine's page kind (0 a class page, 1 buildings, 11 worn, 12 obstacles, 13 surprise crates)
  uint8_t unknown_0C[8];  // +0x0C
  int32_t confirmed;      // +0x14 action 11 goes straight to mode 12 when set
  int32_t inStock;        // +0x18
  uint32_t pos;           // +0x1C an accessory position (14 on a colour), or an index into the page's table
};

// The bytes of the shop's text fields.
inline constexpr uint32_t kSlotMachineTextSize = 128;
inline constexpr uint32_t kSlotMachineCrateNameSize = 16;
inline constexpr uint32_t kSlotMachineCrateMessageSize = 256;
inline constexpr uint32_t kSlotMachineCameraSettings = 5;

// entitySceneControlPinataSlotMachineInst_s: the slot machine shop (2128 bytes on the guest).
struct entitySceneControlPinataSlotMachineInst_s {
  scene::sceneControlObjInst_s base;                        // +0x000
  int32_t mode;                                             // +0x0A0 the shop's mode (entitySceneControlPinataSlotMachine_meSetMode)
  Ptr<app::appScene_s> gardenScene;                         // +0x0A4 the topmost garden's scene when the shop opened
  Ptr<player::playerInst_s> player;                         // +0x0A8 the paying player
  uint8_t unknown_0AC[4];                                   // +0x0AC
  uint32_t active;                                          // +0x0B0 set while the shop is on top of the scene stack
  Ptr<const db::dbAudioCueList_s> musicList;                // +0x0B4 the shop's audio cue list asset
  Ptr<const uint32_t> musicCue;                             // +0x0B8 the tune picked from it
  int32_t musicRef;                                         // +0x0BC its reference on the scene's tune stack
  int32_t closing;                                          // +0x0C0 set: no service is left and the bubble's close does nothing
  int32_t keepCursorTool;                                   // +0x0C4 message 131: the end leaves the garden cursor's tool alone
  int32_t ended;                                            // +0x0C8
  char firstPhrase[kSlotMachineTextSize];                   // +0x0CC the aid of Lottie's phrase for mode 3 ("aid_" when there is one)
  cam::camVirt_s camera;                                    // +0x14C "Slotto McCam"
  float cameraSettings[kSlotMachineCameraSettings];         // +0x1C4 its position, pitch and yaw
  Ptr<pad::padInfo_s> pad;                                  // +0x1D8 "Slotto McPad"
  float padWait;                                            // +0x1DC seconds until the pad moves the machine again
  int32_t machineTag;                                       // +0x1E0
  Ptr<avatar::avatarInst_s> machine;                        // +0x1E4 the slot machine (entityAvatarPinataSlotMachine)
  ml::mlVec machinePos;                                     // +0x1E8
  float machineTurn;                                        // +0x1F4 about the second axis
  float machineScale;                                       // +0x1F8
  uint32_t machineSwitch;                                   // +0x1FC the model's switch bits 2 and 3
  uint32_t machineColour;                                   // +0x200 the model's colour displacement target (its low byte)
  int32_t lottieTag;                                        // +0x204 the shopkeeper's tag
  Ptr<avatar::avatarInst_s> lottie;                         // +0x208 the shopkeeper
  ml::mlVec lottiePos;                                      // +0x20C
  float lottieTurn;                                         // +0x218
  float lottieScale;                                        // +0x21C
  char unknown_220[kSlotMachineTextSize];                   // +0x220 its first byte cleared by the constructor
  char speechAid[kSlotMachineTextSize];                     // +0x2A0 the speech bubble's settings asset
  int32_t propTag;                                          // +0x320 a prop spawned with the shop when the tag is usable
  Ptr<avatar::avatarInst_s> prop;                           // +0x324 also the avatar mirroring Lottie's animations
  ml::mlVec propPos;                                        // +0x328
  float propTurn;                                           // +0x334
  float propScale;                                          // +0x338
  Ptr<ui::uiXuiScene_s> bubble;                             // +0x33C the speech bubble scene
  uint32_t bubbleStopped;                                   // +0x340 set: the bubble's speech is stopped instead of hidden
  uint32_t bubbleOpened;                                    // +0x344 the bubble was opened once
  int32_t shop;                                             // +0x348 which shop (0 general store .. 8 Langston), the player stat base
  float shopRate;                                           // +0x34C the shop's price rate
  uint32_t machineFlags;                                    // +0x350 the model's switch bits 0 and 1
  float sellRate;                                           // +0x354 what the shop pays for an item
  Ptr<garden::gardenShopItems_s> items;                     // +0x358 the garden's items of this shop
  Ptr<entitySceneControlPinataSlotMachineItem_s> item;      // +0x35C the selected item
  uint32_t cursorToolKind;                                  // +0x360 the garden cursor's tool kind when the shop opened (8 for none)
  uint32_t cursorToolExtra;                                 // +0x364 and its +72
  uint32_t cursorReleased;                                  // +0x368 set once the garden's cursor was let go
  float opens;                                              // +0x36C the fraction of the day the shop opens
  float closes;                                             // +0x370 and closes
  Ptr<avatar::avatarInst_s> dressed;                        // +0x374 the animal being dressed
  Ptr<ui::uiShopAccessoriser_s> accessoryShop;              // +0x378 the accessoriser scene (ShopAccessoriser)
  uint32_t accessoriesBought;                               // +0x37C
  int32_t triedOn;                                          // +0x380 the accessory tried on, 1 for none
  uint32_t triedOnPos;                                      // +0x384 its position, 14 for none
  int32_t awaitingHost;                                     // +0x388 set while a buy, sell or swap request waits for the host
  int32_t requestPrice;                                     // +0x38C what the request costs
  Ptr<entitySceneControlPinataSlotMachineItem_s> requestItem;  // +0x390
  int32_t undoTag;                                          // +0x394 the accessory tried on before, or the one sold
  int32_t swapTag;                                          // +0x398 the accessory swapped in
  int32_t swapOldTag;                                       // +0x39C the accessory swapped out
  uint32_t undoPos;                                         // +0x3A0 the position tried on before
  uint8_t unknown_3A4[4];                                   // +0x3A4
  uint32_t crateValue;                                      // +0x3A8 the gift's value
  uint32_t crateMenu;                                       // +0x3AC the friends menu's handle, -1 for none
  uint64_t crateXuid;                                       // +0x3B0 the friend chosen
  char16_t crateName[kSlotMachineCrateNameSize];            // +0x3B8 their name
  char16_t crateMessage[kSlotMachineCrateMessageSize];      // +0x3D8 the gift's message
  uint32_t sale;                                            // +0x5D8 set: prices are the sale's
  Ptr<ui::uiXuiScene_s> messageBox;                         // +0x5DC the shop message box (ShopMessageBox)
  uint32_t hunterService;                                   // +0x5E0 the hunter's service (2 at first)
  uint32_t hunterOut;                                       // +0x5E4 set while the hunter is out on it
  int32_t fetchedTag;                                       // +0x5E8 the tag the hunter was sent for (action 53)
  int32_t fetched;                                          // +0x5EC set by action 53; mode 3's phrase waits for the stick
  int32_t pendingAction;                                    // +0x5F0 the action a first time speech holds back, 65 for none
  Ptr<void> pendingData;                                    // +0x5F4 its item
  uint8_t unknown_5F8[600];                                 // +0x5F8
};

// entitySceneControlPinataSlotMachineParams_s: what the shop is built from (576 bytes on the guest).
struct entitySceneControlPinataSlotMachineParams_s {
  scene::sceneControlObjParams_s base;                      // +0x000
  float cameraSettings[kSlotMachineCameraSettings];         // +0x0D0
  int32_t machineTag;                                       // +0x0E4
  ml::mlVec machinePos;                                     // +0x0E8
  float machineScale;                                       // +0x0F4
  float machineTurn;                                        // +0x0F8
  uint32_t machineSwitch;                                   // +0x0FC
  uint32_t machineColour;                                   // +0x100
  int32_t lottieTag;                                        // +0x104
  ml::mlVec lottiePos;                                      // +0x108
  float lottieScale;                                        // +0x114
  float lottieTurn;                                         // +0x118
  char speechAid[kSlotMachineTextSize];                     // +0x11C
  int32_t propTag;                                          // +0x19C
  ml::mlVec propPos;                                        // +0x1A0
  float propScale;                                          // +0x1AC
  float propTurn;                                           // +0x1B0
  int32_t shop;                                             // +0x1B4
  float opens;                                              // +0x1B8
  float closes;                                             // +0x1BC
  char musicAid[kSlotMachineTextSize];                      // +0x1C0
};

// The speech phrase lookup (0x83A58990, 28 bytes a speech): the index in the shopkeeper's phrase list of each of a
// speech's six phrases, and the last one picked (-1 at first).
inline constexpr uint32_t kSlotMachineSpeeches = 51;
inline constexpr uint32_t kSlotMachineSpeechPhrases = 6;
struct entitySceneControlPinataSlotMachineSpeechPhrases_s {
  int32_t phrases[kSlotMachineSpeechPhrases];
  int32_t last;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataSlotMachineInst_s) == 2128 && offsetof(entitySceneControlPinataSlotMachineInst_s, camera) == 332 && offsetof(entitySceneControlPinataSlotMachineInst_s, pad) == 472);
static_assert(offsetof(entitySceneControlPinataSlotMachineInst_s, speechAid) == 672 && offsetof(entitySceneControlPinataSlotMachineInst_s, bubble) == 828 && offsetof(entitySceneControlPinataSlotMachineInst_s, dressed) == 884);
static_assert(offsetof(entitySceneControlPinataSlotMachineInst_s, crateXuid) == 944 && offsetof(entitySceneControlPinataSlotMachineInst_s, crateMessage) == 984 && offsetof(entitySceneControlPinataSlotMachineInst_s, sale) == 1496);
static_assert(offsetof(entitySceneControlPinataSlotMachineInst_s, pendingAction) == 1520 && offsetof(entitySceneControlPinataSlotMachineInst_s, unknown_5F8) == 1528);
static_assert(sizeof(entitySceneControlPinataSlotMachineParams_s) == 576 && offsetof(entitySceneControlPinataSlotMachineParams_s, speechAid) == 284 && offsetof(entitySceneControlPinataSlotMachineParams_s, propTag) == 412);
static_assert(offsetof(entitySceneControlPinataSlotMachineParams_s, shop) == 436 && offsetof(entitySceneControlPinataSlotMachineParams_s, musicAid) == 448);
static_assert(sizeof(entitySceneControlPinataSlotMachineSpeechPhrases_s) == 28);
#endif

}  // namespace detip::native::entity::scenecontrol
